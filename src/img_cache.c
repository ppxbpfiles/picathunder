#include "img_cache.h"
#include <turbojpeg.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#define CACHE_MAX_SLOTS   64
#define THUMB_MAX_SLOTS   900
#define THUMB_MAX_DIM     384
#define PREFETCH_MAX_Q    8
#define THUMB_MAX_Q       256
#define PREFETCH_WORKERS  16

typedef struct CacheEntry {
    wchar_t     *path;
    uint64_t     path_hash;
    uint64_t     file_size;
    FILETIME     mtime;
    LoadedImage  img;
    size_t       bytes;
    uint64_t     stamp;
} CacheEntry;

static CRITICAL_SECTION g_cs;
static int              g_cs_init = 0;
static HWND             g_notify_hwnd = NULL;

/* Full-size image LRU cache */
static CacheEntry       g_slots[CACHE_MAX_SLOTS];
static size_t           g_total_bytes = 0;
static uint64_t         g_clock = 0;
static int              g_max_dim = 2048;

/* Thumbnail LRU cache (for filmstrip) */
static CacheEntry       g_thumbs[THUMB_MAX_SLOTS];
static uint64_t         g_thumb_clock = 0;
static int              g_thumb_max_dim = THUMB_MAX_DIM;

/* Prefetch worker pool */
static HANDLE           g_workers[PREFETCH_WORKERS];
static int              g_worker_count = 3;
static int              g_worker_override = 0;
static HANDLE           g_sem_work = NULL;
static volatile LONG    g_stop = 0;
static wchar_t         *g_queue[PREFETCH_MAX_Q];
static int              g_q_count = 0;
static uint64_t         g_q_gen = 0;
static uint64_t         g_clear_gen = 0;
static volatile LONG    g_ui_loading = 0;
#define ZIP_MAX_WORKERS 3
static int              g_zip_workers_active = 0;

/* Dedicated normal-priority worker for currently viewed preview->full swap */
static HANDLE           g_urgent_worker = NULL;
static HANDLE           g_ev_urgent = NULL;
static wchar_t          g_urgent_path[MAX_PATH * 2];
static wchar_t          g_urgent_failed_path[MAX_PATH * 2];
static uint64_t         g_urgent_gen = 0;
static volatile LONG    g_urgent_busy = 0;

static wchar_t         *g_tqueue[THUMB_MAX_Q];
static int              g_tq_count = 0;
static uint64_t         g_tq_gen = 0;
static int              g_tbatch_total = 0;
static int              g_tbatch_done = 0;
static int              g_tactive_cnt = 0;
static wchar_t          g_tcur_name[260];

static wchar_t         *g_inflight[PREFETCH_WORKERS];
static volatile LONG    g_disk_cache_enabled = 1;
static CRITICAL_SECTION g_db_cs;    /* serializes SetFilePointerEx + ReadFile/WriteFile on g_dat_handle */
static int              g_db_cs_init = 0;
static SRWLOCK          g_db_srw = SRWLOCK_INIT;

/* Custom high-speed 2-file pack cache: thumbcache.idx + thumbcache.dat
 * - In-memory open-addressing hash table -> O(1) RAM-only lookup (~15 ns on miss, zero disk I/O)
 * - Shared SRWLOCK reads -> multi-threaded concurrent hits
 * - Append-only JPEG writes -> no SQLite WAL/fsync stalls
 * - Atomic index flush + full compaction when exceeding disk budget */
#define PTC_MAGIC   0x31435450u /* "PTC1" */
#define PTC_VERSION 1u

typedef struct PtcHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t reserved;
} PtcHeader;

typedef struct DiskIdxRec {
    uint64_t path_hash; /* 0 = empty slot */
    uint64_t file_size;
    uint32_t mtime_lo;
    uint32_t mtime_hi;
    uint64_t offset;
    uint32_t length;
    uint32_t last_used;
    uint16_t w;
    uint16_t h;
    uint32_t flags;
} DiskIdxRec;

static HANDLE           g_dat_handle = INVALID_HANDLE_VALUE;
static int              g_dat_open = 0;
static int              g_db_open_failed = 0;
static wchar_t          g_dat_path[MAX_PATH * 2];
static wchar_t          g_idx_path[MAX_PATH * 2];
static uint64_t         g_dat_size = 0;
static DiskIdxRec      *g_ht_slots = NULL;
static uint32_t         g_ht_cap = 0;   /* power of 2 */
static uint32_t         g_ht_count = 0;
static int              g_idx_dirty = 0;
static int              g_db_writes_since_flush = 0;

static size_t           g_ram_cache_max_bytes = (192ULL * 1024ULL * 1024ULL);
static int64_t          g_disk_cache_max_bytes = (256LL * 1024LL * 1024LL);
static int64_t          g_disk_cache_target_bytes = (200LL * 1024LL * 1024LL);

static uint64_t hash_path_fnv1a(const wchar_t *path)
{
    uint64_t h = 14695981039346656037ULL;
    while (*path) {
        uint16_t c = (uint16_t)towlower(*path++);
        h ^= (uint8_t)(c & 0xFFu);
        h *= 1099511628211ULL;
        h ^= (uint8_t)((c >> 8) & 0xFFu);
        h *= 1099511628211ULL;
    }
    return h ? h : 1ULL;
}

static int64_t now_unix_sec(void)
{
    FILETIME ft;
    ULARGE_INTEGER ui;
    GetSystemTimeAsFileTime(&ft);
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return (int64_t)((ui.QuadPart / 10000000ULL) - 11644473600ULL);
}

static int ht_grow_locked(uint32_t min_cap)
{
    uint32_t new_cap = 1024;
    DiskIdxRec *new_slots;
    uint32_t i;
    while (new_cap < min_cap && new_cap < (1u << 24)) new_cap <<= 1;
    new_slots = (DiskIdxRec *)calloc(new_cap, sizeof(DiskIdxRec));
    if (!new_slots) return 0;
    if (g_ht_slots && g_ht_cap > 0) {
        uint32_t mask = new_cap - 1;
        for (i = 0; i < g_ht_cap; i++) {
            if (g_ht_slots[i].path_hash != 0) {
                uint32_t pos = (uint32_t)g_ht_slots[i].path_hash & mask;
                while (new_slots[pos].path_hash != 0) pos = (pos + 1) & mask;
                new_slots[pos] = g_ht_slots[i];
            }
        }
        free(g_ht_slots);
    }
    g_ht_slots = new_slots;
    g_ht_cap = new_cap;
    return 1;
}

static DiskIdxRec *ht_find_locked(uint64_t hkey)
{
    uint32_t mask, pos;
    if (!g_ht_slots || g_ht_cap == 0 || hkey == 0) return NULL;
    mask = g_ht_cap - 1;
    pos = (uint32_t)hkey & mask;
    for (;;) {
        uint64_t k = g_ht_slots[pos].path_hash;
        if (k == 0) return NULL;
        if (k == hkey) return &g_ht_slots[pos];
        pos = (pos + 1) & mask;
    }
}

static void ht_put_locked(const DiskIdxRec *rec)
{
    uint32_t mask, pos;
    if (!g_ht_slots || (uint64_t)(g_ht_count + 1) * 100ULL > (uint64_t)g_ht_cap * 65ULL) {
        if (!ht_grow_locked(g_ht_cap ? g_ht_cap * 2 : 1024))
            return;
    }
    mask = g_ht_cap - 1;
    pos = (uint32_t)rec->path_hash & mask;
    for (;;) {
        uint64_t k = g_ht_slots[pos].path_hash;
        if (k == 0) {
            g_ht_slots[pos] = *rec;
            g_ht_count++;
            return;
        }
        if (k == rec->path_hash) {
            g_ht_slots[pos] = *rec;
            return;
        }
        pos = (pos + 1) & mask;
    }
}

static void db_flush_index_locked(void)
{
    wchar_t tmp_path[MAX_PATH * 2];
    HANDLE hf;
    PtcHeader hdr;
    DiskIdxRec *packed = NULL;
    uint32_t i, n = 0;
    DWORD bw = 0;

    if (!g_dat_open || !g_idx_path[0]) return;
    _snwprintf(tmp_path, MAX_PATH * 2 - 1, L"%ls.tmp", g_idx_path);
    tmp_path[MAX_PATH * 2 - 1] = L'\0';

    if (g_ht_count > 0 && g_ht_slots) {
        packed = (DiskIdxRec *)malloc((size_t)g_ht_count * sizeof(DiskIdxRec));
        if (!packed) return;
        for (i = 0; i < g_ht_cap && n < g_ht_count; i++) {
            if (g_ht_slots[i].path_hash != 0)
                packed[n++] = g_ht_slots[i];
        }
    }

    hf = CreateFileW(tmp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        hdr.magic = PTC_MAGIC;
        hdr.version = PTC_VERSION;
        hdr.count = n;
        hdr.reserved = 0;
        WriteFile(hf, &hdr, sizeof(hdr), &bw, NULL);
        if (n > 0 && packed)
            WriteFile(hf, packed, (DWORD)(n * sizeof(DiskIdxRec)), &bw, NULL);
        CloseHandle(hf);
        MoveFileExW(tmp_path, g_idx_path, MOVEFILE_REPLACE_EXISTING);
        g_idx_dirty = 0;
    }
    free(packed);
}

static int cmp_rec_newest(const void *a, const void *b)
{
    const DiskIdxRec *ra = (const DiskIdxRec *)a;
    const DiskIdxRec *rb = (const DiskIdxRec *)b;
    if (rb->last_used > ra->last_used) return 1;
    if (rb->last_used < ra->last_used) return -1;
    return 0;
}

static void db_compact_locked(void)
{
    wchar_t tmp_dat[MAX_PATH * 2];
    DiskIdxRec *recs;
    uint32_t i, n = 0, kept = 0;
    int64_t kept_bytes = 0;
    HANDLE h_out;
    uint8_t *copy_buf = NULL;
    size_t copy_cap = 0;

    if (!g_dat_open || g_dat_handle == INVALID_HANDLE_VALUE || !g_ht_slots || g_ht_count == 0)
        return;

    recs = (DiskIdxRec *)malloc((size_t)g_ht_count * sizeof(DiskIdxRec));
    if (!recs) return;
    for (i = 0; i < g_ht_cap && n < g_ht_count; i++) {
        if (g_ht_slots[i].path_hash != 0 &&
            g_ht_slots[i].length > 0 &&
            g_ht_slots[i].offset + (uint64_t)g_ht_slots[i].length <= g_dat_size) {
            recs[n++] = g_ht_slots[i];
        }
    }
    qsort(recs, n, sizeof(DiskIdxRec), cmp_rec_newest);

    _snwprintf(tmp_dat, MAX_PATH * 2 - 1, L"%ls.tmp", g_dat_path);
    tmp_dat[MAX_PATH * 2 - 1] = L'\0';
    h_out = CreateFileW(tmp_dat, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h_out == INVALID_HANDLE_VALUE) {
        free(recs);
        return;
    }

    EnterCriticalSection(&g_db_cs);
    for (i = 0; i < n; i++) {
        LARGE_INTEGER li;
        DWORD br = 0, bw = 0;
        if (kept_bytes + (int64_t)recs[i].length > g_disk_cache_target_bytes && kept > 0)
            break;
        if (recs[i].length > copy_cap) {
            uint8_t *nb = (uint8_t *)realloc(copy_buf, recs[i].length);
            if (!nb) break;
            copy_buf = nb;
            copy_cap = recs[i].length;
        }
        li.QuadPart = (LONGLONG)recs[i].offset;
        if (!SetFilePointerEx(g_dat_handle, li, NULL, FILE_BEGIN)) continue;
        if (!ReadFile(g_dat_handle, copy_buf, recs[i].length, &br, NULL) || br != recs[i].length) continue;
        if (!WriteFile(h_out, copy_buf, recs[i].length, &bw, NULL) || bw != recs[i].length) break;
        recs[i].offset = (uint64_t)kept_bytes;
        recs[kept++] = recs[i];
        kept_bytes += (int64_t)bw;
    }
    CloseHandle(h_out);
    CloseHandle(g_dat_handle);
    g_dat_handle = INVALID_HANDLE_VALUE;

    if (MoveFileExW(tmp_dat, g_dat_path, MOVEFILE_REPLACE_EXISTING)) {
        g_dat_handle = CreateFileW(g_dat_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                                   NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
        g_dat_size = (uint64_t)kept_bytes;
        free(g_ht_slots);
        g_ht_slots = NULL;
        g_ht_cap = 0;
        g_ht_count = 0;
        if (g_dat_handle != INVALID_HANDLE_VALUE) {
            if (ht_grow_locked(kept * 2 + 1024)) {
                for (i = 0; i < kept; i++)
                    ht_put_locked(&recs[i]);
            }
            db_flush_index_locked();
        } else {
            g_dat_open = 0;
        }
    } else {
        DeleteFileW(tmp_dat);
        g_dat_handle = CreateFileW(g_dat_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                                   NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
        if (g_dat_handle == INVALID_HANDLE_VALUE)
            g_dat_open = 0;
    }
    LeaveCriticalSection(&g_db_cs);
    free(copy_buf);
    free(recs);
}

static int db_ensure_open_locked(void)
{
    wchar_t exe[MAX_PATH * 2];
    DWORD len;
    LARGE_INTEGER fsz;
    HANDLE h_idx;

    if (g_dat_open && g_dat_handle != INVALID_HANDLE_VALUE) return 1;
    if (g_db_open_failed) return 0;

    len = GetModuleFileNameW(NULL, exe, MAX_PATH * 2);
    if (len == 0 || len >= MAX_PATH * 2 - 24) {
        g_db_open_failed = 1;
        return 0;
    }
    while (len > 0 && exe[len - 1] != L'\\' && exe[len - 1] != L'/') len--;
    exe[len] = L'\0';
    _snwprintf(g_dat_path, MAX_PATH * 2 - 1, L"%lsthumbcache.dat", exe);
    g_dat_path[MAX_PATH * 2 - 1] = L'\0';
    _snwprintf(g_idx_path, MAX_PATH * 2 - 1, L"%lsthumbcache.idx", exe);
    g_idx_path[MAX_PATH * 2 - 1] = L'\0';

    g_dat_handle = CreateFileW(g_dat_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                               NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
    if (g_dat_handle == INVALID_HANDLE_VALUE) {
        g_db_open_failed = 1;
        return 0;
    }
    fsz.QuadPart = 0;
    GetFileSizeEx(g_dat_handle, &fsz);
    g_dat_size = (fsz.QuadPart > 0) ? (uint64_t)fsz.QuadPart : 0;

    g_ht_count = 0;
    if (!ht_grow_locked(2048)) {
        CloseHandle(g_dat_handle);
        g_dat_handle = INVALID_HANDLE_VALUE;
        g_db_open_failed = 1;
        return 0;
    }

    h_idx = CreateFileW(g_idx_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h_idx != INVALID_HANDLE_VALUE) {
        PtcHeader hdr;
        DWORD br = 0;
        int valid = 0;
        if (ReadFile(h_idx, &hdr, sizeof(hdr), &br, NULL) && br == sizeof(hdr) &&
            hdr.magic == PTC_MAGIC && hdr.version == PTC_VERSION && hdr.count <= 2000000u) {
            valid = 1;
            if (hdr.count > 0) {
                DiskIdxRec *recs = (DiskIdxRec *)malloc((size_t)hdr.count * sizeof(DiskIdxRec));
                if (recs) {
                    DWORD need = (DWORD)(hdr.count * sizeof(DiskIdxRec));
                    if (ReadFile(h_idx, recs, need, &br, NULL) && br == need) {
                        uint32_t i;
                        ht_grow_locked(hdr.count * 2 + 1024);
                        for (i = 0; i < hdr.count; i++) {
                            if (recs[i].path_hash != 0 &&
                                recs[i].length > 0 && recs[i].length <= (4u << 20) &&
                                recs[i].offset + (uint64_t)recs[i].length <= g_dat_size) {
                                ht_put_locked(&recs[i]);
                            }
                        }
                    } else {
                        valid = 0;
                    }
                    free(recs);
                }
            }
        }
        CloseHandle(h_idx);
        if (!valid && g_dat_size > 0) {
            /* Corrupt index -> reset data file cleanly */
            LARGE_INTEGER zero = { { 0, 0 } };
            SetFilePointerEx(g_dat_handle, zero, NULL, FILE_BEGIN);
            SetEndOfFile(g_dat_handle);
            g_dat_size = 0;
        }
    } else if (g_dat_size > 0) {
        /* No index file -> reset orphaned data file */
        LARGE_INTEGER zero = { { 0, 0 } };
        SetFilePointerEx(g_dat_handle, zero, NULL, FILE_BEGIN);
        SetEndOfFile(g_dat_handle);
        g_dat_size = 0;
    }

    g_dat_open = 1;
    g_idx_dirty = 0;
    return 1;
}

static void db_close_locked(void)
{
    if (g_dat_open && g_idx_dirty)
        db_flush_index_locked();
    if (g_dat_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(g_dat_handle);
        g_dat_handle = INVALID_HANDLE_VALUE;
    }
    free(g_ht_slots);
    g_ht_slots = NULL;
    g_ht_cap = 0;
    g_ht_count = 0;
    g_dat_open = 0;
    g_dat_size = 0;
    g_idx_dirty = 0;
}

static int disk_cache_load(const wchar_t *path, uint64_t fsize, FILETIME mtime, LoadedImage *out)
{
    uint8_t *jbuf = NULL;
    size_t jsz = 0;
    tjhandle tj = NULL;
    int w = 0, h = 0, subsamp = 0, cs = 0, stride;
    uint8_t *bgr = NULL;
    uint64_t hkey;

    memset(out, 0, sizeof(*out));
    if (!g_db_cs_init || !InterlockedCompareExchange(&g_disk_cache_enabled, 0, 0))
        return 0;
    if (!path || !path[0] || wcsncmp(path, L"zip://", 6) == 0)
        return 0;

    hkey = hash_path_fnv1a(path);

    AcquireSRWLockShared(&g_db_srw);
    if (!g_dat_open && !g_db_open_failed) {
        ReleaseSRWLockShared(&g_db_srw);
        AcquireSRWLockExclusive(&g_db_srw);
        db_ensure_open_locked();
        ReleaseSRWLockExclusive(&g_db_srw);
        AcquireSRWLockShared(&g_db_srw);
    }
    if (g_dat_open && g_dat_handle != INVALID_HANDLE_VALUE) {
        DiskIdxRec *rec = ht_find_locked(hkey);
        if (rec &&
            rec->file_size == fsize &&
            rec->mtime_lo == mtime.dwLowDateTime &&
            rec->mtime_hi == mtime.dwHighDateTime &&
            rec->length > 0 && rec->length <= (4u << 20) &&
            rec->offset + (uint64_t)rec->length <= g_dat_size) {
            uint64_t off = rec->offset;
            DWORD len = rec->length;
            rec->last_used = (uint32_t)now_unix_sec();
            jbuf = (uint8_t *)malloc(len);
            if (jbuf) {
                LARGE_INTEGER li;
                DWORD br = 0;
                li.QuadPart = (LONGLONG)off;
                EnterCriticalSection(&g_db_cs);
                if (SetFilePointerEx(g_dat_handle, li, NULL, FILE_BEGIN) &&
                    ReadFile(g_dat_handle, jbuf, len, &br, NULL) && br == len) {
                    jsz = (size_t)br;
                }
                LeaveCriticalSection(&g_db_cs);
            }
        }
    }
    ReleaseSRWLockShared(&g_db_srw);

    if (!jbuf || jsz == 0) {
        free(jbuf);
        return 0;
    }

    tj = tjInitDecompress();
    if (!tj) { free(jbuf); return 0; }
    if (tjDecompressHeader3(tj, jbuf, (unsigned long)jsz, &w, &h, &subsamp, &cs) != 0 ||
        w <= 0 || h <= 0 || w > 1024 || h > 1024) {
        tjDestroy(tj);
        free(jbuf);
        return 0;
    }
    stride = (w * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
    if (!bgr) {
        tjDestroy(tj);
        free(jbuf);
        return 0;
    }
    if (tjDecompress2(tj, jbuf, (unsigned long)jsz, bgr, w, stride, h, TJPF_BGR, TJFLAG_FASTDCT) != 0) {
        free(bgr);
        tjDestroy(tj);
        free(jbuf);
        return 0;
    }
    tjDestroy(tj);
    free(jbuf);

    out->w = w;
    out->h = h;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, L"PackCache", 127);
    out->source_info[127] = L'\0';
    return 1;
}

static int should_disk_cache_auto(const wchar_t *path, uint64_t fsize, uint64_t decode_ms)
{
    const wchar_t *dot;
    if (decode_ms >= 25 || fsize >= (2ULL << 20))
        return 1;
    dot = wcsrchr(path, L'.');
    if (dot) {
        if (_wcsicmp(dot, L".webp") == 0 || _wcsicmp(dot, L".pdf") == 0 ||
            _wcsicmp(dot, L".zip") == 0  || _wcsicmp(dot, L".cbz") == 0 ||
            _wcsicmp(dot, L".rar") == 0  || _wcsicmp(dot, L".cbr") == 0 ||
            _wcsicmp(dot, L".7z") == 0   || _wcsicmp(dot, L".heic") == 0 ||
            _wcsicmp(dot, L".heif") == 0 || _wcsicmp(dot, L".avif") == 0 ||
            _wcsicmp(dot, L".jxl") == 0  || _wcsicmp(dot, L".cr2") == 0 ||
            _wcsicmp(dot, L".cr3") == 0  || _wcsicmp(dot, L".nef") == 0 ||
            _wcsicmp(dot, L".arw") == 0  || _wcsicmp(dot, L".raf") == 0 ||
            _wcsicmp(dot, L".orf") == 0  || _wcsicmp(dot, L".rw2") == 0 ||
            _wcsicmp(dot, L".dng") == 0  || _wcsicmp(dot, L".psd") == 0 ||
            _wcsicmp(dot, L".tif") == 0  || _wcsicmp(dot, L".tiff") == 0)
            return 1;
    }
    return 0;
}

static void disk_cache_save(const wchar_t *path, uint64_t fsize, FILETIME mtime,
                            const LoadedImage *thumb, uint64_t decode_ms, int force_save)
{
    tjhandle tj;
    unsigned char *jbuf = NULL;
    unsigned long jsz = 0;
    int64_t hkey;
    LONG mode = InterlockedCompareExchange(&g_disk_cache_enabled, 0, 0);

    if (!g_db_cs_init || (!force_save && mode <= 0))
        return;
    if (!force_save && mode == 1 && !should_disk_cache_auto(path, fsize, decode_ms))
        return;
    if (!path || !path[0] || wcsncmp(path, L"zip://", 6) == 0)
        return;
    if (!thumb || !thumb->bgr || thumb->w <= 0 || thumb->h <= 0)
        return;

    tj = tjInitCompress();
    if (!tj) return;
    if (tjCompress2(tj, thumb->bgr, thumb->w, thumb->stride, thumb->h,
                    TJPF_BGR, &jbuf, &jsz, TJSAMP_420, 82, TJFLAG_FASTDCT) != 0 || !jbuf || jsz == 0) {
        if (jbuf) tjFree(jbuf);
        tjDestroy(tj);
        return;
    }
    tjDestroy(tj);

    hkey = (int64_t)hash_path_fnv1a(path);

    AcquireSRWLockExclusive(&g_db_srw);
    if (db_ensure_open_locked() && g_dat_handle != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER zero = { { 0, 0 } }, end_pos = { { 0, 0 } };
        DWORD bw = 0;
        EnterCriticalSection(&g_db_cs);
        if (SetFilePointerEx(g_dat_handle, zero, &end_pos, FILE_END) &&
            WriteFile(g_dat_handle, jbuf, (DWORD)jsz, &bw, NULL) && bw == (DWORD)jsz) {
            DiskIdxRec rec;
            memset(&rec, 0, sizeof(rec));
            rec.path_hash = (uint64_t)hkey;
            rec.file_size = fsize;
            rec.mtime_lo  = mtime.dwLowDateTime;
            rec.mtime_hi  = mtime.dwHighDateTime;
            rec.offset    = (uint64_t)end_pos.QuadPart;
            rec.length    = bw;
            rec.last_used = (uint32_t)now_unix_sec();
            rec.w         = (uint16_t)thumb->w;
            rec.h         = (uint16_t)thumb->h;
            g_dat_size    = (uint64_t)end_pos.QuadPart + (uint64_t)bw;
            LeaveCriticalSection(&g_db_cs);
            ht_put_locked(&rec);
            g_idx_dirty = 1;
            if (++g_db_writes_since_flush >= 256) {
                g_db_writes_since_flush = 0;
                db_flush_index_locked();
            }
            if ((int64_t)g_dat_size > g_disk_cache_max_bytes) {
                db_compact_locked();
            }
        } else {
            LeaveCriticalSection(&g_db_cs);
        }
    }
    ReleaseSRWLockExclusive(&g_db_srw);
    tjFree(jbuf);
}

void img_cache_set_disk_cache(int mode)
{
    if (mode < 0) mode = 0;
    if (mode > 2) mode = 2;
    InterlockedExchange(&g_disk_cache_enabled, mode);
}

int img_cache_get_disk_cache(void)
{
    return (int)InterlockedCompareExchange(&g_disk_cache_enabled, 0, 0);
}

void img_cache_clear_thumb_prefetch(void)
{
    if (!g_cs_init) return;
    EnterCriticalSection(&g_cs);
    g_tq_count = 0;
    g_tq_gen++;
    LeaveCriticalSection(&g_cs);
}

int img_cache_clear_disk_cache(void)
{
    int removed = 0;
    if (!g_db_cs_init)
        return 0;

    AcquireSRWLockExclusive(&g_db_srw);
    if (db_ensure_open_locked()) {
        LARGE_INTEGER zero = { { 0, 0 } };
        removed = (int)g_ht_count;
        if (g_ht_slots && g_ht_cap > 0)
            memset(g_ht_slots, 0, (size_t)g_ht_cap * sizeof(DiskIdxRec));
        g_ht_count = 0;
        EnterCriticalSection(&g_db_cs);
        if (g_dat_handle != INVALID_HANDLE_VALUE) {
            SetFilePointerEx(g_dat_handle, zero, NULL, FILE_BEGIN);
            SetEndOfFile(g_dat_handle);
        }
        LeaveCriticalSection(&g_db_cs);
        g_dat_size = 0;
        g_idx_dirty = 0;
        if (g_idx_path[0]) DeleteFileW(g_idx_path);
    }
    ReleaseSRWLockExclusive(&g_db_srw);
    return removed;
}

static int get_stat(const wchar_t *path, uint64_t *out_size, FILETIME *out_mtime)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!path || !path[0])
        return 0;
    if (wcsncmp(path, L"zip://", 6) == 0) {
        *out_size = 1;
        out_mtime->dwLowDateTime = 0;
        out_mtime->dwHighDateTime = 0;
        return 1;
    }
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
        return 0;
    *out_size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
    *out_mtime = fad.ftLastWriteTime;
    return 1;
}

static int clone_image(const LoadedImage *src, LoadedImage *dst)
{
    size_t bytes;
    memset(dst, 0, sizeof(*dst));
    if (!src || !src->bgr || src->w <= 0 || src->h <= 0)
        return 0;
    bytes = (size_t)src->stride * (size_t)src->h;
    dst->bgr = (uint8_t *)malloc(bytes);
    if (!dst->bgr)
        return 0;
    memcpy(dst->bgr, src->bgr, bytes);
    dst->w = src->w;
    dst->h = src->h;
    dst->stride = src->stride;
    wcsncpy(dst->source_info, src->source_info, 127);
    dst->source_info[127] = L'\0';
    return 1;
}

static int make_downscaled_thumb(const LoadedImage *src, int max_dim, LoadedImage *dst)
{
    int sw = src->w, sh = src->h;
    int dw, dh, dstride, y, x;
    uint8_t *bgr;

    memset(dst, 0, sizeof(*dst));
    if (!src || !src->bgr || sw <= 0 || sh <= 0)
        return 0;

    if (sw <= max_dim && sh <= max_dim)
        return clone_image(src, dst);

    if (sw >= sh) {
        dw = max_dim;
        dh = (int)((double)sh * (double)max_dim / (double)sw + 0.5);
    } else {
        dh = max_dim;
        dw = (int)((double)sw * (double)max_dim / (double)sh + 0.5);
    }
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;

    dstride = (dw * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!bgr)
        return 0;

    for (y = 0; y < dh; y++) {
        int sy = (int)(((int64_t)y * sh) / dh);
        const uint8_t *srow = src->bgr + (size_t)sy * (size_t)src->stride;
        uint8_t *drow = bgr + (size_t)y * (size_t)dstride;
        for (x = 0; x < dw; x++) {
            int sx = (int)(((int64_t)x * sw) / dw);
            drow[x * 3 + 0] = srow[sx * 3 + 0];
            drow[x * 3 + 1] = srow[sx * 3 + 1];
            drow[x * 3 + 2] = srow[sx * 3 + 2];
        }
        if (dw * 3 < dstride)
            memset(drow + dw * 3, 0, (size_t)(dstride - dw * 3));
    }

    dst->w = dw;
    dst->h = dh;
    dst->stride = dstride;
    dst->bgr = bgr;
    wcsncpy(dst->source_info, src->source_info, 127);
    return 1;
}

static void free_slot_locked(int i)
{
    g_total_bytes -= g_slots[i].bytes;
    free(g_slots[i].path);
    img_loader_free(&g_slots[i].img);
    memset(&g_slots[i], 0, sizeof(g_slots[i]));
}

static void evict_one_locked(void)
{
    int i, victim = -1;
    uint64_t oldest = UINT64_MAX;
    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        if (g_slots[i].path && g_slots[i].stamp < oldest) {
            oldest = g_slots[i].stamp;
            victim = i;
        }
    }
    if (victim >= 0)
        free_slot_locked(victim);
}

static int find_slot_locked(const wchar_t *path, uint64_t fsize, FILETIME mtime)
{
    int i;
    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        CacheEntry *e = &g_slots[i];
        if (e->path && e->file_size == fsize &&
            e->mtime.dwLowDateTime == mtime.dwLowDateTime &&
            e->mtime.dwHighDateTime == mtime.dwHighDateTime &&
            _wcsicmp(e->path, path) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_thumb_locked(const wchar_t *path, uint64_t fsize, FILETIME mtime)
{
    uint64_t h = hash_path_fnv1a(path);
    int i;
    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        CacheEntry *e = &g_thumbs[i];
        if (e->path && e->path_hash == h && e->file_size == fsize &&
            e->mtime.dwLowDateTime == mtime.dwLowDateTime &&
            e->mtime.dwHighDateTime == mtime.dwHighDateTime &&
            _wcsicmp(e->path, path) == 0) {
            return i;
        }
    }
    return -1;
}

static void store_thumb_locked(const wchar_t *path, uint64_t fsize, FILETIME mtime, const LoadedImage *thumb)
{
    uint64_t h = hash_path_fnv1a(path);
    int i, slot = -1;
    uint64_t oldest = UINT64_MAX;
    wchar_t *pdup;
    LoadedImage copy;

    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        if (g_thumbs[i].path && g_thumbs[i].path_hash == h && _wcsicmp(g_thumbs[i].path, path) == 0) {
            free(g_thumbs[i].path);
            img_loader_free(&g_thumbs[i].img);
            memset(&g_thumbs[i], 0, sizeof(g_thumbs[i]));
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        for (i = 0; i < THUMB_MAX_SLOTS; i++) {
            if (!g_thumbs[i].path) {
                slot = i;
                break;
            }
            if (g_thumbs[i].stamp < oldest) {
                oldest = g_thumbs[i].stamp;
                slot = i;
            }
        }
    }
    if (slot < 0)
        return;

    pdup = _wcsdup(path);
    if (!pdup) return;
    if (!clone_image(thumb, &copy)) {
        free(pdup);
        return;
    }

    free(g_thumbs[slot].path);
    img_loader_free(&g_thumbs[slot].img);
    g_thumbs[slot].path = pdup;
    g_thumbs[slot].path_hash = h;
    g_thumbs[slot].file_size = fsize;
    g_thumbs[slot].mtime = mtime;
    g_thumbs[slot].img = copy;
    g_thumbs[slot].bytes = (size_t)copy.stride * (size_t)copy.h;
    g_thumbs[slot].stamp = ++g_thumb_clock;
}

static void store_locked(const wchar_t *path, uint64_t fsize, FILETIME mtime, const LoadedImage *img)
{
    size_t bytes = (size_t)img->stride * (size_t)img->h;
    int i, slot = -1;
    LoadedImage copy;
    wchar_t *pdup;

    /* Also populate thumbnail cache from this decoded image (zero extra I/O) */
    if (find_thumb_locked(path, fsize, mtime) < 0) {
        LoadedImage th;
        if (make_downscaled_thumb(img, g_thumb_max_dim, &th)) {
            store_thumb_locked(path, fsize, mtime, &th);
            img_loader_free(&th);
        }
    }

    if (bytes == 0 || bytes > g_ram_cache_max_bytes / 2)
        return;

    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        if (g_slots[i].path && _wcsicmp(g_slots[i].path, path) == 0) {
            free_slot_locked(i);
            slot = i;
            break;
        }
    }

    while (g_total_bytes + bytes > g_ram_cache_max_bytes) {
        size_t before = g_total_bytes;
        evict_one_locked();
        if (g_total_bytes == before)
            break;
    }

    if (slot < 0) {
        for (i = 0; i < CACHE_MAX_SLOTS; i++) {
            if (!g_slots[i].path) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) {
        evict_one_locked();
        for (i = 0; i < CACHE_MAX_SLOTS; i++) {
            if (!g_slots[i].path) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0)
        return;

    pdup = _wcsdup(path);
    if (!pdup)
        return;
    if (!clone_image(img, &copy)) {
        free(pdup);
        return;
    }

    g_slots[slot].path = pdup;
    g_slots[slot].file_size = fsize;
    g_slots[slot].mtime = mtime;
    g_slots[slot].img = copy;
    g_slots[slot].bytes = bytes;
    g_slots[slot].stamp = ++g_clock;
    g_total_bytes += bytes;
}

static int is_inflight_locked(const wchar_t *path)
{
    int i;
    for (i = 0; i < PREFETCH_WORKERS; i++) {
        if (g_inflight[i] && _wcsicmp(g_inflight[i], path) == 0)
            return 1;
    }
    return 0;
}

static DWORD WINAPI prefetch_worker_proc(LPVOID param)
{
    int worker_id = (int)(intptr_t)param;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    while (!InterlockedCompareExchange(&g_stop, 0, 0)) {
        wchar_t *job_path = NULL;
        uint64_t job_gen = 0;
        uint64_t clear_gen = 0;
        int is_thumb_job = 0;
        int is_zip_job = 0;

        if (WaitForSingleObject(g_sem_work, 250) != WAIT_OBJECT_0)
            continue;
        if (InterlockedCompareExchange(&g_stop, 0, 0))
            break;

        /* Yield briefly if UI thread or urgent full-image worker is actively decoding */
        while ((InterlockedCompareExchange(&g_ui_loading, 0, 0) > 0 ||
                InterlockedCompareExchange(&g_urgent_busy, 0, 0) > 0) &&
               !InterlockedCompareExchange(&g_stop, 0, 0)) {
            Sleep(12);
        }
        if (InterlockedCompareExchange(&g_stop, 0, 0))
            break;

        EnterCriticalSection(&g_cs);
        /* Prioritize full-image prefetch first, then thumbnail prefetch */
        while (g_q_count > 0) {
            wchar_t *cand = g_queue[0];
            int cand_zip = (wcsncmp(cand, L"zip://", 6) == 0);
            if (cand_zip && g_zip_workers_active >= ZIP_MAX_WORKERS) {
                /* Limit concurrent archive decoders to avoid lock contention while allowing multi-core AVIF/WebP decode */
                break;
            }
            memmove(&g_queue[0], &g_queue[1], (size_t)(g_q_count - 1) * sizeof(wchar_t *));
            g_queue[g_q_count - 1] = NULL;
            g_q_count--;
            if (is_inflight_locked(cand)) {
                free(cand);
                continue;
            }
            job_path = cand;
            job_gen = g_q_gen;
            clear_gen = g_clear_gen;
            is_thumb_job = 0;
            is_zip_job = cand_zip;
            if (is_zip_job) g_zip_workers_active++;
            g_inflight[worker_id] = job_path;
            break;
        }
        if (!job_path) {
            while (g_tq_count > 0) {
                wchar_t *cand = g_tqueue[0];
                int cand_zip = (wcsncmp(cand, L"zip://", 6) == 0);
                if (cand_zip && g_zip_workers_active >= ZIP_MAX_WORKERS)
                    break;
                memmove(&g_tqueue[0], &g_tqueue[1], (size_t)(g_tq_count - 1) * sizeof(wchar_t *));
                g_tqueue[g_tq_count - 1] = NULL;
                g_tq_count--;
                if (is_inflight_locked(cand)) {
                    free(cand);
                    continue;
                }
                job_path = cand;
                job_gen = g_tq_gen;
                clear_gen = g_clear_gen;
                is_thumb_job = 1;
                is_zip_job = cand_zip;
                if (is_zip_job) g_zip_workers_active++;
                g_inflight[worker_id] = job_path;
                g_tactive_cnt++;
                {
                    const wchar_t *p = job_path;
                    const wchar_t *base = p;
                    while (*p) {
                        if (*p == L'\\' || *p == L'/' || *p == L'|')
                            base = p + 1;
                        p++;
                    }
                    wcsncpy(g_tcur_name, base, 259);
                    g_tcur_name[259] = L'\0';
                }
                break;
            }
        }
        LeaveCriticalSection(&g_cs);

        if (!job_path)
            continue;

        {
            uint64_t fsize = 0;
            FILETIME mtime = {0, 0};
            if (get_stat(job_path, &fsize, &mtime)) {
                int already = 0;
                EnterCriticalSection(&g_cs);
                already = is_thumb_job
                    ? (find_thumb_locked(job_path, fsize, mtime) >= 0)
                    : (find_slot_locked(job_path, fsize, mtime) >= 0);
                LeaveCriticalSection(&g_cs);

                if (!already && !InterlockedCompareExchange(&g_stop, 0, 0)) {
                    LoadedImage img;
                    int dim = is_thumb_job ? g_thumb_max_dim : g_max_dim;
                    int loaded_ok = 0;
                    int from_disk = 0;
                    uint64_t decode_ms = 0;
                    if (is_thumb_job && disk_cache_load(job_path, fsize, mtime, &img)) {
                        loaded_ok = 1;
                        from_disk = 1;
                    } else {
                        uint64_t t0 = GetTickCount64();
                        if (img_loader_load(job_path, dim, &img)) {
                            loaded_ok = 1;
                            decode_ms = GetTickCount64() - t0;
                        }
                    }
                    if (loaded_ok) {
                        int stored_thumb = 0;
                        EnterCriticalSection(&g_cs);
                        if (!InterlockedCompareExchange(&g_stop, 0, 0) && g_clear_gen == clear_gen) {
                            if (is_thumb_job) {
                                store_thumb_locked(job_path, fsize, mtime, &img);
                                stored_thumb = 1;
                            } else {
                                store_locked(job_path, fsize, mtime, &img);
                                stored_thumb = 1;
                            }
                        }
                        LeaveCriticalSection(&g_cs);
                        if (stored_thumb && g_notify_hwnd)
                            PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
                        /* Persist to disk cache AFTER displaying on screen so UI sees it immediately */
                        if (is_thumb_job && !from_disk && !InterlockedCompareExchange(&g_stop, 0, 0))
                            disk_cache_save(job_path, fsize, mtime, &img, decode_ms, 0);
                        img_loader_free(&img);
                    }
                }
            }
        }

        EnterCriticalSection(&g_cs);
        g_inflight[worker_id] = NULL;
        if (is_zip_job) {
            if (g_zip_workers_active > 0) g_zip_workers_active--;
            if (g_sem_work && (g_q_count > 0 || g_tq_count > 0))
                ReleaseSemaphore(g_sem_work, 1, NULL);
        }
        if (is_thumb_job) {
            if (g_tactive_cnt > 0) g_tactive_cnt--;
            if (g_tq_gen == job_gen) g_tbatch_done++;
            if (g_tactive_cnt == 0 && g_tq_count == 0)
                g_tcur_name[0] = L'\0';
        }
        LeaveCriticalSection(&g_cs);
        if (is_thumb_job && g_notify_hwnd && !InterlockedCompareExchange(&g_stop, 0, 0))
            PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
        free(job_path);
    }

    CoUninitialize();
    return 0;
}

static DWORD WINAPI urgent_worker_proc(LPVOID param)
{
    (void)param;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    while (!InterlockedCompareExchange(&g_stop, 0, 0)) {
        wchar_t my_path[MAX_PATH * 2];
        uint64_t clear_gen = 0;
        int has_job = 0;

        if (WaitForSingleObject(g_ev_urgent, 250) != WAIT_OBJECT_0) {
            if (InterlockedCompareExchange(&g_stop, 0, 0))
                break;
            continue;
        }
        if (InterlockedCompareExchange(&g_stop, 0, 0))
            break;

        for (;;) {
            if (InterlockedCompareExchange(&g_stop, 0, 0))
                break;

            EnterCriticalSection(&g_cs);
            if (g_urgent_path[0]) {
                wcsncpy(my_path, g_urgent_path, MAX_PATH * 2 - 1);
                my_path[MAX_PATH * 2 - 1] = L'\0';
                g_urgent_path[0] = L'\0';
                clear_gen = g_clear_gen;
                has_job = 1;
            } else {
                has_job = 0;
                InterlockedExchange(&g_urgent_busy, 0);
                if (g_sem_work && (g_q_count > 0 || g_tq_count > 0))
                    ReleaseSemaphore(g_sem_work, 1, NULL);
            }
            LeaveCriticalSection(&g_cs);

            if (!has_job)
                break;

            {
                uint64_t fsize = 0;
                FILETIME mtime = {0, 0};
                int already = 0;

                if (get_stat(my_path, &fsize, &mtime)) {
                    EnterCriticalSection(&g_cs);
                    already = (find_slot_locked(my_path, fsize, mtime) >= 0);
                    LeaveCriticalSection(&g_cs);
                }

                if (already) {
                    if (g_notify_hwnd && !InterlockedCompareExchange(&g_stop, 0, 0))
                        PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
                    continue;
                }

                {
                    LoadedImage img;
                    memset(&img, 0, sizeof(img));
                    if (img_loader_load(my_path, g_max_dim, &img)) {
                        int stored = 0;
                        if (fsize == 0 && mtime.dwLowDateTime == 0 && mtime.dwHighDateTime == 0)
                            get_stat(my_path, &fsize, &mtime);
                        EnterCriticalSection(&g_cs);
                        if (!InterlockedCompareExchange(&g_stop, 0, 0) && g_clear_gen == clear_gen) {
                            store_locked(my_path, fsize, mtime, &img);
                            stored = 1;
                        }
                        LeaveCriticalSection(&g_cs);
                        img_loader_free(&img);
                        if (stored && g_notify_hwnd && !InterlockedCompareExchange(&g_stop, 0, 0))
                            PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
                    } else {
                        EnterCriticalSection(&g_cs);
                        wcsncpy(g_urgent_failed_path, my_path, MAX_PATH * 2 - 1);
                        g_urgent_failed_path[MAX_PATH * 2 - 1] = L'\0';
                        LeaveCriticalSection(&g_cs);
                        if (g_notify_hwnd && !InterlockedCompareExchange(&g_stop, 0, 0))
                            PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
                    }
                }
            }
        }
    }

    InterlockedExchange(&g_urgent_busy, 0);
    CoUninitialize();
    return 0;
}

void img_cache_init(int max_dim, HWND notify_hwnd)
{
    int i;
    if (!g_cs_init) {
        InitializeCriticalSection(&g_cs);
        g_cs_init = 1;
    }
    if (!g_db_cs_init) {
        InitializeCriticalSection(&g_db_cs);
        g_db_cs_init = 1;
    }
    g_max_dim = (max_dim > 0) ? max_dim : 2048;
    g_notify_hwnd = notify_hwnd;
    g_stop = 0;
    if (!g_sem_work)
        g_sem_work = CreateSemaphoreW(NULL, 0, 256, NULL);
    if (!g_ev_urgent)
        g_ev_urgent = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!g_urgent_worker) {
        g_urgent_worker = CreateThread(NULL, 0, urgent_worker_proc, NULL, 0, NULL);
        if (g_urgent_worker)
            SetThreadPriority(g_urgent_worker, THREAD_PRIORITY_NORMAL);
    }
    if (g_worker_override >= 1 && g_worker_override <= PREFETCH_WORKERS) {
        g_worker_count = g_worker_override;
    } else {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        if (si.dwNumberOfProcessors <= 2) g_worker_count = 1;
        else if (si.dwNumberOfProcessors <= 4) g_worker_count = 2;
        else {
            int auto_n = (int)si.dwNumberOfProcessors - 2;
            if (auto_n < 3) auto_n = 3;
            if (auto_n > 12) auto_n = 12;
            g_worker_count = auto_n;
        }
    }
    for (i = 0; i < g_worker_count; i++) {
        g_inflight[i] = NULL;
        if (!g_workers[i]) {
            g_workers[i] = CreateThread(NULL, 0, prefetch_worker_proc, (LPVOID)(intptr_t)i, 0, NULL);
            if (g_workers[i])
                SetThreadPriority(g_workers[i], THREAD_PRIORITY_BELOW_NORMAL);
        }
    }
}

void img_cache_set_worker_threads(int count)
{
    if (count < 0) count = 0;
    if (count > PREFETCH_WORKERS) count = PREFETCH_WORKERS;
    g_worker_override = count;
}

void img_cache_set_thumb_dim(int max_dim)
{
    if (max_dim < 128) max_dim = 128;
    if (max_dim > 768) max_dim = 768;
    g_thumb_max_dim = max_dim;
}

void img_cache_shutdown(void)
{
    int i;
    InterlockedExchange(&g_stop, 1);
    if (g_ev_urgent)
        SetEvent(g_ev_urgent);
    if (g_sem_work)
        ReleaseSemaphore(g_sem_work, PREFETCH_WORKERS, NULL);
    if (g_urgent_worker) {
        WaitForSingleObject(g_urgent_worker, 2000);
        CloseHandle(g_urgent_worker);
        g_urgent_worker = NULL;
    }
    if (g_ev_urgent) {
        CloseHandle(g_ev_urgent);
        g_ev_urgent = NULL;
    }
    for (i = 0; i < PREFETCH_WORKERS; i++) {
        if (g_workers[i]) {
            WaitForSingleObject(g_workers[i], 2000);
            CloseHandle(g_workers[i]);
            g_workers[i] = NULL;
        }
    }
    if (g_sem_work) {
        CloseHandle(g_sem_work);
        g_sem_work = NULL;
    }
    if (g_cs_init) {
        EnterCriticalSection(&g_cs);
        for (i = 0; i < PREFETCH_MAX_Q; i++) {
            free(g_queue[i]);
            g_queue[i] = NULL;
        }
        g_q_count = 0;
        for (i = 0; i < THUMB_MAX_Q; i++) {
            free(g_tqueue[i]);
            g_tqueue[i] = NULL;
        }
        g_tq_count = 0;
        for (i = 0; i < CACHE_MAX_SLOTS; i++)
            free_slot_locked(i);
        for (i = 0; i < THUMB_MAX_SLOTS; i++) {
            free(g_thumbs[i].path);
            img_loader_free(&g_thumbs[i].img);
            memset(&g_thumbs[i], 0, sizeof(g_thumbs[i]));
        }
        LeaveCriticalSection(&g_cs);
        DeleteCriticalSection(&g_cs);
        g_cs_init = 0;
    }
    if (g_db_cs_init) {
        AcquireSRWLockExclusive(&g_db_srw);
        db_close_locked();
        ReleaseSRWLockExclusive(&g_db_srw);
        DeleteCriticalSection(&g_db_cs);
        g_db_cs_init = 0;
    }
}

int img_cache_get(const wchar_t *path, LoadedImage *out)
{
    int i, hit = 0;

    memset(out, 0, sizeof(*out));
    if (!g_cs_init || !path || !path[0])
        return 0;

    /* Pure in-memory lookup: avoids per-frame filesystem stat (NAS / Wine overhead).
       Staleness is validated asynchronously by background prefetch workers. */
    EnterCriticalSection(&g_cs);
    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        if (g_slots[i].path && _wcsicmp(g_slots[i].path, path) == 0) {
            if (clone_image(&g_slots[i].img, out)) {
                g_slots[i].stamp = ++g_clock;
                hit = 1;
            }
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
    return hit;
}

int img_cache_load(const wchar_t *path, LoadedImage *out)
{
    uint64_t fsize = 0;
    FILETIME mtime = {0, 0};

    if (img_cache_get(path, out))
        return 1;

    InterlockedIncrement(&g_ui_loading);
    if (!img_loader_load(path, g_max_dim, out)) {
        InterlockedDecrement(&g_ui_loading);
        return 0;
    }
    InterlockedDecrement(&g_ui_loading);

    if (g_cs_init && get_stat(path, &fsize, &mtime)) {
        EnterCriticalSection(&g_cs);
        store_locked(path, fsize, mtime, out);
        LeaveCriticalSection(&g_cs);
    }
    return 1;
}

void img_cache_set_prefetch(const wchar_t *const *paths, int count)
{
    int i;
    if (!g_cs_init)
        return;

    EnterCriticalSection(&g_cs);
    for (i = 0; i < g_q_count; i++) {
        free(g_queue[i]);
        g_queue[i] = NULL;
    }
    g_q_count = 0;
    g_q_gen++;

    if (paths && count > 0) {
        for (i = 0; i < count && g_q_count < PREFETCH_MAX_Q; i++) {
            if (paths[i] && paths[i][0]) {
                wchar_t *dup = _wcsdup(paths[i]);
                if (dup)
                    g_queue[g_q_count++] = dup;
            }
        }
    }
    LeaveCriticalSection(&g_cs);

    if (g_sem_work && g_q_count > 0)
        ReleaseSemaphore(g_sem_work, g_q_count, NULL);
}

void img_cache_request_urgent(const wchar_t *path)
{
    if (!g_cs_init || !path || !path[0])
        return;
    EnterCriticalSection(&g_cs);
    wcsncpy(g_urgent_path, path, MAX_PATH * 2 - 1);
    g_urgent_path[MAX_PATH * 2 - 1] = L'\0';
    g_urgent_failed_path[0] = L'\0';
    g_urgent_gen++;
    InterlockedExchange(&g_urgent_busy, 1);
    LeaveCriticalSection(&g_cs);
    if (g_ev_urgent)
        SetEvent(g_ev_urgent);
}

void img_cache_cancel_urgent(void)
{
    if (!g_cs_init)
        return;
    EnterCriticalSection(&g_cs);
    g_urgent_path[0] = L'\0';
    g_urgent_failed_path[0] = L'\0';
    g_urgent_gen++;
    LeaveCriticalSection(&g_cs);
}

int img_cache_is_urgent_failed(const wchar_t *path)
{
    int failed = 0;
    if (!g_cs_init || !path || !path[0])
        return 0;
    EnterCriticalSection(&g_cs);
    if (g_urgent_failed_path[0] && _wcsicmp(g_urgent_failed_path, path) == 0)
        failed = 1;
    LeaveCriticalSection(&g_cs);
    return failed;
}

static int clone_image_fitted(const LoadedImage *src, int dst_w, int dst_h, LoadedImage *out)
{
    if (!src || !src->bgr || src->w <= 0 || src->h <= 0 || !out)
        return 0;
    if (dst_w > 0 && dst_h > 0 && src->w > dst_w * 2 && src->h > dst_h * 2) {
        double sw = (double)dst_w / (double)src->w;
        double sh = (double)dst_h / (double)src->h;
        double sc = (sw > sh) ? sw : sh;
        int dw = (int)((double)src->w * sc + 0.5);
        int dh = (int)((double)src->h * sc + 0.5);
        int dstride, y, x;
        uint8_t *buf;
        if (dw < dst_w) dw = dst_w;
        if (dh < dst_h) dh = dst_h;
        if (dw < src->w && dh < src->h) {
            dstride = (dw * 3 + 3) & ~3;
            buf = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
            if (!buf) return 0;
            for (y = 0; y < dh; y++) {
                int sy = (y * src->h) / dh;
                const uint8_t *srow = src->bgr + (size_t)sy * (size_t)src->stride;
                uint8_t *drow = buf + (size_t)y * (size_t)dstride;
                for (x = 0; x < dw; x++) {
                    int sx = (x * src->w) / dw;
                    const uint8_t *sp = srow + sx * 3;
                    uint8_t *dp = drow + x * 3;
                    dp[0] = sp[0];
                    dp[1] = sp[1];
                    dp[2] = sp[2];
                }
            }
            memset(out, 0, sizeof(*out));
            out->w = dw;
            out->h = dh;
            out->stride = dstride;
            out->bgr = buf;
            return 1;
        }
    }
    return clone_image(src, out);
}

int img_cache_get_thumb_fitted(const wchar_t *path, int dst_w, int dst_h,
                               LoadedImage *out, int *out_orig_w, int *out_orig_h)
{
    uint64_t h;
    int i, hit = 0;

    if (out)
        memset(out, 0, sizeof(*out));
    if (out_orig_w) *out_orig_w = 0;
    if (out_orig_h) *out_orig_h = 0;
    if (!g_cs_init || !path || !path[0])
        return 0;

    h = hash_path_fnv1a(path);
    EnterCriticalSection(&g_cs);
    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        if (g_thumbs[i].path && g_thumbs[i].path_hash == h && _wcsicmp(g_thumbs[i].path, path) == 0) {
            if (out_orig_w) *out_orig_w = g_thumbs[i].img.w;
            if (out_orig_h) *out_orig_h = g_thumbs[i].img.h;
            if (!out) {
                hit = 1;
            } else if (clone_image_fitted(&g_thumbs[i].img, dst_w, dst_h, out)) {
                g_thumbs[i].stamp = ++g_thumb_clock;
                hit = 1;
            }
            break;
        }
    }
    LeaveCriticalSection(&g_cs);
    return hit;
}

int img_cache_get_thumb(const wchar_t *path, LoadedImage *out)
{
    return img_cache_get_thumb_fitted(path, 0, 0, out, NULL, NULL);
}

int img_cache_generate_thumb_sync(const wchar_t *path, int force_disk)
{
    uint64_t fsize = 0;
    FILETIME mtime = {0, 0};
    LoadedImage img;
    uint64_t t0, dt;

    if (!g_cs_init || !path || !path[0])
        return 0;
    if (!get_stat(path, &fsize, &mtime))
        return 0;

    memset(&img, 0, sizeof(img));
    if (disk_cache_load(path, fsize, mtime, &img)) {
        EnterCriticalSection(&g_cs);
        store_thumb_locked(path, fsize, mtime, &img);
        LeaveCriticalSection(&g_cs);
        img_loader_free(&img);
        return 1;
    }

    t0 = GetTickCount64();
    if (!img_loader_load(path, g_thumb_max_dim, &img))
        return 0;
    dt = GetTickCount64() - t0;

    disk_cache_save(path, fsize, mtime, &img, dt, force_disk);
    EnterCriticalSection(&g_cs);
    store_thumb_locked(path, fsize, mtime, &img);
    LeaveCriticalSection(&g_cs);
    img_loader_free(&img);
    return 1;
}

void img_cache_set_thumb_prefetch(const wchar_t *const *paths, int count)
{
    int i;
    if (!g_cs_init)
        return;

    EnterCriticalSection(&g_cs);
    for (i = 0; i < g_tq_count; i++) {
        free(g_tqueue[i]);
        g_tqueue[i] = NULL;
    }
    g_tq_count = 0;
    g_tq_gen++;
    g_tbatch_total = 0;
    g_tbatch_done = 0;
    g_tcur_name[0] = L'\0';

    if (paths && count > 0) {
        for (i = 0; i < count && g_tq_count < THUMB_MAX_Q; i++) {
            if (paths[i] && paths[i][0]) {
                wchar_t *dup = _wcsdup(paths[i]);
                if (dup)
                    g_tqueue[g_tq_count++] = dup;
            }
        }
    }
    g_tbatch_total = g_tq_count;
    g_tbatch_done = 0;
    LeaveCriticalSection(&g_cs);

    if (g_sem_work && g_tq_count > 0)
        ReleaseSemaphore(g_sem_work, g_tq_count, NULL);
}

void img_cache_get_thumb_progress(int *out_done, int *out_total, int *out_pending,
                                  wchar_t *out_cur_name, int cur_name_cap)
{
    if (out_done) *out_done = 0;
    if (out_total) *out_total = 0;
    if (out_pending) *out_pending = 0;
    if (out_cur_name && cur_name_cap > 0) out_cur_name[0] = L'\0';
    if (!g_cs_init)
        return;

    EnterCriticalSection(&g_cs);
    if (out_done) *out_done = g_tbatch_done;
    if (out_total) *out_total = g_tbatch_total;
    if (out_pending) *out_pending = g_tactive_cnt + g_tq_count;
    if (out_cur_name && cur_name_cap > 0) {
        wcsncpy(out_cur_name, g_tcur_name, (size_t)(cur_name_cap - 1));
        out_cur_name[cur_name_cap - 1] = L'\0';
    }
    LeaveCriticalSection(&g_cs);
}

void img_cache_clear(void)
{
    int i;
    if (!g_cs_init)
        return;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < g_q_count; i++) {
        free(g_queue[i]);
        g_queue[i] = NULL;
    }
    g_q_count = 0;
    g_q_gen++;
    g_clear_gen++;
    for (i = 0; i < g_tq_count; i++) {
        free(g_tqueue[i]);
        g_tqueue[i] = NULL;
    }
    g_tq_count = 0;
    g_tq_gen++;
    g_tbatch_total = 0;
    g_tbatch_done = 0;
    g_tcur_name[0] = L'\0';
    for (i = 0; i < CACHE_MAX_SLOTS; i++)
        free_slot_locked(i);
    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        if (g_thumbs[i].path && wcsncmp(g_thumbs[i].path, L"zip://", 6) == 0) {
            free(g_thumbs[i].path);
            img_loader_free(&g_thumbs[i].img);
            memset(&g_thumbs[i], 0, sizeof(g_thumbs[i]));
        }
    }
    LeaveCriticalSection(&g_cs);
}

int img_cache_count(void)
{
    int i, n = 0;
    if (!g_cs_init)
        return 0;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        if (g_slots[i].path)
            n++;
    }
    LeaveCriticalSection(&g_cs);
    return n;
}

void img_cache_set_limits(int ram_mb, int disk_mb)
{
    size_t new_ram;
    int64_t new_disk, new_target;

    if (ram_mb < 32) ram_mb = 32;
    if (ram_mb > 2048) ram_mb = 2048;
    if (disk_mb < 32) disk_mb = 32;
    if (disk_mb > 4096) disk_mb = 4096;

    new_ram = (size_t)ram_mb * 1024ULL * 1024ULL;
    new_disk = (int64_t)disk_mb * 1024LL * 1024LL;
    new_target = (new_disk * 4LL) / 5LL;

    if (g_cs_init) {
        EnterCriticalSection(&g_cs);
        g_ram_cache_max_bytes = new_ram;
        while (g_total_bytes > g_ram_cache_max_bytes) {
            size_t before = g_total_bytes;
            evict_one_locked();
            if (g_total_bytes == before)
                break;
        }
        LeaveCriticalSection(&g_cs);
    } else {
        g_ram_cache_max_bytes = new_ram;
    }

    if (g_db_cs_init) {
        AcquireSRWLockExclusive(&g_db_srw);
        g_disk_cache_max_bytes = new_disk;
        g_disk_cache_target_bytes = new_target;
        if (g_dat_open && (int64_t)g_dat_size > g_disk_cache_max_bytes)
            db_compact_locked();
        ReleaseSRWLockExclusive(&g_db_srw);
    } else {
        g_disk_cache_max_bytes = new_disk;
        g_disk_cache_target_bytes = new_target;
    }
}
