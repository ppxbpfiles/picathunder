#include "img_loader.h"
#include "zip_reader.h"
#include "pdf_reader.h"
#include "color_mgmt.h"
#include <turbojpeg.h>
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>

/* -------------------------------------------------------------------------
 * Susie 00IN (*.sph) plugin discovery & loading
 * ------------------------------------------------------------------------- */

typedef int (WINAPI *SpiIsSupportedW_fn)(LPCWSTR, void *);
typedef int (WINAPI *SpiIsSupportedA_fn)(LPCSTR, void *);
typedef int (WINAPI *SpiGetPictureW_fn)(LPCWSTR, LONG_PTR, unsigned int, HLOCAL *, HLOCAL *, void *, LONG_PTR);
typedef int (WINAPI *SpiGetPictureA_fn)(LPCSTR, LONG_PTR, unsigned int, HLOCAL *, HLOCAL *, void *, LONG_PTR);
typedef int (WINAPI *SpiGetPictureInfoW_fn)(LPCWSTR, LONG_PTR, unsigned int, void *);
typedef int (WINAPI *SpiGetPictureInfoA_fn)(LPCSTR, LONG_PTR, unsigned int, void *);
typedef int (WINAPI *SpiGetPluginInfoA_fn)(int, LPSTR, int);

typedef struct SusiePlugin {
    HMODULE                mod;
    wchar_t                name[128];
    wchar_t                info[160];
    wchar_t                default_exts[160];
    SpiIsSupportedW_fn     is_sup_w;
    SpiIsSupportedA_fn     is_sup_a;
    SpiGetPictureW_fn      get_pic_w;
    SpiGetPictureA_fn      get_pic_a;
    SpiGetPictureW_fn      get_prev_w;
    SpiGetPictureA_fn      get_prev_a;
    SpiGetPictureInfoW_fn  get_info_w;
    SpiGetPictureInfoA_fn  get_info_a;
} SusiePlugin;

#define MAX_SUSIE_PLUGINS 64
static SusiePlugin g_plugins[MAX_SUSIE_PLUGINS];
static int g_num_plugins = 0;
static int g_plugins_loaded = 0;
static wchar_t g_susie_custom_dir[MAX_PATH * 2] = L"";
static int g_decoder_order = DECODER_ORDER_DEFAULT;
static wchar_t g_susie_priority[512] = L"";
static wchar_t g_susie_exclude[512] = L"";
static wchar_t g_susie_ext_rules[2048] = L"";
static wchar_t g_susie_preview_only[512] = L"";
static int g_use_builtin_pdf = 1;
static CRITICAL_SECTION g_susie_cs;
static int g_susie_cs_init = 0;
static ZipArchive *g_active_zip = NULL;
static volatile LONG g_raw_develop_mode = 0;

/* -------------------------------------------------------------------------
 * Optional dynamic libraw.dll integration (LGPL-clean runtime loading)
 * ------------------------------------------------------------------------- */

typedef enum LibRawImageFormat {
    LR_IMAGE_JPEG   = 1,
    LR_IMAGE_BITMAP = 2
} LibRawImageFormat;

typedef struct LibRawProcessedImage {
    enum LibRawImageFormat type;
    unsigned short height;
    unsigned short width;
    unsigned short colors;
    unsigned short bits;
    unsigned int   data_size;
    unsigned char  data[1];
} LibRawProcessedImage;

typedef void *(*lr_init_fn)(unsigned int flags);
typedef int   (*lr_open_wfile_fn)(void *lr, const wchar_t *fname);
typedef int   (*lr_open_buffer_fn)(void *lr, const void *buf, size_t size);
typedef int   (*lr_unpack_fn)(void *lr);
typedef int   (*lr_unpack_thumb_fn)(void *lr);
typedef int   (*lr_dcraw_process_fn)(void *lr);
typedef LibRawProcessedImage *(*lr_make_mem_image_fn)(void *lr, int *errc);
typedef LibRawProcessedImage *(*lr_make_mem_thumb_fn)(void *lr, int *errc);
typedef void  (*lr_clear_mem_fn)(LibRawProcessedImage *img);
typedef void  (*lr_close_fn)(void *lr);
typedef void  (*lr_set_int_fn)(void *lr, int val);

typedef struct LibRawApi {
    int                  probed;
    int                  loaded;
    HMODULE              mod;
    lr_init_fn           init;
    lr_open_wfile_fn     open_wfile;
    lr_open_buffer_fn    open_buffer;
    lr_unpack_fn         unpack;
    lr_unpack_thumb_fn   unpack_thumb;
    lr_dcraw_process_fn  dcraw_process;
    lr_make_mem_image_fn make_mem_image;
    lr_make_mem_thumb_fn make_mem_thumb;
    lr_clear_mem_fn      clear_mem;
    lr_close_fn          close;
    lr_set_int_fn        set_output_bps;
    lr_set_int_fn        set_output_color;
} LibRawApi;

static LibRawApi g_libraw;

static int is_raw_ext_w(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    static const wchar_t *const exts[] = {
        L"dng", L"cr2", L"cr3", L"crw", L"nef", L"nrw",
        L"arw", L"srf", L"sr2", L"raf", L"orf", L"rw2",
        L"pef", L"srw", L"3fr", L"mrw", L"rwl", L"raw"
    };
    size_t i;
    if (!dot || !dot[1]) return 0;
    dot++;
    for (i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
        if (_wcsicmp(dot, exts[i]) == 0)
            return 1;
    }
    return 0;
}

static HMODULE try_load_libraw_dll(const wchar_t *dir)
{
    static const wchar_t *const names[] = {
        L"libraw.dll", L"libraw_r.dll", L"libraw-23.dll", L"libraw-20.dll"
    };
    size_t i;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        HMODULE m = NULL;
        if (dir && dir[0]) {
            wchar_t full[MAX_PATH * 2];
            _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", dir, names[i]);
            full[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(full, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!m) m = LoadLibraryW(full);
        } else {
            m = LoadLibraryExW(names[i], NULL, 0x00000200u | 0x00000800u);
        }
        if (m) return m;
    }
    return NULL;
}

static wchar_t g_libraw_extra_dir[MAX_PATH * 2] = L"";

static void get_exe_dir(wchar_t *buf, DWORD cap);

void img_loader_set_extra_dir(const wchar_t *dir)
{
    if (g_susie_cs_init) EnterCriticalSection(&g_susie_cs);
    if (dir && dir[0]) {
        size_t len;
        wcsncpy(g_libraw_extra_dir, dir, MAX_PATH * 2 - 2);
        g_libraw_extra_dir[MAX_PATH * 2 - 2] = L'\0';
        len = wcslen(g_libraw_extra_dir);
        if (len > 0 && g_libraw_extra_dir[len - 1] != L'\\' && g_libraw_extra_dir[len - 1] != L'/') {
            g_libraw_extra_dir[len] = L'\\';
            g_libraw_extra_dir[len + 1] = L'\0';
        }
    } else {
        g_libraw_extra_dir[0] = L'\0';
    }
    if (!g_libraw.loaded)
        g_libraw.probed = 0;
    if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
}

static int ensure_libraw(void)
{
    HMODULE m = NULL;
    wchar_t dir[MAX_PATH * 2];
    wchar_t sub[MAX_PATH * 2];

    if (g_susie_cs_init) EnterCriticalSection(&g_susie_cs);
    if (g_libraw.probed) {
        int ok = g_libraw.loaded;
        if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
        return ok;
    }
    g_libraw.probed = 1;

    if (g_libraw_extra_dir[0])
        m = try_load_libraw_dll(g_libraw_extra_dir);

    get_exe_dir(dir, MAX_PATH * 2);
    if (!m && dir[0]) {
        m = try_load_libraw_dll(dir);
        if (!m) {
            _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsplugins\\", dir);
            sub[MAX_PATH * 2 - 1] = L'\0';
            m = try_load_libraw_dll(sub);
        }
        if (!m) {
            _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsspi\\", dir);
            sub[MAX_PATH * 2 - 1] = L'\0';
            m = try_load_libraw_dll(sub);
        }
    }
    if (!m)
        m = try_load_libraw_dll(NULL);

    if (m) {
        g_libraw.mod            = m;
        g_libraw.init           = (lr_init_fn)GetProcAddress(m, "libraw_init");
        g_libraw.open_wfile     = (lr_open_wfile_fn)GetProcAddress(m, "libraw_open_wfile");
        g_libraw.open_buffer    = (lr_open_buffer_fn)GetProcAddress(m, "libraw_open_buffer");
        g_libraw.unpack         = (lr_unpack_fn)GetProcAddress(m, "libraw_unpack");
        g_libraw.unpack_thumb   = (lr_unpack_thumb_fn)GetProcAddress(m, "libraw_unpack_thumb");
        g_libraw.dcraw_process  = (lr_dcraw_process_fn)GetProcAddress(m, "libraw_dcraw_process");
        g_libraw.make_mem_image = (lr_make_mem_image_fn)GetProcAddress(m, "libraw_dcraw_make_mem_image");
        g_libraw.make_mem_thumb = (lr_make_mem_thumb_fn)GetProcAddress(m, "libraw_dcraw_make_mem_thumb");
        g_libraw.clear_mem      = (lr_clear_mem_fn)GetProcAddress(m, "libraw_dcraw_clear_mem");
        g_libraw.close          = (lr_close_fn)GetProcAddress(m, "libraw_close");
        g_libraw.set_output_bps   = (lr_set_int_fn)GetProcAddress(m, "libraw_set_output_bps");
        g_libraw.set_output_color = (lr_set_int_fn)GetProcAddress(m, "libraw_set_output_color");

        if (g_libraw.init && g_libraw.open_buffer && g_libraw.unpack &&
            g_libraw.dcraw_process && g_libraw.make_mem_image &&
            g_libraw.clear_mem && g_libraw.close) {
            g_libraw.loaded = 1;
        } else {
            FreeLibrary(m);
            memset(&g_libraw, 0, sizeof(g_libraw));
            g_libraw.probed = 1;
        }
    }

    {
        int ok = g_libraw.loaded;
        if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
        return ok;
    }
}

void img_loader_set_raw_develop(int enable)
{
    InterlockedExchange(&g_raw_develop_mode, enable ? 1 : 0);
}

int img_loader_get_raw_develop(void)
{
    return (int)InterlockedCompareExchange(&g_raw_develop_mode, 0, 0);
}

int img_loader_has_libraw(void)
{
    return ensure_libraw();
}

static unsigned int g_active_zip_gen = 0;

unsigned int img_loader_set_zip(ZipArchive *z)
{
    unsigned int gen = 0;
    if (g_susie_cs_init) EnterCriticalSection(&g_susie_cs);
    g_active_zip = z;
    if (z) {
        g_active_zip_gen++;
        if (g_active_zip_gen == 0) g_active_zip_gen = 1;
        gen = g_active_zip_gen;
    }
    if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
    return gen;
}

static void get_exe_dir(wchar_t *buf, DWORD cap)
{
    DWORD len = GetModuleFileNameW(NULL, buf, cap);
    if (len == 0 || len >= cap) {
        buf[0] = L'\0';
        return;
    }
    while (len > 0 && buf[len - 1] != L'\\' && buf[len - 1] != L'/')
        len--;
    buf[len] = L'\0';
}

static void scan_susie_dir(const wchar_t *dir)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    if (!dir || !dir[0] || g_num_plugins >= MAX_SUSIE_PLUGINS)
        return;

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*.sph", dir);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do {
        wchar_t full[MAX_PATH * 2];
        HMODULE mod;
        SpiGetPluginInfoA_fn info_a;
        char type_buf[16] = "";
        int dup = 0, i;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        if (g_num_plugins >= MAX_SUSIE_PLUGINS)
            break;

        for (i = 0; i < g_num_plugins; i++) {
            if (_wcsicmp(g_plugins[i].name, fd.cFileName) == 0) {
                dup = 1;
                break;
            }
        }
        if (dup)
            continue;

        _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", dir, fd.cFileName);
        full[MAX_PATH * 2 - 1] = L'\0';

        mod = LoadLibraryExW(full, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!mod)
            mod = LoadLibraryW(full);
        if (!mod)
            continue;

        info_a = (SpiGetPluginInfoA_fn)GetProcAddress(mod, "GetPluginInfo");
        if (!info_a || info_a(0, type_buf, sizeof(type_buf)) < 4 ||
            strncmp(type_buf, "00IN", 4) != 0) {
            FreeLibrary(mod);
            continue;
        }

        {
            SusiePlugin *p = &g_plugins[g_num_plugins];
            char ibuf[256];
            int ext_idx;
            memset(p, 0, sizeof(*p));
            p->mod = mod;
            wcsncpy(p->name, fd.cFileName, 127);
            ibuf[0] = '\0';
            if (info_a(1, ibuf, sizeof(ibuf)) > 0 && ibuf[0])
                MultiByteToWideChar(CP_ACP, 0, ibuf, -1, p->info, 159);
            for (ext_idx = 2; ext_idx <= 32; ext_idx += 2) {
                wchar_t wext[160];
                ibuf[0] = '\0';
                if (info_a(ext_idx, ibuf, sizeof(ibuf)) <= 0 || !ibuf[0])
                    break;
                wext[0] = L'\0';
                MultiByteToWideChar(CP_ACP, 0, ibuf, -1, wext, 159);
                if (wext[0]) {
                    size_t cur_len = wcslen(p->default_exts);
                    if (cur_len > 0 && cur_len + 2 < 159) {
                        wcscat(p->default_exts, L";");
                        cur_len++;
                    }
                    if (cur_len + 1 < 159)
                        wcsncat(p->default_exts, wext, 158 - cur_len);
                }
            }
            p->is_sup_w   = (SpiIsSupportedW_fn)GetProcAddress(mod, "IsSupportedW");
            p->is_sup_a   = (SpiIsSupportedA_fn)GetProcAddress(mod, "IsSupported");
            p->get_pic_w  = (SpiGetPictureW_fn)GetProcAddress(mod, "GetPictureW");
            p->get_pic_a  = (SpiGetPictureA_fn)GetProcAddress(mod, "GetPicture");
            p->get_prev_w = (SpiGetPictureW_fn)GetProcAddress(mod, "GetPreviewW");
            p->get_prev_a = (SpiGetPictureA_fn)GetProcAddress(mod, "GetPreview");
            p->get_info_w = (SpiGetPictureInfoW_fn)GetProcAddress(mod, "GetPictureInfoW");
            p->get_info_a = (SpiGetPictureInfoA_fn)GetProcAddress(mod, "GetPictureInfo");
            if ((p->is_sup_w && (p->get_pic_w || p->get_prev_w)) ||
                (p->is_sup_a && (p->get_pic_a || p->get_prev_a))) {
                g_num_plugins++;
            } else {
                FreeLibrary(mod);
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

/* Returns 1-based position if plugin `name` matches a comma/semicolon-separated token in `list`, else 0 */
static int susie_token_rank(const wchar_t *name, const wchar_t *list)
{
    const wchar_t *p = list;
    int rank = 0;
    if (!name || !name[0] || !list || !list[0])
        return 0;
    while (*p) {
        const wchar_t *start, *end;
        wchar_t tok[128];
        size_t len;
        while (*p == L' ' || *p == L'\t' || *p == L',' || *p == L';') p++;
        if (!*p) break;
        start = p;
        while (*p && *p != L',' && *p != L';') p++;
        end = p;
        while (end > start && (end[-1] == L' ' || end[-1] == L'\t')) end--;
        len = (size_t)(end - start);
        if (len == 0) continue;
        rank++;
        if (len >= 127) len = 127;
        memcpy(tok, start, len * sizeof(wchar_t));
        tok[len] = L'\0';
        if (_wcsicmp(name, tok) == 0)
            return rank;
        /* Also allow omitting ".sph" extension */
        if (len + 4 < 128 && wcschr(tok, L'.') == NULL) {
            wcscat(tok, L".sph");
            if (_wcsicmp(name, tok) == 0)
                return rank;
        }
    }
    return 0;
}

static void sort_susie_plugins_by_priority(void)
{
    int i, j;
    if (!g_susie_priority[0] || g_num_plugins <= 1)
        return;
    /* Stable insertion sort: prioritized plugins first by rank, then original order */
    for (i = 1; i < g_num_plugins; i++) {
        SusiePlugin key = g_plugins[i];
        int kr = susie_token_rank(key.name, g_susie_priority);
        if (kr == 0) kr = 100000;
        j = i - 1;
        while (j >= 0) {
            int jr = susie_token_rank(g_plugins[j].name, g_susie_priority);
            if (jr == 0) jr = 100000;
            if (jr <= kr) break;
            g_plugins[j + 1] = g_plugins[j];
            j--;
        }
        g_plugins[j + 1] = key;
    }
}

static void ensure_susie_plugins(void)
{
    wchar_t dir[MAX_PATH * 2];
    wchar_t sub[MAX_PATH * 2];

    if (g_plugins_loaded)
        return;
    g_plugins_loaded = 1;

    /* 1. Optional user-specified Susie plugin folder */
    if (g_susie_custom_dir[0]) {
        size_t len = wcslen(g_susie_custom_dir);
        wcsncpy(sub, g_susie_custom_dir, MAX_PATH * 2 - 2);
        sub[MAX_PATH * 2 - 2] = L'\0';
        if (len > 0 && sub[len - 1] != L'\\' && sub[len - 1] != L'/') {
            sub[len] = L'\\';
            sub[len + 1] = L'\0';
        }
        scan_susie_dir(sub);
    }

    get_exe_dir(dir, MAX_PATH * 2);
    if (dir[0]) {
        /* 2. Standard viewer locations: exe dir, exe_dir\spi\, exe_dir\plugins\ */
        scan_susie_dir(dir);
        _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsspi\\", dir);
        sub[MAX_PATH * 2 - 1] = L'\0';
        scan_susie_dir(sub);
        _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsplugins\\", dir);
        sub[MAX_PATH * 2 - 1] = L'\0';
        scan_susie_dir(sub);
    }

    sort_susie_plugins_by_priority();
}

/* Looks up per-plugin custom extension rule in "name=exts|name2=exts2" */
static int susie_find_ext_rule(const wchar_t *plugin_name, wchar_t *out, int out_cap)
{
    const wchar_t *p = g_susie_ext_rules;
    if (out && out_cap > 0) out[0] = L'\0';
    if (!plugin_name || !plugin_name[0] || !p[0])
        return 0;
    while (*p) {
        const wchar_t *entry_start, *eq, *entry_end;
        while (*p == L'|' || *p == L'\r' || *p == L'\n' || *p == L' ') p++;
        if (!*p) break;
        entry_start = p;
        while (*p && *p != L'|' && *p != L'\r' && *p != L'\n') p++;
        entry_end = p;
        eq = entry_start;
        while (eq < entry_end && *eq != L'=') eq++;
        if (eq < entry_end) {
            const wchar_t *k_end = eq;
            const wchar_t *v_start = eq + 1;
            const wchar_t *v_end = entry_end;
            wchar_t key[128];
            size_t klen;
            while (k_end > entry_start && (k_end[-1] == L' ' || k_end[-1] == L'\t')) k_end--;
            while (v_start < v_end && (*v_start == L' ' || *v_start == L'\t')) v_start++;
            while (v_end > v_start && (v_end[-1] == L' ' || v_end[-1] == L'\t')) v_end--;
            klen = (size_t)(k_end - entry_start);
            if (klen > 0 && klen < 127 && v_end > v_start) {
                memcpy(key, entry_start, klen * sizeof(wchar_t));
                key[klen] = L'\0';
                if (_wcsicmp(key, plugin_name) == 0) {
                    size_t vlen = (size_t)(v_end - v_start);
                    if (out && out_cap > 1) {
                        if (vlen >= (size_t)out_cap) vlen = (size_t)(out_cap - 1);
                        memcpy(out, v_start, vlen * sizeof(wchar_t));
                        out[vlen] = L'\0';
                    }
                    return 1;
                }
            }
        }
    }
    return 0;
}

static int susie_ext_matches_rule(const wchar_t *path_or_name, const wchar_t *rule)
{
    const wchar_t *dot, *ext, *p;
    if (!rule || !rule[0])
        return 1;
    if (!path_or_name || !path_or_name[0])
        return 0;
    dot = wcsrchr(path_or_name, L'.');
    ext = (dot && dot[1]) ? (dot + 1) : L"";
    p = rule;
    while (*p) {
        const wchar_t *s, *e;
        wchar_t tok[64];
        size_t len;
        while (*p == L' ' || *p == L'\t' || *p == L';' || *p == L',') p++;
        if (!*p) break;
        s = p;
        while (*p && *p != L';' && *p != L',' && *p != L' ' && *p != L'\t') p++;
        e = p;
        while (s < e && (*s == L'*' || *s == L'.')) s++;
        if (s == e) {
            return 1;
        }
        len = (size_t)(e - s);
        if (len >= 63) len = 63;
        memcpy(tok, s, len * sizeof(wchar_t));
        tok[len] = L'\0';
        if (ext[0] && _wcsicmp(ext, tok) == 0)
            return 1;
    }
    return 0;
}

void img_loader_set_decoder_config(int order, const wchar_t *susie_priority,
                                   const wchar_t *susie_exclude, const wchar_t *susie_ext_rules)
{
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    if (order < DECODER_ORDER_DEFAULT || order > DECODER_ORDER_MAX)
        order = DECODER_ORDER_DEFAULT;
    g_decoder_order = order;
    if (susie_priority && susie_priority[0]) {
        wcsncpy(g_susie_priority, susie_priority, 511);
        g_susie_priority[511] = L'\0';
    } else {
        g_susie_priority[0] = L'\0';
    }
    if (susie_exclude && susie_exclude[0]) {
        wcsncpy(g_susie_exclude, susie_exclude, 511);
        g_susie_exclude[511] = L'\0';
    } else {
        g_susie_exclude[0] = L'\0';
    }
    if (susie_ext_rules && susie_ext_rules[0]) {
        wcsncpy(g_susie_ext_rules, susie_ext_rules, 2047);
        g_susie_ext_rules[2047] = L'\0';
    } else {
        g_susie_ext_rules[0] = L'\0';
    }
    if (g_plugins_loaded)
        sort_susie_plugins_by_priority();
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
}

void img_loader_set_susie_preview_only(const wchar_t *susie_preview_only)
{
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    if (susie_preview_only && susie_preview_only[0]) {
        wcsncpy(g_susie_preview_only, susie_preview_only, 511);
        g_susie_preview_only[511] = L'\0';
    } else {
        g_susie_preview_only[0] = L'\0';
    }
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
}

static int is_core_builtin_image_ext(const wchar_t *path)
{
    static const wchar_t *const core_exts[] = {
        L"jpg", L"jpeg", L"jpe", L"jfif",
        L"png", L"bmp", L"dib", L"gif",
        L"webp", L"ico", L"tif", L"tiff",
        L"avif", L"heic", L"heif", L"jxl", L"qoi",
        NULL
    };
    const wchar_t *dot = path ? wcsrchr(path, L'.') : NULL;
    int i;
    if (!dot || !dot[1]) return 0;
    for (i = 0; core_exts[i]; i++) {
        if (_wcsicmp(dot + 1, core_exts[i]) == 0) return 1;
    }
    return 0;
}

static int susie_rule_has_explicit_ext(const wchar_t *path, const wchar_t *rule)
{
    const wchar_t *dot, *ext, *p;
    if (!path || !rule || !rule[0]) return 0;
    dot = wcsrchr(path, L'.');
    if (!dot || !dot[1]) return 0;
    ext = dot + 1;
    p = rule;
    while (*p) {
        const wchar_t *s, *e;
        wchar_t tok[64];
        size_t len;
        while (*p == L' ' || *p == L'\t' || *p == L';' || *p == L',') p++;
        if (!*p) break;
        s = p;
        while (*p && *p != L';' && *p != L',' && *p != L' ' && *p != L'\t') p++;
        e = p;
        while (s < e && (*s == L'*' || *s == L'.')) s++;
        if (s == e) continue; /* skip wildcard like *.* */
        len = (size_t)(e - s);
        if (len >= 63) len = 63;
        memcpy(tok, s, len * sizeof(wchar_t));
        tok[len] = L'\0';
        if (_wcsicmp(ext, tok) == 0)
            return 1;
    }
    return 0;
}

void img_loader_set_use_builtin_pdf(int enable)
{
    g_use_builtin_pdf = enable ? 1 : 0;
}

int img_loader_get_use_builtin_pdf(void)
{
    return g_use_builtin_pdf;
}

static int is_pdf_ext_w(const wchar_t *path)
{
    const wchar_t *dot = path ? wcsrchr(path, L'.') : NULL;
    return (dot && _wcsicmp(dot, L".pdf") == 0) ? 1 : 0;
}

static int is_native_comic_archive_ext(const wchar_t *path)
{
    static const wchar_t *const arc_exts[] = {
        L"zip", L"cbz", L"rar", L"cbr", L"7z", L"cb7",
        L"tar", L"cbt", L"lzh", L"lha", NULL
    };
    const wchar_t *dot = path ? wcsrchr(path, L'.') : NULL;
    int i;
    if (!dot || !dot[1]) return 0;
    if (g_use_builtin_pdf && _wcsicmp(dot + 1, L"pdf") == 0) return 1;
    for (i = 0; arc_exts[i]; i++) {
        if (_wcsicmp(dot + 1, arc_exts[i]) == 0) return 1;
    }
    return 0;
}

int img_loader_is_preview_only_ext(const wchar_t *path)
{
    int i, res = 0;
    int core_img;
    uint8_t hdr[2048];
    DWORD got = 0;
    int hdr_read = 0;
    char ansi_path[MAX_PATH * 2];

    if (!path || !path[0] || wcsncmp(path, L"zip://", 6) == 0)
        return 0;
    if (!g_use_builtin_pdf && is_pdf_ext_w(path))
        return 1;
    if (is_native_comic_archive_ext(path))
        return 0;
    core_img = is_core_builtin_image_ext(path);
    ansi_path[0] = '\0';

    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    for (i = 0; i < g_num_plugins; i++) {
        SusiePlugin *p = &g_plugins[i];
        wchar_t custom[160];
        const wchar_t *rule;
        int is_po, matched;
        int prev_only_export;
        if (susie_token_rank(p->name, g_susie_exclude) > 0)
            continue;
        is_po = (g_susie_preview_only[0] && susie_token_rank(p->name, g_susie_preview_only) > 0) ? 1 : 0;
        prev_only_export = (!p->get_pic_w && !p->get_pic_a && (p->get_prev_w || p->get_prev_a)) ? 1 : 0;

        if (susie_find_ext_rule(p->name, custom, 160) && custom[0]) {
            rule = custom;
            matched = core_img ? susie_rule_has_explicit_ext(path, rule)
                               : susie_ext_matches_rule(path, rule);
        } else if (p->default_exts[0]) {
            rule = p->default_exts;
            matched = core_img ? 0 : susie_ext_matches_rule(path, rule);
        } else {
            matched = 0;
        }
        if (!matched)
            continue;

        /* 1. Explicit user setting in Picathunder Susie Manager */
        if (is_po) {
            res = 1;
            break;
        }
        /* Core photos are never auto-rerouted unless explicitly configured above */
        if (core_img)
            continue;

        /* 2. Auto-detect preview-only SPI (exports only GetPreview, OR IsSupported=1 & GetPictureInfo!=0) */
        if (prev_only_export || ((p->get_prev_w || p->get_prev_a) && (p->get_info_w || p->get_info_a))) {
            int sup = 0;
            if (!hdr_read) {
                HANDLE hf = CreateFileW(path, GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                memset(hdr, 0, sizeof(hdr));
                if (hf != INVALID_HANDLE_VALUE) {
                    ReadFile(hf, hdr, sizeof(hdr), &got, NULL);
                    CloseHandle(hf);
                }
                WideCharToMultiByte(CP_ACP, 0, path, -1, ansi_path, sizeof(ansi_path), NULL, NULL);
                hdr_read = 1;
            }
            if (got > 0) {
                if (p->is_sup_w) sup = p->is_sup_w(path, hdr) ? 1 : 0;
                else if (p->is_sup_a) sup = p->is_sup_a(ansi_path, hdr) ? 1 : 0;
            }
            if (!sup)
                continue;
            if (prev_only_export) {
                res = 1;
                break;
            }
            {
                uint8_t pinfo[128];
                int iret = 0;
                memset(pinfo, 0, sizeof(pinfo));
                if (p->get_info_w)
                    iret = p->get_info_w(path, 0, 0, pinfo);
                else if (p->get_info_a)
                    iret = p->get_info_a(ansi_path, 0, 0, pinfo);
                if (iret != 0) {
                    /* SPI supports this file for GetPreview only (e.g. ifcover PreviewOnlyExts) */
                    res = 1;
                    break;
                }
            }
        }
        /* Matched a normal full-view Susie plugin */
        res = 0;
        break;
    }
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return res;
}

int img_loader_is_susie_previewable(const wchar_t *path)
{
    int i, res = 0;
    if (!path || !path[0] || wcsncmp(path, L"zip://", 6) == 0)
        return 0;
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    for (i = 0; i < g_num_plugins; i++) {
        SusiePlugin *p = &g_plugins[i];
        wchar_t custom[160];
        if (susie_token_rank(p->name, g_susie_exclude) > 0)
            continue;
        if (susie_find_ext_rule(p->name, custom, 160) && custom[0]) {
            if (susie_rule_has_explicit_ext(path, custom)) { res = 1; break; }
        } else if (p->default_exts[0]) {
            if (susie_rule_has_explicit_ext(path, p->default_exts)) { res = 1; break; }
        }
    }
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return res;
}

int img_loader_list_susie_plugins(SusiePluginDesc *out, int max_count)
{
    int i, n = 0;
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    for (i = 0; i < g_num_plugins && i < max_count; i++) {
        SusiePlugin *p = &g_plugins[i];
        SusiePluginDesc *d = &out[n++];
        memset(d, 0, sizeof(*d));
        wcsncpy(d->name, p->name, 127);
        wcsncpy(d->info, p->info, 159);
        wcsncpy(d->default_exts, p->default_exts, 159);
        susie_find_ext_rule(p->name, d->custom_exts, 160);
        d->enabled = (susie_token_rank(p->name, g_susie_exclude) == 0) ? 1 : 0;
        d->preview_only = (susie_token_rank(p->name, g_susie_preview_only) > 0) ? 1 : 0;
    }
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return n;
}

void img_loader_set_susie_dir(const wchar_t *dir)
{
    int i;
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    if (dir && dir[0]) {
        wcsncpy(g_susie_custom_dir, dir, MAX_PATH * 2 - 1);
        g_susie_custom_dir[MAX_PATH * 2 - 1] = L'\0';
    } else {
        g_susie_custom_dir[0] = L'\0';
    }
    for (i = 0; i < g_num_plugins; i++) {
        if (g_plugins[i].mod)
            FreeLibrary(g_plugins[i].mod);
    }
    g_num_plugins = 0;
    g_plugins_loaded = 0;
    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
}

void img_loader_init(void)
{
    if (!g_susie_cs_init) {
        InitializeCriticalSection(&g_susie_cs);
        g_susie_cs_init = 1;
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    color_mgmt_init();
}

void img_loader_shutdown(void)
{
    int i;
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    for (i = 0; i < g_num_plugins; i++) {
        if (g_plugins[i].mod)
            FreeLibrary(g_plugins[i].mod);
    }
    g_num_plugins = 0;
    g_plugins_loaded = 0;
    if (g_libraw.mod) {
        FreeLibrary(g_libraw.mod);
        memset(&g_libraw, 0, sizeof(g_libraw));
    }
    if (g_susie_cs_init) {
        LeaveCriticalSection(&g_susie_cs);
        DeleteCriticalSection(&g_susie_cs);
        g_susie_cs_init = 0;
    }
    color_mgmt_shutdown();
    CoUninitialize();
}

void img_loader_free(LoadedImage *img)
{
    if (!img) return;
    free(img->bgr);
    memset(img, 0, sizeof(*img));
}

/* -------------------------------------------------------------------------
 * Bilinear resize helper (top-down BGR24)
 * ------------------------------------------------------------------------- */

static int resize_bgr24(LoadedImage *img, int max_dim)
{
    int sw = img->w, sh = img->h;
    int dw, dh, dstride;
    uint8_t *dst;
    int y, x;

    if (max_dim <= 0 || (sw <= max_dim && sh <= max_dim))
        return 1;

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
    dst = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!dst)
        return 0;

    for (y = 0; y < dh; y++) {
        double fy = ((double)y + 0.5) * (double)sh / (double)dh - 0.5;
        int y0 = (int)fy;
        int y1 = y0 + 1;
        double wy;
        const uint8_t *r0, *r1;
        uint8_t *drow = dst + (size_t)y * (size_t)dstride;

        if (y0 < 0) { y0 = 0; fy = 0.0; }
        if (y1 >= sh) y1 = sh - 1;
        wy = fy - (double)y0;
        if (wy < 0.0) wy = 0.0;
        if (wy > 1.0) wy = 1.0;

        r0 = img->bgr + (size_t)y0 * (size_t)img->stride;
        r1 = img->bgr + (size_t)y1 * (size_t)img->stride;

        for (x = 0; x < dw; x++) {
            double fx = ((double)x + 0.5) * (double)sw / (double)dw - 0.5;
            int x0 = (int)fx;
            int x1 = x0 + 1;
            double wx;
            int c;
            if (x0 < 0) { x0 = 0; fx = 0.0; }
            if (x1 >= sw) x1 = sw - 1;
            wx = fx - (double)x0;
            if (wx < 0.0) wx = 0.0;
            if (wx > 1.0) wx = 1.0;

            for (c = 0; c < 3; c++) {
                double v00 = r0[x0 * 3 + c];
                double v10 = r0[x1 * 3 + c];
                double v01 = r1[x0 * 3 + c];
                double v11 = r1[x1 * 3 + c];
                double v0 = v00 + (v10 - v00) * wx;
                double v1 = v01 + (v11 - v01) * wx;
                int v = (int)(v0 + (v1 - v0) * wy + 0.5);
                if (v < 0) v = 0;
                if (v > 255) v = 255;
                drow[x * 3 + c] = (uint8_t)v;
            }
        }
        if (dw * 3 < dstride)
            memset(drow + dw * 3, 0, (size_t)(dstride - dw * 3));
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = dw;
    img->h = dh;
    img->stride = dstride;
    return 1;
}

static void append_icc_tag(wchar_t *src_info)
{
    size_t len = wcslen(src_info);
    if (len + 7 < 128)
        wcscat(src_info, L" [ICC]");
}

static void apply_wic_frame_icc(
    IWICImagingFactory *factory,
    IWICBitmapFrameDecode *frame,
    LoadedImage *out,
    int max_dim)
{
    UINT cnt = 0;
    uint8_t *icc = NULL;
    size_t icc_sz = 0;

    if (!color_mgmt_get_enabled() || (max_dim > 0 && max_dim <= 256))
        return;

    if (frame && factory && SUCCEEDED(frame->lpVtbl->GetColorContexts(frame, 0, NULL, &cnt)) && cnt > 0) {
        IWICColorContext *ctx = NULL;
        if (SUCCEEDED(factory->lpVtbl->CreateColorContext(factory, &ctx)) && ctx) {
            UINT got = 0;
            if (SUCCEEDED(frame->lpVtbl->GetColorContexts(frame, 1, &ctx, &got)) && got >= 1) {
                WICColorContextType ctype = WICColorContextUninitialized;
                if (SUCCEEDED(ctx->lpVtbl->GetType(ctx, &ctype)) && ctype == WICColorContextProfile) {
                    UINT cb = 0;
                    if (SUCCEEDED(ctx->lpVtbl->GetProfileBytes(ctx, 0, NULL, &cb)) &&
                        cb >= 128 && cb <= (8u << 20)) {
                        icc = (uint8_t *)malloc(cb);
                        if (icc) {
                            UINT actual = 0;
                            if (SUCCEEDED(ctx->lpVtbl->GetProfileBytes(ctx, cb, icc, &actual)) && actual >= 128) {
                                icc_sz = actual;
                            } else {
                                free(icc);
                                icc = NULL;
                            }
                        }
                    }
                }
            }
            ctx->lpVtbl->Release(ctx);
        }
    }

    if (color_mgmt_apply_bgr24(out->bgr, out->w, out->h, out->stride, icc, icc_sz))
        append_icc_tag(out->source_info);

    free(icc);
}

/* -------------------------------------------------------------------------
 * WIC loader (JPEG / PNG / BMP / GIF / TIFF / ICO / etc.)
 * ------------------------------------------------------------------------- */

static int load_via_wic(const wchar_t *path, int max_dim, LoadedImage *out)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICBitmapSource *src = NULL;
    UINT w = 0, h = 0, tw = 0, th = 0;
    int stride;
    uint8_t *bgra = NULL;
    uint8_t *bgr = NULL;
    HRESULT hr;
    int ok = 0;

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void **)&factory);
    if (FAILED(hr) || !factory)
        return 0;

    hr = factory->lpVtbl->CreateDecoderFromFilename(
        factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
    if (FAILED(hr) || !decoder)
        goto done;

    hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
    if (FAILED(hr) || !frame)
        goto done;

    hr = frame->lpVtbl->GetSize(frame, &w, &h);
    if (FAILED(hr) || w == 0 || h == 0 || w > 16384 || h > 16384)
        goto done;

    tw = w;
    th = h;
    if (max_dim > 0 && ((int)w > max_dim || (int)h > max_dim)) {
        if (w >= h) {
            tw = (UINT)max_dim;
            th = (UINT)((double)h * (double)max_dim / (double)w + 0.5);
        } else {
            th = (UINT)max_dim;
            tw = (UINT)((double)w * (double)max_dim / (double)h + 0.5);
        }
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
    }

    src = (IWICBitmapSource *)frame;
    if (tw != w || th != h) {
        hr = factory->lpVtbl->CreateBitmapScaler(factory, &scaler);
        if (SUCCEEDED(hr) && scaler) {
            hr = scaler->lpVtbl->Initialize(scaler, src, tw, th, WICBitmapInterpolationModeFant);
            if (SUCCEEDED(hr)) {
                src = (IWICBitmapSource *)scaler;
                w = tw;
                h = th;
            }
        }
    }

    hr = factory->lpVtbl->CreateFormatConverter(factory, &conv);
    if (FAILED(hr) || !conv)
        goto done;

    hr = conv->lpVtbl->Initialize(
        conv, src, &GUID_WICPixelFormat32bppBGRA,
        WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr))
        goto done;

    bgra = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    stride = ((int)w * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
    if (!bgra || !bgr)
        goto done;

    hr = conv->lpVtbl->CopyPixels(conv, NULL, w * 4u, w * h * 4u, bgra);
    if (FAILED(hr))
        goto done;

    /* Composite BGRA over dark background (X68000 black) into BGR24 */
    {
        UINT y, x;
        for (y = 0; y < h; y++) {
            const uint8_t *srow = bgra + (size_t)y * (size_t)w * 4u;
            uint8_t *drow = bgr + (size_t)y * (size_t)stride;
            for (x = 0; x < w; x++) {
                uint32_t b = srow[x * 4 + 0];
                uint32_t g = srow[x * 4 + 1];
                uint32_t r = srow[x * 4 + 2];
                uint32_t a = srow[x * 4 + 3];
                drow[x * 3 + 0] = (uint8_t)((b * a + 127u) / 255u);
                drow[x * 3 + 1] = (uint8_t)((g * a + 127u) / 255u);
                drow[x * 3 + 2] = (uint8_t)((r * a + 127u) / 255u);
            }
            if ((int)(w * 3) < stride)
                memset(drow + w * 3, 0, (size_t)(stride - (int)(w * 3)));
        }
    }

    out->w = (int)w;
    out->h = (int)h;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, L"WIC", 127);
    apply_wic_frame_icc(factory, frame, out, max_dim);
    bgr = NULL;
    ok = 1;

done:
    free(bgra);
    free(bgr);
    if (conv) conv->lpVtbl->Release(conv);
    if (scaler) scaler->lpVtbl->Release(scaler);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (factory) factory->lpVtbl->Release(factory);
    return ok;
}

/* -------------------------------------------------------------------------
 * Convert Susie DIB (HLOCAL hbi + hbm) to top-down BGR24
 * ------------------------------------------------------------------------- */

static int dib_to_loaded_image(HLOCAL hbi, HLOCAL hbm, int max_dim, const wchar_t *plugin_name, LoadedImage *out)
{
    const BITMAPINFO *bmi = (const BITMAPINFO *)LocalLock(hbi);
    const uint8_t *bits = (const uint8_t *)LocalLock(hbm);
    int ok = 0;

    if (bmi && bits) {
        int w = bmi->bmiHeader.biWidth;
        int h = bmi->bmiHeader.biHeight;
        int top_down = 0;
        if (h < 0) {
            h = -h;
            top_down = 1;
        }
        if (w > 0 && h > 0 && w <= 16384 && h <= 16384) {
            int stride = (w * 3 + 3) & ~3;
            uint8_t *bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
            if (bgr) {
                HDC hdc = CreateCompatibleDC(NULL);
                BITMAPINFO dst_bi;
                void *dib_bits = NULL;
                HBITMAP hbmp;

                memset(&dst_bi, 0, sizeof(dst_bi));
                dst_bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                dst_bi.bmiHeader.biWidth = w;
                dst_bi.bmiHeader.biHeight = -h; /* top-down */
                dst_bi.bmiHeader.biPlanes = 1;
                dst_bi.bmiHeader.biBitCount = 24;
                dst_bi.bmiHeader.biCompression = BI_RGB;

                hbmp = CreateDIBSection(hdc, &dst_bi, DIB_RGB_COLORS, &dib_bits, NULL, 0);
                if (hbmp && dib_bits) {
                    HGDIOBJ old = SelectObject(hdc, hbmp);
                    SetDIBitsToDevice(
                        hdc, 0, 0, (DWORD)w, (DWORD)h,
                        0, 0, 0, (UINT)h,
                        bits, bmi, DIB_RGB_COLORS);
                    memcpy(bgr, dib_bits, (size_t)stride * (size_t)h);
                    SelectObject(hdc, old);
                    DeleteObject(hbmp);

                    out->w = w;
                    out->h = h;
                    out->stride = stride;
                    out->bgr = bgr;
                    wcsncpy(out->source_info, plugin_name ? plugin_name : L"Susie", 127);
                    bgr = NULL;
                    ok = 1;
                    (void)top_down;
                }
                if (hdc) DeleteDC(hdc);
                free(bgr);
            }
        }
    }

    if (bmi) LocalUnlock(hbi);
    if (bits) LocalUnlock(hbm);

    if (ok && max_dim > 0)
        resize_bgr24(out, max_dim);
    return ok;
}

static int load_via_susie(const wchar_t *path, int max_dim, LoadedImage *out)
{
    uint8_t hdr[2048];
    DWORD got = 0;
    HANDLE hf;
    int i;
    char ansi_path[MAX_PATH * 2];

    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    if (g_num_plugins == 0) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }

    memset(hdr, 0, sizeof(hdr));
    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }
    ReadFile(hf, hdr, sizeof(hdr), &got, NULL);
    CloseHandle(hf);
    if (got == 0) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }

    WideCharToMultiByte(CP_ACP, 0, path, -1, ansi_path, sizeof(ansi_path), NULL, NULL);

    for (i = 0; i < g_num_plugins; i++) {
        SusiePlugin *p = &g_plugins[i];
        HLOCAL hbi = NULL, hbm = NULL;
        int ret = -1;

        if (susie_token_rank(p->name, g_susie_exclude) > 0)
            continue;
        {
            wchar_t ext_rule[160];
            if (susie_find_ext_rule(p->name, ext_rule, 160) &&
                !susie_ext_matches_rule(path, ext_rule))
                continue;
        }

        {
            int prefer_prev = ((max_dim > 0 && max_dim <= 640) ||
                               susie_token_rank(p->name, g_susie_preview_only) > 0);
            if (p->is_sup_w && (p->get_pic_w || p->get_prev_w)) {
                if (!p->is_sup_w(path, hdr))
                    continue;
                if (prefer_prev && p->get_prev_w) {
                    ret = p->get_prev_w(path, 0, 0, &hbi, &hbm, NULL, 0);
                    if ((ret != 0 || !hbi || !hbm) && p->get_pic_w) {
                        if (hbi) { LocalFree(hbi); hbi = NULL; }
                        if (hbm) { LocalFree(hbm); hbm = NULL; }
                        ret = p->get_pic_w(path, 0, 0, &hbi, &hbm, NULL, 0);
                    }
                } else if (p->get_pic_w) {
                    ret = p->get_pic_w(path, 0, 0, &hbi, &hbm, NULL, 0);
                    if ((ret != 0 || !hbi || !hbm) && p->get_prev_w) {
                        if (hbi) { LocalFree(hbi); hbi = NULL; }
                        if (hbm) { LocalFree(hbm); hbm = NULL; }
                        ret = p->get_prev_w(path, 0, 0, &hbi, &hbm, NULL, 0);
                    }
                } else if (p->get_prev_w) {
                    ret = p->get_prev_w(path, 0, 0, &hbi, &hbm, NULL, 0);
                }
            } else if (p->is_sup_a && (p->get_pic_a || p->get_prev_a)) {
                if (!p->is_sup_a(ansi_path, hdr))
                    continue;
                if (prefer_prev && p->get_prev_a) {
                    ret = p->get_prev_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
                    if ((ret != 0 || !hbi || !hbm) && p->get_pic_a) {
                        if (hbi) { LocalFree(hbi); hbi = NULL; }
                        if (hbm) { LocalFree(hbm); hbm = NULL; }
                        ret = p->get_pic_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
                    }
                } else if (p->get_pic_a) {
                    ret = p->get_pic_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
                    if ((ret != 0 || !hbi || !hbm) && p->get_prev_a) {
                        if (hbi) { LocalFree(hbi); hbi = NULL; }
                        if (hbm) { LocalFree(hbm); hbm = NULL; }
                        ret = p->get_prev_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
                    }
                } else if (p->get_prev_a) {
                    ret = p->get_prev_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
                }
            }
        }

        if (ret == 0 && hbi && hbm) {
            int ok = dib_to_loaded_image(hbi, hbm, max_dim, p->name, out);
            LocalFree(hbi);
            LocalFree(hbm);
            if (ok) {
                if (g_susie_cs_init)
                    LeaveCriticalSection(&g_susie_cs);
                return 1;
            }
        } else {
            if (hbi) LocalFree(hbi);
            if (hbm) LocalFree(hbm);
        }
    }

    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return 0;
}

/* -------------------------------------------------------------------------
 * libjpeg-turbo direct JPEG decoder (fast DCT scaling, bypasses WIC)
 * ------------------------------------------------------------------------- */

static uint16_t exif_rd16(const uint8_t *p, int be)
{
    return be ? (uint16_t)(((uint16_t)p[0] << 8) | p[1])
              : (uint16_t)(((uint16_t)p[1] << 8) | p[0]);
}

static uint32_t exif_rd32(const uint8_t *p, int be)
{
    return be ? (((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3])
              : (((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0]);
}

static int decode_jpeg_mem(const uint8_t *data, size_t size, int max_dim, const wchar_t *src_tag, LoadedImage *out);

/* Fast EXIF IFD1 embedded thumbnail extractor from the first 64KB of a JPEG.
 * Avoids reading multi-MB JPEG payloads over NAS when generating thumbnails. */
static int try_extract_jpeg_exif_thumb(const uint8_t *buf, size_t len, int max_dim, LoadedImage *out)
{
    size_t pos = 2;
    if (!buf || len < 32 || buf[0] != 0xFF || buf[1] != 0xD8)
        return 0;

    while (pos + 4 <= len) {
        uint8_t mk;
        uint16_t seg_len;
        while (pos < len && buf[pos] == 0xFF) pos++;
        if (pos >= len) break;
        mk = buf[pos++];
        if (mk == 0xDA || mk == 0xD9) break; /* SOS or EOI */
        if (mk == 0x01 || (mk >= 0xD0 && mk <= 0xD7)) continue;
        if (pos + 2 > len) break;
        seg_len = (uint16_t)(((uint16_t)buf[pos] << 8) | buf[pos + 1]);
        if (seg_len < 2 || pos + seg_len > len) break;

        if (mk == 0xE1 && seg_len > 16 && memcmp(buf + pos + 2, "Exif\0\0", 6) == 0) {
            const uint8_t *tiff = buf + pos + 8;
            size_t tiff_len = (size_t)seg_len - 8;
            int be;
            uint32_t ifd0_off, ifd1_off;
            uint16_t cnt0, cnt1, i;
            uint32_t thumb_off = 0, thumb_len = 0;

            if (tiff_len < 16) return 0;
            if (tiff[0] == 'I' && tiff[1] == 'I') be = 0;
            else if (tiff[0] == 'M' && tiff[1] == 'M') be = 1;
            else return 0;
            if (exif_rd16(tiff + 2, be) != 0x002A) return 0;

            ifd0_off = exif_rd32(tiff + 4, be);
            if ((size_t)ifd0_off + 2 > tiff_len) return 0;
            cnt0 = exif_rd16(tiff + ifd0_off, be);
            if ((size_t)ifd0_off + 2 + (size_t)cnt0 * 12 + 4 > tiff_len) return 0;
            ifd1_off = exif_rd32(tiff + ifd0_off + 2 + (size_t)cnt0 * 12, be);
            if (ifd1_off == 0 || (size_t)ifd1_off + 2 > tiff_len) return 0;

            cnt1 = exif_rd16(tiff + ifd1_off, be);
            if ((size_t)ifd1_off + 2 + (size_t)cnt1 * 12 > tiff_len) return 0;
            for (i = 0; i < cnt1; i++) {
                const uint8_t *e = tiff + ifd1_off + 2 + (size_t)i * 12;
                uint16_t tag = exif_rd16(e, be);
                uint16_t typ = exif_rd16(e + 2, be);
                uint32_t val = (typ == 3) ? exif_rd16(e + 8, be) : exif_rd32(e + 8, be);
                if (tag == 0x0201) thumb_off = val;
                else if (tag == 0x0202) thumb_len = val;
            }
            if (thumb_off > 0 && thumb_len >= 512 &&
                (size_t)thumb_off + (size_t)thumb_len <= tiff_len &&
                tiff[thumb_off] == 0xFF && tiff[thumb_off + 1] == 0xD8 && tiff[thumb_off + 2] == 0xFF) {
                tjhandle tj = tjInitDecompress();
                int tw = 0, th = 0, sub = 0, cs = 0;
                int good = 0;
                if (tj) {
                    if (tjDecompressHeader3(tj, tiff + thumb_off, (unsigned long)thumb_len,
                                            &tw, &th, &sub, &cs) == 0 &&
                        tw >= 120 && th >= 90) {
                        good = 1;
                    }
                    tjDestroy(tj);
                }
                if (good)
                    return decode_jpeg_mem(tiff + thumb_off, (size_t)thumb_len, max_dim, L"EXIF-Thumb", out);
            }
            return 0;
        }
        pos += seg_len;
    }
    return 0;
}

static int load_via_libjpeg_turbo(const wchar_t *path, int max_dim, LoadedImage *out)
{
    HANDLE hf;
    LARGE_INTEGER fsize;
    uint8_t *file_buf = NULL;
    DWORD got = 0;
    tjhandle tj = NULL;
    int w = 0, h = 0, subsamp = 0, cs = 0;
    int tw, th, stride;
    uint8_t *bgr = NULL;
    int ok = 0;
    size_t pre_read = 0;
    uint8_t peek_buf[65536];

    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
        return 0;

    if (!GetFileSizeEx(hf, &fsize) || fsize.QuadPart < 4 ||
        fsize.QuadPart > 64LL * 1024LL * 1024LL) {
        CloseHandle(hf);
        return 0;
    }

    /* Fast path for thumbnails: read only first 64KB and check for EXIF IFD1 thumbnail */
    if (max_dim > 0 && max_dim <= 384 && fsize.QuadPart > (LONGLONG)sizeof(peek_buf)) {
        if (!ReadFile(hf, peek_buf, (DWORD)sizeof(peek_buf), &got, NULL) || got < 3 ||
            peek_buf[0] != 0xFF || peek_buf[1] != 0xD8 || peek_buf[2] != 0xFF) {
            CloseHandle(hf);
            return 0;
        }
        if (try_extract_jpeg_exif_thumb(peek_buf, (size_t)got, max_dim, out)) {
            CloseHandle(hf);
            return 1;
        }
        pre_read = (size_t)got;
    } else {
        /* Quick magic check (SOI = FF D8 FF) before allocating full buffer */
        if (!ReadFile(hf, peek_buf, 3, &got, NULL) || got < 3 ||
            peek_buf[0] != 0xFF || peek_buf[1] != 0xD8 || peek_buf[2] != 0xFF) {
            CloseHandle(hf);
            return 0;
        }
        pre_read = 3;
    }

    file_buf = (uint8_t *)malloc((size_t)fsize.QuadPart);
    if (!file_buf) {
        CloseHandle(hf);
        return 0;
    }
    memcpy(file_buf, peek_buf, pre_read);
    {
        size_t total = pre_read;
        size_t target = (size_t)fsize.QuadPart;
        while (total < target) {
            DWORD chunk = (target - total > 0x1000000u) ? 0x1000000u : (DWORD)(target - total);
            if (!ReadFile(hf, file_buf + total, chunk, &got, NULL) || got == 0)
                break;
            total += got;
        }
        CloseHandle(hf);
        if (total < target) {
            free(file_buf);
            return 0;
        }
    }

    tj = tjInitDecompress();
    if (!tj) {
        free(file_buf);
        return 0;
    }

    if (tjDecompressHeader3(tj, file_buf, (unsigned long)fsize.QuadPart, &w, &h, &subsamp, &cs) != 0 ||
        w <= 0 || h <= 0 || w > 16384 || h > 16384) {
        goto done;
    }

    /* Pick smallest DCT scaling factor >= max_dim so we decode fast and stay sharp */
    tw = w;
    th = h;
    if (max_dim > 0 && (w > max_dim || h > max_dim)) {
        int nfactors = 0;
        tjscalingfactor *factors = tjGetScalingFactors(&nfactors);
        if (factors && nfactors > 0) {
            int i;
            int best_w = w, best_h = h;
            for (i = 0; i < nfactors; i++) {
                int sw = TJSCALED(w, factors[i]);
                int sh = TJSCALED(h, factors[i]);
                if ((sw >= max_dim || sh >= max_dim) && sw < best_w) {
                    best_w = sw;
                    best_h = sh;
                }
            }
            tw = best_w;
            th = best_h;
        }
    }

    stride = (tw * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)th);
    if (!bgr)
        goto done;

    if (tjDecompress2(tj, file_buf, (unsigned long)fsize.QuadPart,
                      bgr, tw, stride, th, TJPF_BGR, TJFLAG_FASTDCT) != 0) {
        goto done;
    }

    out->w = tw;
    out->h = th;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, L"turbojpeg", 127);
    bgr = NULL;
    ok = 1;

    if (max_dim > 0 && (out->w > max_dim || out->h > max_dim))
        resize_bgr24(out, max_dim);

    if (color_mgmt_get_enabled() && !(max_dim > 0 && max_dim <= 768)) {
        uint8_t *icc = NULL;
        size_t icc_sz = 0;
        color_mgmt_extract_jpeg_icc(file_buf, (size_t)fsize.QuadPart, &icc, &icc_sz);
        if (color_mgmt_apply_bgr24(out->bgr, out->w, out->h, out->stride, icc, icc_sz))
            append_icc_tag(out->source_info);
        free(icc);
    }

done:
    free(bgr);
    if (tj) tjDestroy(tj);
    free(file_buf);
    return ok;
}

static int decode_jpeg_mem(const uint8_t *data, size_t size, int max_dim, const wchar_t *src_tag, LoadedImage *out)
{
    tjhandle tj = NULL;
    int w = 0, h = 0, subsamp = 0, cs = 0;
    int tw, th, stride;
    uint8_t *bgr = NULL;
    int ok = 0;

    if (!data || size < 4 || data[0] != 0xFF || data[1] != 0xD8 || data[2] != 0xFF)
        return 0;

    tj = tjInitDecompress();
    if (!tj) return 0;

    if (tjDecompressHeader3(tj, data, (unsigned long)size, &w, &h, &subsamp, &cs) != 0 ||
        w <= 0 || h <= 0 || w > 16384 || h > 16384)
        goto done;

    tw = w;
    th = h;
    if (max_dim > 0 && (w > max_dim || h > max_dim)) {
        int nfactors = 0;
        tjscalingfactor *factors = tjGetScalingFactors(&nfactors);
        if (factors && nfactors > 0) {
            int i, best_w = w, best_h = h;
            for (i = 0; i < nfactors; i++) {
                int sw = TJSCALED(w, factors[i]);
                int sh = TJSCALED(h, factors[i]);
                if ((sw >= max_dim || sh >= max_dim) && sw < best_w) {
                    best_w = sw;
                    best_h = sh;
                }
            }
            tw = best_w;
            th = best_h;
        }
    }

    stride = (tw * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)th);
    if (!bgr) goto done;

    if (tjDecompress2(tj, data, (unsigned long)size,
                      bgr, tw, stride, th, TJPF_BGR, TJFLAG_FASTDCT) != 0)
        goto done;

    out->w = tw;
    out->h = th;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, src_tag ? src_tag : L"turbojpeg", 127);
    bgr = NULL;
    ok = 1;

    if (max_dim > 0 && (out->w > max_dim || out->h > max_dim))
        resize_bgr24(out, max_dim);

    if (color_mgmt_get_enabled() && !(max_dim > 0 && max_dim <= 768)) {
        uint8_t *icc = NULL;
        size_t icc_sz = 0;
        color_mgmt_extract_jpeg_icc(data, size, &icc, &icc_sz);
        if (color_mgmt_apply_bgr24(out->bgr, out->w, out->h, out->stride, icc, icc_sz))
            append_icc_tag(out->source_info);
        free(icc);
    }

done:
    free(bgr);
    if (tj) tjDestroy(tj);
    return ok;
}

static int decode_wic_mem(const uint8_t *data, size_t size, int max_dim, const wchar_t *src_tag, LoadedImage *out)
{
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICBitmapSource *src = NULL;
    UINT w = 0, h = 0, tw = 0, th = 0;
    int stride;
    uint8_t *bgra = NULL, *bgr = NULL;
    HRESULT hr;
    int ok = 0;

    if (!data || size == 0 || size > 0x7FFFFFFFu) return 0;

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void **)&factory);
    if (FAILED(hr) || !factory) return 0;

    hr = factory->lpVtbl->CreateStream(factory, &stream);
    if (FAILED(hr) || !stream) goto done;

    hr = stream->lpVtbl->InitializeFromMemory(stream, (BYTE *)data, (DWORD)size);
    if (FAILED(hr)) goto done;

    hr = factory->lpVtbl->CreateDecoderFromStream(
        factory, (IStream *)stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder);
    if (FAILED(hr) || !decoder) goto done;

    hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
    if (FAILED(hr) || !frame) goto done;

    hr = frame->lpVtbl->GetSize(frame, &w, &h);
    if (FAILED(hr) || w == 0 || h == 0 || w > 16384 || h > 16384) goto done;

    tw = w; th = h;
    if (max_dim > 0 && ((int)w > max_dim || (int)h > max_dim)) {
        if (w >= h) { tw = (UINT)max_dim; th = (UINT)((double)h * (double)max_dim / (double)w + 0.5); }
        else        { th = (UINT)max_dim; tw = (UINT)((double)w * (double)max_dim / (double)h + 0.5); }
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
    }

    src = (IWICBitmapSource *)frame;
    if (tw != w || th != h) {
        hr = factory->lpVtbl->CreateBitmapScaler(factory, &scaler);
        if (SUCCEEDED(hr) && scaler &&
            SUCCEEDED(scaler->lpVtbl->Initialize(scaler, src, tw, th, WICBitmapInterpolationModeFant))) {
            src = (IWICBitmapSource *)scaler;
            w = tw; h = th;
        }
    }

    hr = factory->lpVtbl->CreateFormatConverter(factory, &conv);
    if (FAILED(hr) || !conv) goto done;
    hr = conv->lpVtbl->Initialize(conv, src, &GUID_WICPixelFormat32bppBGRA,
        WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) goto done;

    bgra = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    stride = ((int)w * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
    if (!bgra || !bgr) goto done;

    if (FAILED(conv->lpVtbl->CopyPixels(conv, NULL, w * 4u, w * h * 4u, bgra)))
        goto done;

    {
        UINT y, x;
        for (y = 0; y < h; y++) {
            const uint8_t *srow = bgra + (size_t)y * (size_t)w * 4u;
            uint8_t *drow = bgr + (size_t)y * (size_t)stride;
            for (x = 0; x < w; x++) {
                uint32_t a = srow[x * 4 + 3];
                drow[x * 3 + 0] = (uint8_t)((srow[x * 4 + 0] * a + 127u) / 255u);
                drow[x * 3 + 1] = (uint8_t)((srow[x * 4 + 1] * a + 127u) / 255u);
                drow[x * 3 + 2] = (uint8_t)((srow[x * 4 + 2] * a + 127u) / 255u);
            }
            if ((int)(w * 3) < stride)
                memset(drow + w * 3, 0, (size_t)(stride - (int)(w * 3)));
        }
    }

    out->w = (int)w;
    out->h = (int)h;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, src_tag ? src_tag : L"WIC(mem)", 127);
    apply_wic_frame_icc(factory, frame, out, max_dim);
    bgr = NULL;
    ok = 1;

done:
    free(bgra);
    free(bgr);
    if (conv) conv->lpVtbl->Release(conv);
    if (scaler) scaler->lpVtbl->Release(scaler);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (stream) stream->lpVtbl->Release(stream);
    if (factory) factory->lpVtbl->Release(factory);
    return ok;
}

static int decode_susie_mem(
    const uint8_t *data,
    size_t size,
    const wchar_t *hint_name,
    int max_dim,
    LoadedImage *out)
{
    uint8_t hdr[2048];
    size_t copy_len;
    int i;
    const wchar_t *wname = (hint_name && hint_name[0]) ? hint_name : L"image.bin";
    char aname[MAX_PATH * 2];

    if (!data || size == 0)
        return 0;

    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    if (g_num_plugins == 0) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }

    memset(hdr, 0, sizeof(hdr));
    copy_len = (size < sizeof(hdr)) ? size : sizeof(hdr);
    memcpy(hdr, data, copy_len);
    WideCharToMultiByte(CP_ACP, 0, wname, -1, aname, sizeof(aname), NULL, NULL);

    for (i = 0; i < g_num_plugins; i++) {
        SusiePlugin *p = &g_plugins[i];
        HLOCAL hbi = NULL, hbm = NULL;
        int ret = -1;

        /* Skip ifcover* and user-excluded plugins */
        if (_wcsnicmp(p->name, L"ifcover", 7) == 0)
            continue;
        if (susie_token_rank(p->name, g_susie_exclude) > 0)
            continue;
        {
            wchar_t ext_rule[160];
            if (susie_find_ext_rule(p->name, ext_rule, 160) &&
                !susie_ext_matches_rule(wname, ext_rule))
                continue;
        }

        if (p->is_sup_w && p->get_pic_w) {
            if (!p->is_sup_w(wname, hdr))
                continue;
            ret = p->get_pic_w((const wchar_t *)data, (LONG_PTR)size, 1, &hbi, &hbm, NULL, 0);
        } else if (p->is_sup_a && p->get_pic_a) {
            if (!p->is_sup_a(aname, hdr))
                continue;
            ret = p->get_pic_a((const char *)data, (LONG_PTR)size, 1, &hbi, &hbm, NULL, 0);
        }

        if (ret == 0 && hbi && hbm) {
            wchar_t tag[128];
            int ok;
            _snwprintf(tag, 127, L"Archive/%ls", p->name);
            tag[127] = L'\0';
            ok = dib_to_loaded_image(hbi, hbm, max_dim, tag, out);
            LocalFree(hbi);
            LocalFree(hbm);
            if (ok) {
                if (g_susie_cs_init)
                    LeaveCriticalSection(&g_susie_cs);
                return 1;
            }
        } else {
            if (hbi) LocalFree(hbi);
            if (hbm) LocalFree(hbm);
        }
    }

    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return 0;
}

int img_loader_load_mem(const uint8_t *data, size_t size, int max_dim, const wchar_t *src_tag, LoadedImage *out)
{
    memset(out, 0, sizeof(*out));
    if (!data || size == 0) return 0;
    if (decode_jpeg_mem(data, size, max_dim, src_tag ? src_tag : L"Archive/turbojpeg", out))
        return 1;
    if (decode_wic_mem(data, size, max_dim, src_tag ? src_tag : L"Archive/WIC", out))
        return 1;
    if (decode_susie_mem(data, size, src_tag, max_dim, out))
        return 1;
    return 0;
}

static int read_file_bytes(const wchar_t *path, size_t max_bytes, uint8_t **out_buf, size_t *out_sz)
{
    HANDLE h;
    LARGE_INTEGER fsz;
    uint8_t *buf;
    DWORD rd = 0;
    size_t total = 0;

    *out_buf = NULL;
    *out_sz = 0;

    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart <= 0 || (uint64_t)fsz.QuadPart > (uint64_t)max_bytes) {
        CloseHandle(h);
        return 0;
    }

    buf = (uint8_t *)malloc((size_t)fsz.QuadPart);
    if (!buf) {
        CloseHandle(h);
        return 0;
    }

    while (total < (size_t)fsz.QuadPart) {
        DWORD chunk = (DWORD)((size_t)fsz.QuadPart - total > (16u << 20)
                              ? (16u << 20) : ((size_t)fsz.QuadPart - total));
        if (!ReadFile(h, buf + total, chunk, &rd, NULL) || rd == 0) {
            free(buf);
            CloseHandle(h);
            return 0;
        }
        total += rd;
    }
    CloseHandle(h);
    *out_buf = buf;
    *out_sz = total;
    return 1;
}

static int convert_libraw_bitmap(
    const LibRawProcessedImage *pimg,
    int max_dim,
    const wchar_t *tag,
    LoadedImage *out)
{
    int sw = (int)pimg->width;
    int sh = (int)pimg->height;
    int dw = sw, dh = sh;
    int stride, y, x;
    uint8_t *bgr;

    if (sw <= 0 || sh <= 0 || (pimg->colors != 3 && pimg->colors != 1))
        return 0;
    if (pimg->bits != 8 && pimg->bits != 16)
        return 0;

    if (max_dim > 0 && (sw > max_dim || sh > max_dim)) {
        if (sw >= sh) {
            dw = max_dim;
            dh = (int)((int64_t)sh * max_dim / sw);
        } else {
            dh = max_dim;
            dw = (int)((int64_t)sw * max_dim / sh);
        }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
    }

    stride = (dw * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)dh);
    if (!bgr)
        return 0;

    for (y = 0; y < dh; y++) {
        int sy = (dh == sh) ? y : (int)((int64_t)y * sh / dh);
        uint8_t *drow = bgr + (size_t)y * (size_t)stride;
        for (x = 0; x < dw; x++) {
            int sx = (dw == sw) ? x : (int)((int64_t)x * sw / dw);
            size_t si = ((size_t)sy * (size_t)sw + (size_t)sx) * (size_t)pimg->colors;
            uint8_t r, g, b;
            if (pimg->bits == 8) {
                if (pimg->colors == 3) {
                    r = pimg->data[si + 0];
                    g = pimg->data[si + 1];
                    b = pimg->data[si + 2];
                } else {
                    r = g = b = pimg->data[si];
                }
            } else {
                const uint16_t *p16 = (const uint16_t *)pimg->data;
                if (pimg->colors == 3) {
                    r = (uint8_t)(p16[si + 0] >> 8);
                    g = (uint8_t)(p16[si + 1] >> 8);
                    b = (uint8_t)(p16[si + 2] >> 8);
                } else {
                    r = g = b = (uint8_t)(p16[si] >> 8);
                }
            }
            drow[x * 3 + 0] = b;
            drow[x * 3 + 1] = g;
            drow[x * 3 + 2] = r;
        }
        if (dw * 3 < stride)
            memset(drow + dw * 3, 0, (size_t)(stride - dw * 3));
    }

    out->w = dw;
    out->h = dh;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, tag, 127);
    return 1;
}

#define RAW_MAX_CANDS 24

typedef struct RawJpegCand {
    uint64_t offset;
    uint64_t length;
    int      w;
    int      h;
} RawJpegCand;

static uint16_t raw_rd16(const uint8_t *p, int be)
{
    return be ? (uint16_t)(((uint16_t)p[0] << 8) | p[1])
              : (uint16_t)(((uint16_t)p[1] << 8) | p[0]);
}

static uint32_t raw_rd32(const uint8_t *p, int be)
{
    return be ? (((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3])
              : (((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0]);
}

static uint64_t raw_rd64be(const uint8_t *p)
{
    return ((uint64_t)raw_rd32(p, 1) << 32) | (uint64_t)raw_rd32(p + 4, 1);
}

static DWORD raw_read_at(HANDLE h, uint64_t file_size, uint64_t off, void *dst, DWORD len)
{
    LARGE_INTEGER li;
    DWORD total = 0;
    if (off >= file_size || len == 0)
        return 0;
    if (off + len > file_size)
        len = (DWORD)(file_size - off);
    li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(h, li, NULL, FILE_BEGIN))
        return 0;
    while (total < len) {
        DWORD rd = 0;
        if (!ReadFile(h, (uint8_t *)dst + total, len - total, &rd, NULL) || rd == 0)
            break;
        total += rd;
    }
    return total;
}

static void raw_add_candidate(
    HANDLE h,
    uint64_t file_size,
    tjhandle tj,
    uint8_t *peek_buf,
    DWORD peek_cap,
    RawJpegCand *cands,
    int *ncands,
    uint64_t off,
    uint64_t len)
{
    int i, w = 0, hgt = 0, subsamp = 0, cs = 0;
    DWORD plen, rd;

    if (*ncands >= RAW_MAX_CANDS || off >= file_size)
        return;
    if (len == 0) {
        uint64_t rem = file_size - off;
        len = (rem > (24u << 20)) ? (24u << 20) : rem;
    }
    if (len < 512 || off + len > file_size) {
        if (off + 512 > file_size) return;
        len = file_size - off;
    }
    for (i = 0; i < *ncands; i++) {
        if (cands[i].offset == off) {
            if (len > cands[i].length) cands[i].length = len;
            return;
        }
    }

    plen = (len < (uint64_t)peek_cap) ? (DWORD)len : peek_cap;
    rd = raw_read_at(h, file_size, off, peek_buf, plen);
    if (rd < 16 || peek_buf[0] != 0xFF || peek_buf[1] != 0xD8 || peek_buf[2] != 0xFF)
        return;

    if (tjDecompressHeader3(tj, peek_buf, (unsigned long)rd, &w, &hgt, &subsamp, &cs) == 0 &&
        w >= 64 && hgt >= 64 && w <= 16384 && hgt <= 16384) {
        cands[*ncands].offset = off;
        cands[*ncands].length = len;
        cands[*ncands].w = w;
        cands[*ncands].h = hgt;
        (*ncands)++;
    }
}

static uint32_t raw_ifd_val_u32(const uint8_t *ent, int be)
{
    uint16_t type = raw_rd16(ent + 2, be);
    uint32_t count = raw_rd32(ent + 4, be);
    if (count == 1 && type == 3)
        return (uint32_t)raw_rd16(ent + 8, be);
    return raw_rd32(ent + 8, be);
}

static void raw_scan_tiff_ifd(
    HANDLE h,
    uint64_t file_size,
    tjhandle tj,
    uint8_t *peek_buf,
    DWORD peek_cap,
    uint64_t tiff_base,
    int be,
    uint64_t ifd_rel_off,
    int depth,
    uint64_t *visited,
    int *nvisited,
    RawJpegCand *cands,
    int *ncands)
{
    int chain = 0;
    while (ifd_rel_off > 0 && chain < 8 && depth <= 4 && *nvisited < 32 && *ncands < RAW_MAX_CANDS) {
        uint64_t abs_off = tiff_base + ifd_rel_off;
        uint8_t cnt_b[2];
        uint16_t nent;
        uint8_t *dir_buf;
        DWORD dir_bytes;
        uint64_t jpg_off = 0, jpg_len = 0;
        uint64_t strip_off = 0, strip_len = 0;
        uint64_t exif_ifd = 0;
        uint64_t sub_ifds[8];
        int nsub = 0;
        uint64_t mk_off = 0, mk_len = 0;
        int i;

        if (abs_off + 2 > file_size)
            break;
        for (i = 0; i < *nvisited; i++) {
            if (visited[i] == abs_off)
                return;
        }
        visited[(*nvisited)++] = abs_off;

        if (raw_read_at(h, file_size, abs_off, cnt_b, 2) != 2)
            break;
        nent = raw_rd16(cnt_b, be);
        if (nent == 0 || nent > 256)
            break;

        dir_bytes = (DWORD)nent * 12u + 4u;
        dir_buf = (uint8_t *)malloc(dir_bytes);
        if (!dir_buf)
            break;
        if (raw_read_at(h, file_size, abs_off + 2, dir_buf, dir_bytes) < (DWORD)nent * 12u) {
            free(dir_buf);
            break;
        }

        for (i = 0; i < (int)nent; i++) {
            const uint8_t *e = dir_buf + (size_t)i * 12u;
            uint16_t tag = raw_rd16(e, be);
            uint16_t type = raw_rd16(e + 2, be);
            uint32_t count = raw_rd32(e + 4, be);
            uint32_t val = raw_ifd_val_u32(e, be);

            if (tag == 0x0201) {
                jpg_off = (uint64_t)val;
            } else if (tag == 0x0202) {
                jpg_len = (uint64_t)val;
            } else if (tag == 0x0111) {
                if (count == 1) {
                    strip_off = (uint64_t)val;
                } else if (count > 1 && (type == 3 || type == 4)) {
                    uint8_t tmp[4];
                    DWORD nb = (type == 3) ? 2 : 4;
                    if (raw_read_at(h, file_size, tiff_base + val, tmp, nb) == nb)
                        strip_off = (type == 3) ? raw_rd16(tmp, be) : raw_rd32(tmp, be);
                }
            } else if (tag == 0x0117) {
                if (count == 1) {
                    strip_len = (uint64_t)val;
                } else if (count > 1 && (type == 3 || type == 4)) {
                    uint8_t tmp[4];
                    DWORD nb = (type == 3) ? 2 : 4;
                    if (raw_read_at(h, file_size, tiff_base + val, tmp, nb) == nb)
                        strip_len = (type == 3) ? raw_rd16(tmp, be) : raw_rd32(tmp, be);
                }
            } else if (tag == 0x002E && count >= 512) {
                /* Panasonic RW2 embedded JPEG (JpgFromRaw) */
                raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, ncands,
                                  tiff_base + raw_rd32(e + 8, be), count);
            } else if (tag == 0x014A && count >= 1) {
                if (count == 1) {
                    if (nsub < 8) sub_ifds[nsub++] = val;
                } else {
                    int k, lim = (count > 8) ? 8 : (int)count;
                    uint8_t sbuf[32];
                    if (raw_read_at(h, file_size, tiff_base + raw_rd32(e + 8, be), sbuf, (DWORD)(lim * 4)) == (DWORD)(lim * 4)) {
                        for (k = 0; k < lim && nsub < 8; k++)
                            sub_ifds[nsub++] = raw_rd32(sbuf + k * 4, be);
                    }
                }
            } else if (tag == 0x8769 && count == 1) {
                exif_ifd = val;
            } else if (tag == 0x927C && count >= 18) {
                mk_off = tiff_base + raw_rd32(e + 8, be);
                mk_len = count;
            } else if (tag == 0x0011 && count == 1 && depth > 0) {
                /* Nikon MakerNote PreviewIFD */
                if (nsub < 8) sub_ifds[nsub++] = val;
            }
        }

        if (jpg_off > 0 && jpg_len >= 512) {
            raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, ncands,
                              tiff_base + jpg_off, jpg_len);
        }
        if (strip_off > 0 && strip_len >= 512) {
            raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, ncands,
                              tiff_base + strip_off, strip_len);
        }

        for (i = 0; i < nsub; i++) {
            raw_scan_tiff_ifd(h, file_size, tj, peek_buf, peek_cap, tiff_base, be,
                              sub_ifds[i], depth + 1, visited, nvisited, cands, ncands);
        }
        if (exif_ifd > 0) {
            raw_scan_tiff_ifd(h, file_size, tj, peek_buf, peek_cap, tiff_base, be,
                              exif_ifd, depth + 1, visited, nvisited, cands, ncands);
        }
        if (mk_off > 0 && mk_len >= 18 && depth < 3) {
            uint8_t mkh[18];
            if (raw_read_at(h, file_size, mk_off, mkh, 18) == 18 &&
                memcmp(mkh, "Nikon\0", 6) == 0 &&
                ((mkh[10] == 'I' && mkh[11] == 'I') || (mkh[10] == 'M' && mkh[11] == 'M'))) {
                int mbe = (mkh[10] == 'M');
                uint32_t mifd = raw_rd32(mkh + 14, mbe);
                raw_scan_tiff_ifd(h, file_size, tj, peek_buf, peek_cap, mk_off + 10, mbe,
                                  mifd, depth + 1, visited, nvisited, cands, ncands);
            }
        }

        ifd_rel_off = raw_rd32(dir_buf + (size_t)nent * 12u, be);
        free(dir_buf);
        chain++;
    }
}

static void raw_scan_cr3_moov(
    HANDLE h,
    uint64_t file_size,
    tjhandle tj,
    uint8_t *peek_buf,
    DWORD peek_cap,
    const uint8_t *buf,
    size_t len,
    uint64_t buf_file_off,
    int depth,
    uint64_t *trak_off,
    uint64_t *trak_sz,
    RawJpegCand *cands,
    int *ncands)
{
    size_t pos = 0;
    if (depth > 8) return;

    while (pos + 8 <= len && *ncands < RAW_MAX_CANDS) {
        uint64_t bsz = raw_rd32(buf + pos, 1);
        const uint8_t *typ = buf + pos + 4;
        size_t hdr = 8;
        if (bsz == 1) {
            if (pos + 16 > len) break;
            bsz = raw_rd64be(buf + pos + 8);
            hdr = 16;
        } else if (bsz == 0) {
            bsz = len - pos;
        }
        if (bsz < hdr || pos + bsz > len) break;

        if (memcmp(typ, "PRVW", 4) == 0 || memcmp(typ, "THMB", 4) == 0) {
            size_t k, lim = (bsz > 48) ? 48 : (size_t)bsz;
            for (k = hdr; k + 3 < lim; k++) {
                if (buf[pos + k] == 0xFF && buf[pos + k + 1] == 0xD8 && buf[pos + k + 2] == 0xFF) {
                    raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, ncands,
                                      buf_file_off + pos + k, bsz - k);
                    break;
                }
            }
        } else if (memcmp(typ, "uuid", 4) == 0 && bsz > hdr + 16) {
            raw_scan_cr3_moov(h, file_size, tj, peek_buf, peek_cap,
                              buf + pos + hdr + 16, (size_t)(bsz - hdr - 16),
                              buf_file_off + pos + hdr + 16, depth + 1,
                              trak_off, trak_sz, cands, ncands);
        } else if (memcmp(typ, "trak", 4) == 0) {
            uint64_t toff = 0, tsz = 0;
            raw_scan_cr3_moov(h, file_size, tj, peek_buf, peek_cap,
                              buf + pos + hdr, (size_t)(bsz - hdr),
                              buf_file_off + pos + hdr, depth + 1,
                              &toff, &tsz, cands, ncands);
            if (toff > 0 && tsz >= 512) {
                raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, ncands, toff, tsz);
            }
        } else if (memcmp(typ, "mdia", 4) == 0 || memcmp(typ, "minf", 4) == 0 || memcmp(typ, "stbl", 4) == 0) {
            raw_scan_cr3_moov(h, file_size, tj, peek_buf, peek_cap,
                              buf + pos + hdr, (size_t)(bsz - hdr),
                              buf_file_off + pos + hdr, depth + 1,
                              trak_off, trak_sz, cands, ncands);
        } else if (memcmp(typ, "stsz", 4) == 0 && trak_sz && bsz >= hdr + 12) {
            uint32_t ssz = raw_rd32(buf + pos + hdr + 4, 1);
            uint32_t scnt = raw_rd32(buf + pos + hdr + 8, 1);
            if (ssz > 0) *trak_sz = ssz;
            else if (scnt >= 1 && bsz >= hdr + 16) *trak_sz = raw_rd32(buf + pos + hdr + 12, 1);
        } else if (memcmp(typ, "stco", 4) == 0 && trak_off && bsz >= hdr + 12) {
            uint32_t cnt = raw_rd32(buf + pos + hdr + 4, 1);
            if (cnt >= 1) *trak_off = raw_rd32(buf + pos + hdr + 8, 1);
        } else if (memcmp(typ, "co64", 4) == 0 && trak_off && bsz >= hdr + 16) {
            uint32_t cnt = raw_rd32(buf + pos + hdr + 4, 1);
            if (cnt >= 1) *trak_off = raw_rd64be(buf + pos + hdr + 8);
        }
        pos += (size_t)bsz;
    }
}

static int load_raw_embedded_jpeg_mem(
    const uint8_t *buf,
    size_t sz,
    int max_dim,
    LoadedImage *out)
{
    tjhandle tj = tjInitDecompress();
    const uint8_t *p = buf;
    const uint8_t *end = (sz > 16) ? (buf + sz - 16) : buf;
    size_t best_pos = 0;
    uint64_t best_area = 0;

    if (!tj)
        return 0;

    while (p < end) {
        const uint8_t *hit = (const uint8_t *)memchr(p, 0xFF, (size_t)(end - p));
        if (!hit)
            break;
        if (hit[1] == 0xD8 && hit[2] == 0xFF) {
            uint8_t m = hit[3];
            if ((m >= 0xE0 && m <= 0xEF) || m == 0xDB || m == 0xC0 || m == 0xC4) {
                int w = 0, h = 0, subsamp = 0, cs = 0;
                size_t off = (size_t)(hit - buf);
                if (tjDecompressHeader3(tj, hit, (unsigned long)(sz - off),
                                        &w, &h, &subsamp, &cs) == 0) {
                    uint64_t area = (uint64_t)w * (uint64_t)h;
                    if (w >= 64 && h >= 64 && area > best_area) {
                        best_area = area;
                        best_pos = off;
                    }
                }
            }
        }
        p = hit + 1;
    }
    tjDestroy(tj);

    if (best_area == 0)
        return 0;
    return decode_jpeg_mem(buf + best_pos, sz - best_pos, max_dim, L"RAW(Preview)", out);
}

/* Fast zero-full-file-read RAW preview extractor:
   Parses TIFF/EXIF IFDs (CR2/NEF/ARW/DNG/ORF/RW2/PEF/SRW), Fujifilm RAF, and Canon CR3
   boxes to seek directly to the embedded JPEG without reading tens of MB of Bayer data. */
static int load_raw_fast_file(const wchar_t *path, int max_dim, LoadedImage *out)
{
    HANDLE h;
    LARGE_INTEGER fsz_li;
    uint64_t file_size;
    uint8_t hdr[128];
    DWORD rd;
    tjhandle tj;
    uint8_t *peek_buf;
    const DWORD peek_cap = 65536u;
    RawJpegCand cands[RAW_MAX_CANDS];
    int ncands = 0;
    int is_thumb = (max_dim > 0 && max_dim <= 768);
    int ok = 0;

    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    if (!GetFileSizeEx(h, &fsz_li) || fsz_li.QuadPart < 64) {
        CloseHandle(h);
        return 0;
    }
    file_size = (uint64_t)fsz_li.QuadPart;

    rd = raw_read_at(h, file_size, 0, hdr, sizeof(hdr));
    if (rd < 16) {
        CloseHandle(h);
        return 0;
    }

    tj = tjInitDecompress();
    peek_buf = (uint8_t *)malloc(peek_cap);
    if (!tj || !peek_buf) {
        if (tj) tjDestroy(tj);
        free(peek_buf);
        CloseHandle(h);
        return 0;
    }

    if (rd >= 92 && memcmp(hdr, "FUJIFILMCCD-RAW ", 16) == 0) {
        /* Fujifilm RAF: big-endian JPEG offset at 0x54, length at 0x58 */
        uint32_t joff = raw_rd32(hdr + 0x54, 1);
        uint32_t jlen = raw_rd32(hdr + 0x58, 1);
        if (joff > 0 && jlen >= 512)
            raw_add_candidate(h, file_size, tj, peek_buf, peek_cap, cands, &ncands, joff, jlen);
    } else if (rd >= 12 && memcmp(hdr + 4, "ftyp", 4) == 0) {
        /* Canon CR3 (ISO Base Media File Format): walk top-level boxes, skip mdat */
        uint64_t pos = 0;
        int steps = 0;
        while (pos + 8 <= file_size && steps < 64 && ncands < RAW_MAX_CANDS) {
            uint8_t bh[16];
            uint64_t bsz;
            uint64_t bhdr = 8;
            if (raw_read_at(h, file_size, pos, bh, 16) < 8)
                break;
            bsz = raw_rd32(bh, 1);
            if (bsz == 1) {
                bsz = raw_rd64be(bh + 8);
                bhdr = 16;
            } else if (bsz == 0) {
                bsz = file_size - pos;
            }
            if (bsz < bhdr || pos + bsz > file_size)
                break;
            if (memcmp(bh + 4, "moov", 4) == 0 && bsz <= (8u << 20)) {
                size_t mlen = (size_t)(bsz - bhdr);
                uint8_t *mbuf = (uint8_t *)malloc(mlen);
                if (mbuf) {
                    if (raw_read_at(h, file_size, pos + bhdr, mbuf, (DWORD)mlen) == (DWORD)mlen) {
                        raw_scan_cr3_moov(h, file_size, tj, peek_buf, peek_cap,
                                          mbuf, mlen, pos + bhdr, 0, NULL, NULL, cands, &ncands);
                    }
                    free(mbuf);
                }
            } else if (memcmp(bh + 4, "uuid", 4) == 0 && bsz <= (4u << 20) && bsz > bhdr + 16) {
                size_t ulen = (size_t)(bsz - bhdr - 16);
                uint8_t *ubuf = (uint8_t *)malloc(ulen);
                if (ubuf) {
                    if (raw_read_at(h, file_size, pos + bhdr + 16, ubuf, (DWORD)ulen) == (DWORD)ulen) {
                        raw_scan_cr3_moov(h, file_size, tj, peek_buf, peek_cap,
                                          ubuf, ulen, pos + bhdr + 16, 0, NULL, NULL, cands, &ncands);
                    }
                    free(ubuf);
                }
            }
            pos += bsz;
            steps++;
        }
    } else if ((hdr[0] == 'I' && hdr[1] == 'I') || (hdr[0] == 'M' && hdr[1] == 'M')) {
        /* Standard TIFF / EXIF / Olympus ORF (0x4F52) / Panasonic RW2 (0x0055) */
        int be = (hdr[0] == 'M');
        uint16_t magic = raw_rd16(hdr + 2, be);
        if (magic == 42 || magic == 0x4F52 || magic == 0x5352 || magic == 0x0055) {
            uint64_t visited[32];
            int nvisited = 0;
            uint32_t ifd0 = raw_rd32(hdr + 4, be);
            raw_scan_tiff_ifd(h, file_size, tj, peek_buf, peek_cap, 0, be,
                              ifd0, 0, visited, &nvisited, cands, &ncands);
        }
    }

    tjDestroy(tj);
    free(peek_buf);

    if (ncands > 0) {
        int best = -1, i;
        if (is_thumb) {
            /* Pick smallest embedded JPEG that still meets max_dim (avoids reading multi-MB full preview for gallery) */
            uint64_t best_fit_area = UINT64_MAX;
            uint64_t best_any_area = 0;
            int best_fit = -1, best_any = -1;
            for (i = 0; i < ncands; i++) {
                uint64_t area = (uint64_t)cands[i].w * (uint64_t)cands[i].h;
                int long_side = (cands[i].w > cands[i].h) ? cands[i].w : cands[i].h;
                if (long_side >= max_dim && area < best_fit_area) {
                    best_fit_area = area;
                    best_fit = i;
                }
                if (area > best_any_area) {
                    best_any_area = area;
                    best_any = i;
                }
            }
            best = (best_fit >= 0) ? best_fit : best_any;
        } else {
            uint64_t best_area = 0;
            for (i = 0; i < ncands; i++) {
                uint64_t area = (uint64_t)cands[i].w * (uint64_t)cands[i].h;
                if (area > best_area) {
                    best_area = area;
                    best = i;
                }
            }
        }

        if (best >= 0 && cands[best].length <= (32u << 20)) {
            DWORD jlen = (DWORD)cands[best].length;
            uint8_t *jbuf = (uint8_t *)malloc(jlen);
            if (jbuf) {
                DWORD got = raw_read_at(h, file_size, cands[best].offset, jbuf, jlen);
                if (got >= 512) {
                    ok = decode_jpeg_mem(jbuf, got, max_dim, L"RAW(Preview)", out);
                }
                free(jbuf);
            }
        }
    }

    if (!ok) {
        /* Prefix fallback: scan only the first 4MB before giving up on fast path */
        DWORD pre_len = (file_size < (4u << 20)) ? (DWORD)file_size : (4u << 20);
        uint8_t *pre_buf = (uint8_t *)malloc(pre_len);
        if (pre_buf) {
            DWORD got = raw_read_at(h, file_size, 0, pre_buf, pre_len);
            if (got >= 512)
                ok = load_raw_embedded_jpeg_mem(pre_buf, got, max_dim, out);
            free(pre_buf);
        }
    }

    CloseHandle(h);
    return ok;
}

static int load_via_raw(const wchar_t *path, int max_dim, LoadedImage *out)
{
    uint8_t *buf = NULL;
    size_t sz = 0;
    int develop = img_loader_get_raw_develop();
    int is_thumb = (max_dim > 0 && max_dim <= 768);
    int ok = 0;

    if (!is_raw_ext_w(path))
        return 0;

    /* Fast path: seek directly to embedded JPEG preview without reading full RAW file */
    if (!develop || is_thumb) {
        if (load_raw_fast_file(path, max_dim, out))
            return 1;
    }

    if (ensure_libraw()) {
        void *lr = g_libraw.init(0);
        if (lr) {
            int opened = 0;
            if (g_libraw.open_wfile) {
                opened = (g_libraw.open_wfile(lr, path) == 0);
            } else if (read_file_bytes(path, 128u << 20, &buf, &sz)) {
                opened = (g_libraw.open_buffer(lr, buf, sz) == 0);
            }
            if (opened) {
                if ((!develop || is_thumb) && g_libraw.unpack_thumb && g_libraw.make_mem_thumb) {
                    if (g_libraw.unpack_thumb(lr) == 0) {
                        int errc = 0;
                        LibRawProcessedImage *pimg = g_libraw.make_mem_thumb(lr, &errc);
                        if (pimg) {
                            if (pimg->type == LR_IMAGE_JPEG)
                                ok = decode_jpeg_mem(pimg->data, pimg->data_size, max_dim, L"LibRaw(Thumb)", out);
                            else if (pimg->type == LR_IMAGE_BITMAP)
                                ok = convert_libraw_bitmap(pimg, max_dim, L"LibRaw(Thumb)", out);
                            g_libraw.clear_mem(pimg);
                        }
                    }
                }
                if (!ok) {
                    /* Full demosaic: when RAW Develop mode is ON, or as automatic fallback when no embedded preview exists */
                    if (g_libraw.set_output_bps)   g_libraw.set_output_bps(lr, 8);
                    if (g_libraw.set_output_color) g_libraw.set_output_color(lr, 1);
                    if (g_libraw.unpack(lr) == 0 && g_libraw.dcraw_process(lr) == 0) {
                        int errc = 0;
                        LibRawProcessedImage *pimg = g_libraw.make_mem_image(lr, &errc);
                        if (pimg) {
                            if (pimg->type == LR_IMAGE_BITMAP)
                                ok = convert_libraw_bitmap(pimg, max_dim, L"LibRaw(RAW)", out);
                            g_libraw.clear_mem(pimg);
                        }
                    }
                }
            }
            g_libraw.close(lr);
        }
    }

    if (!ok) {
        if (!buf)
            read_file_bytes(path, 128u << 20, &buf, &sz);
        if (buf && sz > 0)
            ok = load_raw_embedded_jpeg_mem(buf, sz, max_dim, out);
    }

    free(buf);
    return ok;
}

static int decode_mem_with_order(const uint8_t *buf, size_t sz, const wchar_t *hint_name, int max_dim, LoadedImage *out)
{
    int ord = g_decoder_order;
    switch (ord) {
    case DECODER_ORDER_WIC_SUSIE:
        if (decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out)) return 1;
        if (decode_susie_mem(buf, sz, hint_name, max_dim, out)) return 1;
        return 0;
    case DECODER_ORDER_SUSIE_FIRST:
        if (decode_susie_mem(buf, sz, hint_name, max_dim, out)) return 1;
        if (decode_jpeg_mem(buf, sz, max_dim, L"Archive/turbojpeg", out)) return 1;
        if (decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out)) return 1;
        return 0;
    case DECODER_ORDER_SUSIE_WIC:
        if (decode_susie_mem(buf, sz, hint_name, max_dim, out)) return 1;
        if (decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out)) return 1;
        return 0;
    case DECODER_ORDER_WIC_ONLY:
        return decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out);
    case DECODER_ORDER_SUSIE_ONLY:
        return decode_susie_mem(buf, sz, hint_name, max_dim, out);
    case DECODER_ORDER_JPEG_SUSIE_WIC:
        if (decode_jpeg_mem(buf, sz, max_dim, L"Archive/turbojpeg", out)) return 1;
        if (decode_susie_mem(buf, sz, hint_name, max_dim, out)) return 1;
        if (decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out)) return 1;
        return 0;
    case DECODER_ORDER_DEFAULT:
    default:
        if (decode_jpeg_mem(buf, sz, max_dim, L"Archive/turbojpeg", out)) return 1;
        if (decode_wic_mem(buf, sz, max_dim, L"Archive/WIC", out)) return 1;
        if (decode_susie_mem(buf, sz, hint_name, max_dim, out)) return 1;
        return 0;
    }
}

static int load_via_pdf_cover(const wchar_t *path, int max_dim, LoadedImage *out)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    PdfArchive *pdf;
    uint8_t *buf = NULL;
    size_t sz = 0;
    int res = 0;

    if (!dot || _wcsicmp(dot, L".pdf") != 0)
        return 0;

    pdf = pdf_reader_open(path);
    if (!pdf)
        return 0;

    if (pdf_reader_count(pdf) > 0 &&
        pdf_reader_extract(pdf, 0, 64ULL * 1024ULL * 1024ULL, &buf, &sz) && buf) {
        const wchar_t *hint = pdf_reader_entry_name(pdf, 0);
        res = decode_mem_with_order(buf, sz, hint, max_dim, out);
        free(buf);
    }
    pdf_reader_close(pdf);
    return res;
}

int img_loader_load(const wchar_t *path, int max_dim, LoadedImage *out)
{
    int ord = g_decoder_order;
    memset(out, 0, sizeof(*out));
    if (!path || !path[0])
        return 0;

    /* Virtual ZIP/PDF entry path: "zip://<gen>/<index>" (or legacy "zip://<index>") */
    if (wcsncmp(path, L"zip://", 6) == 0) {
        const wchar_t *p = path + 6;
        const wchar_t *sl = wcschr(p, L'/');
        unsigned int req_gen = sl ? (unsigned int)_wtoi(p) : 0u;
        size_t idx = sl ? (size_t)_wtoi(sl + 1) : (size_t)_wtoi(p);
        ZipArchive *z = NULL;
        uint8_t *buf = NULL;
        size_t sz = 0;
        wchar_t hint_name[MAX_PATH] = L"";
        int ok = 0;
        if (g_susie_cs_init) EnterCriticalSection(&g_susie_cs);
        z = g_active_zip;
        if (z && (!sl || req_gen == g_active_zip_gen)) {
            const ZipEntry *e = zip_reader_get(z, idx);
            if (e && e->path) {
                wcsncpy(hint_name, e->path, MAX_PATH - 1);
                hint_name[MAX_PATH - 1] = L'\0';
            }
            ok = zip_reader_extract(z, idx, 64ULL * 1024ULL * 1024ULL, &buf, &sz);
        }
        if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
        if (ok && buf) {
            int res = decode_mem_with_order(buf, sz, hint_name[0] ? hint_name : NULL, max_dim, out);
            free(buf);
            return res;
        }
        free(buf);
        return 0;
    }

    /* RAW fast preview / optional libraw.dll full demosaic */
    if (load_via_raw(path, max_dim, out))
        return 1;

    switch (ord) {
    case DECODER_ORDER_WIC_SUSIE:
        if (load_via_wic(path, max_dim, out)) return 1;
        if (load_via_susie(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_SUSIE_FIRST:
        if (load_via_susie(path, max_dim, out)) return 1;
        if (load_via_libjpeg_turbo(path, max_dim, out)) return 1;
        if (load_via_wic(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_SUSIE_WIC:
        if (load_via_susie(path, max_dim, out)) return 1;
        if (load_via_wic(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_WIC_ONLY:
        if (load_via_wic(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_SUSIE_ONLY:
        if (load_via_susie(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_JPEG_SUSIE_WIC:
        if (load_via_libjpeg_turbo(path, max_dim, out)) return 1;
        if (load_via_susie(path, max_dim, out)) return 1;
        if (load_via_wic(path, max_dim, out)) return 1;
        break;
    case DECODER_ORDER_DEFAULT:
    default:
        if (load_via_libjpeg_turbo(path, max_dim, out)) return 1;
        if (load_via_wic(path, max_dim, out)) return 1;
        if (load_via_susie(path, max_dim, out)) return 1;
        break;
    }

    if (load_via_pdf_cover(path, max_dim, out))
        return 1;
    return 0;
}

/* -------------------------------------------------------------------------
 * Animated GIF / multi-frame WebP decoding via WIC
 * ------------------------------------------------------------------------- */

void img_loader_free_anim(AnimImage *anim)
{
    int i;
    if (!anim) return;
    if (anim->frames) {
        for (i = 0; i < anim->frame_count; i++)
            free(anim->frames[i].bgr);
        free(anim->frames);
    }
    memset(anim, 0, sizeof(*anim));
}

static int is_anim_candidate_ext(const wchar_t *name)
{
    const wchar_t *dot;
    if (!name) return 0;
    dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    return (_wcsicmp(dot, L".gif") == 0 || _wcsicmp(dot, L".webp") == 0) ? 1 : 0;
}

static int wic_query_meta_uint(IWICMetadataQueryReader *qr, const wchar_t *key, unsigned int *out_val)
{
    PROPVARIANT pv;
    int ok = 0;
    if (!qr || !key || !out_val) return 0;
    PropVariantInit(&pv);
    if (SUCCEEDED(qr->lpVtbl->GetMetadataByName(qr, key, &pv))) {
        switch (pv.vt) {
        case VT_UI1: *out_val = pv.bVal; ok = 1; break;
        case VT_UI2: *out_val = pv.uiVal; ok = 1; break;
        case VT_UI4: *out_val = pv.ulVal; ok = 1; break;
        case VT_I2:  if (pv.iVal >= 0) { *out_val = (unsigned int)pv.iVal; ok = 1; } break;
        case VT_I4:  if (pv.lVal >= 0) { *out_val = (unsigned int)pv.lVal; ok = 1; } break;
        default: break;
        }
    }
    PropVariantClear(&pv);
    return ok;
}

static int wic_decode_anim_from_decoder(IWICImagingFactory *factory, IWICBitmapDecoder *decoder,
                                        int max_dim, AnimImage *out)
{
    UINT fc = 0, fi;
    UINT cw = 0, ch = 0;
    int ow, oh, stride;
    uint8_t *canvas = NULL;
    uint8_t *prev_canvas = NULL;
    IWICMetadataQueryReader *cqr = NULL;
    int ok = 0;

    if (!factory || !decoder || !out) return 0;
    memset(out, 0, sizeof(*out));

    if (FAILED(decoder->lpVtbl->GetFrameCount(decoder, &fc)) || fc < 2)
        return 0;
    if (fc > 600) fc = 600;

    if (SUCCEEDED(decoder->lpVtbl->GetMetadataQueryReader(decoder, &cqr)) && cqr) {
        unsigned int lw = 0, lh = 0;
        if (wic_query_meta_uint(cqr, L"/logscrdesc/Width", &lw) &&
            wic_query_meta_uint(cqr, L"/logscrdesc/Height", &lh) &&
            lw > 0 && lh > 0 && lw <= 8192 && lh <= 8192) {
            cw = lw;
            ch = lh;
        }
        cqr->lpVtbl->Release(cqr);
        cqr = NULL;
    }

    if (cw == 0 || ch == 0) {
        IWICBitmapFrameDecode *f0 = NULL;
        if (SUCCEEDED(decoder->lpVtbl->GetFrame(decoder, 0, &f0)) && f0) {
            f0->lpVtbl->GetSize(f0, &cw, &ch);
            f0->lpVtbl->Release(f0);
        }
    }
    if (cw == 0 || ch == 0 || cw > 8192 || ch > 8192)
        return 0;

    /* Cap output dimensions so multi-frame RAM stays bounded */
    ow = (int)cw;
    oh = (int)ch;
    {
        int cap_dim = (max_dim > 0 && max_dim < 1920) ? max_dim : 1920;
        if (fc > 120 && cap_dim > 1280) cap_dim = 1280;
        if (ow > cap_dim || oh > cap_dim) {
            if (ow >= oh) {
                oh = (int)((double)oh * (double)cap_dim / (double)ow + 0.5);
                ow = cap_dim;
            } else {
                ow = (int)((double)ow * (double)cap_dim / (double)oh + 0.5);
                oh = cap_dim;
            }
            if (ow < 1) ow = 1;
            if (oh < 1) oh = 1;
        }
    }

    stride = (ow * 3 + 3) & ~3;
    canvas = (uint8_t *)malloc((size_t)cw * (size_t)ch * 4u);
    prev_canvas = (uint8_t *)malloc((size_t)cw * (size_t)ch * 4u);
    out->frames = (AnimFrame *)calloc(fc, sizeof(AnimFrame));
    if (!canvas || !prev_canvas || !out->frames)
        goto done;

    /* Clear canvas to neutral dark background */
    {
        size_t i, n = (size_t)cw * (size_t)ch;
        for (i = 0; i < n; i++) {
            canvas[i * 4 + 0] = 22;
            canvas[i * 4 + 1] = 18;
            canvas[i * 4 + 2] = 18;
            canvas[i * 4 + 3] = 255;
        }
    }

    out->w = ow;
    out->h = oh;
    out->stride = stride;
    out->frame_count = 0;

    for (fi = 0; fi < fc; fi++) {
        IWICBitmapFrameDecode *frame = NULL;
        IWICFormatConverter *conv = NULL;
        IWICMetadataQueryReader *fqr = NULL;
        UINT fw = 0, fh = 0;
        unsigned int fx = 0, fy = 0, delay_cs = 0, disposal = 0;
        int delay_ms = 100;
        uint8_t *fbuf = NULL;
        uint8_t *dst_bgr = NULL;

        if (FAILED(decoder->lpVtbl->GetFrame(decoder, fi, &frame)) || !frame)
            break;
        if (FAILED(frame->lpVtbl->GetSize(frame, &fw, &fh)) || fw == 0 || fh == 0) {
            frame->lpVtbl->Release(frame);
            break;
        }

        if (SUCCEEDED(frame->lpVtbl->GetMetadataQueryReader(frame, &fqr)) && fqr) {
            wic_query_meta_uint(fqr, L"/imgdesc/Left", &fx);
            wic_query_meta_uint(fqr, L"/imgdesc/Top", &fy);
            if (wic_query_meta_uint(fqr, L"/grctlext/Delay", &delay_cs) && delay_cs > 0)
                delay_ms = (int)(delay_cs * 10u);
            wic_query_meta_uint(fqr, L"/grctlext/Disposal", &disposal);
            fqr->lpVtbl->Release(fqr);
            fqr = NULL;
        }
        if (delay_ms < 20) delay_ms = 20;

        if (disposal == 3)
            memcpy(prev_canvas, canvas, (size_t)cw * (size_t)ch * 4u);

        if (SUCCEEDED(factory->lpVtbl->CreateFormatConverter(factory, &conv)) && conv) {
            if (SUCCEEDED(conv->lpVtbl->Initialize(conv, (IWICBitmapSource *)frame,
                    &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
                    NULL, 0.0, WICBitmapPaletteTypeCustom))) {
                fbuf = (uint8_t *)malloc((size_t)fw * (size_t)fh * 4u);
                if (fbuf && SUCCEEDED(conv->lpVtbl->CopyPixels(conv, NULL, fw * 4u, fw * fh * 4u, fbuf))) {
                    UINT y, x;
                    for (y = 0; y < fh; y++) {
                        UINT dy = fy + y;
                        const uint8_t *sr;
                        uint8_t *dr;
                        if (dy >= ch) break;
                        sr = fbuf + (size_t)y * (size_t)fw * 4u;
                        dr = canvas + (size_t)dy * (size_t)cw * 4u;
                        for (x = 0; x < fw; x++) {
                            UINT dx = fx + x;
                            uint8_t a;
                            if (dx >= cw) break;
                            a = sr[x * 4 + 3];
                            if (a == 255) {
                                dr[dx * 4 + 0] = sr[x * 4 + 0];
                                dr[dx * 4 + 1] = sr[x * 4 + 1];
                                dr[dx * 4 + 2] = sr[x * 4 + 2];
                                dr[dx * 4 + 3] = 255;
                            } else if (a > 0) {
                                uint32_t ia = 255u - a;
                                dr[dx * 4 + 0] = (uint8_t)((sr[x * 4 + 0] * a + dr[dx * 4 + 0] * ia) / 255u);
                                dr[dx * 4 + 1] = (uint8_t)((sr[x * 4 + 1] * a + dr[dx * 4 + 1] * ia) / 255u);
                                dr[dx * 4 + 2] = (uint8_t)((sr[x * 4 + 2] * a + dr[dx * 4 + 2] * ia) / 255u);
                                dr[dx * 4 + 3] = 255;
                            }
                        }
                    }
                }
                free(fbuf);
            }
            conv->lpVtbl->Release(conv);
        }
        frame->lpVtbl->Release(frame);

        dst_bgr = (uint8_t *)malloc((size_t)stride * (size_t)oh);
        if (!dst_bgr) break;

        if (ow == (int)cw && oh == (int)ch) {
            int y, x;
            for (y = 0; y < oh; y++) {
                const uint8_t *sr = canvas + (size_t)y * (size_t)cw * 4u;
                uint8_t *dr = dst_bgr + (size_t)y * (size_t)stride;
                for (x = 0; x < ow; x++) {
                    dr[x * 3 + 0] = sr[x * 4 + 0];
                    dr[x * 3 + 1] = sr[x * 4 + 1];
                    dr[x * 3 + 2] = sr[x * 4 + 2];
                }
            }
        } else {
            int y, x;
            for (y = 0; y < oh; y++) {
                UINT sy = (UINT)((uint64_t)y * ch / (uint64_t)oh);
                const uint8_t *sr = canvas + (size_t)sy * (size_t)cw * 4u;
                uint8_t *dr = dst_bgr + (size_t)y * (size_t)stride;
                for (x = 0; x < ow; x++) {
                    UINT sx = (UINT)((uint64_t)x * cw / (uint64_t)ow);
                    dr[x * 3 + 0] = sr[sx * 4 + 0];
                    dr[x * 3 + 1] = sr[sx * 4 + 1];
                    dr[x * 3 + 2] = sr[sx * 4 + 2];
                }
            }
        }

        out->frames[out->frame_count].bgr = dst_bgr;
        out->frames[out->frame_count].delay_ms = delay_ms;
        out->frame_count++;

        if (disposal == 2) {
            UINT y, x;
            for (y = 0; y < fh; y++) {
                UINT dy = fy + y;
                uint8_t *dr;
                if (dy >= ch) break;
                dr = canvas + (size_t)dy * (size_t)cw * 4u;
                for (x = 0; x < fw; x++) {
                    UINT dx = fx + x;
                    if (dx >= cw) break;
                    dr[dx * 4 + 0] = 22;
                    dr[dx * 4 + 1] = 18;
                    dr[dx * 4 + 2] = 18;
                    dr[dx * 4 + 3] = 255;
                }
            }
        } else if (disposal == 3) {
            memcpy(canvas, prev_canvas, (size_t)cw * (size_t)ch * 4u);
        }
    }

    if (out->frame_count >= 2)
        ok = 1;

done:
    free(canvas);
    free(prev_canvas);
    if (!ok)
        img_loader_free_anim(out);
    return ok;
}

int img_loader_load_anim(const wchar_t *path, int max_dim, AnimImage *out)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICStream *stream = NULL;
    uint8_t *zbuf = NULL;
    int ok = 0;

    if (!path || !path[0] || !out) return 0;
    memset(out, 0, sizeof(*out));

    if (wcsncmp(path, L"zip://", 6) == 0) {
        const wchar_t *p = path + 6;
        const wchar_t *sl = wcschr(p, L'/');
        unsigned int req_gen = sl ? (unsigned int)_wtoi(p) : 0u;
        size_t idx = sl ? (size_t)_wtoi(sl + 1) : (size_t)_wtoi(p);
        size_t sz = 0;
        wchar_t hint[MAX_PATH] = L"";
        int extracted = 0;
        if (g_susie_cs_init) EnterCriticalSection(&g_susie_cs);
        if (g_active_zip && (!sl || req_gen == g_active_zip_gen)) {
            const ZipEntry *e = zip_reader_get(g_active_zip, idx);
            if (e && e->path) {
                wcsncpy(hint, e->path, MAX_PATH - 1);
                hint[MAX_PATH - 1] = L'\0';
            }
            if (is_anim_candidate_ext(hint)) {
                extracted = zip_reader_extract(g_active_zip, idx, 64ULL * 1024ULL * 1024ULL, &zbuf, &sz);
            }
        }
        if (g_susie_cs_init) LeaveCriticalSection(&g_susie_cs);
        if (!extracted || !zbuf || sz == 0) {
            free(zbuf);
            return 0;
        }
        if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                       &IID_IWICImagingFactory, (void **)&factory)) && factory) {
            if (SUCCEEDED(factory->lpVtbl->CreateStream(factory, &stream)) && stream &&
                SUCCEEDED(stream->lpVtbl->InitializeFromMemory(stream, (BYTE *)zbuf, (DWORD)sz)) &&
                SUCCEEDED(factory->lpVtbl->CreateDecoderFromStream(
                    factory, (IStream *)stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder)) && decoder) {
                ok = wic_decode_anim_from_decoder(factory, decoder, max_dim, out);
                decoder->lpVtbl->Release(decoder);
            }
            if (stream) stream->lpVtbl->Release(stream);
            factory->lpVtbl->Release(factory);
        }
        free(zbuf);
        return ok;
    }

    if (!is_anim_candidate_ext(path))
        return 0;

    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                   &IID_IWICImagingFactory, (void **)&factory)) && factory) {
        if (SUCCEEDED(factory->lpVtbl->CreateDecoderFromFilename(
                factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) && decoder) {
            ok = wic_decode_anim_from_decoder(factory, decoder, max_dim, out);
            decoder->lpVtbl->Release(decoder);
        }
        factory->lpVtbl->Release(factory);
    }
    return ok;
}
