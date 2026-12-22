#include "img_loader.h"
#include "img_cache.h"
#include "pic_thunder.h"
#include "fx_info.h"
#include <commdlg.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <stdio.h>
#include <math.h>

#define TIMER_ID_ANIM 1
#define MAX_IMAGE_DIM 2048

/* Sort modes (Explorer-independent) */
enum {
    SORT_NAME   = 0,
    SORT_DATE   = 1,
    SORT_SIZE   = 2,
    SORT_RANDOM = 3
};

/* Context menu IDs */
enum {
    IDM_SORT_NAME   = 2001,
    IDM_SORT_DATE   = 2002,
    IDM_SORT_SIZE   = 2003,
    IDM_SORT_RANDOM = 2004,
    IDM_SORT_DESC   = 2005,
    IDM_THUNDER_ON  = 2010,
    IDM_THUNDER_ONE = 2016,
    IDM_COLORS_16   = 2011,
    IDM_COLORS_32   = 2012,
    IDM_COLORS_64   = 2013,
    IDM_COLORS_BW2  = 2014,
    IDM_COLORS_GR4  = 2015,
    IDM_BACKDROP    = 2020,
    IDM_WINDOWED    = 2021,
    IDM_FILMSTRIP   = 2022,
    IDM_INFO_OVL    = 2023,
    IDM_PSEUDO4     = 2024,
    IDM_ROT_LEFT    = 2030,
    IDM_ROT_RIGHT   = 2031,
    IDM_FIT_ZOOM    = 2032,
    IDM_OPEN        = 2040,
    IDM_EXIT        = 2041
};

/* HUD toolbar button indices */
enum {
    HUD_PREV = 0,
    HUD_NEXT,
    HUD_ZOOM_OUT,
    HUD_ZOOM,
    HUD_ZOOM_IN,
    HUD_ROT_L,
    HUD_ROT_R,
    HUD_THUNDER,
    HUD_SORT,
    HUD_BACKDROP,
    HUD_CLOSE,
    HUD_COUNT
};

typedef struct DirEntry {
    wchar_t  *path;
    wchar_t  *name;
    uint64_t  size;
    uint64_t  mtime;
    uint32_t  rand_key;
} DirEntry;

#define MAX_STRIP_ITEMS 101

typedef struct AppState {
    HWND        hwnd;
    LoadedImage loaded;
    PicThunder  thunder;
    int         has_image;
    int         thunder_active;   /* 1 if currently animating / using thunder buffer */
    wchar_t     cur_path[MAX_PATH * 2];

    /* Persistent settings (picthunder.ini) */
    int         sort_mode;        /* SORT_* */
    int         sort_desc;        /* 0=asc, 1=desc */
    int         thunder_enabled;  /* 0=instant (ACDSee/FlyPhotos), 1=PIC lightning */
    int         num_colors;       /* 16, 32, 64 */
    int         speed_level;      /* 1..5 */
    int         backdrop_mode;    /* 1=pseudo-translucent desktop capture, 0=solid dark */
    int         windowed_mode;    /* 0=borderless overlay (Picasa style), 1=normal window */
    int         filmstrip_enabled;/* 1=show Picasa filmstrip above bottom bar */
    int         info_overlay;     /* 1=show top-left info card (I) */
    int         pseudo4_enabled;  /* 1=MangaMeeya-style pseudo 4-color curve filter (G) */
    wchar_t     curve_file[MAX_PATH];

    /* Active effect buffer & metadata */
    CurveLut    curve_lut;
    uint8_t    *fx_bgr;
    ExifSummary cur_exif;
    uint64_t    cur_file_size;
    FILETIME    cur_file_mtime;

    /* View transform */
    int         fit_mode;         /* 1=fit to screen, 0=custom zoom */
    double      zoom;             /* 1.0 = 100% */
    double      pan_x;            /* offset from center in screen px */
    double      pan_y;
    RECT        last_img_rect;    /* drawn image rect on screen */

    /* Mouse interaction (pan & rubber-band area zoom) */
    int         dragging;
    int         drag_mode;        /* 0=none, 1=pan, 2=box-zoom (left), 3=box-zoom (right) */
    int         drag_moved;
    POINT       drag_start;
    POINT       drag_cur;
    double      drag_pan_x0;
    double      drag_pan_y0;

    /* HUD visibility & hit-testing */
    int         hud_visible;
    int         top_bar_visible;
    double      hud_last_active_ms;
    double      strip_anim_start_ms;
    int         hud_hover_btn;
    int         strip_hover_slot; /* -1 or index into strip_items */
    RECT        hud_bar_rect;
    RECT        hud_btn_rects[HUD_COUNT];
    RECT        strip_area_rect;
    RECT        strip_rects[MAX_STRIP_ITEMS];
    int         strip_dir_indices[MAX_STRIP_ITEMS];
    int         strip_count;

    /* Top-right window control buttons (borderless mode: Restore/Windowed & Close) */
    RECT        win_btn_rects[2]; /* 0=windowed toggle, 1=close */
    int         win_btn_hover;    /* -1, 0, or 1 */

    /* High-resolution clock for silky-smooth animations */
    LARGE_INTEGER qpc_freq;

    /* Pseudo-translucent desktop backdrop (captured before showing window) */
    HBITMAP     hbm_backdrop;
    int         backdrop_w;
    int         backdrop_h;
    RECT        mon_rect;

    /* GDI double buffer */
    HBITMAP     hbm_backbuf;
    int         backbuf_w;
    int         backbuf_h;
    HFONT       hfont_ui;
    HFONT       hfont_small;

    /* Directory file list */
    DirEntry   *dir_entries;
    int         dir_count;
    int         dir_index;
} AppState;

static AppState g_app;

/* -------------------------------------------------------------------------
 * INI persistence (picthunder.ini next to exe)
 * ------------------------------------------------------------------------- */

static int get_ini_path(wchar_t *out, DWORD cap)
{
    DWORD len = GetModuleFileNameW(NULL, out, cap);
    if (len == 0 || len >= cap) return 0;
    while (len > 0 && out[len - 1] != L'\\' && out[len - 1] != L'/')
        len--;
    if (len + 20 >= cap) return 0;
    wcscpy(out + len, L"picathunder.ini");
    return 1;
}

static void load_settings(void)
{
    wchar_t ini[MAX_PATH * 2];
    g_app.sort_mode       = SORT_NAME;
    g_app.sort_desc       = 0;
    g_app.thunder_enabled = 0; /* Fast instant mode by default; toggle with L or HUD button */
    g_app.num_colors      = 32;
    g_app.speed_level     = 3;
    g_app.backdrop_mode   = 1;
    g_app.windowed_mode   = 0;
    g_app.filmstrip_enabled = 1;
    g_app.info_overlay    = 0;
    g_app.pseudo4_enabled = 0;
    g_app.curve_file[0]   = L'\0';

    if (!get_ini_path(ini, MAX_PATH * 2))
        return;
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES)
        return;

    g_app.sort_mode       = (int)GetPrivateProfileIntW(L"picathunder", L"SortMode", SORT_NAME, ini);
    if (g_app.sort_mode < 0 || g_app.sort_mode > SORT_RANDOM) g_app.sort_mode = SORT_NAME;
    g_app.sort_desc       = GetPrivateProfileIntW(L"picathunder", L"SortDesc", 0, ini) ? 1 : 0;
    g_app.thunder_enabled = GetPrivateProfileIntW(L"picathunder", L"ThunderEffect", 0, ini) ? 1 : 0;
    g_app.num_colors      = (int)GetPrivateProfileIntW(L"picathunder", L"ThunderColors", 32, ini);
    if (g_app.num_colors != 2 && g_app.num_colors != 4 &&
        g_app.num_colors != 16 && g_app.num_colors != 32 && g_app.num_colors != 64)
        g_app.num_colors = 32;
    g_app.speed_level     = (int)GetPrivateProfileIntW(L"picathunder", L"ThunderSpeed", 3, ini);
    if (g_app.speed_level < 1 || g_app.speed_level > 5) g_app.speed_level = 3;
    g_app.backdrop_mode   = GetPrivateProfileIntW(L"picathunder", L"BackdropMode", 1, ini) ? 1 : 0;
    g_app.windowed_mode   = GetPrivateProfileIntW(L"picathunder", L"WindowedMode", 0, ini) ? 1 : 0;
    g_app.filmstrip_enabled = GetPrivateProfileIntW(L"picathunder", L"Filmstrip", 1, ini) ? 1 : 0;
    g_app.info_overlay    = GetPrivateProfileIntW(L"picathunder", L"InfoOverlay", 0, ini) ? 1 : 0;
    g_app.pseudo4_enabled = GetPrivateProfileIntW(L"picathunder", L"Pseudo4Color", 0, ini) ? 1 : 0;
    GetPrivateProfileStringW(L"picathunder", L"CurveFile", L"", g_app.curve_file, MAX_PATH, ini);
}

static void init_curve_lut(void)
{
    wchar_t path[MAX_PATH * 2];
    DWORD len;

    if (g_app.curve_file[0]) {
        if (fx_curve_load_file(g_app.curve_file, &g_app.curve_lut))
            return;
        /* Also try relative to exe directory */
        len = GetModuleFileNameW(NULL, path, MAX_PATH * 2);
        if (len > 0 && len < MAX_PATH * 2) {
            while (len > 0 && path[len - 1] != L'\\' && path[len - 1] != L'/') len--;
            path[len] = L'\0';
            if (len + wcslen(g_app.curve_file) + 1 < MAX_PATH * 2) {
                wcscat(path, g_app.curve_file);
                if (fx_curve_load_file(path, &g_app.curve_lut))
                    return;
            }
        }
    }

    /* Auto-detect optional 4color4.cur next to executable */
    len = GetModuleFileNameW(NULL, path, MAX_PATH * 2);
    if (len > 0 && len < MAX_PATH * 2) {
        while (len > 0 && path[len - 1] != L'\\' && path[len - 1] != L'/') len--;
        if (len + 16 < MAX_PATH * 2) {
            wcscpy(path + len, L"4color4.cur");
            if (fx_curve_load_file(path, &g_app.curve_lut))
                return;
        }
    }

    fx_curve_init_builtin_4color(&g_app.curve_lut);
}

static void rebuild_fx_buffer(void)
{
    free(g_app.fx_bgr);
    g_app.fx_bgr = NULL;
    if (!g_app.pseudo4_enabled || !g_app.has_image || !g_app.loaded.bgr)
        return;
    {
        size_t bytes = (size_t)g_app.loaded.stride * (size_t)g_app.loaded.h;
        g_app.fx_bgr = (uint8_t *)malloc(bytes);
        if (g_app.fx_bgr) {
            fx_curve_apply_bgr24(
                &g_app.curve_lut, g_app.loaded.bgr, g_app.fx_bgr,
                g_app.loaded.w, g_app.loaded.h, g_app.loaded.stride);
        }
    }
}

static void save_settings(void)
{
    wchar_t ini[MAX_PATH * 2];
    wchar_t num[16];
    if (!get_ini_path(ini, MAX_PATH * 2))
        return;
    _snwprintf(num, 15, L"%d", g_app.sort_mode);
    WritePrivateProfileStringW(L"picathunder", L"SortMode", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"SortDesc", g_app.sort_desc ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"ThunderEffect", g_app.thunder_enabled ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.num_colors);
    WritePrivateProfileStringW(L"picathunder", L"ThunderColors", num, ini);
    _snwprintf(num, 15, L"%d", g_app.speed_level);
    WritePrivateProfileStringW(L"picathunder", L"ThunderSpeed", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"BackdropMode", g_app.backdrop_mode ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"WindowedMode", g_app.windowed_mode ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"Filmstrip", g_app.filmstrip_enabled ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"InfoOverlay", g_app.info_overlay ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"Pseudo4Color", g_app.pseudo4_enabled ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"CurveFile", g_app.curve_file, ini);
}

/* -------------------------------------------------------------------------
 * Pseudo-translucent desktop backdrop (fast Picasa/FlyPhotos aesthetic)
 * ------------------------------------------------------------------------- */

static void capture_monitor_backdrop(void)
{
    POINT pt;
    HMONITOR hMon;
    MONITORINFO mi;
    HDC hdcScreen, hdcMem;
    BITMAPINFO bmi;
    void *bits = NULL;
    HBITMAP hbm;
    int w, h;

    if (g_app.hbm_backdrop) {
        DeleteObject(g_app.hbm_backdrop);
        g_app.hbm_backdrop = NULL;
    }

    GetCursorPos(&pt);
    hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        SetRect(&g_app.mon_rect, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    } else {
        g_app.mon_rect = mi.rcMonitor;
    }

    w = g_app.mon_rect.right - g_app.mon_rect.left;
    h = g_app.mon_rect.bottom - g_app.mon_rect.top;
    if (w <= 0 || h <= 0) return;

    hdcScreen = GetDC(NULL);
    hdcMem = CreateCompatibleDC(hdcScreen);
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hbm && bits) {
        HGDIOBJ old = SelectObject(hdcMem, hbm);
        BitBlt(hdcMem, 0, 0, w, h, hdcScreen, g_app.mon_rect.left, g_app.mon_rect.top, SRCCOPY);
        SelectObject(hdcMem, old);

        /* Darken captured desktop to ~24% brightness for Picasa-like translucent dim */
        {
            uint8_t *p = (uint8_t *)bits;
            size_t count = (size_t)w * (size_t)h * 4u;
            size_t i;
            for (i = 0; i < count; i += 4) {
                p[i + 0] = (uint8_t)((p[i + 0] * 60u) >> 8);
                p[i + 1] = (uint8_t)((p[i + 1] * 60u) >> 8);
                p[i + 2] = (uint8_t)((p[i + 2] * 60u) >> 8);
            }
        }
        g_app.hbm_backdrop = hbm;
        g_app.backdrop_w = w;
        g_app.backdrop_h = h;
    } else if (hbm) {
        DeleteObject(hbm);
    }

    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
}

/* -------------------------------------------------------------------------
 * Directory listing & Explorer-independent sorting
 * ------------------------------------------------------------------------- */

static const wchar_t *basename_w(const wchar_t *path)
{
    const wchar_t *p = path, *last = path;
    while (*p) {
        if (*p == L'\\' || *p == L'/')
            last = p + 1;
        p++;
    }
    return last;
}

static int is_candidate_file(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    static const wchar_t *const exts[] = {
        L"jpg", L"jpeg", L"jpe", L"jfif", L"png", L"bmp", L"dib",
        L"gif", L"tif", L"tiff", L"webp", L"ico", L"avif", L"heic", L"heif", L"jxl",
        L"psd", L"psb", L"tga", L"dds", L"pcx", L"pic", L"mag",
        L"pdf", L"epub", L"cbz", L"cbr", L"cb7", L"zip", L"rar", L"7z",
        L"dng", L"cr2", L"cr3", L"nef", L"arw", L"orf", L"rw2", L"raf", L"raw"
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

static int natural_cmp_w(const wchar_t *a, const wchar_t *b)
{
    while (*a && *b) {
        if (iswdigit(*a) && iswdigit(*b)) {
            const wchar_t *az = a, *bz = b;
            while (*a == L'0') a++;
            while (*b == L'0') b++;
            const wchar_t *as = a, *bs = b;
            while (iswdigit(*a)) a++;
            while (iswdigit(*b)) b++;
            size_t alen = (size_t)(a - as);
            size_t blen = (size_t)(b - bs);
            if (alen != blen)
                return (alen < blen) ? -1 : 1;
            int cmp = wcsncmp(as, bs, alen);
            if (cmp != 0)
                return cmp;
            if ((a - az) != (b - bz))
                return ((a - az) < (b - bz)) ? -1 : 1;
        } else {
            wint_t ca = towlower(*a);
            wint_t cb = towlower(*b);
            if (ca != cb)
                return (ca < cb) ? -1 : 1;
            a++;
            b++;
        }
    }
    return (*a == *b) ? 0 : (*a ? 1 : -1);
}

static int cmp_dir_entry(const void *pa, const void *pb)
{
    const DirEntry *a = (const DirEntry *)pa;
    const DirEntry *b = (const DirEntry *)pb;
    int r = 0;

    switch (g_app.sort_mode) {
    case SORT_DATE:
        if (a->mtime != b->mtime)
            r = (a->mtime < b->mtime) ? -1 : 1;
        else
            r = natural_cmp_w(a->name, b->name);
        break;
    case SORT_SIZE:
        if (a->size != b->size)
            r = (a->size < b->size) ? -1 : 1;
        else
            r = natural_cmp_w(a->name, b->name);
        break;
    case SORT_RANDOM:
        if (a->rand_key != b->rand_key)
            r = (a->rand_key < b->rand_key) ? -1 : 1;
        else
            r = natural_cmp_w(a->name, b->name);
        break;
    case SORT_NAME:
    default:
        r = natural_cmp_w(a->name, b->name);
        break;
    }

    return g_app.sort_desc ? -r : r;
}

static void free_dir_list(void)
{
    int i;
    for (i = 0; i < g_app.dir_count; i++) {
        free(g_app.dir_entries[i].path);
        free(g_app.dir_entries[i].name);
    }
    free(g_app.dir_entries);
    g_app.dir_entries = NULL;
    g_app.dir_count = 0;
    g_app.dir_index = -1;
}

static void schedule_prefetch(void)
{
    const wchar_t *jobs[6];
    int nj = 0;
    static const int offsets[6] = { 1, -1, 2, -2, 3, -3 };
    int k;

    if (g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    for (k = 0; k < 6; k++) {
        int idx = (g_app.dir_index + offsets[k] + g_app.dir_count * 4) % g_app.dir_count;
        if (idx == g_app.dir_index)
            continue;
        {
            int dup = 0, j;
            for (j = 0; j < nj; j++) {
                if (jobs[j] == g_app.dir_entries[idx].path) {
                    dup = 1;
                    break;
                }
            }
            if (!dup)
                jobs[nj++] = g_app.dir_entries[idx].path;
        }
    }
    img_cache_set_prefetch(jobs, nj);

    /* Schedule filmstrip thumbnails (center-out order up to +/-25 for full screen width) */
    if (g_app.filmstrip_enabled) {
        const wchar_t *tjobs[52];
        int nt = 0;
        int d;
        for (d = 0; d <= 25 && nt < 52; d++) {
            int dirs[2] = { d, -d };
            int s, sc = (d == 0) ? 1 : 2;
            for (s = 0; s < sc && nt < 52; s++) {
                int idx = g_app.dir_index + dirs[s];
                if (idx >= 0 && idx < g_app.dir_count)
                    tjobs[nt++] = g_app.dir_entries[idx].path;
            }
        }
        img_cache_set_thumb_prefetch(tjobs, nt);
    }
}

static void resort_dir_list(void)
{
    int i;
    if (g_app.dir_count <= 1)
        return;

    if (g_app.sort_mode == SORT_RANDOM) {
        uint32_t seed = (uint32_t)GetTickCount();
        for (i = 0; i < g_app.dir_count; i++) {
            seed = seed * 1664525u + 1013904223u;
            g_app.dir_entries[i].rand_key = seed;
        }
    }

    qsort(g_app.dir_entries, (size_t)g_app.dir_count, sizeof(DirEntry), cmp_dir_entry);

    g_app.dir_index = -1;
    for (i = 0; i < g_app.dir_count; i++) {
        if (_wcsicmp(g_app.dir_entries[i].path, g_app.cur_path) == 0) {
            g_app.dir_index = i;
            break;
        }
    }
    schedule_prefetch();
}

static void build_dir_list(const wchar_t *file_path)
{
    wchar_t dir[MAX_PATH * 2];
    wchar_t pattern[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    int cap = 128;
    uint32_t seed = (uint32_t)GetTickCount();

    free_dir_list();

    base = basename_w(file_path);
    dlen = (size_t)(base - file_path);
    if (dlen >= MAX_PATH * 2 - 4)
        return;
    memcpy(dir, file_path, dlen * sizeof(wchar_t));
    dir[dlen] = L'\0';

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*", dir);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    g_app.dir_entries = (DirEntry *)malloc((size_t)cap * sizeof(DirEntry));
    if (!g_app.dir_entries) {
        FindClose(hFind);
        return;
    }

    do {
        wchar_t full[MAX_PATH * 2];
        int is_cur;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", dir, fd.cFileName);
        full[MAX_PATH * 2 - 1] = L'\0';
        is_cur = (_wcsicmp(full, file_path) == 0);
        if (!is_cur && !is_candidate_file(fd.cFileName))
            continue;

        if (g_app.dir_count >= cap) {
            cap *= 2;
            DirEntry *ne = (DirEntry *)realloc(g_app.dir_entries, (size_t)cap * sizeof(DirEntry));
            if (!ne) break;
            g_app.dir_entries = ne;
        }
        seed = seed * 1664525u + 1013904223u;
        {
            DirEntry *e = &g_app.dir_entries[g_app.dir_count];
            e->path = _wcsdup(full);
            e->name = _wcsdup(fd.cFileName);
            e->size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
            e->mtime = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) |
                       (uint64_t)fd.ftLastWriteTime.dwLowDateTime;
            e->rand_key = seed;
            if (e->path && e->name)
                g_app.dir_count++;
            else {
                free(e->path);
                free(e->name);
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
    wcsncpy(g_app.cur_path, file_path, MAX_PATH * 2 - 1);
    g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';
    resort_dir_list();
}

/* -------------------------------------------------------------------------
 * Image loading, rotation, and zoom helpers
 * ------------------------------------------------------------------------- */

static void reset_view_transform(void)
{
    g_app.fit_mode = 1;
    g_app.zoom = 1.0;
    g_app.pan_x = 0.0;
    g_app.pan_y = 0.0;
}

static double calc_fit_zoom(int cw, int ch, int iw, int ih)
{
    double margin = g_app.windowed_mode ? 0.98 : 0.92;
    double zx, zy, z;
    if (cw <= 0 || ch <= 0 || iw <= 0 || ih <= 0)
        return 1.0;
    zx = ((double)cw * margin) / (double)iw;
    zy = ((double)ch * margin) / (double)ih;
    z = (zx < zy) ? zx : zy;
    if (z > 32.0) z = 32.0;
    return z;
}

static double now_ms(void)
{
    LARGE_INTEGER c;
    if (g_app.qpc_freq.QuadPart <= 0)
        return (double)GetTickCount();
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)g_app.qpc_freq.QuadPart;
}

static void wake_hud(void)
{
    double now = now_ms();
    if (!g_app.hud_visible) {
        g_app.strip_anim_start_ms = now;
    }
    g_app.hud_visible = 1;
    g_app.hud_last_active_ms = now;
}

static void update_title(void)
{
    wchar_t title[512];
    if (!g_app.has_image) {
        SetWindowTextW(g_app.hwnd, L"PICathunder");
        return;
    }
    _snwprintf(title, 511, L"%ls (%d/%d) [%dx%d] - PICathunder",
        basename_w(g_app.cur_path),
        g_app.dir_index + 1,
        g_app.dir_count > 0 ? g_app.dir_count : 1,
        g_app.loaded.w, g_app.loaded.h);
    title[511] = L'\0';
    SetWindowTextW(g_app.hwnd, title);
}

static void trigger_thunder_once(void)
{
    pic_thunder_free(&g_app.thunder);
    g_app.thunder_active = 0;

    if (g_app.has_image) {
        if (pic_thunder_init(&g_app.thunder, &g_app.loaded, g_app.num_colors)) {
            g_app.thunder_active = 1;
        }
    }
}

static void start_or_skip_thunder(void)
{
    if (g_app.thunder_enabled) {
        trigger_thunder_once();
    } else {
        pic_thunder_free(&g_app.thunder);
        g_app.thunder_active = 0;
    }
}

static int load_image_file(const wchar_t *path, int rebuild_dir)
{
    LoadedImage tmp;

    if (!img_cache_load(path, &tmp))
        return 0;

    pic_thunder_free(&g_app.thunder);
    img_loader_free(&g_app.loaded);

    g_app.loaded = tmp;
    g_app.has_image = 1;
    wcsncpy(g_app.cur_path, path, MAX_PATH * 2 - 1);
    g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';

    {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        g_app.cur_file_size = 0;
        memset(&g_app.cur_file_mtime, 0, sizeof(g_app.cur_file_mtime));
        if (GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
            g_app.cur_file_size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
            g_app.cur_file_mtime = fad.ftLastWriteTime;
        }
        fx_read_jpeg_exif(path, &g_app.cur_exif);
    }

    rebuild_fx_buffer();
    reset_view_transform();
    start_or_skip_thunder();

    if (rebuild_dir)
        build_dir_list(path);
    else
        schedule_prefetch();

    update_title();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
    return 1;
}

static void navigate_dir(int delta)
{
    int tried = 0;
    int idx;
    if (g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    idx = g_app.dir_index;
    while (tried < g_app.dir_count - 1) {
        idx = (idx + delta + g_app.dir_count) % g_app.dir_count;
        tried++;
        if (load_image_file(g_app.dir_entries[idx].path, 0)) {
            g_app.dir_index = idx;
            schedule_prefetch();
            update_title();
            return;
        }
    }
}

static void rotate_current_image(int cw90)
{
    int sw, sh, dw, dh, dstride, y, x;
    uint8_t *dst;

    if (!g_app.has_image || !g_app.loaded.bgr)
        return;

    sw = g_app.loaded.w;
    sh = g_app.loaded.h;
    dw = sh;
    dh = sw;
    dstride = (dw * 3 + 3) & ~3;
    dst = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!dst) return;

    for (y = 0; y < sh; y++) {
        const uint8_t *srow = g_app.loaded.bgr + (size_t)y * (size_t)g_app.loaded.stride;
        for (x = 0; x < sw; x++) {
            int dx = cw90 ? (sh - 1 - y) : y;
            int dy = cw90 ? x : (sw - 1 - x);
            uint8_t *dp = dst + (size_t)dy * (size_t)dstride + (size_t)dx * 3u;
            dp[0] = srow[x * 3 + 0];
            dp[1] = srow[x * 3 + 1];
            dp[2] = srow[x * 3 + 2];
        }
    }

    free(g_app.loaded.bgr);
    g_app.loaded.bgr = dst;
    g_app.loaded.w = dw;
    g_app.loaded.h = dh;
    g_app.loaded.stride = dstride;

    pic_thunder_free(&g_app.thunder);
    g_app.thunder_active = 0;
    rebuild_fx_buffer();
    reset_view_transform();
    wake_hud();
    update_title();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void zoom_at_point(int mx, int my, double factor)
{
    RECT rc;
    int cw, ch;
    double old_z, new_z, rel_x, rel_y;

    if (!g_app.has_image) return;
    GetClientRect(g_app.hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;

    old_z = g_app.fit_mode ? calc_fit_zoom(cw, ch, g_app.loaded.w, g_app.loaded.h) : g_app.zoom;
    new_z = old_z * factor;
    if (new_z < 0.1) new_z = 0.1;
    if (new_z > 32.0) new_z = 32.0;

    rel_x = (double)mx - ((double)cw * 0.5 + g_app.pan_x);
    rel_y = (double)my - ((double)ch * 0.5 + g_app.pan_y);

    g_app.fit_mode = 0;
    g_app.zoom = new_z;
    g_app.pan_x -= rel_x * (new_z / old_z - 1.0);
    g_app.pan_y -= rel_y * (new_z / old_z - 1.0);

    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void zoom_to_screen_rect(int x1, int y1, int x2, int y2)
{
    RECT rc;
    int cw, ch, iw, ih;
    double cur_z, img_x, img_y;
    double ix1, iy1, ix2, iy2, sel_w, sel_h, icx, icy, new_z;

    if (!g_app.has_image || !g_app.loaded.bgr)
        return;

    if (x1 > x2) { int t = x1; x1 = x2; x2 = t; }
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; }
    if (x2 - x1 < 8 || y2 - y1 < 8)
        return;

    GetClientRect(g_app.hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    iw = g_app.loaded.w;
    ih = g_app.loaded.h;
    if (cw <= 0 || ch <= 0 || iw <= 0 || ih <= 0)
        return;

    cur_z = g_app.fit_mode ? calc_fit_zoom(cw, ch, iw, ih) : g_app.zoom;
    img_x = (double)cw * 0.5 + g_app.pan_x - (double)iw * cur_z * 0.5;
    img_y = (double)ch * 0.5 + g_app.pan_y - (double)ih * cur_z * 0.5;

    ix1 = ((double)x1 - img_x) / cur_z;
    iy1 = ((double)y1 - img_y) / cur_z;
    ix2 = ((double)x2 - img_x) / cur_z;
    iy2 = ((double)y2 - img_y) / cur_z;

    if (ix1 < 0.0) ix1 = 0.0;
    if (iy1 < 0.0) iy1 = 0.0;
    if (ix2 > (double)iw) ix2 = (double)iw;
    if (iy2 > (double)ih) iy2 = (double)ih;

    sel_w = ix2 - ix1;
    sel_h = iy2 - iy1;
    if (sel_w < 2.0 || sel_h < 2.0)
        return;

    icx = (ix1 + ix2) * 0.5;
    icy = (iy1 + iy2) * 0.5;

    {
        double zx = ((double)cw * 0.96) / sel_w;
        double zy = ((double)ch * 0.96) / sel_h;
        new_z = (zx < zy) ? zx : zy;
        if (new_z < 0.1) new_z = 0.1;
        if (new_z > 32.0) new_z = 32.0;
    }

    g_app.fit_mode = 0;
    g_app.zoom = new_z;
    g_app.pan_x = ((double)iw * 0.5 - icx) * new_z;
    g_app.pan_y = ((double)ih * 0.5 - icy) * new_z;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void toggle_fit_100(void)
{
    if (!g_app.has_image) return;
    if (g_app.fit_mode) {
        g_app.fit_mode = 0;
        g_app.zoom = 1.0;
        g_app.pan_x = 0.0;
        g_app.pan_y = 0.0;
    } else {
        reset_view_transform();
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void apply_window_mode(HWND hwnd)
{
    if (g_app.windowed_mode) {
        SetWindowLongPtrW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST,
            g_app.mon_rect.left + 80, g_app.mon_rect.top + 60,
            1024, 720, SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP,
            g_app.mon_rect.left, g_app.mon_rect.top,
            g_app.mon_rect.right - g_app.mon_rect.left,
            g_app.mon_rect.bottom - g_app.mon_rect.top,
            SWP_FRAMECHANGED);
    }
    reset_view_transform();
    InvalidateRect(hwnd, NULL, FALSE);
}

static void open_file_dialog(HWND hwnd)
{
    OPENFILENAMEW ofn;
    wchar_t buf[MAX_PATH * 2];
    buf[0] = L'\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrFilter =
        L"Images & Archives\0*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.webp;*.tif;*.tiff;*.psd;*.pdf;*.cbz;*.zip;*.epub;*.rar\0"
        L"All Files (*.*)\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        load_image_file(buf, 1);
    }
}

/* -------------------------------------------------------------------------
 * Double-buffered Picasa/FlyPhotos rendering + translucent HUD bar
 * ------------------------------------------------------------------------- */

static void fill_alpha_rect(HDC hdc, const RECT *r, COLORREF rgb, BYTE alpha)
{
    int w = r->right - r->left;
    int h = r->bottom - r->top;
    HDC hTmp;
    BITMAPINFO bmi;
    void *bits = NULL;
    HBITMAP hbm;
    BLENDFUNCTION bf;

    if (w <= 0 || h <= 0) return;

    hTmp = CreateCompatibleDC(hdc);
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 1;
    bmi.bmiHeader.biHeight = 1;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    hbm = CreateDIBSection(hTmp, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hbm && bits) {
        uint8_t *px = (uint8_t *)bits;
        HGDIOBJ old = SelectObject(hTmp, hbm);
        px[0] = GetBValue(rgb);
        px[1] = GetGValue(rgb);
        px[2] = GetRValue(rgb);
        px[3] = 255;

        bf.BlendOp = AC_SRC_OVER;
        bf.BlendFlags = 0;
        bf.SourceConstantAlpha = alpha;
        bf.AlphaFormat = 0;
        AlphaBlend(hdc, r->left, r->top, w, h, hTmp, 0, 0, 1, 1, bf);
        SelectObject(hTmp, old);
        DeleteObject(hbm);
    }
    DeleteDC(hTmp);
}

static const wchar_t *sort_label_w(void)
{
    static wchar_t buf[32];
    const wchar_t *name = L"\u540D\u524D"; /* 名前 */
    if (g_app.sort_mode == SORT_DATE) name = L"\u65E5\u4ED8"; /* 日付 */
    else if (g_app.sort_mode == SORT_SIZE) name = L"\u30B5\u30A4\u30BA"; /* サイズ */
    else if (g_app.sort_mode == SORT_RANDOM) name = L"\u30E9\u30F3\u30C0\u30E0"; /* ランダム */
    _snwprintf(buf, 31, L"%ls%ls", name, g_app.sort_desc ? L"\u2193" : L"\u2191");
    buf[31] = L'\0';
    return buf;
}

static void draw_filmstrip(HDC hdc, int cw, int bar_top)
{
    int thumb_w = 42, thumb_h = 34, gap = 0;
    int cur_w = 50, cur_h = 40;
    int half = (cw - cur_w) / (2 * thumb_w) + 1;
    int center_x = cw / 2;
    int base_bottom = bar_top - 4;
    double now = now_ms();
    int off, count = 0;
    int hover_dir_idx = (g_app.strip_hover_slot >= 0 && g_app.strip_hover_slot < g_app.strip_count)
        ? g_app.strip_dir_indices[g_app.strip_hover_slot] : -1;

    g_app.strip_count = 0;
    SetRectEmpty(&g_app.strip_area_rect);

    if (!g_app.filmstrip_enabled || g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    if (half < 1) half = 1;
    if (half > (MAX_STRIP_ITEMS - 1) / 2) half = (MAX_STRIP_ITEMS - 1) / 2;

    /* Draw outer to inner so center / hovered tiles overlap cleanly */
    {
        int order[MAX_STRIP_ITEMS];
        int n_ord = 0, d;
        for (d = half; d >= 1; d--) {
            order[n_ord++] = -d;
            order[n_ord++] =  d;
        }
        order[n_ord++] = 0;

        SetRect(&g_app.strip_area_rect,
            0,
            base_bottom - cur_h - 12,
            cw,
            base_bottom + 4);

        for (d = 0; d < n_ord; d++) {
            int dir_idx;
            int dist;
            double elapsed, delay_ms, dur_ms, t, inv, ease;
            int w, h, cx, x, y, draw_h;
            RECT r;
            LoadedImage th;
            int is_cur, is_hov;

            off = order[d];
            dir_idx = g_app.dir_index + off;
            if (dir_idx < 0 || dir_idx >= g_app.dir_count)
                continue;

            dist = (off < 0) ? -off : off;
            elapsed = now - g_app.strip_anim_start_ms;
            delay_ms = (double)dist * 10.0;
            dur_ms = 230.0;
            t = (elapsed - delay_ms) / dur_ms;
            if (t <= 0.0)
                continue;
            if (t > 1.0)
                t = 1.0;

            /* Silky-smooth ease-out quint */
            inv = 1.0 - t;
            ease = 1.0 - inv * inv * inv * inv * inv;

            is_cur = (off == 0);
            w = is_cur ? cur_w : thumb_w;
            h = is_cur ? cur_h : thumb_h;

            if (off == 0) {
                cx = center_x;
            } else if (off > 0) {
                cx = center_x + cur_w / 2 + gap + (off - 1) * (thumb_w + gap) + thumb_w / 2;
            } else {
                cx = center_x - cur_w / 2 - gap + (off + 1) * (thumb_w + gap) - thumb_w / 2;
            }

            if (cx + w / 2 < 0 || cx - w / 2 > cw)
                continue;

            draw_h = (int)((double)h * (0.20 + 0.80 * ease) + 0.5);
            if (draw_h < 4) draw_h = 4;
            x = cx - w / 2;
            y = base_bottom - draw_h + (int)((1.0 - ease) * 32.0 + 0.5);

            is_hov = (hover_dir_idx >= 0 && hover_dir_idx == dir_idx);
            if (is_hov)
                y -= 5;

            SetRect(&r, x, y, x + w, y + draw_h);

            if (count < MAX_STRIP_ITEMS) {
                g_app.strip_rects[count] = r;
                g_app.strip_dir_indices[count] = dir_idx;
                count++;
            }

            if (img_cache_get_thumb(g_app.dir_entries[dir_idx].path, &th)) {
                /* Center-crop (object-fit: cover) to fill the tile edge-to-edge with zero margins */
                int src_x = 0, src_y = 0, src_w = th.w, src_h = th.h;
                double tile_aspect = (double)w / (double)draw_h;
                double img_aspect = (double)th.w / (double)th.h;
                BITMAPINFO bmi;

                if (img_aspect > tile_aspect) {
                    /* Image is wider than tile: crop left/right */
                    src_w = (int)((double)th.h * tile_aspect + 0.5);
                    if (src_w < 1) src_w = 1;
                    if (src_w > th.w) src_w = th.w;
                    src_x = (th.w - src_w) / 2;
                } else {
                    /* Image is taller than tile: crop top/bottom */
                    src_h = (int)((double)th.w / tile_aspect + 0.5);
                    if (src_h < 1) src_h = 1;
                    if (src_h > th.h) src_h = th.h;
                    src_y = (th.h - src_h) / 2;
                }

                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = th.w;
                bmi.bmiHeader.biHeight = -th.h; /* top-down */
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 24;
                bmi.bmiHeader.biCompression = BI_RGB;

                SetStretchBltMode(hdc, HALFTONE);
                SetBrushOrgEx(hdc, 0, 0, NULL);
                /* StretchDIBits source Y is from bottom of DIB even for top-down?
                 * For top-down DIB, ySrc is measured from top in Windows GDI when biHeight < 0,
                 * but Wine/GDI safest approach is passing bottom-up Y = th.h - src_y - src_h */
                StretchDIBits(
                    hdc,
                    x, y, w, draw_h,
                    src_x, th.h - src_y - src_h, src_w, src_h,
                    th.bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                img_loader_free(&th);
            } else {
                fill_alpha_rect(hdc, &r, RGB(34, 38, 46), (BYTE)(210.0 * ease));
            }

            /* Crisp tile border (highlight active & hovered, seamless otherwise) */
            if (is_cur || is_hov) {
                COLORREF bcol = is_cur ? RGB(255, 255, 255) : RGB(110, 190, 255);
                HPEN pen = CreatePen(PS_SOLID, 2, bcol);
                HGDIOBJ old_p = SelectObject(hdc, pen);
                HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, r.left, r.top, r.right, r.bottom);
                SelectObject(hdc, old_p);
                SelectObject(hdc, old_b);
                DeleteObject(pen);
            }
        }
    }

    g_app.strip_count = count;
}

static void draw_info_overlay(HDC hdc, int cw, int ch)
{
    wchar_t lines[10][160];
    int nlines = 0;
    int max_w = 0, i;
    int line_h = 18;
    int pad_x = 12, pad_y = 9;
    RECT card;
    double cur_z;

    if (!g_app.info_overlay || !g_app.has_image)
        return;

    cur_z = g_app.fit_mode
        ? calc_fit_zoom(cw, ch, g_app.loaded.w, g_app.loaded.h)
        : g_app.zoom;

    _snwprintf(lines[nlines++], 159, L"%ls", basename_w(g_app.cur_path));
    _snwprintf(lines[nlines++], 159, L"\u4F4D\u7F6E: %d / %d  (%ls)",
        g_app.dir_index + 1, g_app.dir_count > 0 ? g_app.dir_count : 1, sort_label_w());
    _snwprintf(lines[nlines++], 159, L"\u89E3\u50CF\u5EA6: %d x %d  (%d%%)",
        g_app.loaded.w, g_app.loaded.h, (int)(cur_z * 100.0 + 0.5));

    if (g_app.cur_file_size >= 1024ULL * 1024ULL) {
        _snwprintf(lines[nlines++], 159, L"\u30B5\u30A4\u30BA: %.2f MB",
            (double)g_app.cur_file_size / (1024.0 * 1024.0));
    } else if (g_app.cur_file_size >= 1024ULL) {
        _snwprintf(lines[nlines++], 159, L"\u30B5\u30A4\u30BA: %.1f KB",
            (double)g_app.cur_file_size / 1024.0);
    } else {
        _snwprintf(lines[nlines++], 159, L"\u30B5\u30A4\u30BA: %llu B",
            (unsigned long long)g_app.cur_file_size);
    }

    if (g_app.cur_file_mtime.dwLowDateTime || g_app.cur_file_mtime.dwHighDateTime) {
        FILETIME lft;
        SYSTEMTIME st;
        if (FileTimeToLocalFileTime(&g_app.cur_file_mtime, &lft) &&
            FileTimeToSystemTime(&lft, &st)) {
            _snwprintf(lines[nlines++], 159, L"\u66F4\u65B0: %04u-%02u-%02u %02u:%02u:%02u",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        }
    }

    _snwprintf(lines[nlines++], 159, L"\u30C7\u30B3\u30FC\u30C0: %ls  |  Cache: %d",
        g_app.loaded.source_info, img_cache_count());

    if (g_app.pseudo4_enabled) {
        _snwprintf(lines[nlines++], 159, L"\u30A8\u30D5\u30A7\u30AF\u30C8: %ls", g_app.curve_lut.name);
    }

    if (g_app.cur_exif.valid) {
        if (g_app.cur_exif.model[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"\u30AB\u30E1\u30E9: %ls", g_app.cur_exif.model);
        if (g_app.cur_exif.datetime[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"\u64AE\u5F71: %ls", g_app.cur_exif.datetime);
        if (g_app.cur_exif.exposure[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"EXIF: %ls", g_app.cur_exif.exposure);
    }

    SelectObject(hdc, g_app.hfont_small);
    for (i = 0; i < nlines; i++) {
        SIZE sz = {0, 0};
        lines[i][159] = L'\0';
        GetTextExtentPoint32W(hdc, lines[i], (int)wcslen(lines[i]), &sz);
        if (sz.cx > max_w) max_w = sz.cx;
    }
    if (max_w > cw - 40) max_w = cw - 40;
    if (max_w < 160) max_w = 160;

    SetRect(&card, 14, 30, 14 + max_w + pad_x * 2, 30 + nlines * line_h + pad_y * 2);
    fill_alpha_rect(hdc, &card, RGB(14, 16, 22), 205);

    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(70, 76, 92));
        HGDIOBJ old_p = SelectObject(hdc, pen);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    for (i = 0; i < nlines; i++) {
        RECT lr;
        SetRect(&lr, card.left + pad_x, card.top + pad_y + i * line_h,
                card.right - pad_x, card.top + pad_y + (i + 1) * line_h);
        SetTextColor(hdc, (i == 0) ? RGB(255, 255, 255) : RGB(210, 218, 232));
        DrawTextW(hdc, lines[i], -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void draw_top_right_controls(HDC hdc, int cw)
{
    int btn_w = 38, btn_h = 28;
    int y0 = 6;
    int x_close = cw - btn_w - 6;
    int x_mode  = x_close - btn_w - 2;
    const wchar_t *lbl[2];
    int i;

    if (g_app.windowed_mode) {
        SetRectEmpty(&g_app.win_btn_rects[0]);
        SetRectEmpty(&g_app.win_btn_rects[1]);
        return;
    }

    SetRect(&g_app.win_btn_rects[0], x_mode,  y0, x_mode  + btn_w, y0 + btn_h);
    SetRect(&g_app.win_btn_rects[1], x_close, y0, x_close + btn_w, y0 + btn_h);

    lbl[0] = L"\u2750"; /* ❐ (通常ウィンドウ/全画面切替) */
    lbl[1] = L"\u2715"; /* ✕ (閉じる) */

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_ui);

    for (i = 0; i < 2; i++) {
        int hov = (g_app.win_btn_hover == i);
        COLORREF bg = (i == 1 && hov) ? RGB(200, 48, 56)
                    : (hov ? RGB(75, 86, 110) : RGB(18, 20, 26));
        BYTE alpha = hov ? 230 : 145;
        fill_alpha_rect(hdc, &g_app.win_btn_rects[i], bg, alpha);

        {
            HPEN pen = CreatePen(PS_SOLID, 1, hov ? RGB(150, 160, 185) : RGB(62, 68, 82));
            HGDIOBJ old_p = SelectObject(hdc, pen);
            HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.win_btn_rects[i].left, g_app.win_btn_rects[i].top,
                      g_app.win_btn_rects[i].right, g_app.win_btn_rects[i].bottom);
            SelectObject(hdc, old_p);
            SelectObject(hdc, old_b);
            DeleteObject(pen);
        }

        SetTextColor(hdc, hov ? RGB(255, 255, 255) : RGB(215, 220, 230));
        DrawTextW(hdc, lbl[i], -1, &g_app.win_btn_rects[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void draw_hud(HDC hdc, int cw, int ch)
{
    RECT top_r, bar_r;
    wchar_t info[512];
    const wchar_t *labels[HUD_COUNT];
    int widths[HUD_COUNT] = { 28, 28, 24, 48, 24, 28, 28, 60, 66, 44, 28 };
    int total_w = 12, i, x;
    wchar_t zoom_lbl[32];
    double cur_z;

    /* Top info strip: only shown when pointer touches the very top edge */
    if (g_app.top_bar_visible) {
        SetRect(&top_r, 0, 0, cw, 24);
        fill_alpha_rect(hdc, &top_r, RGB(14, 14, 18), 165);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(225, 230, 238));
        SelectObject(hdc, g_app.hfont_small);

        if (g_app.has_image) {
            _snwprintf(info, 511,
                L"  %ls   |   %d / %d   |   %dx%d   |   %ls   |   Cache: %d",
                basename_w(g_app.cur_path),
                g_app.dir_index + 1, g_app.dir_count > 0 ? g_app.dir_count : 1,
                g_app.loaded.w, g_app.loaded.h,
                g_app.loaded.source_info,
                img_cache_count());
        } else {
            wcsncpy(info, L"  PICathunder - Drop an image or press [O] to open", 511);
        }
        info[511] = L'\0';
        DrawTextW(hdc, info, -1, &top_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    draw_info_overlay(hdc, cw, ch);
    draw_top_right_controls(hdc, cw);

    if (!g_app.hud_visible) {
        SetRectEmpty(&g_app.hud_bar_rect);
        SetRectEmpty(&g_app.strip_area_rect);
        g_app.strip_count = 0;
        return;
    }

    /* Slim bottom bar (26px tall, unobtrusive) */
    cur_z = g_app.has_image
        ? (g_app.fit_mode ? calc_fit_zoom(cw, ch, g_app.loaded.w, g_app.loaded.h) : g_app.zoom)
        : 1.0;
    _snwprintf(zoom_lbl, 31, L"%d%%", (int)(cur_z * 100.0 + 0.5));
    zoom_lbl[31] = L'\0';

    labels[HUD_PREV]     = L"\u25C0";
    labels[HUD_NEXT]     = L"\u25B6";
    labels[HUD_ZOOM_OUT] = L"\u2212";
    labels[HUD_ZOOM]     = zoom_lbl;
    labels[HUD_ZOOM_IN]  = L"+";
    labels[HUD_ROT_L]    = L"\u21BA";
    labels[HUD_ROT_R]    = L"\u21BB";
    labels[HUD_THUNDER]  = g_app.thunder_enabled ? L"\u26A1ON" : L"\u26A1OFF";
    labels[HUD_SORT]     = sort_label_w();
    labels[HUD_BACKDROP] = g_app.backdrop_mode ? L"\u900F\u904E" : L"\u9ED2";
    labels[HUD_CLOSE]    = L"\u2715";

    for (i = 0; i < HUD_COUNT; i++)
        total_w += widths[i] + 3;

    SetRect(&bar_r, (cw - total_w) / 2, ch - 34, (cw + total_w) / 2, ch - 8);
    g_app.hud_bar_rect = bar_r;

    /* Draw Picasa-style rising tile filmstrip directly above the slim bar */
    draw_filmstrip(hdc, cw, bar_r.top);

    fill_alpha_rect(hdc, &bar_r, RGB(18, 20, 26), 195);

    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 66, 80));
        HGDIOBJ old_p = SelectObject(hdc, pen);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, bar_r.left, bar_r.top, bar_r.right, bar_r.bottom);
        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    x = bar_r.left + 8;
    for (i = 0; i < HUD_COUNT; i++) {
        RECT br;
        SetRect(&br, x, bar_r.top + 3, x + widths[i], bar_r.bottom - 3);
        g_app.hud_btn_rects[i] = br;

        if (i == g_app.hud_hover_btn) {
            fill_alpha_rect(hdc, &br, RGB(85, 110, 160), 185);
        } else if (i == HUD_THUNDER && g_app.thunder_enabled) {
            fill_alpha_rect(hdc, &br, RGB(140, 105, 20), 175);
        }

        SetTextColor(hdc, (i == HUD_CLOSE && i == g_app.hud_hover_btn)
            ? RGB(255, 140, 140) : RGB(232, 236, 242));
        DrawTextW(hdc, labels[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += widths[i] + 3;
    }
}

static void paint_scene(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    int cw, ch;
    HDC hMem;

    GetClientRect(hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) {
        EndPaint(hwnd, &ps);
        return;
    }

    if (!g_app.hbm_backbuf || g_app.backbuf_w != cw || g_app.backbuf_h != ch) {
        if (g_app.hbm_backbuf) DeleteObject(g_app.hbm_backbuf);
        g_app.hbm_backbuf = CreateCompatibleBitmap(hdc, cw, ch);
        g_app.backbuf_w = cw;
        g_app.backbuf_h = ch;
    }

    hMem = CreateCompatibleDC(hdc);
    HGDIOBJ old_bb = SelectObject(hMem, g_app.hbm_backbuf);

    /* 1. Draw background (pseudo-translucent desktop capture or solid dark) */
    if (g_app.backdrop_mode && !g_app.windowed_mode && g_app.hbm_backdrop) {
        HDC hBg = CreateCompatibleDC(hdc);
        HGDIOBJ old_bg = SelectObject(hBg, g_app.hbm_backdrop);
        BitBlt(hMem, 0, 0, cw, ch, hBg, 0, 0, SRCCOPY);
        SelectObject(hBg, old_bg);
        DeleteDC(hBg);
    } else {
        HBRUSH br = CreateSolidBrush(RGB(18, 18, 22));
        FillRect(hMem, &rc, br);
        DeleteObject(br);
    }

    /* 2. Draw image (with subtle Picasa-style drop shadow & thin frame) */
    SetRectEmpty(&g_app.last_img_rect);
    if (g_app.has_image && g_app.loaded.bgr) {
        const uint8_t *pixels = (g_app.thunder_active && g_app.thunder.canvas_bgr &&
                                 g_app.thunder.phase != PIC_PHASE_DONE)
            ? g_app.thunder.canvas_bgr
            : ((g_app.pseudo4_enabled && g_app.fx_bgr) ? g_app.fx_bgr : g_app.loaded.bgr);
        int iw = g_app.loaded.w;
        int ih = g_app.loaded.h;
        double z = g_app.fit_mode ? calc_fit_zoom(cw, ch, iw, ih) : g_app.zoom;
        int dw = (int)((double)iw * z + 0.5);
        int dh = (int)((double)ih * z + 0.5);
        int dx, dy;
        BITMAPINFO bmi;

        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        dx = (int)((double)cw * 0.5 + g_app.pan_x - (double)dw * 0.5 + 0.5);
        dy = (int)((double)ch * 0.5 + g_app.pan_y - (double)dh * 0.5 + 0.5);

        SetRect(&g_app.last_img_rect, dx, dy, dx + dw, dy + dh);

        /* Soft drop shadow */
        {
            RECT sr;
            SetRect(&sr, dx + 6, dy + 8, dx + dw + 10, dy + dh + 12);
            fill_alpha_rect(hMem, &sr, RGB(0, 0, 0), 120);
        }

        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = iw;
        bmi.bmiHeader.biHeight = -ih;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 24;
        bmi.bmiHeader.biCompression = BI_RGB;

        /* Use fast blit while dragging or animating lightning; HALFTONE when idle */
        if (g_app.dragging || (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE)) {
            SetStretchBltMode(hMem, COLORONCOLOR);
        } else {
            SetStretchBltMode(hMem, HALFTONE);
            SetBrushOrgEx(hMem, 0, 0, NULL);
        }

        StretchDIBits(
            hMem,
            dx, dy, dw, dh,
            0, 0, iw, ih,
            pixels, &bmi, DIB_RGB_COLORS, SRCCOPY);

        /* Subtle 1px frame */
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(65, 68, 78));
            HGDIOBJ old_p = SelectObject(hMem, pen);
            HGDIOBJ old_b = SelectObject(hMem, GetStockObject(NULL_BRUSH));
            Rectangle(hMem, dx - 1, dy - 1, dx + dw + 1, dy + dh + 1);
            SelectObject(hMem, old_p);
            SelectObject(hMem, old_b);
            DeleteObject(pen);
        }
    }

    /* 2.5. Draw rubber-band selection box while dragging area zoom */
    if (g_app.dragging && (g_app.drag_mode == 2 || g_app.drag_mode == 3) && g_app.drag_moved) {
        RECT sel;
        int sx1 = g_app.drag_start.x, sy1 = g_app.drag_start.y;
        int sx2 = g_app.drag_cur.x,   sy2 = g_app.drag_cur.y;
        if (sx1 > sx2) { int t = sx1; sx1 = sx2; sx2 = t; }
        if (sy1 > sy2) { int t = sy1; sy1 = sy2; sy2 = t; }
        SetRect(&sel, sx1, sy1, sx2, sy2);
        fill_alpha_rect(hMem, &sel, RGB(70, 150, 255), 65);
        {
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(140, 205, 255));
            HGDIOBJ old_p = SelectObject(hMem, pen);
            HGDIOBJ old_b = SelectObject(hMem, GetStockObject(NULL_BRUSH));
            Rectangle(hMem, sel.left, sel.top, sel.right, sel.bottom);
            SelectObject(hMem, old_p);
            SelectObject(hMem, old_b);
            DeleteObject(pen);
        }
    }

    /* 3. Draw floating HUD */
    draw_hud(hMem, cw, ch);

    BitBlt(hdc, 0, 0, cw, ch, hMem, 0, 0, SRCCOPY);
    SelectObject(hMem, old_bb);
    DeleteDC(hMem);
    EndPaint(hwnd, &ps);
}

/* -------------------------------------------------------------------------
 * Context menu & HUD button actions
 * ------------------------------------------------------------------------- */

static void set_sort(int mode, int toggle_desc_if_same)
{
    if (g_app.sort_mode == mode && toggle_desc_if_same)
        g_app.sort_desc = !g_app.sort_desc;
    else
        g_app.sort_mode = mode;
    save_settings();
    resort_dir_list();
    wake_hud();
    update_title();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void toggle_thunder_mode(void)
{
    g_app.thunder_enabled = !g_app.thunder_enabled;
    save_settings();
    start_or_skip_thunder();
    wake_hud();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void show_context_menu(HWND hwnd, int sx, int sy)
{
    HMENU hm = CreatePopupMenu();
    HMENU hSort = CreatePopupMenu();
    HMENU hCol = CreatePopupMenu();

    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_NAME ? MF_CHECKED : 0),
        IDM_SORT_NAME, L"\u540D\u524D\u9806 (\u6570\u5024\u81EA\u7136\u9806)");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_DATE ? MF_CHECKED : 0),
        IDM_SORT_DATE, L"\u66F4\u65B0\u65E5\u6642\u9806");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_SIZE ? MF_CHECKED : 0),
        IDM_SORT_SIZE, L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_RANDOM ? MF_CHECKED : 0),
        IDM_SORT_RANDOM, L"\u30E9\u30F3\u30C0\u30E0");
    AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hSort, MF_STRING | (g_app.sort_desc ? MF_CHECKED : 0),
        IDM_SORT_DESC, L"\u964D\u9806 (D)");

    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 16 ? MF_CHECKED : 0), IDM_COLORS_16,  L"16\u8272 (1)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 32 ? MF_CHECKED : 0), IDM_COLORS_32,  L"32\u8272 (2)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 64 ? MF_CHECKED : 0), IDM_COLORS_64,  L"64\u8272 (3)");
    AppendMenuW(hCol, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 2  ? MF_CHECKED : 0), IDM_COLORS_BW2, L"\u767D\u9ED22\u5024 (4)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 4  ? MF_CHECKED : 0), IDM_COLORS_GR4, L"4\u968E\u8ABF\u30B0\u30EC\u30FC (5)");

    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSort, L"\u4E26\u3073\u66FF\u3048 (S)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING | (g_app.thunder_enabled ? MF_CHECKED : 0),
        IDM_THUNDER_ON, L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u5E38\u6642ON (E)");
    AppendMenuW(hm, MF_STRING,
        IDM_THUNDER_ONE, L"\u7A32\u59BB\u30921\u56DE\u518D\u751F (P)");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hCol, L"\u7A32\u59BB\u306E\u6E1B\u8272\u6570");
    AppendMenuW(hm, MF_STRING | (g_app.pseudo4_enabled ? MF_CHECKED : 0),
        IDM_PSEUDO4, L"\u7591\u4F3C4\u8272\u5857\u308A\u30A8\u30D5\u30A7\u30AF\u30C8 (G)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING, IDM_FIT_ZOOM, L"\u753B\u9762\u30D5\u30A3\u30C3\u30C8 / \u7B49\u500D (C)");
    AppendMenuW(hm, MF_STRING, IDM_ROT_LEFT, L"\u5DE6\u306B90\u5EA6\u56DE\u8EE2 (L)");
    AppendMenuW(hm, MF_STRING, IDM_ROT_RIGHT, L"\u53F3\u306B90\u5EA6\u56DE\u8EE2 (R)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING | (g_app.info_overlay ? MF_CHECKED : 0),
        IDM_INFO_OVL, L"\u753B\u50CF\u60C5\u5831\u3092\u8868\u793A (I)");
    AppendMenuW(hm, MF_STRING | (g_app.filmstrip_enabled ? MF_CHECKED : 0),
        IDM_FILMSTRIP, L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7\u8868\u793A (B)");
    AppendMenuW(hm, MF_STRING | (g_app.backdrop_mode ? MF_CHECKED : 0),
        IDM_BACKDROP, L"\u80CC\u666F\u3092\u900F\u904E\u98A8\u306B\u3059\u308B (T)");
    AppendMenuW(hm, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),
        IDM_WINDOWED, L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING, IDM_OPEN, L"\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F (O)...");
    AppendMenuW(hm, MF_STRING, IDM_EXIT, L"\u7D42\u4E86 (Esc)");

    TrackPopupMenu(hm, TPM_RIGHTBUTTON, sx, sy, 0, hwnd, NULL);
    DestroyMenu(hm);
}

static int hit_test_win_btns(int x, int y)
{
    POINT pt = { x, y };
    if (g_app.windowed_mode) return -1;
    if (PtInRect(&g_app.win_btn_rects[0], pt)) return 0;
    if (PtInRect(&g_app.win_btn_rects[1], pt)) return 1;
    return -1;
}

static int hit_test_hud(int x, int y)
{
    int i;
    POINT pt = { x, y };
    if (!g_app.hud_visible) return -1;
    for (i = 0; i < HUD_COUNT; i++) {
        if (PtInRect(&g_app.hud_btn_rects[i], pt))
            return i;
    }
    return -1;
}

static int hit_test_strip(int x, int y)
{
    int i;
    POINT pt = { x, y };
    if (!g_app.hud_visible || !g_app.filmstrip_enabled) return -1;
    for (i = g_app.strip_count - 1; i >= 0; i--) {
        if (PtInRect(&g_app.strip_rects[i], pt))
            return i;
    }
    return -1;
}

static void handle_hud_click(HWND hwnd, int btn, int is_right)
{
    switch (btn) {
    case HUD_PREV:     navigate_dir(-1); break;
    case HUD_NEXT:     navigate_dir(1); break;
    case HUD_ZOOM_OUT: {
        RECT rc; GetClientRect(hwnd, &rc);
        zoom_at_point((rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2, 1.0 / 1.25);
        break;
    }
    case HUD_ZOOM:     toggle_fit_100(); break;
    case HUD_ZOOM_IN: {
        RECT rc; GetClientRect(hwnd, &rc);
        zoom_at_point((rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2, 1.25);
        break;
    }
    case HUD_ROT_L:    rotate_current_image(0); break;
    case HUD_ROT_R:    rotate_current_image(1); break;
    case HUD_THUNDER:  toggle_thunder_mode(); break;
    case HUD_SORT:
        if (is_right) {
            g_app.sort_desc = !g_app.sort_desc;
            save_settings();
            resort_dir_list();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
        } else {
            set_sort((g_app.sort_mode + 1) % 4, 0);
        }
        break;
    case HUD_BACKDROP:
        g_app.backdrop_mode = !g_app.backdrop_mode;
        save_settings();
        wake_hud();
        InvalidateRect(hwnd, NULL, FALSE);
        break;
    case HUD_CLOSE:
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        break;
    }
}

/* -------------------------------------------------------------------------
 * Window Procedure
 * ------------------------------------------------------------------------- */

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        DragAcceptFiles(hwnd, TRUE);
        SetTimer(hwnd, TIMER_ID_ANIM, 12, NULL);
        g_app.hud_hover_btn = -1;
        g_app.strip_hover_slot = -1;
        g_app.win_btn_hover = -1;
        g_app.hud_visible = 0;
        g_app.top_bar_visible = 0;
        return 0;

    case WM_APP_THUMB_READY:
        if (g_app.hud_visible && g_app.filmstrip_enabled)
            InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_ID_ANIM) {
            int need_paint = 0;
            double now = now_ms();
            if (g_app.thunder_active && g_app.has_image) {
                if (pic_thunder_tick(&g_app.thunder, g_app.speed_level))
                    need_paint = 1;
            }
            if (g_app.hud_visible && g_app.filmstrip_enabled &&
                (now - g_app.strip_anim_start_ms) <= 650.0) {
                need_paint = 1;
            }
            if (g_app.hud_visible && g_app.hud_hover_btn < 0 && g_app.strip_hover_slot < 0 && !g_app.dragging) {
                POINT pt;
                RECT rc;
                int keep_zone;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                GetClientRect(hwnd, &rc);
                keep_zone = g_app.filmstrip_enabled ? 92 : 48;
                if (pt.y < rc.bottom - keep_zone && (now - g_app.hud_last_active_ms) > 1800.0) {
                    g_app.hud_visible = 0;
                    need_paint = 1;
                }
            }
            if (need_paint)
                InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        paint_scene(hwnd);
        return 0;

    case WM_DROPFILES: {
        HDROP hDrop = (HDROP)wParam;
        wchar_t path[MAX_PATH * 2];
        if (DragQueryFileW(hDrop, 0, path, MAX_PATH * 2) > 0)
            load_image_file(path, 1);
        DragFinish(hDrop);
        return 0;
    }

    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        RECT rc;
        GetClientRect(hwnd, &rc);

        if (g_app.dragging) {
            int dx = x - g_app.drag_start.x;
            int dy = y - g_app.drag_start.y;
            g_app.drag_cur.x = x;
            g_app.drag_cur.y = y;
            if (abs(dx) > 4 || abs(dy) > 4)
                g_app.drag_moved = 1;
            if (g_app.drag_mode == 1) {
                g_app.pan_x = g_app.drag_pan_x0 + (double)dx;
                g_app.pan_y = g_app.drag_pan_y0 + (double)dy;
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (g_app.drag_mode == 2 || g_app.drag_mode == 3) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        {
            int zone = g_app.hud_visible
                ? (g_app.filmstrip_enabled ? 92 : 48)
                : 54;
            int new_top = (y <= 14) ? 1 : 0;
            int wb = hit_test_win_btns(x, y);
            int need_redraw = 0;
            if (new_top != g_app.top_bar_visible) {
                g_app.top_bar_visible = new_top;
                need_redraw = 1;
            }
            if (wb != g_app.win_btn_hover) {
                g_app.win_btn_hover = wb;
                need_redraw = 1;
            }
            if (y >= rc.bottom - zone) {
                int was_vis = g_app.hud_visible;
                int hb, sh;
                wake_hud();
                hb = hit_test_hud(x, y);
                sh = hit_test_strip(x, y);
                if (!was_vis || hb != g_app.hud_hover_btn || sh != g_app.strip_hover_slot) {
                    g_app.hud_hover_btn = hb;
                    g_app.strip_hover_slot = sh;
                    need_redraw = 1;
                }
            } else if (g_app.hud_hover_btn >= 0 || g_app.strip_hover_slot >= 0) {
                g_app.hud_hover_btn = -1;
                g_app.strip_hover_slot = -1;
                need_redraw = 1;
            }
            if (need_redraw)
                InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        int wb = hit_test_win_btns(x, y);
        int hb;
        int sh;
        if (wb == 0) {
            g_app.windowed_mode = !g_app.windowed_mode;
            save_settings();
            apply_window_mode(hwnd);
            return 0;
        }
        if (wb == 1) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        hb = hit_test_hud(x, y);
        if (hb >= 0) {
            handle_hud_click(hwnd, hb, 0);
            return 0;
        }
        sh = hit_test_strip(x, y);
        if (sh >= 0 && sh < g_app.strip_count) {
            int target_idx = g_app.strip_dir_indices[sh];
            if (target_idx >= 0 && target_idx < g_app.dir_count && target_idx != g_app.dir_index) {
                if (load_image_file(g_app.dir_entries[target_idx].path, 0)) {
                    g_app.dir_index = target_idx;
                    schedule_prefetch();
                    update_title();
                }
            }
            return 0;
        }
        g_app.dragging = 1;
        g_app.drag_moved = 0;
        g_app.drag_start.x = x;
        g_app.drag_start.y = y;
        g_app.drag_cur.x = x;
        g_app.drag_cur.y = y;
        g_app.drag_pan_x0 = g_app.pan_x;
        g_app.drag_pan_y0 = g_app.pan_y;
        /* In fit mode or when Shift is held: left-drag draws a zoom box; when zoomed: pans */
        if (g_app.fit_mode || (wParam & MK_SHIFT))
            g_app.drag_mode = 2;
        else
            g_app.drag_mode = 1;
        SetCapture(hwnd);
        return 0;
    }

    case WM_LBUTTONUP: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (g_app.dragging && (g_app.drag_mode == 1 || g_app.drag_mode == 2)) {
            int moved = g_app.drag_moved;
            int mode = g_app.drag_mode;
            g_app.dragging = 0;
            g_app.drag_mode = 0;
            ReleaseCapture();

            if (mode == 2 && moved) {
                zoom_to_screen_rect(g_app.drag_start.x, g_app.drag_start.y, x, y);
                return 0;
            }
            InvalidateRect(hwnd, NULL, FALSE);

            /* Picasa/FlyPhotos style: clicking empty dark backdrop closes viewer */
            if (!moved && !g_app.windowed_mode && g_app.has_image) {
                POINT pt = { x, y };
                if (!PtInRect(&g_app.last_img_rect, pt) &&
                    !PtInRect(&g_app.hud_bar_rect, pt) &&
                    !PtInRect(&g_app.strip_area_rect, pt) && y > 30) {
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
            }
        }
        return 0;
    }

    case WM_RBUTTONDOWN: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (hit_test_hud(x, y) >= 0)
            return 0;
        g_app.dragging = 1;
        g_app.drag_mode = 3; /* Right-drag always draws a zoom box (works even while zoomed!) */
        g_app.drag_moved = 0;
        g_app.drag_start.x = x;
        g_app.drag_start.y = y;
        g_app.drag_cur.x = x;
        g_app.drag_cur.y = y;
        SetCapture(hwnd);
        return 0;
    }

    case WM_LBUTTONDBLCLK: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (hit_test_hud(x, y) < 0)
            toggle_fit_100();
        return 0;
    }

    case WM_MBUTTONDOWN:
        toggle_fit_100();
        return 0;

    case WM_RBUTTONUP: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (g_app.dragging && g_app.drag_mode == 3) {
            int moved = g_app.drag_moved;
            g_app.dragging = 0;
            g_app.drag_mode = 0;
            ReleaseCapture();
            if (moved) {
                zoom_to_screen_rect(g_app.drag_start.x, g_app.drag_start.y, x, y);
                return 0;
            }
            InvalidateRect(hwnd, NULL, FALSE);
        }
        {
            int hb = hit_test_hud(x, y);
            if (hb == HUD_SORT) {
                handle_hud_click(hwnd, hb, 1);
                return 0;
            }
            {
                POINT pt = { x, y };
                ClientToScreen(hwnd, &pt);
                show_context_menu(hwnd, pt.x, pt.y);
            }
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        ScreenToClient(hwnd, &pt);
        /* Wheel over filmstrip -> prev/next image; wheel over main image -> zoom */
        if (g_app.hud_visible && g_app.filmstrip_enabled &&
            (PtInRect(&g_app.strip_area_rect, pt) || PtInRect(&g_app.hud_bar_rect, pt))) {
            if (delta > 0) navigate_dir(-1);
            else if (delta < 0) navigate_dir(1);
            wake_hud();
        } else {
            if (delta > 0) zoom_at_point(pt.x, pt.y, 1.18);
            else if (delta < 0) zoom_at_point(pt.x, pt.y, 1.0 / 1.18);
        }
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_SORT_NAME:   set_sort(SORT_NAME, 1); break;
        case IDM_SORT_DATE:   set_sort(SORT_DATE, 1); break;
        case IDM_SORT_SIZE:   set_sort(SORT_SIZE, 1); break;
        case IDM_SORT_RANDOM: set_sort(SORT_RANDOM, 0); break;
        case IDM_SORT_DESC:
            g_app.sort_desc = !g_app.sort_desc;
            save_settings();
            resort_dir_list();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_THUNDER_ON:  toggle_thunder_mode(); break;
        case IDM_THUNDER_ONE:
            if (g_app.has_image) {
                trigger_thunder_once();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            break;
        case IDM_COLORS_16:
        case IDM_COLORS_32:
        case IDM_COLORS_64:
        case IDM_COLORS_BW2:
        case IDM_COLORS_GR4:
            if (LOWORD(wParam) == IDM_COLORS_16) g_app.num_colors = 16;
            else if (LOWORD(wParam) == IDM_COLORS_64) g_app.num_colors = 64;
            else if (LOWORD(wParam) == IDM_COLORS_BW2) g_app.num_colors = 2;
            else if (LOWORD(wParam) == IDM_COLORS_GR4) g_app.num_colors = 4;
            else g_app.num_colors = 32;
            save_settings();
            if (g_app.thunder_enabled) start_or_skip_thunder();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_INFO_OVL:
            g_app.info_overlay = !g_app.info_overlay;
            save_settings();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_PSEUDO4:
            g_app.pseudo4_enabled = !g_app.pseudo4_enabled;
            save_settings();
            rebuild_fx_buffer();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_FILMSTRIP:
            g_app.filmstrip_enabled = !g_app.filmstrip_enabled;
            save_settings();
            if (g_app.filmstrip_enabled) {
                g_app.strip_anim_start_ms = now_ms();
                schedule_prefetch();
            }
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_BACKDROP:
            g_app.backdrop_mode = !g_app.backdrop_mode;
            save_settings();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_WINDOWED:
            g_app.windowed_mode = !g_app.windowed_mode;
            save_settings();
            apply_window_mode(hwnd);
            break;
        case IDM_ROT_LEFT:  rotate_current_image(0); break;
        case IDM_ROT_RIGHT: rotate_current_image(1); break;
        case IDM_FIT_ZOOM:  toggle_fit_100(); break;
        case IDM_OPEN:      open_file_dialog(hwnd); break;
        case IDM_EXIT:      PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
        }
        return 0;

    case WM_KEYDOWN:
        switch (wParam) {
        case VK_ESCAPE:
        case 'Q':
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        case VK_RIGHT:
        case VK_NEXT:
            navigate_dir(1);
            return 0;
        case VK_LEFT:
        case VK_PRIOR:
            navigate_dir(-1);
            return 0;
        case VK_HOME:
            if (g_app.dir_count > 0 && load_image_file(g_app.dir_entries[0].path, 0)) {
                g_app.dir_index = 0;
                schedule_prefetch();
                update_title();
            }
            return 0;
        case VK_END:
            if (g_app.dir_count > 0 && load_image_file(g_app.dir_entries[g_app.dir_count - 1].path, 0)) {
                g_app.dir_index = g_app.dir_count - 1;
                schedule_prefetch();
                update_title();
            }
            return 0;
        case VK_OEM_PLUS:
        case VK_ADD:
        case 'Z': {
            RECT rc; GetClientRect(hwnd, &rc);
            zoom_at_point((rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2, 1.25);
            return 0;
        }
        case VK_OEM_MINUS:
        case VK_SUBTRACT:
        case 'X': {
            RECT rc; GetClientRect(hwnd, &rc);
            zoom_at_point((rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2, 0.8);
            return 0;
        }
        case '0':
        case 'C':
            toggle_fit_100();
            return 0;
        case 'S':
            set_sort((g_app.sort_mode + 1) % 4, 0);
            return 0;
        case 'D':
            g_app.sort_desc = !g_app.sort_desc;
            save_settings();
            resort_dir_list();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'E':
            toggle_thunder_mode();
            return 0;
        case 'P':
            if (g_app.has_image) {
                trigger_thunder_once();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case 'I':
            g_app.info_overlay = !g_app.info_overlay;
            save_settings();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'G':
            g_app.pseudo4_enabled = !g_app.pseudo4_enabled;
            save_settings();
            rebuild_fx_buffer();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'B':
            g_app.filmstrip_enabled = !g_app.filmstrip_enabled;
            save_settings();
            if (g_app.filmstrip_enabled) {
                g_app.strip_anim_start_ms = now_ms();
                schedule_prefetch();
            }
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'T':
            g_app.backdrop_mode = !g_app.backdrop_mode;
            save_settings();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'F':
            g_app.windowed_mode = !g_app.windowed_mode;
            save_settings();
            apply_window_mode(hwnd);
            return 0;
        case VK_SPACE:
            if (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE) {
                g_app.thunder.paused = !g_app.thunder.paused;
            } else {
                navigate_dir(1);
            }
            return 0;
        case VK_RETURN:
            if (g_app.thunder_active) {
                pic_thunder_finish_now(&g_app.thunder);
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                toggle_fit_100();
            }
            return 0;
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
            if (wParam == '1') g_app.num_colors = 16;
            else if (wParam == '2') g_app.num_colors = 32;
            else if (wParam == '3') g_app.num_colors = 64;
            else if (wParam == '4') g_app.num_colors = 2;
            else g_app.num_colors = 4;
            save_settings();
            if (g_app.thunder_enabled) {
                start_or_skip_thunder();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case VK_UP:
            if (g_app.speed_level < 5) { g_app.speed_level++; save_settings(); wake_hud(); }
            return 0;
        case VK_DOWN:
            if (g_app.speed_level > 1) { g_app.speed_level--; save_settings(); wake_hud(); }
            return 0;
        case 'L':
        case VK_OEM_4: /* [ */
        case VK_OEM_COMMA: /* , */
            rotate_current_image(0);
            return 0;
        case 'R':
        case VK_OEM_6: /* ] */
        case VK_OEM_PERIOD: /* . */
            rotate_current_image(1);
            return 0;
        case 'O':
            open_file_dialog(hwnd);
            return 0;
        }
        break;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ID_ANIM);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmdLine, int nCmdShow)
{
    WNDCLASSEXW wc;
    MSG msg;
    int argc = 0;
    LPWSTR *argv;

    (void)hPrev;
    (void)lpCmdLine;
    (void)nCmdShow;

    memset(&g_app, 0, sizeof(g_app));
    QueryPerformanceFrequency(&g_app.qpc_freq);
    load_settings();
    init_curve_lut();

    img_loader_init();

    /* Capture desktop BEFORE creating our overlay window for Picasa-like backdrop */
    capture_monitor_backdrop();

    g_app.hfont_ui = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Meiryo UI");
    g_app.hfont_small = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Meiryo UI");

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"PicathunderWndClass";
    if (!RegisterClassExW(&wc)) {
        img_loader_shutdown();
        return 1;
    }

    if (g_app.windowed_mode) {
        g_app.hwnd = CreateWindowExW(
            0, wc.lpszClassName, L"PICathunder",
            WS_OVERLAPPEDWINDOW,
            g_app.mon_rect.left + 80, g_app.mon_rect.top + 60, 1024, 720,
            NULL, NULL, hInst, NULL);
    } else {
        g_app.hwnd = CreateWindowExW(
            0, wc.lpszClassName, L"PICathunder",
            WS_POPUP,
            g_app.mon_rect.left, g_app.mon_rect.top,
            g_app.mon_rect.right - g_app.mon_rect.left,
            g_app.mon_rect.bottom - g_app.mon_rect.top,
            NULL, NULL, hInst, NULL);
    }

    if (!g_app.hwnd) {
        img_loader_shutdown();
        return 1;
    }

    img_cache_init(MAX_IMAGE_DIM, g_app.hwnd);

    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2 && argv[1][0]) {
        load_image_file(argv[1], 1);
    }
    if (argv) LocalFree(argv);

    ShowWindow(g_app.hwnd, SW_SHOW);
    UpdateWindow(g_app.hwnd);

    if (!g_app.has_image) {
        open_file_dialog(g_app.hwnd);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_app.hbm_backdrop) DeleteObject(g_app.hbm_backdrop);
    if (g_app.hbm_backbuf) DeleteObject(g_app.hbm_backbuf);
    if (g_app.hfont_ui) DeleteObject(g_app.hfont_ui);
    if (g_app.hfont_small) DeleteObject(g_app.hfont_small);
    free_dir_list();
    free(g_app.fx_bgr);
    pic_thunder_free(&g_app.thunder);
    img_loader_free(&g_app.loaded);
    img_cache_shutdown();
    img_loader_shutdown();
    return (int)msg.wParam;
}
