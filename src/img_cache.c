#include "img_cache.h"
#include <objbase.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define CACHE_MAX_SLOTS   12
#define CACHE_MAX_BYTES   (192ULL * 1024ULL * 1024ULL)
#define THUMB_MAX_SLOTS   160
#define THUMB_MAX_DIM     96
#define PREFETCH_MAX_Q    8
#define THUMB_MAX_Q       64
#define PREFETCH_WORKERS  3

typedef struct CacheEntry {
    wchar_t     *path;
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

/* Thumbnail LRU cache (for Picasa filmstrip) */
static CacheEntry       g_thumbs[THUMB_MAX_SLOTS];
static uint64_t         g_thumb_clock = 0;

/* Prefetch worker pool */
static HANDLE           g_workers[PREFETCH_WORKERS];
static HANDLE           g_sem_work = NULL;
static volatile LONG    g_stop = 0;
static wchar_t         *g_queue[PREFETCH_MAX_Q];
static int              g_q_count = 0;
static uint64_t         g_q_gen = 0;

static wchar_t         *g_tqueue[THUMB_MAX_Q];
static int              g_tq_count = 0;
static uint64_t         g_tq_gen = 0;

static wchar_t         *g_inflight[PREFETCH_WORKERS];

static int get_stat(const wchar_t *path, uint64_t *out_size, FILETIME *out_mtime)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!path || !GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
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
    int i;
    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        CacheEntry *e = &g_thumbs[i];
        if (e->path && e->file_size == fsize &&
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
    int i, slot = -1;
    uint64_t oldest = UINT64_MAX;
    wchar_t *pdup;
    LoadedImage copy;

    for (i = 0; i < THUMB_MAX_SLOTS; i++) {
        if (g_thumbs[i].path && _wcsicmp(g_thumbs[i].path, path) == 0) {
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
        if (make_downscaled_thumb(img, THUMB_MAX_DIM, &th)) {
            store_thumb_locked(path, fsize, mtime, &th);
            img_loader_free(&th);
        }
    }

    if (bytes == 0 || bytes > CACHE_MAX_BYTES / 2)
        return;

    for (i = 0; i < CACHE_MAX_SLOTS; i++) {
        if (g_slots[i].path && _wcsicmp(g_slots[i].path, path) == 0) {
            free_slot_locked(i);
            slot = i;
            break;
        }
    }

    while (g_total_bytes + bytes > CACHE_MAX_BYTES) {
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
        int is_thumb_job = 0;

        if (WaitForSingleObject(g_sem_work, 250) != WAIT_OBJECT_0)
            continue;
        if (InterlockedCompareExchange(&g_stop, 0, 0))
            break;

        EnterCriticalSection(&g_cs);
        /* Prioritize full-image prefetch first, then thumbnail prefetch */
        while (g_q_count > 0) {
            wchar_t *cand = g_queue[0];
            memmove(&g_queue[0], &g_queue[1], (size_t)(g_q_count - 1) * sizeof(wchar_t *));
            g_queue[g_q_count - 1] = NULL;
            g_q_count--;
            if (is_inflight_locked(cand)) {
                free(cand);
                continue;
            }
            job_path = cand;
            job_gen = g_q_gen;
            is_thumb_job = 0;
            g_inflight[worker_id] = job_path;
            break;
        }
        if (!job_path) {
            while (g_tq_count > 0) {
                wchar_t *cand = g_tqueue[0];
                memmove(&g_tqueue[0], &g_tqueue[1], (size_t)(g_tq_count - 1) * sizeof(wchar_t *));
                g_tqueue[g_tq_count - 1] = NULL;
                g_tq_count--;
                if (is_inflight_locked(cand)) {
                    free(cand);
                    continue;
                }
                job_path = cand;
                job_gen = g_tq_gen;
                is_thumb_job = 1;
                g_inflight[worker_id] = job_path;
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
                    int dim = is_thumb_job ? THUMB_MAX_DIM : g_max_dim;
                    if (img_loader_load(job_path, dim, &img)) {
                        int stored_thumb = 0;
                        EnterCriticalSection(&g_cs);
                        if (!InterlockedCompareExchange(&g_stop, 0, 0)) {
                            if (is_thumb_job) {
                                if (g_tq_gen == job_gen) {
                                    store_thumb_locked(job_path, fsize, mtime, &img);
                                    stored_thumb = 1;
                                }
                            } else {
                                if (g_q_gen == job_gen) {
                                    store_locked(job_path, fsize, mtime, &img);
                                    stored_thumb = 1;
                                }
                            }
                        }
                        LeaveCriticalSection(&g_cs);
                        img_loader_free(&img);
                        if (stored_thumb && g_notify_hwnd)
                            PostMessageW(g_notify_hwnd, WM_APP_THUMB_READY, 0, 0);
                    }
                }
            }
        }

        EnterCriticalSection(&g_cs);
        g_inflight[worker_id] = NULL;
        LeaveCriticalSection(&g_cs);
        free(job_path);
    }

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
    g_max_dim = (max_dim > 0) ? max_dim : 2048;
    g_notify_hwnd = notify_hwnd;
    g_stop = 0;
    if (!g_sem_work)
        g_sem_work = CreateSemaphoreW(NULL, 0, 128, NULL);
    for (i = 0; i < PREFETCH_WORKERS; i++) {
        g_inflight[i] = NULL;
        if (!g_workers[i])
            g_workers[i] = CreateThread(NULL, 0, prefetch_worker_proc, (LPVOID)(intptr_t)i, 0, NULL);
    }
}

void img_cache_shutdown(void)
{
    int i;
    InterlockedExchange(&g_stop, 1);
    if (g_sem_work)
        ReleaseSemaphore(g_sem_work, PREFETCH_WORKERS, NULL);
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
}

int img_cache_get(const wchar_t *path, LoadedImage *out)
{
    uint64_t fsize = 0;
    FILETIME mtime = {0, 0};
    int hit = 0;

    memset(out, 0, sizeof(*out));
    if (!g_cs_init || !path || !path[0])
        return 0;
    if (!get_stat(path, &fsize, &mtime))
        return 0;

    EnterCriticalSection(&g_cs);
    {
        int idx = find_slot_locked(path, fsize, mtime);
        if (idx >= 0) {
            if (clone_image(&g_slots[idx].img, out)) {
                g_slots[idx].stamp = ++g_clock;
                hit = 1;
            }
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

    if (!img_loader_load(path, g_max_dim, out))
        return 0;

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

int img_cache_get_thumb(const wchar_t *path, LoadedImage *out)
{
    uint64_t fsize = 0;
    FILETIME mtime = {0, 0};
    int hit = 0;

    memset(out, 0, sizeof(*out));
    if (!g_cs_init || !path || !path[0])
        return 0;
    if (!get_stat(path, &fsize, &mtime))
        return 0;

    EnterCriticalSection(&g_cs);
    {
        int idx = find_thumb_locked(path, fsize, mtime);
        if (idx >= 0) {
            if (clone_image(&g_thumbs[idx].img, out)) {
                g_thumbs[idx].stamp = ++g_thumb_clock;
                hit = 1;
            }
        }
    }
    LeaveCriticalSection(&g_cs);
    return hit;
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

    if (paths && count > 0) {
        for (i = 0; i < count && g_tq_count < THUMB_MAX_Q; i++) {
            if (paths[i] && paths[i][0]) {
                wchar_t *dup = _wcsdup(paths[i]);
                if (dup)
                    g_tqueue[g_tq_count++] = dup;
            }
        }
    }
    LeaveCriticalSection(&g_cs);

    if (g_sem_work && g_tq_count > 0)
        ReleaseSemaphore(g_sem_work, g_tq_count, NULL);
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
    for (i = 0; i < g_tq_count; i++) {
        free(g_tqueue[i]);
        g_tqueue[i] = NULL;
    }
    g_tq_count = 0;
    g_tq_gen++;
    for (i = 0; i < CACHE_MAX_SLOTS; i++)
        free_slot_locked(i);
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
