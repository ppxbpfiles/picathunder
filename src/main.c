#include "img_loader.h"
#include "img_cache.h"
#include "pic_thunder.h"
#include "fx_info.h"
#include "zip_reader.h"
#include "color_mgmt.h"
#include "img_edit.h"
#include "settings_dlg.h"
#include <math.h>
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
    IDM_SPREAD      = 2025,
    IDM_MANGA_RTL   = 2026,
    IDM_PAGE_FLIP   = 2027,
    IDM_TOURNAMENT  = 2028,
    IDM_SUBFOLDERS  = 2029,
    IDM_FOCUS_PEAK  = 2033,
    IDM_RAW_DEVELOP = 2034,
    IDM_COLOR_MGMT  = 2046,
    IDM_COPY_PATH   = 2035,
    IDM_REVEAL_EXP  = 2036,
    IDM_OPEN_SHELL  = 2037,
    IDM_MOVE_SELECT = 2038,
    IDM_PREV_ARC    = 2042,
    IDM_NEXT_ARC    = 2043,
    IDM_EXIT_ARC    = 2044,
    IDM_EXT_APP1    = 2051,
    IDM_EXT_APP2    = 2052,
    IDM_EXT_APP3    = 2053,
    IDM_ROT_LEFT    = 2030,
    IDM_ROT_RIGHT   = 2031,
    IDM_FIT_ZOOM    = 2032,
    IDM_OPEN        = 2040,
    IDM_EXIT        = 2041,
    IDM_HELP        = 2045,
    IDM_EDIT_TILT   = 2060,
    IDM_EDIT_CROP   = 2061,
    IDM_EDIT_RESIZE = 2062,
    IDM_EDIT_FLIP_H = 2063,
    IDM_EDIT_FLIP_V = 2064,
    IDM_EDIT_AUTO   = 2065,
    IDM_EDIT_BRI_UP = 2066,
    IDM_EDIT_BRI_DN = 2067,
    IDM_EDIT_CON_UP = 2068,
    IDM_EDIT_CON_DN = 2069,
    IDM_EDIT_SHARP  = 2070,
    IDM_EDIT_GRAY   = 2071,
    IDM_EDIT_UNDO   = 2072,
    IDM_EDIT_COPY   = 2073,
    IDM_EDIT_SAVE   = 2074,
    IDM_EDIT_DRAW   = 2075,
    IDM_SETTINGS    = 2076,
    IDM_GALLERY     = 2077
};

enum {
    EDIT_TOOL_NONE = 0,
    EDIT_TOOL_CROP,
    EDIT_TOOL_STRAIGHTEN,
    EDIT_TOOL_LINE,
    EDIT_TOOL_PEN,
    EDIT_TOOL_FILL_RECT,
    EDIT_TOOL_BUCKET,
    EDIT_TOOL_TEXT
};

enum {
    EBAR_CROP = 0,
    EBAR_TILT,
    EBAR_LINE,
    EBAR_PEN,
    EBAR_RECT,
    EBAR_BUCKET,
    EBAR_TEXT,
    EBAR_COLOR,
    EBAR_SIZE,
    EBAR_UNDO,
    EBAR_DONE,
    EBAR_COUNT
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
    HUD_FX,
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

typedef struct TourHistory {
    int left_idx;
    int right_idx;
    int added_count; /* 0, 1, or 2 */
    int prev_pos;
    int prev_next_cnt;
    int prev_champ_left;
    int prev_champ_right;
    int prev_champ_mode;
} TourHistory;

typedef struct GalTile {
    int dir_idx;
    int x, y, w, h;
} GalTile;

typedef struct GalHeader {
    int     y, h;
    int     start_pos;
    int     end_pos;
    wchar_t label[96];
} GalHeader;

enum {
    GAL_GRP_NONE   = 0,
    GAL_GRP_YEAR   = 1,
    GAL_GRP_MONTH  = 2,
    GAL_GRP_DAY    = 3,
    GAL_GRP_FOLDER = 4,
    GAL_GRP_COUNT  = 5
};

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
    int         thunder_enabled;  /* 0=instant, 1=PIC lightning */
    int         num_colors;       /* 16, 32, 64 */
    int         speed_level;      /* 1..5 */
    int         backdrop_mode;    /* 1=pseudo-translucent desktop capture, 0=solid dark */
    int         windowed_mode;    /* 0=borderless overlay, 1=normal window */
    int         filmstrip_enabled;/* 1=show filmstrip above bottom bar */
    int         info_overlay;     /* 1=show top-left info card (I) */
    int         pseudo4_enabled;  /* 1=pseudo 4-color curve filter (G) */
    int         spread_mode;          /* 1=2-page manga spread (W) */
    int         auto_spread_archive;  /* 1=auto-enable 2-page spread when opening an archive */
    int         spread_auto_saved;    /* -1=none, 0/1=pre-archive spread_mode to restore on exit */
    int         manga_rtl;        /* 1=right-to-left manga reading order (M) */
    int         page_flip_fx;     /* 1=page flip transition (A) */
    int         page_flip_spread_only; /* 1=only animate page flip in 2-page spread mode (default 1) */
    int         page_flip_dur_ms; /* Page flip animation duration in ms (default 520) */
    int         color_mgmt;       /* 1=ICC color management via mscms.dll */
    int         disk_thumb_cache; /* 1=persistent disk thumbnail cache in cache\ */
    wchar_t     curve_file[MAX_PATH];
    wchar_t     select_folder[MAX_PATH]; /* Destination folder for Keep/Move (default "_selected") */
    wchar_t     susie_dir[MAX_PATH];     /* Optional extra Susie plugin / 7z.dll folder */
    int         decoder_order;           /* DECODER_ORDER_* */
    wchar_t     susie_priority[512];     /* Comma-separated preferred *.sph list */
    wchar_t     susie_exclude[512];      /* Comma-separated excluded *.sph list */
    wchar_t     susie_ext_rules[2048];   /* Pipe-separated "plugin.sph=*.ext;..." rules */
    wchar_t     ext_app[3][MAX_PATH];
    wchar_t     ext_app_name[3][64];

    /* ZIP archive browsing state */
    ZipArchive *zip_arc;
    wchar_t     zip_path[MAX_PATH * 2];
    int         spread_showing_two;

    /* Session-only recursive subfolder scan (U) & focus peaking (H) & help (F1) */
    int         include_subfolders;
    wchar_t     scan_root[MAX_PATH * 2];
    int         focus_peaking;    /* 1=highlight sharp in-focus edges in red (H) */
    int         help_overlay;     /* 1=show centered one-key help card (F1 / ?) */

    /* Quick image editing, interactive crop, tilt, line/pen/fill/text tools */
    LoadedImage undo_img;
    int         has_undo;
    int         straighten_mode;
    int         straighten_dragging;
    POINT       straighten_p0;
    POINT       straighten_p1;
    int         edit_tool;
    int         edit_dragging;
    POINT       edit_p0;
    POINT       edit_p1;
    POINT       edit_last_img;
    COLORREF    edit_color;
    COLORREF    edit_custom_colors[16];
    int         edit_thickness;
    int         edit_font_px;
    RECT        ebar_rects[EBAR_COUNT];
    RECT        ebar_bar_rect;
    int         ebar_hover;
    int         crop_x0, crop_y0, crop_x1, crop_y1;
    int         crop_drag_mode;
    int         crop_orig_x0, crop_orig_y0, crop_orig_x1, crop_orig_y1;

    /* Page-flip transition snapshot */
    LoadedImage flip_prev;
    double      flip_start_ms;
    int         flip_dir;         /* +1 or -1 */
    int         flip_active;

    /* Brief toast notification */
    wchar_t     toast_text[128];
    double      toast_until_ms;

    /* Tournament comparison mode (V) */
    int          tour_active;
    int         *tour_pool;       /* dir_entries indices in current round */
    int          tour_pool_cnt;
    int         *tour_next;       /* winners advancing to next round */
    int          tour_next_cnt;
    int          tour_pos;        /* current pair start index in tour_pool (0, 2, 4...) */
    int          tour_round;      /* 1-based round number */
    int          tour_champ_mode; /* 1=champion stay-on-screen (default), 0=round pairs */
    int          tour_champ_left; /* active left index in champion mode */
    int          tour_champ_right;/* active right index in champion mode */
    int          tour_solo_side;  /* -1=2-up compare, 0=solo left, 1=solo right */
    int          tour_lock_side;  /* -1=none, 0=left locked, 1=right locked */
    int          tour_locked_idx; /* dir_entries index pinned by lock */
    TourHistory *tour_hist;
    int          tour_hist_cnt;
    int          tour_hist_cap;
    LoadedImage  tour_left_img;
    LoadedImage  tour_right_img;
    int          tour_loaded_idx[2]; /* cached dir_index for left/right to skip reload */
    ExifSummary  tour_exif[2];
    uint8_t     *tour_left_fx;
    uint8_t     *tour_right_fx;
    RECT         tour_left_rect;
    RECT         tour_right_rect;
    RECT         tour_img_boxes[2];  /* 0=left img viewport, 1=right img viewport */
    RECT         tour_lock_rects[2]; /* 0=left LOCK btn, 1=right LOCK btn */
    RECT         tour_move_rects[2]; /* 0=left Move btn, 1=right Move btn */
    int          tour_hover_side; /* -1=none, 0=left, 1=right */
    int          tour_hover_btn;  /* -1=none, 0=L-lock, 1=R-lock, 2=L-move, 3=R-move */
    double       tour_zoom;       /* 1.0=fit to card, up to 12.0 (synced L+R) */
    double       tour_pan_x;      /* normalized pan [-0.5..+0.5] */
    double       tour_pan_y;
    int          tour_loupe_active; /* 1=Shift/Right-hold instant loupe */
    int          tour_loupe_src;    /* 1=Shift key, 2=Right button */
    int          tour_loupe_pct;    /* Loupe scale in % of 1:1 pixels (50..400, default 100) */
    double       tour_loupe_saved_zoom;
    double       tour_loupe_saved_pan_x;
    double       tour_loupe_saved_pan_y;
    int          tour_dragging;
    int          tour_drag_side;
    int          tour_drag_moved;
    POINT        tour_drag_start;
    double       tour_drag_pan_x0;
    double       tour_drag_pan_y0;

    /* Justified Gallery thumbnail view (Tab) */
    int          gal_active;
    int          gal_row_h;       /* target row height / tile size in px (80..360, default 180) */
    int          gal_tile_mode;   /* 0=justified aspect-fit, 1=square cover tiles (crop edges) */
    int          gal_group_mode;  /* GAL_GRP_* */
    int          gal_scroll_y;
    int          gal_total_h;
    int          gal_focus;       /* display-order index (0..gal_tile_cnt-1) */
    int          gal_hover;       /* display-order index or -1 */
    int          gal_anchor;
    int          gal_sb_dragging;
    int          gal_sb_drag_y0;
    int          gal_sb_scroll0;
    int          gal_sz_dragging; /* 1=dragging thumbnail size slider */
    RECT         gal_sb_track;
    RECT         gal_sb_thumb;
    RECT         gal_mode_btn_rect;
    RECT         gal_sort_btn_rect;
    RECT         gal_grp_btn_rect;
    RECT         gal_sz_bar_rect;
    RECT         gal_sz_track_rect;
    GalTile     *gal_tiles;
    int          gal_tile_cnt;
    GalHeader   *gal_headers;
    int          gal_hdr_cnt;
    float       *gal_aspects;
    int          gal_aspect_cnt;
    uint8_t     *gal_sel;
    int          gal_sel_cnt;
    int          gal_dirty;
    double       gal_last_paint_ms;
    int          gal_layout_dirty;
    int          gal_layout_cw;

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
    int         short_fit_active; /* 1=Shift-hold fit-to-short-side preview */
    int         short_fit_mx;
    int         short_fit_my;
    int         short_fit_kb_lock; /* 1=ignore tiny WM_MOUSEMOVE jitter during Shift+arrow */
    int         short_fit_last_mx;
    int         short_fit_last_my;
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
    int         hud_pinned;       /* 1=keep bottom seek bar & HUD always visible */
    int         top_bar_visible;
    double      hud_last_active_ms;
    double      strip_anim_start_ms;
    int         hud_hover_btn;
    int         strip_hover_slot; /* -1 or index into strip_items */
    RECT        hud_bar_rect;
    RECT        hud_btn_rects[HUD_COUNT];
    RECT        seek_bar_rect;
    RECT        seek_track_rect;
    RECT        seek_pin_rect;
    RECT        seek_exit_rect;
    int         seek_dragging;
    int         seek_preview_idx;
    int         seek_hover;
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
    g_app.spread_mode     = 0;
    g_app.auto_spread_archive = 0;
    g_app.spread_auto_saved = -1;
    g_app.manga_rtl       = 1;
    g_app.page_flip_fx    = 1;
    g_app.page_flip_spread_only = 1;
    g_app.page_flip_dur_ms = 520;
    g_app.tour_loupe_pct  = 100;
    g_app.gal_row_h       = 180;
    g_app.gal_hover       = -1;
    g_app.gal_focus       = 0;
    g_app.gal_anchor      = -1;
    g_app.color_mgmt      = 1;
    color_mgmt_set_enabled(1);
    g_app.disk_thumb_cache = 1;
    img_cache_set_disk_cache(1);
    g_app.curve_file[0]   = L'\0';
    wcscpy(g_app.select_folder, L"_selected");
    memset(g_app.ext_app, 0, sizeof(g_app.ext_app));
    memset(g_app.ext_app_name, 0, sizeof(g_app.ext_app_name));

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
    g_app.hud_pinned = GetPrivateProfileIntW(L"picathunder", L"HudPinned", 0, ini) ? 1 : 0;
    g_app.info_overlay    = GetPrivateProfileIntW(L"picathunder", L"InfoOverlay", 0, ini) ? 1 : 0;
    g_app.pseudo4_enabled = GetPrivateProfileIntW(L"picathunder", L"Pseudo4Color", 0, ini) ? 1 : 0;
    g_app.spread_mode     = GetPrivateProfileIntW(L"picathunder", L"SpreadMode", 0, ini) ? 1 : 0;
    g_app.auto_spread_archive = GetPrivateProfileIntW(L"picathunder", L"AutoSpreadArchive", 0, ini) ? 1 : 0;
    g_app.manga_rtl       = GetPrivateProfileIntW(L"picathunder", L"MangaRTL", 1, ini) ? 1 : 0;
    g_app.page_flip_fx    = GetPrivateProfileIntW(L"picathunder", L"PageFlipEffect", 1, ini) ? 1 : 0;
    g_app.page_flip_spread_only = GetPrivateProfileIntW(L"picathunder", L"PageFlipSpreadOnly", 1, ini) ? 1 : 0;
    {
        int d = (int)GetPrivateProfileIntW(L"picathunder", L"PageFlipDurationMs", 520, ini);
        if (d < 100) d = 100;
        if (d > 2000) d = 2000;
        g_app.page_flip_dur_ms = d;
    }
    {
        int lp = (int)GetPrivateProfileIntW(L"picathunder", L"LoupeScalePct", 100, ini);
        if (lp < 50) lp = 50;
        if (lp > 400) lp = 400;
        g_app.tour_loupe_pct = lp;
    }
    g_app.color_mgmt      = GetPrivateProfileIntW(L"picathunder", L"ColorManagement", 1, ini) ? 1 : 0;
    color_mgmt_set_enabled(g_app.color_mgmt);
    g_app.disk_thumb_cache = GetPrivateProfileIntW(L"picathunder", L"DiskThumbCache", 1, ini) ? 1 : 0;
    img_cache_set_disk_cache(g_app.disk_thumb_cache);
    GetPrivateProfileStringW(L"picathunder", L"CurveFile", L"", g_app.curve_file, MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"SelectFolder", L"_selected", g_app.select_folder, MAX_PATH, ini);
    if (!g_app.select_folder[0]) wcscpy(g_app.select_folder, L"_selected");
    GetPrivateProfileStringW(L"picathunder", L"SusiePluginDir", L"", g_app.susie_dir, MAX_PATH, ini);
    g_app.decoder_order = (int)GetPrivateProfileIntW(L"picathunder", L"DecoderOrder", 0, ini);
    if (g_app.decoder_order < 0 || g_app.decoder_order > DECODER_ORDER_MAX)
        g_app.decoder_order = 0;
    GetPrivateProfileStringW(L"picathunder", L"SusiePriority", L"", g_app.susie_priority, 512, ini);
    GetPrivateProfileStringW(L"picathunder", L"SusieExclude",  L"", g_app.susie_exclude,  512, ini);
    GetPrivateProfileStringW(L"picathunder", L"SusieExtRules", L"", g_app.susie_ext_rules, 2048, ini);
    img_loader_set_susie_dir(g_app.susie_dir);
    img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
    zip_reader_set_dll_dir(g_app.susie_dir);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp1", L"", g_app.ext_app[0], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp1Name", L"\u5916\u90E8\u30BD\u30D5\u30C81", g_app.ext_app_name[0], 64, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp2", L"", g_app.ext_app[1], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp2Name", L"\u5916\u90E8\u30BD\u30D5\u30C82", g_app.ext_app_name[1], 64, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp3", L"", g_app.ext_app[2], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp3Name", L"\u5916\u90E8\u30BD\u30D5\u30C83", g_app.ext_app_name[2], 64, ini);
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
    if ((!g_app.pseudo4_enabled && !g_app.focus_peaking) || !g_app.has_image || !g_app.loaded.bgr)
        return;
    {
        size_t bytes = (size_t)g_app.loaded.stride * (size_t)g_app.loaded.h;
        g_app.fx_bgr = (uint8_t *)malloc(bytes);
        if (g_app.fx_bgr) {
            if (g_app.pseudo4_enabled) {
                fx_curve_apply_bgr24(
                    &g_app.curve_lut, g_app.loaded.bgr, g_app.fx_bgr,
                    g_app.loaded.w, g_app.loaded.h, g_app.loaded.stride);
            } else {
                memcpy(g_app.fx_bgr, g_app.loaded.bgr, bytes);
            }
            if (g_app.focus_peaking) {
                fx_apply_focus_peaking_bgr24(
                    g_app.fx_bgr, g_app.fx_bgr,
                    g_app.loaded.w, g_app.loaded.h, g_app.loaded.stride);
            }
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
    WritePrivateProfileStringW(L"picathunder", L"HudPinned", g_app.hud_pinned ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"InfoOverlay", g_app.info_overlay ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"Pseudo4Color", g_app.pseudo4_enabled ? L"1" : L"0", ini);
    {
        int save_spread = (g_app.spread_auto_saved >= 0) ? g_app.spread_auto_saved : g_app.spread_mode;
        WritePrivateProfileStringW(L"picathunder", L"SpreadMode", save_spread ? L"1" : L"0", ini);
    }
    WritePrivateProfileStringW(L"picathunder", L"AutoSpreadArchive", g_app.auto_spread_archive ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"MangaRTL", g_app.manga_rtl ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipEffect", g_app.page_flip_fx ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipSpreadOnly", g_app.page_flip_spread_only ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.page_flip_dur_ms);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipDurationMs", num, ini);
    _snwprintf(num, 15, L"%d", g_app.tour_loupe_pct);
    WritePrivateProfileStringW(L"picathunder", L"LoupeScalePct", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"ColorManagement", g_app.color_mgmt ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"DiskThumbCache", g_app.disk_thumb_cache ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"CurveFile", g_app.curve_file, ini);
    WritePrivateProfileStringW(L"picathunder", L"SelectFolder", g_app.select_folder, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusiePluginDir", g_app.susie_dir, ini);
    _snwprintf(num, 15, L"%d", g_app.decoder_order);
    WritePrivateProfileStringW(L"picathunder", L"DecoderOrder", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusiePriority", g_app.susie_priority, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusieExclude",  g_app.susie_exclude,  ini);
    WritePrivateProfileStringW(L"picathunder", L"SusieExtRules", g_app.susie_ext_rules, ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp1", g_app.ext_app[0], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp2", g_app.ext_app[1], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp3", g_app.ext_app[2], ini);
}

/* -------------------------------------------------------------------------
 * Pseudo-translucent desktop backdrop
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

        /* Darken captured desktop to ~24% brightness for translucent dim */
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
        L"dng", L"cr2", L"cr3", L"crw", L"nef", L"nrw", L"arw", L"srf", L"sr2",
        L"orf", L"rw2", L"raf", L"pef", L"srw", L"3fr", L"mrw", L"rwl", L"raw"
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

static void gal_free_buffers(void)
{
    free(g_app.gal_tiles);   g_app.gal_tiles = NULL;   g_app.gal_tile_cnt = 0;
    free(g_app.gal_headers); g_app.gal_headers = NULL; g_app.gal_hdr_cnt = 0;
    free(g_app.gal_aspects); g_app.gal_aspects = NULL; g_app.gal_aspect_cnt = 0;
    free(g_app.gal_sel);     g_app.gal_sel = NULL;     g_app.gal_sel_cnt = 0;
    g_app.gal_total_h = 0;
    g_app.gal_hover = -1;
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
    gal_free_buffers();
}

static void schedule_prefetch(void)
{
    const wchar_t *jobs[6];
    int nj = 0;
    static const int normal_offsets[6] = { 1, -1, 2, -2, 3, -3 };
    static const int arc_offsets[6]    = { 1, 2, 3, 4, -1, -2 };
    const int *offsets = g_app.zip_arc ? arc_offsets : normal_offsets;
    int is_7z = zip_reader_is_7z(g_app.zip_arc);
    int k;

    if (g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    for (k = 0; k < 6; k++) {
        int idx;
        if (g_app.zip_arc) {
            /* Do not wrap around to the last page in archives (avoids full solid-archive scan) */
            idx = g_app.dir_index + offsets[k];
            if (idx < 0 || idx >= g_app.dir_count)
                continue;
        } else {
            idx = (g_app.dir_index + offsets[k] + g_app.dir_count * 4) % g_app.dir_count;
        }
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

    /* Schedule filmstrip thumbnails (skip inside archives since seek bar is used instead) */
    if (g_app.filmstrip_enabled && !g_app.zip_arc) {
        const wchar_t *tjobs[52];
        int nt = 0;
        int max_d = is_7z ? 4 : 25;
        int d;
        for (d = 0; d <= max_d && nt < 52; d++) {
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

static void scan_dir_recursive(
    const wchar_t *root_dir,
    const wchar_t *rel_prefix,
    const wchar_t *cur_file_path,
    int depth,
    int *cap,
    uint32_t *seed)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    const int MAX_SCAN_ENTRIES = 50000;
    const int MAX_SCAN_DEPTH   = 16;

    if (g_app.dir_count >= MAX_SCAN_ENTRIES)
        return;

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls%ls*", root_dir, rel_prefix);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do {
        if (g_app.dir_count >= MAX_SCAN_ENTRIES)
            break;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!g_app.include_subfolders || depth >= MAX_SCAN_DEPTH)
                continue;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT))
                continue;
            if (g_app.select_folder[0] && _wcsicmp(fd.cFileName, g_app.select_folder) == 0)
                continue;
            {
                wchar_t next_rel[MAX_PATH * 2];
                size_t need = wcslen(rel_prefix) + wcslen(fd.cFileName) + 2;
                if (need < MAX_PATH * 2) {
                    _snwprintf(next_rel, MAX_PATH * 2 - 1, L"%ls%ls\\", rel_prefix, fd.cFileName);
                    next_rel[MAX_PATH * 2 - 1] = L'\0';
                    scan_dir_recursive(root_dir, next_rel, cur_file_path, depth + 1, cap, seed);
                }
            }
            continue;
        }

        {
            wchar_t full[MAX_PATH * 2];
            wchar_t rel_name[MAX_PATH * 2];
            int is_cur;

            _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls%ls", root_dir, rel_prefix, fd.cFileName);
            full[MAX_PATH * 2 - 1] = L'\0';
            is_cur = (cur_file_path && _wcsicmp(full, cur_file_path) == 0);
            if (!is_cur && !is_candidate_file(fd.cFileName))
                continue;

            _snwprintf(rel_name, MAX_PATH * 2 - 1, L"%ls%ls", rel_prefix, fd.cFileName);
            rel_name[MAX_PATH * 2 - 1] = L'\0';

            if (g_app.dir_count >= *cap) {
                int new_cap = (*cap) * 2;
                DirEntry *ne = (DirEntry *)realloc(g_app.dir_entries, (size_t)new_cap * sizeof(DirEntry));
                if (!ne) break;
                g_app.dir_entries = ne;
                *cap = new_cap;
            }
            *seed = (*seed) * 1664525u + 1013904223u;
            {
                DirEntry *e = &g_app.dir_entries[g_app.dir_count];
                e->path = _wcsdup(full);
                e->name = _wcsdup(rel_name);
                e->size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
                e->mtime = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) |
                           (uint64_t)fd.ftLastWriteTime.dwLowDateTime;
                e->rand_key = *seed;
                if (e->path && e->name)
                    g_app.dir_count++;
                else {
                    free(e->path);
                    free(e->name);
                }
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static void build_dir_list(const wchar_t *file_path)
{
    wchar_t dir[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;
    int cap = 128;
    uint32_t seed = (uint32_t)GetTickCount();

    free_dir_list();

    base = basename_w(file_path);
    dlen = (size_t)(base - file_path);
    if (dlen >= MAX_PATH * 2 - 4)
        return;
    memcpy(dir, file_path, dlen * sizeof(wchar_t));
    dir[dlen] = L'\0';

    wcsncpy(g_app.scan_root, dir, MAX_PATH * 2 - 1);
    g_app.scan_root[MAX_PATH * 2 - 1] = L'\0';

    g_app.dir_entries = (DirEntry *)malloc((size_t)cap * sizeof(DirEntry));
    if (!g_app.dir_entries)
        return;

    scan_dir_recursive(dir, L"", file_path, 0, &cap, &seed);

    wcsncpy(g_app.cur_path, file_path, MAX_PATH * 2 - 1);
    g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';
    resort_dir_list();
}

static void wake_hud(void);
static void show_toast(const wchar_t *msg);

static void toggle_subfolders(void)
{
    wchar_t msg[128];
    if (!g_app.has_image || g_app.zip_arc) {
        show_toast(L"\u66F8\u5EAB\u95B2\u89A7\u4E2D\u306F\u4F7F\u7528\u3067\u304D\u307E\u305B\u3093");
        return;
    }
    g_app.include_subfolders = !g_app.include_subfolders;
    build_dir_list(g_app.cur_path);
    _snwprintf(msg, 127,
        g_app.include_subfolders
            ? L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B ON (%d\u679A)"
            : L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B OFF (%d\u679A)",
        g_app.dir_count);
    msg[127] = L'\0';
    show_toast(msg);
    wake_hud();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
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

static void show_toast(const wchar_t *msg)
{
    if (!msg) return;
    wcsncpy(g_app.toast_text, msg, 127);
    g_app.toast_text[127] = L'\0';
    g_app.toast_until_ms = now_ms() + 1400.0;
    if (g_app.hwnd)
        InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static const wchar_t *get_real_current_path(void)
{
    if (g_app.zip_arc && g_app.zip_path[0])
        return g_app.zip_path;
    return g_app.cur_path;
}

static const wchar_t *get_display_name(void)
{
    if (g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count &&
        g_app.dir_entries[g_app.dir_index].name) {
        if (g_app.include_subfolders)
            return g_app.dir_entries[g_app.dir_index].name;
        if (g_app.zip_arc)
            return basename_w(g_app.dir_entries[g_app.dir_index].name);
    }
    return basename_w(g_app.cur_path);
}

static void copy_current_path_to_clipboard(void)
{
    const wchar_t *p = get_real_current_path();
    size_t len;
    HGLOBAL hMem;
    wchar_t *dst;

    if (!p || !p[0]) return;
    len = wcslen(p) + 1;
    if (!OpenClipboard(g_app.hwnd)) return;
    EmptyClipboard();
    hMem = GlobalAlloc(GMEM_MOVEABLE, len * sizeof(wchar_t));
    if (hMem) {
        dst = (wchar_t *)GlobalLock(hMem);
        if (dst) {
            memcpy(dst, p, len * sizeof(wchar_t));
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
            show_toast(L"\u30D1\u30B9\u3092\u30B3\u30D4\u30FC\u3057\u307E\u3057\u305F"); /* パスをコピーしました */
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

static void reveal_in_explorer(void)
{
    const wchar_t *p = get_real_current_path();
    wchar_t args[MAX_PATH * 2 + 32];
    if (!p || !p[0]) return;
    _snwprintf(args, MAX_PATH * 2 + 31, L"/select,\"%ls\"", p);
    args[MAX_PATH * 2 + 31] = L'\0';
    ShellExecuteW(g_app.hwnd, L"open", L"explorer.exe", args, NULL, SW_SHOWNORMAL);
}

static void open_with_shell(void)
{
    const wchar_t *p = get_real_current_path();
    if (!p || !p[0]) return;
    ShellExecuteW(g_app.hwnd, L"open", p, NULL, NULL, SW_SHOWNORMAL);
}

static int move_file_to_select_folder(const wchar_t *src_path, wchar_t *out_dest, size_t out_cap)
{
    wchar_t dst_dir[MAX_PATH * 2];
    wchar_t dst_path[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;

    if (!src_path || !src_path[0] || wcsncmp(src_path, L"zip://", 6) == 0)
        return 0;

    base = basename_w(src_path);
    if (!base || !base[0]) return 0;

    /* Absolute path if SelectFolder contains ':' or starts with '\\' */
    if ((g_app.select_folder[0] && g_app.select_folder[1] == L':') ||
        g_app.select_folder[0] == L'\\' || g_app.select_folder[0] == L'/') {
        wcsncpy(dst_dir, g_app.select_folder, MAX_PATH * 2 - 2);
        dst_dir[MAX_PATH * 2 - 2] = L'\0';
    } else if (g_app.include_subfolders && g_app.scan_root[0]) {
        dlen = wcslen(g_app.scan_root);
        if (dlen + wcslen(g_app.select_folder) + 4 >= MAX_PATH * 2) return 0;
        memcpy(dst_dir, g_app.scan_root, dlen * sizeof(wchar_t));
        dst_dir[dlen] = L'\0';
        wcscat(dst_dir, g_app.select_folder);
    } else {
        dlen = (size_t)(base - src_path);
        if (dlen + wcslen(g_app.select_folder) + 4 >= MAX_PATH * 2) return 0;
        memcpy(dst_dir, src_path, dlen * sizeof(wchar_t));
        dst_dir[dlen] = L'\0';
        wcscat(dst_dir, g_app.select_folder);
    }

    CreateDirectoryW(dst_dir, NULL);

    _snwprintf(dst_path, MAX_PATH * 2 - 1, L"%ls\\%ls", dst_dir, base);
    dst_path[MAX_PATH * 2 - 1] = L'\0';

    /* Avoid overwriting existing file by appending _1, _2... */
    if (GetFileAttributesW(dst_path) != INVALID_FILE_ATTRIBUTES) {
        const wchar_t *dot = wcsrchr(base, L'.');
        wchar_t stem[MAX_PATH];
        const wchar_t *ext = dot ? dot : L"";
        size_t slen = dot ? (size_t)(dot - base) : wcslen(base);
        int n;
        if (slen >= MAX_PATH) slen = MAX_PATH - 1;
        memcpy(stem, base, slen * sizeof(wchar_t));
        stem[slen] = L'\0';
        for (n = 1; n < 1000; n++) {
            _snwprintf(dst_path, MAX_PATH * 2 - 1, L"%ls\\%ls_%d%ls", dst_dir, stem, n, ext);
            dst_path[MAX_PATH * 2 - 1] = L'\0';
            if (GetFileAttributesW(dst_path) == INVALID_FILE_ATTRIBUTES)
                break;
        }
    }

    if (!MoveFileExW(src_path, dst_path, MOVEFILE_COPY_ALLOWED))
        return 0;

    if (out_dest && out_cap > 0) {
        wcsncpy(out_dest, dst_path, out_cap - 1);
        out_dest[out_cap - 1] = L'\0';
    }
    return 1;
}

static int load_image_file(const wchar_t *path, int rebuild_dir);

static void move_current_to_select_folder(void)
{
    wchar_t moved_path[MAX_PATH * 2];
    int old_idx = g_app.dir_index;

    if (!g_app.has_image || g_app.zip_arc) {
        show_toast(L"\u66F8\u5EAB\u5185\u30D5\u30A1\u30A4\u30EB\u306F\u79FB\u52D5\u3067\u304D\u307E\u305B\u3093");
        return;
    }

    if (!move_file_to_select_folder(g_app.cur_path, moved_path, MAX_PATH * 2)) {
        show_toast(L"\u9078\u5B9A\u30D5\u30A9\u30EB\u30C0\u3078\u306E\u79FB\u52D5\u306B\u5931\u6557\u3057\u307E\u3057\u305F");
        return;
    }

    /* Remove entry from dir_entries and advance to next */
    if (old_idx >= 0 && old_idx < g_app.dir_count) {
        free(g_app.dir_entries[old_idx].path);
        free(g_app.dir_entries[old_idx].name);
        if (old_idx < g_app.dir_count - 1) {
            memmove(&g_app.dir_entries[old_idx], &g_app.dir_entries[old_idx + 1],
                    (size_t)(g_app.dir_count - 1 - old_idx) * sizeof(DirEntry));
        }
        g_app.dir_count--;
        if (g_app.dir_count == 0) {
            g_app.dir_index = -1;
            g_app.has_image = 0;
            img_loader_free(&g_app.loaded);
        } else {
            int next_idx = (old_idx < g_app.dir_count) ? old_idx : (g_app.dir_count - 1);
            load_image_file(g_app.dir_entries[next_idx].path, 0);
        }
    }

    {
        wchar_t msg[128];
        _snwprintf(msg, 127, L"%ls \u3078\u79FB\u52D5: %ls", g_app.select_folder, basename_w(moved_path));
        msg[127] = L'\0';
        show_toast(msg);
    }
}

static void launch_external_app(int slot)
{
    const wchar_t *p = get_real_current_path();
    wchar_t args[MAX_PATH * 2 + 16];
    if (slot < 0 || slot >= 3 || !g_app.ext_app[slot][0] || !p || !p[0]) {
        show_toast(L"picathunder.ini \u306B ExternalApp \u3092\u8A2D\u5B9A\u3057\u3066\u304F\u3060\u3055\u3044");
        return;
    }
    _snwprintf(args, MAX_PATH * 2 + 15, L"\"%ls\"", p);
    args[MAX_PATH * 2 + 15] = L'\0';
    ShellExecuteW(g_app.hwnd, L"open", g_app.ext_app[slot], args, NULL, SW_SHOWNORMAL);
}

static int is_zip_ext_w(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    static const wchar_t *const exts[] = {
        L"zip", L"cbz", L"rar", L"cbr", L"7z", L"cb7", L"tar", L"cbt", L"lzh", L"lha"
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

static int is_zip_image_ext_w(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    const wchar_t *base = basename_w(name);
    static const wchar_t *const exts[] = {
        L"jpg", L"jpeg", L"jpe", L"jfif", L"png", L"bmp", L"dib",
        L"gif", L"webp", L"tif", L"tiff", L"ico", L"avif", L"heic", L"heif", L"jxl"
    };
    size_t i;
    if (!dot || !dot[1]) return 0;
    if (wcsstr(name, L"__MACOSX") != NULL) return 0;
    if (base && base[0] == L'.') return 0;
    dot++;
    for (i = 0; i < sizeof(exts) / sizeof(exts[0]); i++) {
        if (_wcsicmp(dot, exts[i]) == 0)
            return 1;
    }
    return 0;
}

static void close_active_zip(void)
{
    if (g_app.zip_arc) {
        img_cache_clear();
        img_loader_set_zip(NULL);
        zip_reader_close(g_app.zip_arc);
        g_app.zip_arc = NULL;
        g_app.zip_path[0] = L'\0';
        if (g_app.spread_auto_saved >= 0) {
            g_app.spread_mode = g_app.spread_auto_saved;
            g_app.spread_auto_saved = -1;
        }
    }
}

static int open_zip_archive_list(const wchar_t *zip_file)
{
    ZipArchive *z = zip_reader_open(zip_file);
    size_t n, i;
    int cap = 128;
    uint32_t seed = (uint32_t)GetTickCount();

    if (!z) return 0;
    n = zip_reader_count(z);
    if (n == 0) {
        zip_reader_close(z);
        return 0;
    }

    close_active_zip();
    free_dir_list();

    g_app.dir_entries = (DirEntry *)malloc((size_t)cap * sizeof(DirEntry));
    if (!g_app.dir_entries) {
        zip_reader_close(z);
        return 0;
    }

    for (i = 0; i < n; i++) {
        const ZipEntry *e = zip_reader_get(z, i);
        wchar_t vpath[64];
        if (!e || e->is_dir || e->is_encrypted || !e->path || !is_zip_image_ext_w(e->path))
            continue;
        if (g_app.dir_count >= cap) {
            cap *= 2;
            DirEntry *ne = (DirEntry *)realloc(g_app.dir_entries, (size_t)cap * sizeof(DirEntry));
            if (!ne) break;
            g_app.dir_entries = ne;
        }
        _snwprintf(vpath, 63, L"zip://%zu", i);
        vpath[63] = L'\0';
        seed = seed * 1664525u + 1013904223u;
        {
            DirEntry *de = &g_app.dir_entries[g_app.dir_count];
            de->path = _wcsdup(vpath);
            de->name = _wcsdup(e->path);
            de->size = e->uncomp_size;
            de->mtime = (uint64_t)i;
            de->rand_key = seed;
            if (de->path && de->name)
                g_app.dir_count++;
            else {
                free(de->path);
                free(de->name);
            }
        }
    }

    if (g_app.dir_count == 0) {
        free_dir_list();
        zip_reader_close(z);
        return 0;
    }

    g_app.zip_arc = z;
    wcsncpy(g_app.zip_path, zip_file, MAX_PATH * 2 - 1);
    g_app.zip_path[MAX_PATH * 2 - 1] = L'\0';
    img_loader_set_zip(z);
    img_cache_clear();
    if (g_app.auto_spread_archive && !g_app.spread_mode) {
        if (g_app.spread_auto_saved < 0)
            g_app.spread_auto_saved = g_app.spread_mode;
        g_app.spread_mode = 1;
    }

    qsort(g_app.dir_entries, (size_t)g_app.dir_count, sizeof(DirEntry), cmp_dir_entry);
    g_app.dir_index = 0;
    return 1;
}

/* Composes two portrait pages side-by-side with center spine shadow */
static int compose_spread_images(const LoadedImage *a, const LoadedImage *b, int rtl, LoadedImage *out)
{
    const LoadedImage *left  = rtl ? b : a;
    const LoadedImage *right = rtl ? a : b;
    int th = (left->h > right->h) ? left->h : right->h;
    int lw = (int)((double)left->w  * (double)th / (double)left->h  + 0.5);
    int rw = (int)((double)right->w * (double)th / (double)right->h + 0.5);
    int tw = lw + rw;
    int stride = (tw * 3 + 3) & ~3;
    uint8_t *bgr;
    int y, x, shadow_w;

    memset(out, 0, sizeof(*out));
    if (lw < 1 || rw < 1 || th < 1 || tw > 8192)
        return 0;

    bgr = (uint8_t *)malloc((size_t)stride * (size_t)th);
    if (!bgr) return 0;

    for (y = 0; y < th; y++) {
        int sy_l = (int)(((int64_t)y * left->h)  / th);
        int sy_r = (int)(((int64_t)y * right->h) / th);
        const uint8_t *rl = left->bgr  + (size_t)sy_l * (size_t)left->stride;
        const uint8_t *rr = right->bgr + (size_t)sy_r * (size_t)right->stride;
        uint8_t *drow = bgr + (size_t)y * (size_t)stride;

        for (x = 0; x < lw; x++) {
            int sx = (int)(((int64_t)x * left->w) / lw);
            drow[x * 3 + 0] = rl[sx * 3 + 0];
            drow[x * 3 + 1] = rl[sx * 3 + 1];
            drow[x * 3 + 2] = rl[sx * 3 + 2];
        }
        for (x = 0; x < rw; x++) {
            int sx = (int)(((int64_t)x * right->w) / rw);
            int dx = lw + x;
            drow[dx * 3 + 0] = rr[sx * 3 + 0];
            drow[dx * 3 + 1] = rr[sx * 3 + 1];
            drow[dx * 3 + 2] = rr[sx * 3 + 2];
        }
        if (tw * 3 < stride)
            memset(drow + tw * 3, 0, (size_t)(stride - tw * 3));
    }

    /* Subtle center spine crease shadow */
    shadow_w = (lw < rw ? lw : rw) / 8;
    if (shadow_w > 36) shadow_w = 36;
    if (shadow_w < 8)  shadow_w = 8;
    for (y = 0; y < th; y++) {
        uint8_t *drow = bgr + (size_t)y * (size_t)stride;
        int d;
        for (d = 0; d < shadow_w; d++) {
            double t = (double)d / (double)shadow_w;
            /* Smooth quadratic falloff: 62% brightness at spine -> 100% outward */
            uint32_t mul = (uint32_t)((0.62 + 0.38 * (1.0 - (1.0 - t) * (1.0 - t))) * 256.0 + 0.5);
            int lx = lw - 1 - d;
            int rx = lw + d;
            if (lx >= 0) {
                drow[lx * 3 + 0] = (uint8_t)((drow[lx * 3 + 0] * mul) >> 8);
                drow[lx * 3 + 1] = (uint8_t)((drow[lx * 3 + 1] * mul) >> 8);
                drow[lx * 3 + 2] = (uint8_t)((drow[lx * 3 + 2] * mul) >> 8);
            }
            if (rx < tw) {
                drow[rx * 3 + 0] = (uint8_t)((drow[rx * 3 + 0] * mul) >> 8);
                drow[rx * 3 + 1] = (uint8_t)((drow[rx * 3 + 1] * mul) >> 8);
                drow[rx * 3 + 2] = (uint8_t)((drow[rx * 3 + 2] * mul) >> 8);
            }
        }
    }

    out->w = tw;
    out->h = th;
    out->stride = stride;
    out->bgr = bgr;
    _snwprintf(out->source_info, 127, L"%ls (2P)", a->source_info);
    out->source_info[127] = L'\0';
    return 1;
}

static void save_flip_snapshot(int dir)
{
    img_loader_free(&g_app.flip_prev);
    g_app.flip_active = 0;
    if (!g_app.page_flip_fx || (g_app.page_flip_spread_only && !g_app.spread_mode) ||
        !g_app.has_image || !g_app.loaded.bgr || g_app.thunder_enabled)
        return;

    {
        const uint8_t *src = ((g_app.pseudo4_enabled || g_app.focus_peaking) && g_app.fx_bgr) ? g_app.fx_bgr : g_app.loaded.bgr;
        size_t bytes = (size_t)g_app.loaded.stride * (size_t)g_app.loaded.h;
        uint8_t *copy = (uint8_t *)malloc(bytes);
        if (!copy) return;
        memcpy(copy, src, bytes);
        g_app.flip_prev.w = g_app.loaded.w;
        g_app.flip_prev.h = g_app.loaded.h;
        g_app.flip_prev.stride = g_app.loaded.stride;
        g_app.flip_prev.bgr = copy;
        g_app.flip_start_ms = now_ms();
        g_app.flip_dir = dir;
        g_app.flip_active = 1;
    }
}

static void update_title(void)
{
    wchar_t title[512];
    if (!g_app.has_image) {
        SetWindowTextW(g_app.hwnd, L"PICathunder");
        return;
    }
    if (g_app.zip_arc && g_app.zip_path[0]) {
        _snwprintf(title, 511, L"[\u66F8\u5EAB: %ls] %ls (%d/%d) [%dx%d]%ls - PICathunder",
            basename_w(g_app.zip_path),
            get_display_name(),
            g_app.dir_index + 1,
            g_app.dir_count > 0 ? g_app.dir_count : 1,
            g_app.loaded.w, g_app.loaded.h,
            g_app.spread_showing_two ? L" [2P]" : L"");
    } else {
        _snwprintf(title, 511, L"%ls (%d/%d) [%dx%d]%ls - PICathunder",
            get_display_name(),
            g_app.dir_index + 1,
            g_app.dir_count > 0 ? g_app.dir_count : 1,
            g_app.loaded.w, g_app.loaded.h,
            g_app.spread_showing_two ? L" [2P]" : L"");
    }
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
    const wchar_t *load_path = path;
    int just_opened_archive = 0;

    /* If user opens an archive file directly, browse pages inside it */
    if (rebuild_dir && is_zip_ext_w(path)) {
        if (open_zip_archive_list(path)) {
            int i, loaded_ok = 0;
            for (i = 0; i < g_app.dir_count; i++) {
                if (img_cache_load(g_app.dir_entries[i].path, &tmp)) {
                    load_path = g_app.dir_entries[i].path;
                    loaded_ok = 1;
                    break;
                }
            }
            if (!loaded_ok) {
                close_active_zip();
                build_dir_list(path);
                return 0;
            }
            rebuild_dir = 0;
            just_opened_archive = 1;
            goto loaded_image_ok;
        }
    } else if (rebuild_dir && wcsncmp(path, L"zip://", 6) != 0) {
        close_active_zip();
    }

    if (!img_cache_load(load_path, &tmp))
        return 0;

loaded_image_ok:
    if (rebuild_dir)
        build_dir_list(load_path);

    /* Ensure cur_path & dir_index are aligned before checking spread partner */
    wcsncpy(g_app.cur_path, load_path, MAX_PATH * 2 - 1);
    g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';
    {
        int i;
        for (i = 0; i < g_app.dir_count; i++) {
            if (_wcsicmp(g_app.dir_entries[i].path, load_path) == 0) {
                g_app.dir_index = i;
                break;
            }
        }
    }

    /* Manga 2-page spread composition (skip if current or next page is landscape) */
    g_app.spread_showing_two = 0;
    if (g_app.spread_mode && tmp.w <= tmp.h &&
        g_app.dir_index >= 0 && g_app.dir_index + 1 < g_app.dir_count) {
        LoadedImage next_img;
        if (img_cache_load(g_app.dir_entries[g_app.dir_index + 1].path, &next_img)) {
            if (next_img.w <= next_img.h) {
                LoadedImage combined;
                if (compose_spread_images(&tmp, &next_img, g_app.manga_rtl, &combined)) {
                    img_loader_free(&tmp);
                    tmp = combined;
                    g_app.spread_showing_two = 1;
                }
            }
            img_loader_free(&next_img);
        }
    }

    pic_thunder_free(&g_app.thunder);
    img_loader_free(&g_app.loaded);
    img_loader_free(&g_app.undo_img);
    g_app.has_undo = 0;
    g_app.straighten_mode = 0;
    g_app.straighten_dragging = 0;
    g_app.edit_tool = EDIT_TOOL_NONE;
    g_app.edit_dragging = 0;
    g_app.crop_drag_mode = 0;

    g_app.loaded = tmp;
    g_app.has_image = 1;

    {
        const wchar_t *stat_path = get_real_current_path();
        WIN32_FILE_ATTRIBUTE_DATA fad;
        g_app.cur_file_size = 0;
        memset(&g_app.cur_file_mtime, 0, sizeof(g_app.cur_file_mtime));
        if (g_app.zip_arc && g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count) {
            g_app.cur_file_size = g_app.dir_entries[g_app.dir_index].size;
            memset(&g_app.cur_exif, 0, sizeof(g_app.cur_exif));
        } else if (GetFileAttributesExW(stat_path, GetFileExInfoStandard, &fad)) {
            g_app.cur_file_size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
            g_app.cur_file_mtime = fad.ftLastWriteTime;
            fx_read_jpeg_exif(stat_path, &g_app.cur_exif);
        }
    }

    rebuild_fx_buffer();
    reset_view_transform();
    if (g_app.flip_active)
        g_app.flip_start_ms = now_ms();
    start_or_skip_thunder();
    schedule_prefetch();

    update_title();
    if (just_opened_archive && g_app.zip_arc) {
        wchar_t msg[256];
        _snwprintf(msg, 255, L"\u66F8\u5EAB\u5185: %ls (%d\u30DA\u30FC\u30B8)  [Shift+BackSpace: \u30D5\u30A9\u30EB\u30C0\u3078\u623B\u308B]",
            basename_w(g_app.zip_path), g_app.dir_count);
        msg[255] = L'\0';
        show_toast(msg);
    } else if (!g_app.zip_arc && is_zip_ext_w(g_app.cur_path)) {
        wchar_t msg[256];
        _snwprintf(msg, 255, L"\u66F8\u5EAB\u306E\u8868\u7D19: %ls  [Enter: \u66F8\u5EAB\u306E\u4E2D\u306B\u5165\u308B]",
            basename_w(g_app.cur_path));
        msg[255] = L'\0';
        show_toast(msg);
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
    return 1;
}

static int cmp_wstr_natural(const void *pa, const void *pb)
{
    const wchar_t *a = *(const wchar_t *const *)pa;
    const wchar_t *b = *(const wchar_t *const *)pb;
    return natural_cmp_w(basename_w(a), basename_w(b));
}

static int open_adjacent_archive(int dir, int open_at_end, int ask_confirm)
{
    const wchar_t *ref_path = g_app.zip_arc ? g_app.zip_path : g_app.cur_path;
    wchar_t folder[MAX_PATH * 2];
    wchar_t pattern[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    wchar_t **list = NULL;
    int count = 0, cap = 32, i, cur = -1, target;
    wchar_t target_path[MAX_PATH * 2];

    if (!ref_path || !ref_path[0])
        return 0;

    base = basename_w(ref_path);
    dlen = (size_t)(base - ref_path);
    if (dlen >= MAX_PATH * 2 - 4)
        return 0;
    memcpy(folder, ref_path, dlen * sizeof(wchar_t));
    folder[dlen] = L'\0';

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*", folder);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return 0;

    list = (wchar_t **)malloc((size_t)cap * sizeof(wchar_t *));
    if (!list) {
        FindClose(hFind);
        return 0;
    }

    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        if (!is_zip_ext_w(fd.cFileName))
            continue;
        if (count >= cap) {
            int ncap = cap * 2;
            wchar_t **nl = (wchar_t **)realloc(list, (size_t)ncap * sizeof(wchar_t *));
            if (!nl) break;
            list = nl;
            cap = ncap;
        }
        {
            wchar_t full[MAX_PATH * 2];
            _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", folder, fd.cFileName);
            full[MAX_PATH * 2 - 1] = L'\0';
            list[count] = _wcsdup(full);
            if (list[count]) count++;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    if (count == 0) {
        free(list);
        return 0;
    }

    qsort(list, (size_t)count, sizeof(wchar_t *), cmp_wstr_natural);

    for (i = 0; i < count; i++) {
        if (_wcsicmp(list[i], ref_path) == 0) {
            cur = i;
            break;
        }
    }

    if (cur < 0) {
        target = (dir > 0) ? 0 : (count - 1);
    } else {
        target = cur + (dir > 0 ? 1 : -1);
    }

    if (target < 0 || target >= count) {
        for (i = 0; i < count; i++) free(list[i]);
        free(list);
        return 0;
    }

    wcsncpy(target_path, list[target], MAX_PATH * 2 - 1);
    target_path[MAX_PATH * 2 - 1] = L'\0';
    for (i = 0; i < count; i++) free(list[i]);
    free(list);

    if (ask_confirm) {
        wchar_t qmsg[512];
        _snwprintf(qmsg, 511, L"%ls\u3078\u79FB\u52D5\u3057\u307E\u3059\u304B\uFF1F\n\n%ls",
            dir > 0 ? L"\u6B21\u306E\u66F8\u5EAB" : L"\u524D\u306E\u66F8\u5EAB",
            basename_w(target_path));
        qmsg[511] = L'\0';
        if (MessageBoxW(g_app.hwnd, qmsg, L"PICathunder", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return -1;
    }

    if (!load_image_file(target_path, 1))
        return 0;

    if (open_at_end && g_app.dir_count > 1) {
        int last_idx = g_app.dir_count - 1;
        if (g_app.spread_mode && last_idx >= 1)
            last_idx = g_app.dir_count - 2;
        load_image_file(g_app.dir_entries[last_idx].path, 0);
    }

    {
        wchar_t msg[512];
        _snwprintf(msg, 511, L"%ls\u3078\u5207\u308A\u66FF\u3048\u307E\u3057\u305F\u3002\n\n%ls (%d\u30DA\u30FC\u30B8)",
            dir > 0 ? L"\u6B21\u306E\u66F8\u5EAB" : L"\u524D\u306E\u66F8\u5EAB",
            basename_w(target_path), g_app.dir_count);
        msg[511] = L'\0';
        if (!ask_confirm)
            MessageBoxW(g_app.hwnd, msg, L"PICathunder", MB_OK | MB_ICONINFORMATION);
        else
            show_toast(basename_w(target_path));
    }
    return 1;
}

static void gal_open(void);

static void exit_zip_to_parent_folder(void)
{
    wchar_t zpath[MAX_PATH * 2];
    if (!g_app.zip_arc || !g_app.zip_path[0])
        return;

    wcsncpy(zpath, g_app.zip_path, MAX_PATH * 2 - 1);
    zpath[MAX_PATH * 2 - 1] = L'\0';
    close_active_zip();

    build_dir_list(zpath);
    if (g_app.dir_count > 0) {
        int idx = (g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count) ? g_app.dir_index : 0;
        load_image_file(g_app.dir_entries[idx].path, 0);
        gal_open();
        show_toast(L"\u30D5\u30A9\u30EB\u30C0\u30AE\u30E3\u30E9\u30EA\u30FC\u3078\u623B\u308A\u307E\u3057\u305F");
        return;
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void navigate_dir_ex(int delta, int force_single)
{
    int step = 1;
    int target;
    int tried = 0;

    if (g_app.dir_count <= 1 || g_app.dir_index < 0) {
        if (g_app.zip_arc)
            open_adjacent_archive(delta > 0 ? 1 : -1, delta < 0 ? 1 : 0, 1);
        return;
    }

    if (!force_single && g_app.spread_mode) {
        if (delta > 0 && g_app.spread_showing_two)
            step = 2;
        else if (delta < 0)
            step = 2;
    }

    target = g_app.dir_index + (delta > 0 ? step : -step);
    if (g_app.zip_arc) {
        if (delta > 0 && target >= g_app.dir_count) {
            int r = open_adjacent_archive(1, 0, 1);
            if (r == 0)
                show_toast(L"\u66F8\u5EAB\u306E\u6700\u7D42\u30DA\u30FC\u30B8\u3067\u3059");
            return;
        } else if (delta < 0 && g_app.dir_index == 0) {
            int r = open_adjacent_archive(-1, 1, 1);
            if (r == 0)
                show_toast(L"\u66F8\u5EAB\u306E\u5148\u982D\u30DA\u30FC\u30B8\u3067\u3059");
            return;
        }
    }

    save_flip_snapshot(delta > 0 ? 1 : -1);
    if (target < 0) target = (g_app.dir_index == 0) ? (g_app.dir_count - 1) : 0;
    if (target >= g_app.dir_count) target = 0;

    while (tried < g_app.dir_count) {
        if (load_image_file(g_app.dir_entries[target].path, 0))
            return;
        target = (target + (delta > 0 ? 1 : -1) + g_app.dir_count) % g_app.dir_count;
        tried++;
    }
}

static void navigate_dir(int delta)
{
    navigate_dir_ex(delta, 0);
}

static void edit_push_undo(void)
{
    if (!g_app.has_image || !g_app.loaded.bgr) return;
    img_loader_free(&g_app.undo_img);
    g_app.has_undo = img_edit_clone(&g_app.loaded, &g_app.undo_img);
}

static void edit_finish(const wchar_t *toast_msg, int reset_view)
{
    pic_thunder_free(&g_app.thunder);
    g_app.thunder_active = 0;
    if (reset_view) reset_view_transform();
    rebuild_fx_buffer();
    update_title();
    if (toast_msg) show_toast(toast_msg);
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void edit_undo(void)
{
    if (!g_app.has_undo || !g_app.undo_img.bgr) {
        show_toast(L"\u623B\u305B\u308B\u7DE8\u96C6\u5C65\u6B74\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    img_loader_free(&g_app.loaded);
    g_app.loaded = g_app.undo_img;
    memset(&g_app.undo_img, 0, sizeof(g_app.undo_img));
    g_app.has_undo = 0;
    edit_finish(L"\u7DE8\u96C6\u3092\u5143\u306B\u623B\u3057\u307E\u3057\u305F", 1);
}

static double compute_straighten_angle(POINT p0, POINT p1, int *out_is_vert)
{
    double dx = (double)(p1.x - p0.x);
    double dy = (double)(p1.y - p0.y);
    if (fabs(dx) >= fabs(dy)) {
        if (dx < 0.0) { dx = -dx; dy = -dy; }
        if (out_is_vert) *out_is_vert = 0;
        return -atan2(dy, dx) * (180.0 / 3.14159265358979323846);
    } else {
        if (dy < 0.0) { dx = -dx; dy = -dy; }
        if (out_is_vert) *out_is_vert = 1;
        return atan2(dx, dy) * (180.0 / 3.14159265358979323846);
    }
}

static void screen_to_img_clamped(int sx, int sy, int *ox, int *oy)
{
    int dw = g_app.last_img_rect.right - g_app.last_img_rect.left;
    int dh = g_app.last_img_rect.bottom - g_app.last_img_rect.top;
    int ix = 0, iy = 0;
    if (dw > 0 && dh > 0 && g_app.loaded.w > 0 && g_app.loaded.h > 0) {
        ix = (int)floor(((double)(sx - g_app.last_img_rect.left) / (double)dw) * (double)g_app.loaded.w);
        iy = (int)floor(((double)(sy - g_app.last_img_rect.top)  / (double)dh) * (double)g_app.loaded.h);
        if (ix < 0) ix = 0;
        if (iy < 0) iy = 0;
        if (ix > g_app.loaded.w) ix = g_app.loaded.w;
        if (iy > g_app.loaded.h) iy = g_app.loaded.h;
    }
    *ox = ix;
    *oy = iy;
}

static void img_to_screen_pt(int ix, int iy, int *sx, int *sy)
{
    int dw = g_app.last_img_rect.right - g_app.last_img_rect.left;
    int dh = g_app.last_img_rect.bottom - g_app.last_img_rect.top;
    if (g_app.loaded.w > 0 && g_app.loaded.h > 0) {
        *sx = g_app.last_img_rect.left + (int)((double)ix * (double)dw / (double)g_app.loaded.w + 0.5);
        *sy = g_app.last_img_rect.top  + (int)((double)iy * (double)dh / (double)g_app.loaded.h + 0.5);
    } else {
        *sx = 0; *sy = 0;
    }
}

static void edit_init_crop_box(void)
{
    int w = g_app.loaded.w, h = g_app.loaded.h;
    if (w <= 0 || h <= 0) return;
    g_app.crop_x0 = w / 10;
    g_app.crop_y0 = h / 10;
    g_app.crop_x1 = w - w / 10;
    g_app.crop_y1 = h - h / 10;
    if (g_app.crop_x1 <= g_app.crop_x0 + 4) { g_app.crop_x0 = 0; g_app.crop_x1 = w; }
    if (g_app.crop_y1 <= g_app.crop_y0 + 4) { g_app.crop_y0 = 0; g_app.crop_y1 = h; }
    g_app.crop_drag_mode = 0;
}

static void edit_set_tool(int tool)
{
    if (!g_app.has_image || g_app.tour_active)
        return;
    if (g_app.edit_thickness <= 0) g_app.edit_thickness = 4;
    if (g_app.edit_font_px <= 0) g_app.edit_font_px = 36;
    if (g_app.edit_color == 0 && tool != EDIT_TOOL_NONE)
        g_app.edit_color = RGB(240, 45, 45);

    g_app.edit_tool = tool;
    g_app.edit_dragging = 0;
    g_app.crop_drag_mode = 0;
    g_app.straighten_mode = (tool == EDIT_TOOL_STRAIGHTEN) ? 1 : 0;
    g_app.straighten_dragging = 0;

    if (tool == EDIT_TOOL_CROP) {
        edit_init_crop_box();
        show_toast(L"\u5207\u308A\u629C\u304D\u67A0\u3092\u8ABF\u6574\u3057\u3066 Enter \u307E\u305F\u306F\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF\u3067\u78BA\u5B9A [Esc:\u30AD\u30E3\u30F3\u30BB\u30EB]");
    } else if (tool == EDIT_TOOL_STRAIGHTEN) {
        show_toast(L"\u6C34\u5E73\u30FB\u5782\u76F4\u306B\u3057\u305F\u3044\u8F2A\u90ED\u306B\u6CBF\u3063\u3066\u7DDA\u3092\u30C9\u30E9\u30C3\u30B0 [Esc:\u30AD\u30E3\u30F3\u30BB\u30EB]");
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void edit_commit_crop(void)
{
    int x0 = g_app.crop_x0, y0 = g_app.crop_y0;
    int x1 = g_app.crop_x1, y1 = g_app.crop_y1;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x1 - x0 < 2 || y1 - y0 < 2) return;

    edit_push_undo();
    if (img_edit_crop(&g_app.loaded, x0, y0, x1, y1)) {
        wchar_t msg[128];
        g_app.edit_tool = EDIT_TOOL_NONE;
        g_app.crop_drag_mode = 0;
        _snwprintf(msg, 127, L"\u5207\u308A\u629C\u304D: %dx%d (Ctrl+Z\u3067\u623B\u3059)", g_app.loaded.w, g_app.loaded.h);
        msg[127] = L'\0';
        edit_finish(msg, 1);
    }
}

static void edit_pick_color(void)
{
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_app.hwnd;
    cc.rgbResult = g_app.edit_color;
    cc.lpCustColors = g_app.edit_custom_colors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        g_app.edit_color = cc.rgbResult;
        InvalidateRect(g_app.hwnd, NULL, FALSE);
    }
}

static int hit_test_ebar(int x, int y)
{
    POINT pt = { x, y };
    int i;
    if (g_app.edit_tool == EDIT_TOOL_NONE) return -1;
    for (i = 0; i < EBAR_COUNT; i++) {
        if (PtInRect(&g_app.ebar_rects[i], pt))
            return i;
    }
    return -1;
}

static void handle_ebar_click(int btn)
{
    switch (btn) {
    case EBAR_CROP:   edit_set_tool(EDIT_TOOL_CROP); break;
    case EBAR_TILT:   edit_set_tool(EDIT_TOOL_STRAIGHTEN); break;
    case EBAR_LINE:   edit_set_tool(EDIT_TOOL_LINE); break;
    case EBAR_PEN:    edit_set_tool(EDIT_TOOL_PEN); break;
    case EBAR_RECT:   edit_set_tool(EDIT_TOOL_FILL_RECT); break;
    case EBAR_BUCKET: edit_set_tool(EDIT_TOOL_BUCKET); break;
    case EBAR_TEXT:   edit_set_tool(EDIT_TOOL_TEXT); break;
    case EBAR_COLOR:  edit_pick_color(); break;
    case EBAR_SIZE: {
        static const int sizes[] = { 2, 4, 8, 14, 24 };
        int i, next = 2;
        for (i = 0; i < 5; i++) {
            if (g_app.edit_thickness == sizes[i]) { next = sizes[(i + 1) % 5]; break; }
        }
        g_app.edit_thickness = next;
        InvalidateRect(g_app.hwnd, NULL, FALSE);
        break;
    }
    case EBAR_UNDO: edit_undo(); break;
    case EBAR_DONE: edit_set_tool(EDIT_TOOL_NONE); break;
    }
}

static int hit_test_crop_handle(int sx, int sy)
{
    int l, t, r, b, mx, my;
    const int rad = 9;
    img_to_screen_pt(g_app.crop_x0, g_app.crop_y0, &l, &t);
    img_to_screen_pt(g_app.crop_x1, g_app.crop_y1, &r, &b);
    if (l > r) { int tmp = l; l = r; r = tmp; }
    if (t > b) { int tmp = t; t = b; b = tmp; }
    mx = (l + r) / 2;
    my = (t + b) / 2;

    if (abs(sx - l) <= rad && abs(sy - t) <= rad) return 10; /* NW */
    if (abs(sx - mx) <= rad && abs(sy - t) <= rad) return 11; /* N */
    if (abs(sx - r) <= rad && abs(sy - t) <= rad) return 12; /* NE */
    if (abs(sx - r) <= rad && abs(sy - my) <= rad) return 13; /* E */
    if (abs(sx - r) <= rad && abs(sy - b) <= rad) return 14; /* SE */
    if (abs(sx - mx) <= rad && abs(sy - b) <= rad) return 15; /* S */
    if (abs(sx - l) <= rad && abs(sy - b) <= rad) return 16; /* SW */
    if (abs(sx - l) <= rad && abs(sy - my) <= rad) return 17; /* W */
    if (abs(sy - t) <= 6 && sx > l && sx < r) return 11;
    if (abs(sy - b) <= 6 && sx > l && sx < r) return 15;
    if (abs(sx - l) <= 6 && sy > t && sy < b) return 17;
    if (abs(sx - r) <= 6 && sy > t && sy < b) return 13;
    if (sx > l && sx < r && sy > t && sy < b) return 1; /* move */
    return 2; /* draw new */
}

static void edit_start_straighten(void)
{
    if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN)
        edit_set_tool(EDIT_TOOL_NONE);
    else
        edit_set_tool(EDIT_TOOL_STRAIGHTEN);
}

static void edit_crop_to_view(void)
{
    if (g_app.edit_tool == EDIT_TOOL_CROP)
        edit_commit_crop();
    else
        edit_set_tool(EDIT_TOOL_CROP);
}

static void edit_resize_prompt(void)
{
    int nw = 0, nh = 0;
    if (!g_app.has_image || !g_app.loaded.bgr) return;
    if (img_edit_resize_dialog(g_app.hwnd, g_app.loaded.w, g_app.loaded.h, &nw, &nh)) {
        if (nw != g_app.loaded.w || nh != g_app.loaded.h) {
            edit_push_undo();
            if (img_edit_resize(&g_app.loaded, nw, nh)) {
                wchar_t msg[128];
                _snwprintf(msg, 127, L"\u30EA\u30B5\u30A4\u30BA: %dx%d (Ctrl+Z\u3067\u623B\u3059)", nw, nh);
                msg[127] = L'\0';
                edit_finish(msg, 1);
            }
        }
    }
}

static void edit_save_as_dialog(void)
{
    OPENFILENAMEW ofn;
    wchar_t buf[MAX_PATH * 2];
    const wchar_t *src = get_real_current_path();
    const wchar_t *base = basename_w(src);
    const wchar_t *dot = wcsrchr(base, L'.');
    wchar_t stem[MAX_PATH];
    size_t slen;

    if (!g_app.has_image || !g_app.loaded.bgr) return;

    slen = dot ? (size_t)(dot - base) : wcslen(base);
    if (slen >= MAX_PATH - 16) slen = MAX_PATH - 16;
    memcpy(stem, base, slen * sizeof(wchar_t));
    stem[slen] = L'\0';
    _snwprintf(buf, MAX_PATH * 2 - 1, L"%ls_edit.jpg", stem);
    buf[MAX_PATH * 2 - 1] = L'\0';

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrFilter =
        L"JPEG (*.jpg)\0*.jpg;*.jpeg\0"
        L"PNG (*.png)\0*.png\0"
        L"BMP (*.bmp)\0*.bmp\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = L"jpg";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameW(&ofn)) {
        if (img_edit_save_file(&g_app.loaded, buf, 92)) {
            wchar_t msg[128];
            _snwprintf(msg, 127, L"\u4FDD\u5B58\u3057\u307E\u3057\u305F: %ls", basename_w(buf));
            msg[127] = L'\0';
            show_toast(msg);
        } else {
            show_toast(L"\u4FDD\u5B58\u306B\u5931\u6557\u3057\u307E\u3057\u305F");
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

static int is_list_file_ext_w(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    static const wchar_t *const exts[] = {
        L"txt", L"lst", L"m3u", L"m3u8", L"flist", L"rsp"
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

static int load_custom_path_list(const wchar_t *const *paths, int count)
{
    int i, cap = (count > 16) ? count : 16;
    uint32_t seed = (uint32_t)GetTickCount();

    if (!paths || count <= 0)
        return 0;

    close_active_zip();
    free_dir_list();

    g_app.dir_entries = (DirEntry *)malloc((size_t)cap * sizeof(DirEntry));
    if (!g_app.dir_entries)
        return 0;

    for (i = 0; i < count; i++) {
        const wchar_t *p = paths[i];
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (!p || !p[0])
            continue;
        if (!GetFileAttributesExW(p, GetFileExInfoStandard, &fad))
            continue;
        if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;

        if (g_app.dir_count >= cap) {
            int ncap = cap * 2;
            DirEntry *ne = (DirEntry *)realloc(g_app.dir_entries, (size_t)ncap * sizeof(DirEntry));
            if (!ne) break;
            g_app.dir_entries = ne;
            cap = ncap;
        }
        seed = seed * 1664525u + 1013904223u;
        {
            DirEntry *e = &g_app.dir_entries[g_app.dir_count];
            e->path = _wcsdup(p);
            e->name = _wcsdup(basename_w(p));
            e->size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
            e->mtime = ((uint64_t)fad.ftLastWriteTime.dwHighDateTime << 32) |
                       (uint64_t)fad.ftLastWriteTime.dwLowDateTime;
            e->rand_key = seed;
            if (e->path && e->name)
                g_app.dir_count++;
            else {
                free(e->path);
                free(e->name);
            }
        }
    }

    if (g_app.dir_count == 0) {
        free_dir_list();
        return 0;
    }

    /* Record scan_root from first entry for relative SelectFolder moves */
    {
        const wchar_t *b = basename_w(g_app.dir_entries[0].path);
        size_t dlen = (size_t)(b - g_app.dir_entries[0].path);
        if (dlen < MAX_PATH * 2) {
            memcpy(g_app.scan_root, g_app.dir_entries[0].path, dlen * sizeof(wchar_t));
            g_app.scan_root[dlen] = L'\0';
        }
    }

    for (i = 0; i < g_app.dir_count; i++) {
        if (load_image_file(g_app.dir_entries[i].path, 0)) {
            wchar_t msg[128];
            g_app.dir_index = i;
            schedule_prefetch();
            update_title();
            _snwprintf(msg, 127, L"\u30EA\u30B9\u30C8\u8AAD\u307F\u8FBC\u307F: %d\u679A", g_app.dir_count);
            msg[127] = L'\0';
            show_toast(msg);
            return 1;
        }
    }
    return 0;
}

static int load_response_file(const wchar_t *rsp_path)
{
    HANDLE h;
    LARGE_INTEGER fsz;
    uint8_t *raw = NULL;
    DWORD rd = 0;
    size_t total = 0;
    wchar_t *wtext = NULL;
    size_t wlen = 0;
    wchar_t base_dir[MAX_PATH * 2];
    wchar_t **paths = NULL;
    int pcount = 0, pcap = 64, i, ok = 0;

    if (!rsp_path || !rsp_path[0])
        return 0;

    h = CreateFileW(rsp_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart <= 0 || fsz.QuadPart > (32LL << 20)) {
        CloseHandle(h);
        return 0;
    }

    raw = (uint8_t *)malloc((size_t)fsz.QuadPart + 4);
    if (!raw) {
        CloseHandle(h);
        return 0;
    }
    while (total < (size_t)fsz.QuadPart) {
        DWORD chunk = (DWORD)((size_t)fsz.QuadPart - total > (4u << 20)
                              ? (4u << 20) : ((size_t)fsz.QuadPart - total));
        if (!ReadFile(h, raw + total, chunk, &rd, NULL) || rd == 0) {
            free(raw);
            CloseHandle(h);
            return 0;
        }
        total += rd;
    }
    CloseHandle(h);
    raw[total] = 0;
    raw[total + 1] = 0;

    /* Decode UTF-16LE / UTF-16BE / UTF-8 / ANSI(Shift-JIS) */
    if (total >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        wlen = (total - 2) / 2;
        wtext = (wchar_t *)malloc((wlen + 1) * sizeof(wchar_t));
        if (wtext) {
            memcpy(wtext, raw + 2, wlen * sizeof(wchar_t));
            wtext[wlen] = L'\0';
        }
    } else if (total >= 2 && raw[0] == 0xFE && raw[1] == 0xFF) {
        size_t k;
        wlen = (total - 2) / 2;
        wtext = (wchar_t *)malloc((wlen + 1) * sizeof(wchar_t));
        if (wtext) {
            for (k = 0; k < wlen; k++)
                wtext[k] = (wchar_t)(((unsigned)raw[2 + k * 2] << 8) | (unsigned)raw[3 + k * 2]);
            wtext[wlen] = L'\0';
        }
    } else {
        const char *src = (const char *)raw;
        int slen = (int)total;
        UINT cp = CP_UTF8;
        int needed;
        if (total >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) {
            src += 3;
            slen -= 3;
        }
        needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, slen, NULL, 0);
        if (needed <= 0) {
            cp = CP_ACP;
            needed = MultiByteToWideChar(CP_ACP, 0, src, slen, NULL, 0);
        }
        if (needed > 0) {
            wtext = (wchar_t *)malloc(((size_t)needed + 1) * sizeof(wchar_t));
            if (wtext) {
                MultiByteToWideChar(cp, 0, src, slen, wtext, needed);
                wtext[needed] = L'\0';
                wlen = (size_t)needed;
            }
        }
    }
    free(raw);
    if (!wtext)
        return 0;

    /* Base directory of response file for resolving relative entries */
    {
        const wchar_t *b = basename_w(rsp_path);
        size_t dlen = (size_t)(b - rsp_path);
        if (dlen >= MAX_PATH * 2) dlen = MAX_PATH * 2 - 1;
        memcpy(base_dir, rsp_path, dlen * sizeof(wchar_t));
        base_dir[dlen] = L'\0';
    }

    paths = (wchar_t **)malloc((size_t)pcap * sizeof(wchar_t *));
    if (paths) {
        wchar_t *p = wtext;
        while (*p) {
            wchar_t *line = p;
            wchar_t *end;
            wchar_t resolved[MAX_PATH * 2];

            while (*p && *p != L'\r' && *p != L'\n') p++;
            end = p;
            while (*p == L'\r' || *p == L'\n') p++;

            while (line < end && (*line == L' ' || *line == L'\t')) line++;
            while (end > line && (end[-1] == L' ' || end[-1] == L'\t')) end--;
            if (line >= end) continue;
            if (*line == L'#' || *line == L';') continue; /* comment / PPx ListFile header */

            /* Quoted path (also handles PPx ListFile lines like "C:\a.jpg",A:H20,...) */
            if (*line == L'"') {
                wchar_t *q = line + 1;
                while (q < end && *q != L'"') q++;
                line++;
                end = q;
            }
            if (line >= end) continue;
            *end = L'\0';

            if ((line[0] && line[1] == L':') || line[0] == L'\\' || line[0] == L'/') {
                wcsncpy(resolved, line, MAX_PATH * 2 - 1);
                resolved[MAX_PATH * 2 - 1] = L'\0';
            } else {
                _snwprintf(resolved, MAX_PATH * 2 - 1, L"%ls%ls", base_dir, line);
                resolved[MAX_PATH * 2 - 1] = L'\0';
            }

            if (pcount >= pcap) {
                int ncap = pcap * 2;
                wchar_t **np = (wchar_t **)realloc(paths, (size_t)ncap * sizeof(wchar_t *));
                if (!np) break;
                paths = np;
                pcap = ncap;
            }
            paths[pcount] = _wcsdup(resolved);
            if (paths[pcount]) pcount++;
        }

        if (pcount > 0)
            ok = load_custom_path_list((const wchar_t *const *)paths, pcount);

        for (i = 0; i < pcount; i++) free(paths[i]);
        free(paths);
    }

    free(wtext);
    return ok;
}

static int open_path_or_list(const wchar_t *arg)
{
    if (!arg || !arg[0])
        return 0;
    if (arg[0] == L'@' && arg[1])
        return load_response_file(arg + 1);
    if (is_list_file_ext_w(arg))
        return load_response_file(arg);
    return load_image_file(arg, 1);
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
        L"Images / RAW / Archives\0*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.webp;*.tif;*.tiff;*.psd;*.pdf;*.cbz;*.zip;*.cbr;*.rar;*.cb7;*.7z;*.cbt;*.tar;*.lzh;*.lha;*.epub;*.dng;*.cr2;*.cr3;*.nef;*.arw;*.orf;*.rw2;*.raf\0"
        L"Response / List Files\0*.txt;*.lst;*.m3u;*.m3u8;*.flist;*.rsp\0"
        L"All Files (*.*)\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        open_path_or_list(buf);
    }
}

/* -------------------------------------------------------------------------
 * Double-buffered rendering + translucent HUD bar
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
            double elapsed, delay_ms, dur_ms, t, ease;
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
            delay_ms = (double)dist * 32.0;
            dur_ms = 130.0;
            t = (elapsed - delay_ms) / dur_ms;
            if (t <= 0.0)
                continue;
            if (t > 1.0)
                t = 1.0;

            /* Snappy card flip-up (ease-out back: pops slightly past 1.0 then settles) */
            {
                const double c1 = 1.70158;
                const double c3 = c1 + 1.0;
                double u = t - 1.0;
                ease = 1.0 + c3 * u * u * u + c1 * u * u;
            }

            is_cur = (off == 0);
            w = is_cur ? cur_w : thumb_w;
            h = is_cur ? cur_h : thumb_h;

            {
                int vis_off = g_app.manga_rtl ? -off : off;
                if (vis_off == 0) {
                    cx = center_x;
                } else if (vis_off > 0) {
                    cx = center_x + cur_w / 2 + gap + (vis_off - 1) * (thumb_w + gap) + thumb_w / 2;
                } else {
                    cx = center_x - cur_w / 2 - gap + (vis_off + 1) * (thumb_w + gap) - thumb_w / 2;
                }
            }

            if (cx + w / 2 < 0 || cx - w / 2 > cw)
                continue;

            draw_h = (int)((double)h * (0.08 + 0.92 * ease) + 0.5);
            if (draw_h < 3) draw_h = 3;
            x = cx - w / 2;
            y = base_bottom - draw_h + (int)((1.0 - (t > 1.0 ? 1.0 : t)) * 24.0 + 0.5);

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

    _snwprintf(lines[nlines++], 159, L"%ls", get_display_name());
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

static int seek_x_to_index(int x)
{
    int left = g_app.seek_track_rect.left;
    int right = g_app.seek_track_rect.right;
    double t;
    int idx;
    if (g_app.dir_count <= 1) return 0;
    if (right <= left) return g_app.dir_index;
    t = (double)(x - left) / (double)(right - left);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    if (g_app.manga_rtl)
        t = 1.0 - t;
    idx = (int)(t * (double)(g_app.dir_count - 1) + 0.5);
    if (idx < 0) idx = 0;
    if (idx >= g_app.dir_count) idx = g_app.dir_count - 1;
    return idx;
}

static int draw_seekbar(HDC hdc, int cw, int bottom_y)
{
    int bar_w, bar_h = 36;
    int left, top, right, bottom;
    int cur_idx, total;
    int pin_w = 46, num_w = 44;
    int track_l, track_r, track_cy;
    double t;
    int knob_x, knob_r;
    RECT panel_r, tr, fill_r, lr, rr, pin_r;
    wchar_t left_lbl[24], right_lbl[24];

    SetRectEmpty(&g_app.seek_bar_rect);
    SetRectEmpty(&g_app.seek_track_rect);
    SetRectEmpty(&g_app.seek_pin_rect);
    SetRectEmpty(&g_app.seek_exit_rect);

    if ((!g_app.zip_arc && !g_app.spread_mode) || g_app.dir_count <= 1 || g_app.dir_index < 0)
        return bottom_y;

    total = g_app.dir_count;
    cur_idx = g_app.seek_dragging ? g_app.seek_preview_idx : g_app.dir_index;
    if (cur_idx < 0) cur_idx = 0;
    if (cur_idx >= total) cur_idx = total - 1;

    bar_w = (int)(cw * 0.84);
    if (bar_w < 260) bar_w = cw - 24;
    if (bar_w > cw - 24) bar_w = cw - 24;
    if (bar_w < 200) return bottom_y;

    left = (cw - bar_w) / 2;
    right = left + bar_w;
    bottom = bottom_y - 4;
    top = bottom - bar_h;

    SetRect(&panel_r, left, top, right, bottom);
    g_app.seek_bar_rect = panel_r;

    fill_alpha_rect(hdc, &panel_r, RGB(18, 20, 26), g_app.seek_dragging ? 225 : 200);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, g_app.seek_dragging ? RGB(100, 175, 255) : RGB(62, 70, 88));
        HGDIOBJ old_p = SelectObject(hdc, pen);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, panel_r.left, panel_r.top, panel_r.right, panel_r.bottom);
        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pen);
    }

    /* Pin toggle button on the right edge */
    SetRect(&pin_r, right - pin_w - 6, top + 5, right - 6, bottom - 5);
    g_app.seek_pin_rect = pin_r;
    if (g_app.hud_pinned)
        fill_alpha_rect(hdc, &pin_r, RGB(55, 115, 195), 210);
    else
        fill_alpha_rect(hdc, &pin_r, RGB(42, 46, 58), 180);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, g_app.hud_pinned ? RGB(255, 255, 255) : RGB(195, 205, 220));
    DrawTextW(hdc, L"\u56FA\u5B9A", -1, &pin_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* Left button when browsing inside an archive: click to exit to parent folder gallery */
    {
        int content_l = left + 6;
        if (g_app.zip_arc) {
            RECT badge_r;
            SetRect(&badge_r, content_l, top + 5, content_l + 68, bottom - 5);
            g_app.seek_exit_rect = badge_r;
            fill_alpha_rect(hdc, &badge_r, RGB(45, 115, 195), 225);
            SetTextColor(hdc, RGB(255, 255, 255));
            DrawTextW(hdc, L"\u25C0 \u30D5\u30A9\u30EB\u30C0", -1, &badge_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            content_l = badge_r.right + 4;
        }
        /* Left & right endpoint page numbers (respects manga RTL direction) */
        SetRect(&lr, content_l, top, content_l + num_w, bottom);
    }
    SetRect(&rr, pin_r.left - 4 - num_w, top, pin_r.left - 4, bottom);
    if (g_app.manga_rtl) {
        _snwprintf(left_lbl, 23, L"%d", total);
        _snwprintf(right_lbl, 23, L"%d", cur_idx + 1);
    } else {
        _snwprintf(left_lbl, 23, L"%d", cur_idx + 1);
        _snwprintf(right_lbl, 23, L"%d", total);
    }
    left_lbl[23] = L'\0';
    right_lbl[23] = L'\0';

    SetTextColor(hdc, RGB(215, 224, 236));
    DrawTextW(hdc, left_lbl, -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextW(hdc, right_lbl, -1, &rr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* Slider track */
    track_l = lr.right + 8;
    track_r = rr.left - 8;
    track_cy = (top + bottom) / 2;
    if (track_r <= track_l + 20)
        return top;

    SetRect(&g_app.seek_track_rect, track_l, top, track_r, bottom);

    SetRect(&tr, track_l, track_cy - 3, track_r, track_cy + 3);
    fill_alpha_rect(hdc, &tr, RGB(65, 72, 88), 230);

    t = (total > 1) ? ((double)cur_idx / (double)(total - 1)) : 0.0;
    if (g_app.manga_rtl) {
        knob_x = track_r - (int)(t * (double)(track_r - track_l) + 0.5);
        SetRect(&fill_r, knob_x, track_cy - 3, track_r, track_cy + 3);
    } else {
        knob_x = track_l + (int)(t * (double)(track_r - track_l) + 0.5);
        SetRect(&fill_r, track_l, track_cy - 3, knob_x, track_cy + 3);
    }
    fill_alpha_rect(hdc, &fill_r, RGB(88, 172, 255), 245);

    /* Touch-friendly circular thumb */
    knob_r = g_app.seek_dragging ? 12 : (g_app.seek_hover ? 10 : 9);
    {
        HBRUSH br = CreateSolidBrush(g_app.seek_dragging ? RGB(130, 205, 255) : RGB(240, 246, 255));
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(35, 95, 175));
        HGDIOBJ old_b = SelectObject(hdc, br);
        HGDIOBJ old_p = SelectObject(hdc, pen);
        Ellipse(hdc, knob_x - knob_r, track_cy - knob_r, knob_x + knob_r, track_cy + knob_r);
        SelectObject(hdc, old_b);
        SelectObject(hdc, old_p);
        DeleteObject(br);
        DeleteObject(pen);
    }

    /* Floating page bubble above thumb while dragging */
    if (g_app.seek_dragging) {
        int bw = 240, bh = 44;
        int bx = knob_x - bw / 2;
        int by = top - bh - 10;
        RECT br, line1, line2;
        wchar_t pg_txt[64];
        const wchar_t *nm = (cur_idx >= 0 && cur_idx < g_app.dir_count && g_app.dir_entries[cur_idx].name)
            ? basename_w(g_app.dir_entries[cur_idx].name) : L"";
        if (bx < 12) bx = 12;
        if (bx + bw > cw - 12) bx = cw - 12 - bw;
        if (by < 8) by = 8;

        SetRect(&br, bx, by, bx + bw, by + bh);
        fill_alpha_rect(hdc, &br, RGB(14, 18, 26), 235);
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(105, 180, 255));
            HGDIOBJ old_p = SelectObject(hdc, pen);
            HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, br.left, br.top, br.right, br.bottom);
            SelectObject(hdc, old_p);
            SelectObject(hdc, old_b);
            DeleteObject(pen);
        }

        _snwprintf(pg_txt, 63, L"%d / %d", cur_idx + 1, total);
        pg_txt[63] = L'\0';
        SetRect(&line1, br.left + 8, br.top + 3, br.right - 8, br.top + 23);
        SetRect(&line2, br.left + 8, br.top + 23, br.right - 8, br.bottom - 3);
        SelectObject(hdc, g_app.hfont_ui);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, pg_txt, -1, &line1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(180, 195, 215));
        DrawTextW(hdc, nm, -1, &line2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    return top;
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
            if (g_app.zip_arc && g_app.zip_path[0]) {
                _snwprintf(info, 511,
                    L"  [\u66F8\u5EAB: %ls]  %ls   |   %d / %d   |   %dx%d   |   %ls   |   Cache: %d",
                    basename_w(g_app.zip_path),
                    get_display_name(),
                    g_app.dir_index + 1, g_app.dir_count > 0 ? g_app.dir_count : 1,
                    g_app.loaded.w, g_app.loaded.h,
                    g_app.loaded.source_info,
                    img_cache_count());
            } else {
                _snwprintf(info, 511,
                    L"  %ls   |   %d / %d   |   %dx%d   |   %ls   |   Cache: %d",
                    get_display_name(),
                    g_app.dir_index + 1, g_app.dir_count > 0 ? g_app.dir_count : 1,
                    g_app.loaded.w, g_app.loaded.h,
                    g_app.loaded.source_info,
                    img_cache_count());
            }
        } else {
            wcsncpy(info, L"  PICathunder - Drop an image or press [O] to open", 511);
        }
        info[511] = L'\0';
        DrawTextW(hdc, info, -1, &top_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    draw_info_overlay(hdc, cw, ch);
    draw_top_right_controls(hdc, cw);

    if (!g_app.hud_visible && !g_app.seek_dragging) {
        SetRectEmpty(&g_app.hud_bar_rect);
        SetRectEmpty(&g_app.seek_bar_rect);
        SetRectEmpty(&g_app.seek_track_rect);
        SetRectEmpty(&g_app.seek_pin_rect);
        SetRectEmpty(&g_app.seek_exit_rect);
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
    labels[HUD_FX]       = (g_app.thunder_enabled || g_app.pseudo4_enabled || g_app.focus_peaking)
                           ? L"\u52B9\u679C\u25CF" : L"\u52B9\u679C\u25BE"; /* 効果● / 効果▾ */
    labels[HUD_SORT]     = sort_label_w();
    labels[HUD_BACKDROP] = g_app.backdrop_mode ? L"\u900F\u904E" : L"\u9ED2";
    labels[HUD_CLOSE]    = L"\u2715";

    for (i = 0; i < HUD_COUNT; i++)
        total_w += widths[i] + 3;

    SetRect(&bar_r, (cw - total_w) / 2, ch - 34, (cw + total_w) / 2, ch - 8);
    g_app.hud_bar_rect = bar_r;

    /* Draw touch-friendly page seek bar above slim bar, and filmstrip only outside archives */
    {
        int above_y = draw_seekbar(hdc, cw, bar_r.top);
        if (!g_app.seek_dragging && !g_app.zip_arc)
            draw_filmstrip(hdc, cw, above_y);
        else {
            SetRectEmpty(&g_app.strip_area_rect);
            g_app.strip_count = 0;
        }
    }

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
        } else if (i == HUD_FX && (g_app.thunder_enabled || g_app.pseudo4_enabled || g_app.focus_peaking)) {
            fill_alpha_rect(hdc, &br, RGB(140, 105, 20), 175);
        }

        SetTextColor(hdc, (i == HUD_CLOSE && i == g_app.hud_hover_btn)
            ? RGB(255, 140, 140) : RGB(232, 236, 242));
        DrawTextW(hdc, labels[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += widths[i] + 3;
    }
}

/* -------------------------------------------------------------------------
 * Tournament comparison mode (V)
 * ------------------------------------------------------------------------- */

static void tour_stop(void)
{
    g_app.tour_active = 0;
    free(g_app.tour_pool);   g_app.tour_pool = NULL;   g_app.tour_pool_cnt = 0;
    free(g_app.tour_next);   g_app.tour_next = NULL;   g_app.tour_next_cnt = 0;
    free(g_app.tour_hist);   g_app.tour_hist = NULL;   g_app.tour_hist_cnt = 0; g_app.tour_hist_cap = 0;
    img_loader_free(&g_app.tour_left_img);
    img_loader_free(&g_app.tour_right_img);
    g_app.tour_loaded_idx[0] = -1;
    g_app.tour_loaded_idx[1] = -1;
    memset(g_app.tour_exif, 0, sizeof(g_app.tour_exif));
    free(g_app.tour_left_fx);  g_app.tour_left_fx = NULL;
    free(g_app.tour_right_fx); g_app.tour_right_fx = NULL;
    g_app.tour_champ_left = -1;
    g_app.tour_champ_right = -1;
    g_app.tour_solo_side = -1;
    g_app.tour_loupe_active = 0;
    g_app.tour_loupe_src = 0;
    g_app.tour_lock_side = -1;
    g_app.tour_locked_idx = -1;
    g_app.tour_hover_side = -1;
    g_app.tour_hover_btn = -1;
}

static void tour_current_pair_indices(int *out_li, int *out_ri)
{
    *out_li = -1;
    *out_ri = -1;
    if (!g_app.tour_active) return;

    if (g_app.tour_lock_side == 0 && g_app.tour_locked_idx >= 0) {
        *out_li = g_app.tour_locked_idx;
        if (g_app.tour_pos < g_app.tour_pool_cnt)
            *out_ri = g_app.tour_pool[g_app.tour_pos];
    } else if (g_app.tour_lock_side == 1 && g_app.tour_locked_idx >= 0) {
        if (g_app.tour_pos < g_app.tour_pool_cnt)
            *out_li = g_app.tour_pool[g_app.tour_pos];
        *out_ri = g_app.tour_locked_idx;
    } else if (g_app.tour_champ_mode) {
        *out_li = g_app.tour_champ_left;
        *out_ri = g_app.tour_champ_right;
    } else {
        if (g_app.tour_pos < g_app.tour_pool_cnt)
            *out_li = g_app.tour_pool[g_app.tour_pos];
        if (g_app.tour_pos + 1 < g_app.tour_pool_cnt)
            *out_ri = g_app.tour_pool[g_app.tour_pos + 1];
    }
}

static void tour_skip_locked_in_pool(void)
{
    if (g_app.tour_lock_side >= 0) {
        while (g_app.tour_pos < g_app.tour_pool_cnt &&
               g_app.tour_pool[g_app.tour_pos] == g_app.tour_locked_idx) {
            g_app.tour_pos++;
        }
    }
}

static void tour_prefetch_upcoming(void)
{
    const wchar_t *jobs[6];
    int nj = 0, i;
    int start = (g_app.tour_lock_side >= 0) ? (g_app.tour_pos + 1)
              : (g_app.tour_champ_mode ? g_app.tour_pos : (g_app.tour_pos + 2));
    for (i = start; i < g_app.tour_pool_cnt && nj < 6; i++) {
        int di = g_app.tour_pool[i];
        if (di >= 0 && di < g_app.dir_count)
            jobs[nj++] = g_app.dir_entries[di].path;
    }
    if (nj > 0)
        img_cache_set_prefetch(jobs, nj);
}

static void tour_reset_view(void)
{
    g_app.tour_zoom = 1.0;
    g_app.tour_pan_x = 0.0;
    g_app.tour_pan_y = 0.0;
    g_app.tour_dragging = 0;
    g_app.tour_drag_moved = 0;
    g_app.tour_loupe_active = 0;
    g_app.tour_loupe_src = 0;
}

static void tour_calc_fit_size(const RECT *box, const LoadedImage *img, double *out_fw, double *out_fh)
{
    int bw = box->right - box->left;
    int bh = box->bottom - box->top;
    if (bw <= 0 || bh <= 0 || !img || img->w <= 0 || img->h <= 0) {
        *out_fw = 1.0;
        *out_fh = 1.0;
        return;
    }
    if ((double)bw / (double)bh > (double)img->w / (double)img->h) {
        *out_fh = (double)bh;
        *out_fw = (double)img->w * (double)bh / (double)img->h;
    } else {
        *out_fw = (double)bw;
        *out_fh = (double)img->h * (double)bw / (double)img->w;
    }
}

static void tour_zoom_at(int side, int mx, int my, double factor)
{
    const RECT *box;
    const LoadedImage *img;
    double fw, fh, z0, z1, dw0, dh0, dw1, dh1, cx, cy;

    if (side != 0 && side != 1)
        side = 0;
    box = &g_app.tour_img_boxes[side];
    img = (side == 0) ? &g_app.tour_left_img : &g_app.tour_right_img;
    if (!img->bgr || img->w <= 0 || img->h <= 0)
        img = (side == 0) ? &g_app.tour_right_img : &g_app.tour_left_img;
    if (!img->bgr || img->w <= 0 || img->h <= 0)
        return;

    tour_calc_fit_size(box, img, &fw, &fh);
    z0 = (g_app.tour_zoom >= 1.0) ? g_app.tour_zoom : 1.0;
    z1 = z0 * factor;
    if (z1 < 1.0) z1 = 1.0;
    if (z1 > 12.0) z1 = 12.0;

    if (z1 <= 1.001) {
        g_app.tour_zoom = 1.0;
        g_app.tour_pan_x = 0.0;
        g_app.tour_pan_y = 0.0;
    } else {
        cx = 0.5 * (double)(box->left + box->right);
        cy = 0.5 * (double)(box->top + box->bottom);
        dw0 = fw * z0;
        dh0 = fh * z0;
        dw1 = fw * z1;
        dh1 = fh * z1;
        if (mx >= 0 && my >= 0 && dw0 > 1.0 && dh0 > 1.0 && dw1 > 1.0 && dh1 > 1.0) {
            g_app.tour_pan_x += ((double)mx - cx) * (1.0 / dw1 - 1.0 / dw0);
            g_app.tour_pan_y += ((double)my - cy) * (1.0 / dh1 - 1.0 / dh0);
        }
        if (g_app.tour_pan_x < -0.5) g_app.tour_pan_x = -0.5;
        if (g_app.tour_pan_x >  0.5) g_app.tour_pan_x =  0.5;
        if (g_app.tour_pan_y < -0.5) g_app.tour_pan_y = -0.5;
        if (g_app.tour_pan_y >  0.5) g_app.tour_pan_y =  0.5;
        g_app.tour_zoom = z1;
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_rebuild_fx(void)
{
    free(g_app.tour_left_fx);  g_app.tour_left_fx = NULL;
    free(g_app.tour_right_fx); g_app.tour_right_fx = NULL;
    if (!g_app.focus_peaking)
        return;
    if (g_app.tour_left_img.bgr && g_app.tour_left_img.w > 0 && g_app.tour_left_img.h > 0) {
        size_t bytes = (size_t)g_app.tour_left_img.stride * (size_t)g_app.tour_left_img.h;
        g_app.tour_left_fx = (uint8_t *)malloc(bytes);
        if (g_app.tour_left_fx) {
            fx_apply_focus_peaking_bgr24(
                g_app.tour_left_img.bgr, g_app.tour_left_fx,
                g_app.tour_left_img.w, g_app.tour_left_img.h, g_app.tour_left_img.stride);
        }
    }
    if (g_app.tour_right_img.bgr && g_app.tour_right_img.w > 0 && g_app.tour_right_img.h > 0) {
        size_t bytes = (size_t)g_app.tour_right_img.stride * (size_t)g_app.tour_right_img.h;
        g_app.tour_right_fx = (uint8_t *)malloc(bytes);
        if (g_app.tour_right_fx) {
            fx_apply_focus_peaking_bgr24(
                g_app.tour_right_img.bgr, g_app.tour_right_fx,
                g_app.tour_right_img.w, g_app.tour_right_img.h, g_app.tour_right_img.stride);
        }
    }
}

static void tour_load_pair(void);

static void toggle_raw_develop_mode(void)
{
    int next = !img_loader_get_raw_develop();
    if (next && !img_loader_has_libraw()) {
        show_toast(L"libraw.dll \u304C\u898B\u3064\u304B\u308A\u307E\u305B\u3093\uFF08\u30D7\u30EC\u30D3\u30E5\u30FC\u8868\u793A\u3092\u7D99\u7D9A\uFF09");
        return;
    }
    img_loader_set_raw_develop(next);
    img_cache_clear();
    if (g_app.tour_active) {
        tour_load_pair();
    } else if (g_app.has_image) {
        load_image_file(g_app.cur_path, 0);
    }
    show_toast(next
        ? L"RAW\u672C\u73FE\u50CF\u30E2\u30FC\u30C9 ON (libraw.dll)"
        : L"RAW\u9AD8\u901F\u30D7\u30EC\u30D3\u30E5\u30FC\u30E2\u30FC\u30C9");
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void toggle_focus_peaking(void)
{
    g_app.focus_peaking = !g_app.focus_peaking;
    if (g_app.tour_active)
        tour_rebuild_fx();
    else
        rebuild_fx_buffer();
    show_toast(g_app.focus_peaking
        ? L"\u30D4\u30F3\u30C8\u7740\u8272 (\u30D5\u30A9\u30FC\u30AB\u30B9\u30D4\u30FC\u30AD\u30F3\u30B0) ON"
        : L"\u30D4\u30F3\u30C8\u7740\u8272 OFF");
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_loupe_apply_at(int mx, int my)
{
    int side = 0;
    const RECT *box;
    const LoadedImage *img;
    double fw, fh, cx, cy, rel_x, rel_y, z100;

    if (!g_app.tour_active) return;
    if (g_app.tour_solo_side == 0 || g_app.tour_solo_side == 1) {
        side = g_app.tour_solo_side;
    } else {
        POINT pt = { mx, my };
        if (PtInRect(&g_app.tour_right_rect, pt)) side = 1;
        else if (PtInRect(&g_app.tour_left_rect, pt)) side = 0;
        else side = (g_app.tour_hover_side == 1) ? 1 : 0;
    }

    box = &g_app.tour_img_boxes[side];
    img = (side == 0) ? &g_app.tour_left_img : &g_app.tour_right_img;
    if (!img->bgr || img->w <= 0 || img->h <= 0)
        img = (side == 0) ? &g_app.tour_right_img : &g_app.tour_left_img;
    if (!img->bgr || img->w <= 0 || img->h <= 0)
        return;

    tour_calc_fit_size(box, img, &fw, &fh);
    if (fw < 1.0 || fh < 1.0) return;

    z100 = ((double)img->w / fw) * ((double)g_app.tour_loupe_pct / 100.0);
    if (z100 < 1.2) z100 = 1.2;
    if (z100 > 16.0) z100 = 16.0;

    cx = 0.5 * (double)(box->left + box->right);
    cy = 0.5 * (double)(box->top + box->bottom);
    rel_x = ((double)mx - cx) / fw;
    rel_y = ((double)my - cy) / fh;
    if (rel_x < -0.5) rel_x = -0.5;
    if (rel_x >  0.5) rel_x =  0.5;
    if (rel_y < -0.5) rel_y = -0.5;
    if (rel_y >  0.5) rel_y =  0.5;

    g_app.tour_zoom = z100;
    g_app.tour_pan_x = -rel_x;
    g_app.tour_pan_y = -rel_y;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_loupe_begin(int src, int mx, int my)
{
    if (!g_app.tour_active || g_app.tour_loupe_active)
        return;
    g_app.tour_loupe_saved_zoom  = g_app.tour_zoom;
    g_app.tour_loupe_saved_pan_x = g_app.tour_pan_x;
    g_app.tour_loupe_saved_pan_y = g_app.tour_pan_y;
    g_app.tour_loupe_active = 1;
    g_app.tour_loupe_src = src;
    tour_loupe_apply_at(mx, my);
}

static void tour_loupe_end(int src)
{
    if (!g_app.tour_loupe_active)
        return;
    if (src != 0 && g_app.tour_loupe_src != src)
        return;
    g_app.tour_loupe_active = 0;
    g_app.tour_loupe_src = 0;
    g_app.tour_zoom  = g_app.tour_loupe_saved_zoom;
    g_app.tour_pan_x = g_app.tour_loupe_saved_pan_x;
    g_app.tour_pan_y = g_app.tour_loupe_saved_pan_y;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_load_pair(void)
{
    int li = -1, ri = -1;
    int reload_l = 0, reload_r = 0;

    tour_reset_view();
    if (!g_app.tour_active)
        return;

    tour_skip_locked_in_pool();
    tour_current_pair_indices(&li, &ri);

    if (li != g_app.tour_loaded_idx[0] || !g_app.tour_left_img.bgr) {
        img_loader_free(&g_app.tour_left_img);
        free(g_app.tour_left_fx); g_app.tour_left_fx = NULL;
        memset(&g_app.tour_exif[0], 0, sizeof(g_app.tour_exif[0]));
        g_app.tour_loaded_idx[0] = li;
        if (li >= 0 && li < g_app.dir_count) {
            img_cache_load(g_app.dir_entries[li].path, &g_app.tour_left_img);
            fx_read_jpeg_exif(g_app.dir_entries[li].path, &g_app.tour_exif[0]);
        }
        reload_l = 1;
    }
    if (ri != g_app.tour_loaded_idx[1] || !g_app.tour_right_img.bgr) {
        img_loader_free(&g_app.tour_right_img);
        free(g_app.tour_right_fx); g_app.tour_right_fx = NULL;
        memset(&g_app.tour_exif[1], 0, sizeof(g_app.tour_exif[1]));
        g_app.tour_loaded_idx[1] = ri;
        if (ri >= 0 && ri < g_app.dir_count) {
            img_cache_load(g_app.dir_entries[ri].path, &g_app.tour_right_img);
            fx_read_jpeg_exif(g_app.dir_entries[ri].path, &g_app.tour_exif[1]);
        }
        reload_r = 1;
    }
    if (reload_l || reload_r)
        tour_rebuild_fx();
    tour_prefetch_upcoming();
}

static void tour_toggle_lock(int side)
{
    int li = -1, ri = -1;
    if (!g_app.tour_active || (side != 0 && side != 1)) return;

    if (g_app.tour_lock_side == side) {
        /* Unlock */
        g_app.tour_lock_side = -1;
        g_app.tour_locked_idx = -1;
        show_toast(L"LOCK \u89E3\u9664");
        tour_load_pair();
        InvalidateRect(g_app.hwnd, NULL, FALSE);
        return;
    }

    tour_current_pair_indices(&li, &ri);
    g_app.tour_lock_side = side;
    g_app.tour_locked_idx = (side == 0) ? li : ri;
    /* Advance challenger pointer past locked item so right/left starts on opponent */
    if (g_app.tour_pos < g_app.tour_pool_cnt && g_app.tour_pool[g_app.tour_pos] == g_app.tour_locked_idx)
        g_app.tour_pos++;
    show_toast(side == 0 ? L"\u5DE6\u3092 LOCK \u56FA\u5B9A\u3057\u307E\u3057\u305F" : L"\u53F3\u3092 LOCK \u56FA\u5B9A\u3057\u307E\u3057\u305F");
    tour_load_pair();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_move_card_to_select(int side)
{
    int li = -1, ri = -1, di;
    wchar_t moved[MAX_PATH * 2];
    if (!g_app.tour_active || g_app.zip_arc) {
        show_toast(L"\u66F8\u5EAB\u5185\u30D5\u30A1\u30A4\u30EB\u306F\u79FB\u52D5\u3067\u304D\u307E\u305B\u3093");
        return;
    }
    tour_current_pair_indices(&li, &ri);
    di = (side == 0) ? li : ri;
    if (di < 0 || di >= g_app.dir_count) return;

    if (move_file_to_select_folder(g_app.dir_entries[di].path, moved, MAX_PATH * 2)) {
        wchar_t msg[128];
        _snwprintf(msg, 127, L"%ls \u3078\u79FB\u52D5: %ls", g_app.select_folder, basename_w(moved));
        msg[127] = L'\0';
        show_toast(msg);
    } else {
        show_toast(L"\u79FB\u52D5\u306B\u5931\u6557\u3057\u307E\u3057\u305F (\u79FB\u52D5\u6E08\u307F\u304B\u3082\u3057\u308C\u307E\u305B\u3093)");
    }
}

static void tour_move_all_survivors(void)
{
    int i, moved_cnt = 0;
    if (!g_app.tour_active || g_app.zip_arc) return;
    for (i = 0; i < g_app.tour_next_cnt; i++) {
        int di = g_app.tour_next[i];
        if (di >= 0 && di < g_app.dir_count &&
            move_file_to_select_folder(g_app.dir_entries[di].path, NULL, 0))
            moved_cnt++;
    }
    for (i = g_app.tour_pos; i < g_app.tour_pool_cnt; i++) {
        int di = g_app.tour_pool[i];
        if (di >= 0 && di < g_app.dir_count &&
            move_file_to_select_folder(g_app.dir_entries[di].path, NULL, 0))
            moved_cnt++;
    }
    {
        wchar_t msg[128];
        _snwprintf(msg, 127, L"\u52DD\u3061\u6B8B\u308A %d \u679A\u3092 %ls \u3078\u79FB\u52D5\u3057\u307E\u3057\u305F",
                   moved_cnt, g_app.select_folder);
        msg[127] = L'\0';
        show_toast(msg);
    }
}

static void tour_start(void)
{
    int i;
    if (g_app.dir_count < 2) {
        show_toast(L"\u6BD4\u8F03\u3059\u308B\u753B\u50CF\u304C2\u679A\u4EE5\u4E0A\u5FC5\u8981\u3067\u3059");
        return;
    }
    tour_stop();
    g_app.tour_pool = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    g_app.tour_next = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    if (!g_app.tour_pool || !g_app.tour_next) {
        tour_stop();
        return;
    }
    for (i = 0; i < g_app.dir_count; i++)
        g_app.tour_pool[i] = i;
    g_app.tour_pool_cnt = g_app.dir_count;
    g_app.tour_next_cnt = 0;
    g_app.tour_round = 1;
    g_app.tour_champ_mode = 1; /* Default: champion stays on screen for rapid culling */
    g_app.tour_champ_left = g_app.tour_pool[0];
    g_app.tour_champ_right = g_app.tour_pool[1];
    g_app.tour_pos = 2;
    g_app.tour_solo_side = -1;
    g_app.tour_lock_side = -1;
    g_app.tour_locked_idx = -1;
    g_app.tour_hover_side = -1;
    g_app.tour_hover_btn = -1;
    g_app.tour_active = 1;
    tour_load_pair();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_copy_survivors(void)
{
    int total = g_app.tour_next_cnt + (g_app.tour_pool_cnt - g_app.tour_pos);
    size_t cap = (size_t)(total + 1) * (MAX_PATH + 8);
    wchar_t *buf;
    size_t pos = 0;
    int i;

    if (!g_app.tour_active || total <= 0) return;
    buf = (wchar_t *)malloc(cap * sizeof(wchar_t));
    if (!buf) return;
    buf[0] = L'\0';

    for (i = 0; i < g_app.tour_next_cnt; i++) {
        int di = g_app.tour_next[i];
        const wchar_t *p = (di >= 0 && di < g_app.dir_count) ? g_app.dir_entries[di].path : NULL;
        if (p) {
            size_t len = wcslen(p);
            if (pos + len + 4 < cap) {
                memcpy(buf + pos, p, len * sizeof(wchar_t));
                pos += len;
                buf[pos++] = L'\r';
                buf[pos++] = L'\n';
            }
        }
    }
    for (i = g_app.tour_pos; i < g_app.tour_pool_cnt; i++) {
        int di = g_app.tour_pool[i];
        const wchar_t *p = (di >= 0 && di < g_app.dir_count) ? g_app.dir_entries[di].path : NULL;
        if (p) {
            size_t len = wcslen(p);
            if (pos + len + 4 < cap) {
                memcpy(buf + pos, p, len * sizeof(wchar_t));
                pos += len;
                buf[pos++] = L'\r';
                buf[pos++] = L'\n';
            }
        }
    }
    buf[pos] = L'\0';

    if (OpenClipboard(g_app.hwnd)) {
        HGLOBAL hMem;
        EmptyClipboard();
        hMem = GlobalAlloc(GMEM_MOVEABLE, (pos + 1) * sizeof(wchar_t));
        if (hMem) {
            wchar_t *dst = (wchar_t *)GlobalLock(hMem);
            if (dst) {
                memcpy(dst, buf, (pos + 1) * sizeof(wchar_t));
                GlobalUnlock(hMem);
                SetClipboardData(CF_UNICODETEXT, hMem);
            } else {
                GlobalFree(hMem);
            }
        }
        CloseClipboard();
    }
    free(buf);
    {
        wchar_t msg[96];
        _snwprintf(msg, 95, L"\u52DD\u3061\u6B8B\u308A %d \u679A\u306E\u30D1\u30B9\u3092\u30B3\u30D4\u30FC\u3057\u307E\u3057\u305F", total);
        msg[95] = L'\0';
        show_toast(msg);
    }
}

static void tour_finish_with_winner(int winner)
{
    tour_stop();
    if (winner >= 0 && winner < g_app.dir_count) {
        wchar_t msg[128];
        load_image_file(g_app.dir_entries[winner].path, 0);
        _snwprintf(msg, 127, L"\u512A\u52DD: %ls (F10/K \u3067\u9078\u5B9A\u79FB\u52D5 / Ctrl+C \u3067\u30B3\u30D4\u30FC)",
                   basename_w(g_app.dir_entries[winner].name));
        msg[127] = L'\0';
        show_toast(msg);
    }
}

static void tour_pick(int choice) /* 0=left, 1=right, 2=both keep, 3=both drop */
{
    int li = -1, ri = -1, added = 0;
    int prev_pos, prev_next_cnt, prev_cl, prev_cr;
    if (!g_app.tour_active)
        return;

    tour_loupe_end(0);
    g_app.tour_solo_side = -1;

    tour_current_pair_indices(&li, &ri);
    if (li < 0 || ri < 0)
        return;

    prev_pos = g_app.tour_pos;
    prev_next_cnt = g_app.tour_next_cnt;
    prev_cl = g_app.tour_champ_left;
    prev_cr = g_app.tour_champ_right;

    /* Locked comparison mode: keep locked side pinned and step through challengers 1-by-1 */
    if (g_app.tour_lock_side >= 0) {
        int chal_idx = (g_app.tour_lock_side == 0) ? ri : li;
        int chal_picked = (choice == 2) || (choice != 3 && choice != g_app.tour_lock_side);
        if (chal_picked && chal_idx >= 0) {
            g_app.tour_next[g_app.tour_next_cnt++] = chal_idx;
            added = 1;
        }
        g_app.tour_pos++;
        tour_skip_locked_in_pool();
        if (g_app.tour_pos >= g_app.tour_pool_cnt) {
            int has_locked = 0, i;
            for (i = 0; i < g_app.tour_next_cnt; i++) {
                if (g_app.tour_next[i] == g_app.tour_locked_idx) has_locked = 1;
            }
            if (!has_locked && g_app.tour_locked_idx >= 0)
                g_app.tour_next[g_app.tour_next_cnt++] = g_app.tour_locked_idx;

            g_app.tour_lock_side = -1;
            g_app.tour_locked_idx = -1;

            if (g_app.tour_next_cnt <= 1) {
                int winner = (g_app.tour_next_cnt == 1) ? g_app.tour_next[0] : li;
                tour_finish_with_winner(winner);
                return;
            }
            memcpy(g_app.tour_pool, g_app.tour_next, (size_t)g_app.tour_next_cnt * sizeof(int));
            g_app.tour_pool_cnt = g_app.tour_next_cnt;
            g_app.tour_next_cnt = 0;
            g_app.tour_round++;
            g_app.tour_hist_cnt = 0;
            if (g_app.tour_champ_mode) {
                g_app.tour_champ_left = g_app.tour_pool[0];
                g_app.tour_champ_right = g_app.tour_pool[1];
                g_app.tour_pos = 2;
            } else {
                g_app.tour_pos = 0;
            }
        }
        tour_load_pair();
        InvalidateRect(g_app.hwnd, NULL, FALSE);
        return;
    }

    /* Push history entry for reliable Undo */
    if (g_app.tour_hist_cnt >= g_app.tour_hist_cap) {
        int nc = g_app.tour_hist_cap ? g_app.tour_hist_cap * 2 : 64;
        TourHistory *nh = (TourHistory *)realloc(g_app.tour_hist, (size_t)nc * sizeof(TourHistory));
        if (nh) {
            g_app.tour_hist = nh;
            g_app.tour_hist_cap = nc;
        }
    }
    if (g_app.tour_hist_cnt < g_app.tour_hist_cap) {
        TourHistory *h = &g_app.tour_hist[g_app.tour_hist_cnt++];
        h->left_idx = li;
        h->right_idx = ri;
        h->added_count = 0;
        h->prev_pos = prev_pos;
        h->prev_next_cnt = prev_next_cnt;
        h->prev_champ_left = prev_cl;
        h->prev_champ_right = prev_cr;
        h->prev_champ_mode = g_app.tour_champ_mode;
    }

    /* Champion stay-on-screen mode (rapid culling) */
    if (g_app.tour_champ_mode) {
        int end_of_pool = 0;
        int final_winner = -1;

        if (choice == 0) {
            /* Left stays; replace right with next challenger */
            if (g_app.tour_pos < g_app.tour_pool_cnt) {
                g_app.tour_champ_right = g_app.tour_pool[g_app.tour_pos++];
            } else {
                g_app.tour_next[g_app.tour_next_cnt++] = li;
                final_winner = li;
                end_of_pool = 1;
            }
        } else if (choice == 1) {
            /* Right stays; replace left with next challenger */
            if (g_app.tour_pos < g_app.tour_pool_cnt) {
                g_app.tour_champ_left = g_app.tour_pool[g_app.tour_pos++];
            } else {
                g_app.tour_next[g_app.tour_next_cnt++] = ri;
                final_winner = ri;
                end_of_pool = 1;
            }
        } else if (choice == 2) {
            /* Keep both into next round, draw next pair */
            g_app.tour_next[g_app.tour_next_cnt++] = li;
            g_app.tour_next[g_app.tour_next_cnt++] = ri;
            if (g_app.tour_pos + 1 < g_app.tour_pool_cnt) {
                g_app.tour_champ_left = g_app.tour_pool[g_app.tour_pos++];
                g_app.tour_champ_right = g_app.tour_pool[g_app.tour_pos++];
            } else {
                if (g_app.tour_pos < g_app.tour_pool_cnt)
                    g_app.tour_next[g_app.tour_next_cnt++] = g_app.tour_pool[g_app.tour_pos++];
                end_of_pool = 1;
            }
        } else {
            /* Drop both, draw next pair */
            if (g_app.tour_pos + 1 < g_app.tour_pool_cnt) {
                g_app.tour_champ_left = g_app.tour_pool[g_app.tour_pos++];
                g_app.tour_champ_right = g_app.tour_pool[g_app.tour_pos++];
            } else {
                if (g_app.tour_pos < g_app.tour_pool_cnt) {
                    final_winner = g_app.tour_pool[g_app.tour_pos++];
                    g_app.tour_next[g_app.tour_next_cnt++] = final_winner;
                }
                end_of_pool = 1;
            }
        }

        if (end_of_pool) {
            if (g_app.tour_next_cnt == 0) {
                tour_stop();
                show_toast(L"\u5019\u88DC\u304C0\u679A\u306B\u306A\u308A\u307E\u3057\u305F");
                InvalidateRect(g_app.hwnd, NULL, FALSE);
                return;
            }
            if (g_app.tour_next_cnt == 1) {
                tour_finish_with_winner(g_app.tour_next[0]);
                return;
            }
            memcpy(g_app.tour_pool, g_app.tour_next, (size_t)g_app.tour_next_cnt * sizeof(int));
            g_app.tour_pool_cnt = g_app.tour_next_cnt;
            g_app.tour_next_cnt = 0;
            g_app.tour_champ_left = g_app.tour_pool[0];
            g_app.tour_champ_right = g_app.tour_pool[1];
            g_app.tour_pos = 2;
            g_app.tour_round++;
            g_app.tour_hist_cnt = 0;
        }
        (void)final_winner;
        tour_load_pair();
        InvalidateRect(g_app.hwnd, NULL, FALSE);
        return;
    }

    /* Classic round-pair tournament mode */
    if (g_app.tour_pos + 1 >= g_app.tour_pool_cnt)
        return;

    if (choice == 0) {
        g_app.tour_next[g_app.tour_next_cnt++] = li;
        added = 1;
    } else if (choice == 1) {
        g_app.tour_next[g_app.tour_next_cnt++] = ri;
        added = 1;
    } else if (choice == 2) {
        g_app.tour_next[g_app.tour_next_cnt++] = li;
        g_app.tour_next[g_app.tour_next_cnt++] = ri;
        added = 2;
    } else {
        added = 0; /* Drop both */
    }
    if (g_app.tour_hist_cnt > 0)
        g_app.tour_hist[g_app.tour_hist_cnt - 1].added_count = added;

    g_app.tour_pos += 2;

    if (g_app.tour_pos == g_app.tour_pool_cnt - 1) {
        g_app.tour_next[g_app.tour_next_cnt++] = g_app.tour_pool[g_app.tour_pos];
        g_app.tour_pos = g_app.tour_pool_cnt;
    }

    if (g_app.tour_pos >= g_app.tour_pool_cnt) {
        if (g_app.tour_next_cnt == 0) {
            tour_stop();
            show_toast(L"\u5019\u88DC\u304C0\u679A\u306B\u306A\u308A\u307E\u3057\u305F");
            InvalidateRect(g_app.hwnd, NULL, FALSE);
            return;
        }
        if (g_app.tour_next_cnt == 1) {
            tour_finish_with_winner(g_app.tour_next[0]);
            return;
        }
        memcpy(g_app.tour_pool, g_app.tour_next, (size_t)g_app.tour_next_cnt * sizeof(int));
        g_app.tour_pool_cnt = g_app.tour_next_cnt;
        g_app.tour_next_cnt = 0;
        g_app.tour_pos = 0;
        g_app.tour_round++;
        g_app.tour_hist_cnt = 0;
    }

    tour_load_pair();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void tour_undo(void)
{
    TourHistory h;
    if (!g_app.tour_active || g_app.tour_hist_cnt <= 0)
        return;
    tour_loupe_end(0);
    g_app.tour_solo_side = -1;
    h = g_app.tour_hist[--g_app.tour_hist_cnt];
    g_app.tour_pos = h.prev_pos;
    g_app.tour_next_cnt = h.prev_next_cnt;
    g_app.tour_champ_left = h.prev_champ_left;
    g_app.tour_champ_right = h.prev_champ_right;
    g_app.tour_champ_mode = h.prev_champ_mode;
    tour_load_pair();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void draw_tour_card(HDC hdc, int side, const RECT *box, const LoadedImage *img, int dir_idx, const wchar_t *key_lbl, int hovered)
{
    RECT img_box, lock_r, move_r;
    int pad = 5, top_btn_h = 24, label_h = 34;
    int is_locked = (g_app.tour_lock_side == side);
    int lock_hov = (g_app.tour_hover_btn == side);
    int move_hov = (g_app.tour_hover_btn == side + 2);

    fill_alpha_rect(hdc, box, hovered ? RGB(28, 36, 52) : RGB(18, 20, 25), 225);

    {
        HPEN pen = CreatePen(PS_SOLID, (is_locked || hovered) ? 2 : 1,
                             is_locked ? RGB(255, 195, 60)
                             : (hovered ? RGB(100, 190, 255) : RGB(58, 64, 78)));
        HGDIOBJ old_p = SelectObject(hdc, pen);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, box->left, box->top, box->right, box->bottom);
        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pen);
    }

    /* Card top-right buttons: [LOCK] and [選定移動] */
    SetRect(&move_r, box->right - 84, box->top + 4, box->right - 6, box->top + 4 + top_btn_h);
    SetRect(&lock_r, move_r.left - 72, box->top + 4, move_r.left - 5, box->top + 4 + top_btn_h);
    g_app.tour_lock_rects[side] = lock_r;
    g_app.tour_move_rects[side] = move_r;

    fill_alpha_rect(hdc, &lock_r,
        is_locked ? RGB(175, 125, 20) : (lock_hov ? RGB(75, 95, 135) : RGB(34, 38, 48)), 225);
    fill_alpha_rect(hdc, &move_r,
        move_hov ? RGB(60, 130, 90) : RGB(34, 38, 48), 225);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(245, 248, 255));
    DrawTextW(hdc, is_locked ? L"LOCKED" : L"LOCK", -1, &lock_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextW(hdc, L"\u9078\u5B9A(F10)", -1, &move_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&img_box, box->left + pad, box->top + top_btn_h + 7, box->right - pad, box->bottom - label_h - 4);
    g_app.tour_img_boxes[side] = img_box;
    if (img && img->bgr && img->w > 0 && img->h > 0) {
        int bw = img_box.right - img_box.left;
        int bh = img_box.bottom - img_box.top;
        if (bw > 4 && bh > 4) {
            double fw, fh, z = (g_app.tour_zoom >= 1.0) ? g_app.tour_zoom : 1.0;
            double ddw, ddh, cx, cy;
            int dw, dh, dx, dy, saved;
            BITMAPINFO bmi;

            tour_calc_fit_size(&img_box, img, &fw, &fh);
            ddw = fw * z;
            ddh = fh * z;
            dw = (int)(ddw + 0.5);
            dh = (int)(ddh + 0.5);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            cx = 0.5 * (double)(img_box.left + img_box.right);
            cy = 0.5 * (double)(img_box.top + img_box.bottom);
            dx = (int)(cx - ddw * 0.5 + g_app.tour_pan_x * ddw + 0.5);
            dy = (int)(cy - ddh * 0.5 + g_app.tour_pan_y * ddh + 0.5);

            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = img->w;
            bmi.bmiHeader.biHeight = -img->h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 24;
            bmi.bmiHeader.biCompression = BI_RGB;

            {
                const uint8_t *pix = (g_app.focus_peaking && side == 0 && g_app.tour_left_fx) ? g_app.tour_left_fx
                                   : (g_app.focus_peaking && side == 1 && g_app.tour_right_fx) ? g_app.tour_right_fx
                                   : img->bgr;
                saved = SaveDC(hdc);
                IntersectClipRect(hdc, img_box.left, img_box.top, img_box.right, img_box.bottom);
                if (g_app.tour_loupe_active || g_app.tour_dragging) {
                    SetStretchBltMode(hdc, COLORONCOLOR);
                } else {
                    SetStretchBltMode(hdc, HALFTONE);
                    SetBrushOrgEx(hdc, 0, 0, NULL);
                }
                StretchDIBits(hdc, dx, dy, dw, dh, 0, 0, img->w, img->h,
                              pix, &bmi, DIB_RGB_COLORS, SRCCOPY);
                RestoreDC(hdc, saved);
            }
        }
    }

    /* Footer label: filename + dimensions + EXIF exposure/datetime */
    {
        RECT lr1, lr2;
        wchar_t text1[256], text2[256];
        const wchar_t *nm = (dir_idx >= 0 && dir_idx < g_app.dir_count)
            ? basename_w(g_app.dir_entries[dir_idx].name) : L"";
        const ExifSummary *ex = &g_app.tour_exif[side];
        SetRect(&lr1, box->left + 8, box->bottom - label_h, box->right - 8, box->bottom - label_h / 2);
        SetRect(&lr2, box->left + 8, box->bottom - label_h / 2, box->right - 8, box->bottom - 2);
        _snwprintf(text1, 255, L"%ls  %ls  (%dx%d)", key_lbl, nm, img ? img->w : 0, img ? img->h : 0);
        text1[255] = L'\0';
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, hovered ? RGB(255, 255, 255) : RGB(226, 232, 242));
        DrawTextW(hdc, text1, -1, &lr1, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        text2[0] = L'\0';
        if (ex->valid) {
            if (ex->exposure[0] && ex->datetime[0])
                _snwprintf(text2, 255, L"%ls   |   %ls", ex->exposure, ex->datetime);
            else if (ex->exposure[0])
                _snwprintf(text2, 255, L"%ls", ex->exposure);
            else if (ex->datetime[0])
                _snwprintf(text2, 255, L"%ls", ex->datetime);
            else if (ex->model[0])
                _snwprintf(text2, 255, L"%ls", ex->model);
            text2[255] = L'\0';
        }
        if (text2[0]) {
            SetTextColor(hdc, RGB(155, 195, 235));
            DrawTextW(hdc, text2, -1, &lr2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
}

static void paint_tournament(HDC hdc, int cw, int ch)
{
    RECT top_r, bot_r;
    int margin = 6, gap = 6;
    int top_h = 32, bot_h = 30;
    int card_w = (cw - margin * 2 - gap) / 2;
    int card_y0 = top_h + 4;
    int card_y1 = ch - bot_h - 4;
    int li = -1, ri = -1;
    int remaining;
    wchar_t hdr[256];

    tour_current_pair_indices(&li, &ri);
    remaining = g_app.tour_champ_mode
        ? (g_app.tour_next_cnt + (g_app.tour_pool_cnt - g_app.tour_pos) + (li >= 0 ? 1 : 0) + (ri >= 0 ? 1 : 0))
        : (g_app.tour_next_cnt + (g_app.tour_pool_cnt - g_app.tour_pos));

    SetRect(&top_r, 0, 0, cw, top_h);
    fill_alpha_rect(hdc, &top_r, RGB(14, 16, 22), 225);
    {
        wchar_t zbuf[64] = L"";
        if (g_app.tour_loupe_active)
            _snwprintf(zbuf, 63, L"   |   [\u30EB\u30FC\u30DA %d%% (\u30DB\u30A4\u30FC\u30EB/+/-)]", g_app.tour_loupe_pct);
        else if (g_app.tour_zoom > 1.01)
            _snwprintf(zbuf, 63, L"   |   \u30BA\u30FC\u30E0 %d%%", (int)(g_app.tour_zoom * 100.0 + 0.5));
        zbuf[63] = L'\0';
        _snwprintf(hdr, 255,
            L"  %ls   |   Round %d   |   \u6B8B\u308A %d \u679A%ls%ls%ls%ls",
            g_app.tour_champ_mode ? L"\u52DD\u3061\u629C\u304D (\u738B\u8005\u5C45\u6B8B\u308A)" : L"\u30C8\u30FC\u30CA\u30E1\u30F3\u30C8 (\u30E9\u30A6\u30F3\u30C9\u6226)",
            g_app.tour_round,
            remaining,
            g_app.tour_solo_side >= 0 ? L"   |   [\u5358\u72EC\u78BA\u8A8D\u4E2D: Enter\u3067\u623B\u308B]" : L"",
            g_app.tour_lock_side == 0 ? L"   |   [\u5DE6LOCK\u4E2D]"
            : (g_app.tour_lock_side == 1 ? L"   |   [\u53F3LOCK\u4E2D]" : L""),
            zbuf,
            g_app.focus_peaking ? L"   |   [\u30D4\u30F3\u30C8\u7740\u8272ON]" : L"");
        hdr[255] = L'\0';
    }
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, g_app.tour_loupe_active ? RGB(130, 215, 255) : RGB(240, 245, 255));
    DrawTextW(hdc, hdr, -1, &top_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (g_app.tour_solo_side == 0) {
        SetRect(&g_app.tour_left_rect, margin, card_y0, cw - margin, card_y1);
        SetRectEmpty(&g_app.tour_right_rect);
        SetRectEmpty(&g_app.tour_lock_rects[1]);
        SetRectEmpty(&g_app.tour_move_rects[1]);
        draw_tour_card(hdc, 0, &g_app.tour_left_rect, &g_app.tour_left_img, li, L"[\u5DE6 / \u5358\u72EC]", 1);
    } else if (g_app.tour_solo_side == 1) {
        SetRectEmpty(&g_app.tour_left_rect);
        SetRectEmpty(&g_app.tour_lock_rects[0]);
        SetRectEmpty(&g_app.tour_move_rects[0]);
        SetRect(&g_app.tour_right_rect, margin, card_y0, cw - margin, card_y1);
        draw_tour_card(hdc, 1, &g_app.tour_right_rect, &g_app.tour_right_img, ri, L"[\u53F3 / \u5358\u72EC]", 1);
    } else {
        SetRect(&g_app.tour_left_rect,  margin, card_y0, margin + card_w, card_y1);
        SetRect(&g_app.tour_right_rect, margin + card_w + gap, card_y0, cw - margin, card_y1);
        draw_tour_card(hdc, 0, &g_app.tour_left_rect,  &g_app.tour_left_img,  li, L"[\u2190 / 1]", g_app.tour_hover_side == 0);
        draw_tour_card(hdc, 1, &g_app.tour_right_rect, &g_app.tour_right_img, ri, L"[\u2192 / 2]", g_app.tour_hover_side == 1);
    }

    SetRect(&bot_r, 0, ch - bot_h, cw, ch);
    fill_alpha_rect(hdc, &bot_r, RGB(14, 16, 22), 220);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(205, 212, 226));
    DrawTextW(hdc,
        L"[\u2190/\u2192] \u9078\u629E | [Shift/\u53F3\u9577\u62BC\u3057] 100%\u7B49\u500D | [Enter] \u5358\u72EC\u78BA\u8A8D | [Space] \u4E21\u65B9\u6B8B\u3059 | [\u2193/Del] \u4E21\u65B9\u30DC\u30C4 | [F10/K] \u9078\u5B9A | [Tab] \u65B9\u5F0F\u5207\u66FF | [U] \u623B\u3059",
        -1, &bot_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    draw_top_right_controls(hdc, cw);
}

/* -------------------------------------------------------------------------
 * Justified Gallery thumbnail view (Tab / Y)
 * ------------------------------------------------------------------------- */

static void gal_ensure_buffers(void)
{
    int n = g_app.dir_count;
    if (n <= 0) {
        gal_free_buffers();
        return;
    }
    if (g_app.gal_tile_cnt != n) {
        free(g_app.gal_tiles);
        g_app.gal_tiles = (GalTile *)calloc((size_t)n, sizeof(GalTile));
        g_app.gal_tile_cnt = g_app.gal_tiles ? n : 0;
    }
    if (g_app.gal_aspect_cnt != n) {
        int i;
        free(g_app.gal_aspects);
        g_app.gal_aspects = (float *)malloc((size_t)n * sizeof(float));
        g_app.gal_aspect_cnt = g_app.gal_aspects ? n : 0;
        for (i = 0; i < g_app.gal_aspect_cnt; i++)
            g_app.gal_aspects[i] = 1.3333f;
    }
    if (g_app.gal_sel_cnt != n) {
        free(g_app.gal_sel);
        g_app.gal_sel = (uint8_t *)calloc((size_t)n, sizeof(uint8_t));
        g_app.gal_sel_cnt = g_app.gal_sel ? n : 0;
    }
}

static int gal_selected_count(void)
{
    int i, c = 0;
    for (i = 0; i < g_app.gal_sel_cnt && i < g_app.dir_count; i++) {
        if (g_app.gal_sel[i]) c++;
    }
    return c;
}

static const wchar_t *gal_group_mode_label(void)
{
    switch (g_app.gal_group_mode) {
    case GAL_GRP_YEAR:   return L"\u5E74\u3054\u3068";
    case GAL_GRP_MONTH:  return L"\u6708\u3054\u3068";
    case GAL_GRP_DAY:    return L"\u65E5\u3054\u3068";
    case GAL_GRP_FOLDER: return L"\u30D5\u30A9\u30EB\u30C0";
    default:             return L"\u306A\u3057";
    }
}

static void gal_make_group_key(int dir_idx, wchar_t *out_key, size_t cap, int *out_sort_num)
{
    *out_sort_num = 0;
    out_key[0] = L'\0';
    if (dir_idx < 0 || dir_idx >= g_app.dir_count) return;

    if (g_app.gal_group_mode == GAL_GRP_FOLDER) {
        const wchar_t *nm = g_app.dir_entries[dir_idx].name;
        const wchar_t *s1 = nm ? wcsrchr(nm, L'\\') : NULL;
        const wchar_t *s2 = nm ? wcsrchr(nm, L'/') : NULL;
        const wchar_t *sp = (s1 && s2) ? (s1 > s2 ? s1 : s2) : (s1 ? s1 : s2);
        if (sp && sp > nm) {
            size_t len = (size_t)(sp - nm);
            if (len >= cap) len = cap - 1;
            memcpy(out_key, nm, len * sizeof(wchar_t));
            out_key[len] = L'\0';
        } else {
            wcsncpy(out_key, L"(\u30EB\u30FC\u30C8)", cap - 1);
            out_key[cap - 1] = L'\0';
        }
        return;
    }

    if (g_app.gal_group_mode >= GAL_GRP_YEAR && g_app.gal_group_mode <= GAL_GRP_DAY) {
        uint64_t mt = g_app.dir_entries[dir_idx].mtime;
        if (!g_app.zip_arc && mt > 0) {
            FILETIME ft, lft;
            SYSTEMTIME st;
            ft.dwLowDateTime  = (DWORD)(mt & 0xFFFFFFFFu);
            ft.dwHighDateTime = (DWORD)(mt >> 32);
            if (FileTimeToLocalFileTime(&ft, &lft) && FileTimeToSystemTime(&lft, &st) &&
                st.wYear >= 1970 && st.wYear <= 2100) {
                if (g_app.gal_group_mode == GAL_GRP_YEAR) {
                    *out_sort_num = (int)st.wYear;
                    _snwprintf(out_key, cap - 1, L"%04u\u5E74", st.wYear);
                } else if (g_app.gal_group_mode == GAL_GRP_MONTH) {
                    *out_sort_num = (int)st.wYear * 100 + (int)st.wMonth;
                    _snwprintf(out_key, cap - 1, L"%04u\u5E74%02u\u6708", st.wYear, st.wMonth);
                } else {
                    *out_sort_num = (int)st.wYear * 10000 + (int)st.wMonth * 100 + (int)st.wDay;
                    _snwprintf(out_key, cap - 1, L"%04u\u5E74%02u\u6708%02u\u65E5", st.wYear, st.wMonth, st.wDay);
                }
                out_key[cap - 1] = L'\0';
                return;
            }
        }
        *out_sort_num = -1;
        wcsncpy(out_key, L"\u65E5\u4ED8\u4E0D\u660E", cap - 1);
        out_key[cap - 1] = L'\0';
    }
}

typedef struct GalSortItem {
    int     dir_idx;
    int     sort_num;
    wchar_t key[64];
} GalSortItem;

static int cmp_gal_sort_item(const void *pa, const void *pb)
{
    const GalSortItem *a = (const GalSortItem *)pa;
    const GalSortItem *b = (const GalSortItem *)pb;
    if (g_app.gal_group_mode == GAL_GRP_FOLDER) {
        int c = natural_cmp_w(a->key, b->key);
        if (c != 0) return c;
    } else {
        /* Newer dates first (Google Photos style) */
        if (a->sort_num != b->sort_num)
            return (a->sort_num > b->sort_num) ? -1 : 1;
    }
    return (a->dir_idx < b->dir_idx) ? -1 : (a->dir_idx > b->dir_idx ? 1 : 0);
}

static void gal_layout_range(int start_pos, int end_pos, int avail_w, int margin, int gap, int target_h, int *io_y)
{
    int row_start = start_pos;
    int y = *io_y;

    if (g_app.gal_tile_mode) {
        /* Uniform square cover tiles packed edge-to-edge */
        int cols = (avail_w + gap) / (target_h + gap);
        int tile_w, tile_h, pos, col;
        if (cols < 1) cols = 1;
        tile_w = (avail_w - gap * (cols - 1)) / cols;
        if (tile_w < 48) tile_w = 48;
        tile_h = tile_w;

        for (pos = start_pos; pos < end_pos; pos++) {
            col = (pos - start_pos) % cols;
            if (col == 0 && pos > start_pos)
                y += tile_h + gap;
            g_app.gal_tiles[pos].x = margin + col * (tile_w + gap);
            g_app.gal_tiles[pos].y = y;
            g_app.gal_tiles[pos].w = (col == cols - 1) ? ((margin + avail_w) - (margin + col * (tile_w + gap))) : tile_w;
            g_app.gal_tiles[pos].h = tile_h;
        }
        if (end_pos > start_pos)
            y += tile_h + gap;
        *io_y = y;
        return;
    }

    while (row_start < end_pos) {
        double sum_ar = 0.0;
        int row_end = row_start;
        int row_cnt = 0;
        int is_last_row = 0;
        double row_h = (double)target_h;
        int x, i;

        while (row_end < end_pos) {
            int di = g_app.gal_tiles[row_end].dir_idx;
            double ar = (di >= 0 && di < g_app.gal_aspect_cnt) ? (double)g_app.gal_aspects[di] : 1.3333;
            if (ar < 0.35) ar = 0.35;
            if (ar > 3.20) ar = 3.20;
            sum_ar += ar;
            row_cnt++;
            row_end++;
            if (sum_ar * (double)target_h + (double)(gap * (row_cnt - 1)) >= (double)avail_w)
                break;
        }
        if (row_end == end_pos &&
            sum_ar * (double)target_h + (double)(gap * (row_cnt - 1)) < (double)avail_w * 0.85) {
            is_last_row = 1;
        }

        if (!is_last_row && sum_ar > 0.01) {
            row_h = ((double)avail_w - (double)(gap * (row_cnt - 1))) / sum_ar;
            if (row_h < (double)target_h * 0.55) row_h = (double)target_h * 0.55;
            if (row_h > (double)target_h * 1.65) row_h = (double)target_h * 1.65;
        }

        {
            int ih = (int)(row_h + 0.5);
            if (ih < 40) ih = 40;
            x = margin;
            for (i = row_start; i < row_end; i++) {
                int di = g_app.gal_tiles[i].dir_idx;
                double ar = (di >= 0 && di < g_app.gal_aspect_cnt) ? (double)g_app.gal_aspects[di] : 1.3333;
                int iw;
                if (ar < 0.35) ar = 0.35;
                if (ar > 3.20) ar = 3.20;
                if (!is_last_row && i == row_end - 1) {
                    iw = (margin + avail_w) - x;
                    if (iw < 24) iw = (int)(ar * row_h + 0.5);
                } else {
                    iw = (int)(ar * row_h + 0.5);
                    if (iw < 24) iw = 24;
                }
                g_app.gal_tiles[i].x = x;
                g_app.gal_tiles[i].y = y;
                g_app.gal_tiles[i].w = iw;
                g_app.gal_tiles[i].h = ih;
                x += iw + gap;
            }
            y += ih + gap;
        }
        row_start = row_end;
    }

    *io_y = y;
}

static void gal_rebuild_layout(int cw)
{
    int n = g_app.dir_count;
    int margin = 10, gap = 6, sb_w = 14;
    int avail_w = cw - margin * 2 - sb_w;
    int target_h = g_app.gal_row_h;
    int y = margin;
    int i;

    gal_ensure_buffers();
    free(g_app.gal_headers);
    g_app.gal_headers = NULL;
    g_app.gal_hdr_cnt = 0;

    if (n <= 0 || !g_app.gal_tiles || !g_app.gal_aspects) {
        g_app.gal_total_h = 0;
        g_app.gal_layout_dirty = 0;
        g_app.gal_layout_cw = cw;
        return;
    }
    if (avail_w < 160) avail_w = 160;
    if (target_h < 80) target_h = 80;
    if (target_h > 360) target_h = 360;

    if (g_app.gal_group_mode == GAL_GRP_NONE) {
        for (i = 0; i < n; i++)
            g_app.gal_tiles[i].dir_idx = i;
        gal_layout_range(0, n, avail_w, margin, gap, target_h, &y);
    } else {
        GalSortItem *items = (GalSortItem *)malloc((size_t)n * sizeof(GalSortItem));
        int hdr_cap = 32;
        int pos = 0;
        if (!items) {
            for (i = 0; i < n; i++) g_app.gal_tiles[i].dir_idx = i;
            gal_layout_range(0, n, avail_w, margin, gap, target_h, &y);
            g_app.gal_total_h = y + margin;
            return;
        }
        for (i = 0; i < n; i++) {
            items[i].dir_idx = i;
            gal_make_group_key(i, items[i].key, 64, &items[i].sort_num);
        }
        qsort(items, (size_t)n, sizeof(GalSortItem), cmp_gal_sort_item);
        for (i = 0; i < n; i++)
            g_app.gal_tiles[i].dir_idx = items[i].dir_idx;

        g_app.gal_headers = (GalHeader *)malloc((size_t)hdr_cap * sizeof(GalHeader));
        while (pos < n) {
            int end = pos + 1;
            while (end < n && wcscmp(items[end].key, items[pos].key) == 0)
                end++;
            if (g_app.gal_headers) {
                if (g_app.gal_hdr_cnt >= hdr_cap) {
                    int nc = hdr_cap * 2;
                    GalHeader *nh = (GalHeader *)realloc(g_app.gal_headers, (size_t)nc * sizeof(GalHeader));
                    if (nh) { g_app.gal_headers = nh; hdr_cap = nc; }
                }
                if (g_app.gal_hdr_cnt < hdr_cap) {
                    GalHeader *h = &g_app.gal_headers[g_app.gal_hdr_cnt++];
                    if (pos > 0) y += 8;
                    h->y = y;
                    h->h = 30;
                    h->start_pos = pos;
                    h->end_pos = end;
                    _snwprintf(h->label, 95, L"%ls   (%d\u679A)", items[pos].key, end - pos);
                    h->label[95] = L'\0';
                    y += h->h + 4;
                }
            }
            gal_layout_range(pos, end, avail_w, margin, gap, target_h, &y);
            pos = end;
        }
        free(items);
    }

    g_app.gal_total_h = y + margin;
    g_app.gal_layout_dirty = 0;
    g_app.gal_layout_cw = cw;
}

static void gal_clamp_scroll(int ch)
{
    int view_h = ch - 38 - 28;
    int max_s;
    if (view_h < 60) view_h = 60;
    max_s = g_app.gal_total_h - view_h;
    if (max_s < 0) max_s = 0;
    if (g_app.gal_scroll_y < 0) g_app.gal_scroll_y = 0;
    if (g_app.gal_scroll_y > max_s) g_app.gal_scroll_y = max_s;
}

static void gal_ensure_visible(int pos, int ch)
{
    int view_h = ch - 38 - 28;
    if (pos < 0 || pos >= g_app.gal_tile_cnt || !g_app.gal_tiles) return;
    if (view_h < 60) view_h = 60;
    {
        int ty0 = g_app.gal_tiles[pos].y;
        int ty1 = ty0 + g_app.gal_tiles[pos].h;
        if (ty0 < g_app.gal_scroll_y + 12)
            g_app.gal_scroll_y = ty0 - 12;
        else if (ty1 > g_app.gal_scroll_y + view_h - 12)
            g_app.gal_scroll_y = ty1 - view_h + 12;
    }
    gal_clamp_scroll(ch);
}

static void gal_schedule_prefetch(int ch)
{
    const wchar_t *jobs[120];
    int nj = 0, i;
    int max_jobs = zip_reader_is_7z(g_app.zip_arc) ? 24 : 100;
    int view_h = ch - 38 - 28;
    int y0 = g_app.gal_scroll_y - 240;
    int y1 = g_app.gal_scroll_y + view_h + 480;

    if (!g_app.gal_tiles || g_app.dir_count <= 0) return;
    for (i = 0; i < g_app.dir_count && i < g_app.gal_tile_cnt && nj < max_jobs; i++) {
        int ty0 = g_app.gal_tiles[i].y;
        int ty1 = ty0 + g_app.gal_tiles[i].h;
        int di = g_app.gal_tiles[i].dir_idx;
        if (di >= 0 && di < g_app.dir_count && ty1 >= y0 && ty0 <= y1) {
            if (!img_cache_get_thumb(g_app.dir_entries[di].path, NULL))
                jobs[nj++] = g_app.dir_entries[di].path;
        }
    }
    if (nj > 0)
        img_cache_set_thumb_prefetch(jobs, nj);
}

static int gal_hit_test(int mx, int my)
{
    int top_h = 38;
    int cy = my - top_h + g_app.gal_scroll_y;
    int i;
    if (!g_app.gal_tiles || my < top_h) return -1;
    for (i = 0; i < g_app.gal_tile_cnt && i < g_app.dir_count; i++) {
        const GalTile *t = &g_app.gal_tiles[i];
        if (mx >= t->x && mx < t->x + t->w && cy >= t->y && cy < t->y + t->h)
            return i;
    }
    return -1;
}

static int gal_hit_test_header(int my)
{
    int top_h = 38;
    int cy = my - top_h + g_app.gal_scroll_y;
    int i;
    if (!g_app.gal_headers || my < top_h) return -1;
    for (i = 0; i < g_app.gal_hdr_cnt; i++) {
        if (cy >= g_app.gal_headers[i].y && cy < g_app.gal_headers[i].y + g_app.gal_headers[i].h)
            return i;
    }
    return -1;
}

static void gal_apply_size_from_x(HWND hwnd, int x)
{
    RECT rc;
    int l = g_app.gal_sz_track_rect.left;
    int r = g_app.gal_sz_track_rect.right;
    double t;
    int nh;
    if (r <= l) return;
    t = (double)(x - l) / (double)(r - l);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    nh = 80 + (int)(t * (360.0 - 80.0) + 0.5);
    if (nh != g_app.gal_row_h) {
        g_app.gal_row_h = nh;
        GetClientRect(hwnd, &rc);
        gal_rebuild_layout(rc.right - rc.left);
        gal_ensure_visible(g_app.gal_focus, rc.bottom - rc.top);
        gal_schedule_prefetch(rc.bottom - rc.top);
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void gal_cycle_group_mode(HWND hwnd)
{
    static const int order[GAL_GRP_COUNT] = {
        GAL_GRP_NONE, GAL_GRP_MONTH, GAL_GRP_DAY, GAL_GRP_YEAR, GAL_GRP_FOLDER
    };
    RECT rc;
    int i, next_m = GAL_GRP_MONTH;
    for (i = 0; i < GAL_GRP_COUNT; i++) {
        if (order[i] == g_app.gal_group_mode) {
            next_m = order[(i + 1) % GAL_GRP_COUNT];
            break;
        }
    }
    g_app.gal_group_mode = next_m;
    g_app.gal_scroll_y = 0;
    g_app.gal_focus = 0;
    GetClientRect(hwnd, &rc);
    gal_rebuild_layout(rc.right - rc.left);
    gal_clamp_scroll(rc.bottom - rc.top);
    gal_schedule_prefetch(rc.bottom - rc.top);
    {
        wchar_t msg[64];
        _snwprintf(msg, 63, L"\u30B0\u30EB\u30FC\u30D7\u8868\u793A: %ls", gal_group_mode_label());
        msg[63] = L'\0';
        show_toast(msg);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void gal_open(void)
{
    RECT rc;
    int i;
    if (g_app.dir_count <= 0) {
        show_toast(L"\u8868\u793A\u3059\u308B\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    if (g_app.tour_active)
        tour_stop();
    g_app.gal_active = 1;
    g_app.gal_hover = -1;
    GetClientRect(g_app.hwnd, &rc);
    gal_rebuild_layout(rc.right - rc.left);
    g_app.gal_focus = 0;
    for (i = 0; i < g_app.gal_tile_cnt; i++) {
        if (g_app.gal_tiles[i].dir_idx == g_app.dir_index) {
            g_app.gal_focus = i;
            break;
        }
    }
    g_app.gal_anchor = g_app.gal_focus;
    gal_ensure_visible(g_app.gal_focus, rc.bottom - rc.top);
    gal_schedule_prefetch(rc.bottom - rc.top);
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void gal_close_and_open_pos(int pos)
{
    int idx = (pos >= 0 && pos < g_app.gal_tile_cnt && g_app.gal_tiles)
        ? g_app.gal_tiles[pos].dir_idx : -1;
    g_app.gal_active = 0;
    g_app.gal_sb_dragging = 0;
    g_app.gal_sz_dragging = 0;
    if (idx >= 0 && idx < g_app.dir_count) {
        if (!g_app.zip_arc && is_zip_ext_w(g_app.dir_entries[idx].path)) {
            wchar_t zpath[MAX_PATH * 2];
            wcsncpy(zpath, g_app.dir_entries[idx].path, MAX_PATH * 2 - 1);
            zpath[MAX_PATH * 2 - 1] = L'\0';
            load_image_file(zpath, 1);
        } else if (idx != g_app.dir_index) {
            if (load_image_file(g_app.dir_entries[idx].path, 0)) {
                g_app.dir_index = idx;
                schedule_prefetch();
                update_title();
            }
        }
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void gal_start_tournament_from_selection(void)
{
    int sel_cnt = gal_selected_count();
    if (sel_cnt >= 2) {
        int i, k = 0;
        tour_stop();
        g_app.gal_active = 0;
        g_app.tour_pool = (int *)malloc((size_t)sel_cnt * sizeof(int));
        g_app.tour_next = (int *)malloc((size_t)sel_cnt * sizeof(int));
        if (!g_app.tour_pool || !g_app.tour_next) {
            tour_stop();
            return;
        }
        for (i = 0; i < g_app.dir_count && i < g_app.gal_sel_cnt; i++) {
            if (g_app.gal_sel[i])
                g_app.tour_pool[k++] = i;
        }
        g_app.tour_pool_cnt = k;
        g_app.tour_next_cnt = 0;
        g_app.tour_round = 1;
        g_app.tour_champ_mode = 1;
        g_app.tour_champ_left = g_app.tour_pool[0];
        g_app.tour_champ_right = g_app.tour_pool[1];
        g_app.tour_pos = 2;
        g_app.tour_solo_side = -1;
        g_app.tour_lock_side = -1;
        g_app.tour_locked_idx = -1;
        g_app.tour_hover_side = -1;
        g_app.tour_hover_btn = -1;
        g_app.tour_active = 1;
        tour_load_pair();
        {
            wchar_t msg[96];
            _snwprintf(msg, 95, L"\u9078\u629E\u3057\u305F %d \u679A\u3067\u52DD\u3061\u629C\u304D\u3092\u958B\u59CB\u3057\u307E\u3057\u305F", k);
            msg[95] = L'\0';
            show_toast(msg);
        }
        InvalidateRect(g_app.hwnd, NULL, FALSE);
    } else {
        g_app.gal_active = 0;
        tour_start();
    }
}

static void gal_move_selected_to_select(void)
{
    int sel_cnt = gal_selected_count();
    int moved = 0, i;
    if (g_app.zip_arc) {
        show_toast(L"\u66F8\u5EAB\u5185\u306E\u753B\u50CF\u306F\u79FB\u52D5\u3067\u304D\u307E\u305B\u3093");
        return;
    }
    if (sel_cnt > 0) {
        for (i = g_app.dir_count - 1; i >= 0; i--) {
            if (i < g_app.gal_sel_cnt && g_app.gal_sel[i]) {
                if (move_file_to_select_folder(g_app.dir_entries[i].path, NULL, 0)) {
                    free(g_app.dir_entries[i].path);
                    free(g_app.dir_entries[i].name);
                    if (i + 1 < g_app.dir_count)
                        memmove(&g_app.dir_entries[i], &g_app.dir_entries[i + 1],
                                (size_t)(g_app.dir_count - i - 1) * sizeof(DirEntry));
                    g_app.dir_count--;
                    moved++;
                }
            }
        }
    } else if (g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt && g_app.gal_tiles) {
        int idx = g_app.gal_tiles[g_app.gal_focus].dir_idx;
        if (idx >= 0 && idx < g_app.dir_count && move_file_to_select_folder(g_app.dir_entries[idx].path, NULL, 0)) {
            free(g_app.dir_entries[idx].path);
            free(g_app.dir_entries[idx].name);
            if (idx + 1 < g_app.dir_count)
                memmove(&g_app.dir_entries[idx], &g_app.dir_entries[idx + 1],
                        (size_t)(g_app.dir_count - idx - 1) * sizeof(DirEntry));
            g_app.dir_count--;
            moved = 1;
        }
    }
    if (moved > 0) {
        RECT rc;
        wchar_t msg[128];
        gal_free_buffers();
        if (g_app.gal_focus >= g_app.dir_count) g_app.gal_focus = g_app.dir_count - 1;
        if (g_app.gal_focus < 0) g_app.gal_focus = 0;
        GetClientRect(g_app.hwnd, &rc);
        gal_rebuild_layout(rc.right - rc.left);
        gal_clamp_scroll(rc.bottom - rc.top);
        gal_schedule_prefetch(rc.bottom - rc.top);
        _snwprintf(msg, 127, L"%d \u679A\u3092 [%ls] \u3078\u79FB\u52D5\u3057\u307E\u3057\u305F", moved, g_app.select_folder);
        msg[127] = L'\0';
        show_toast(msg);
        InvalidateRect(g_app.hwnd, NULL, FALSE);
    }
}

static void paint_gallery(HDC hdc, int cw, int ch)
{
    int top_h = 38, bot_h = 28;
    int view_h = ch - top_h - bot_h;
    int i, saved, relayout_needed = 0;
    RECT top_r, bot_r;
    wchar_t hdr[256];

    if (g_app.gal_layout_dirty || g_app.gal_layout_cw != cw || g_app.gal_tile_cnt != g_app.dir_count)
        gal_rebuild_layout(cw);
    gal_clamp_scroll(ch);

    /* Top header bar with Group button and Thumbnail Size slider */
    SetRect(&top_r, 0, 0, cw, top_h);
    fill_alpha_rect(hdc, &top_r, RGB(14, 16, 22), 232);
    _snwprintf(hdr, 255,
        L"  \u30AE\u30E3\u30E9\u30EA\u30FC%ls   |   %d \u679A   |   \u9078\u629E: %d",
        g_app.zip_arc ? L" [\u66F8\u5EAB]" : L"",
        g_app.dir_count, gal_selected_count());
    hdr[255] = L'\0';
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(238, 244, 255));
    DrawTextW(hdc, hdr, -1, &top_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Right-side controls in header: [表示: XX] [並び: XX] [グループ: XX] [小 ──●── 大] */
    {
        int right_margin = g_app.windowed_mode ? 12 : 96;
        int sz_w = 170, grp_w = 110, sort_w = 104, mode_w = 96;
        int sz_r = cw - right_margin;
        int sz_l = sz_r - sz_w;
        int grp_r = sz_l - 8;
        int grp_l = grp_r - grp_w;
        int sort_r = grp_l - 8;
        int sort_l = sort_r - sort_w;
        int mode_r = sort_l - 8;
        int mode_l = mode_r - mode_w;
        RECT tr, fill_r, lbl_l, lbl_r;
        int track_l, track_r, track_cy, knob_x, knob_r;
        double ratio;
        wchar_t grp_lbl[48], sort_lbl[48];

        SetRect(&g_app.gal_mode_btn_rect, mode_l, 6, mode_r, top_h - 6);
        fill_alpha_rect(hdc, &g_app.gal_mode_btn_rect,
            g_app.gal_tile_mode ? RGB(45, 105, 185) : RGB(38, 44, 58), 220);
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(80, 100, 135));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.gal_mode_btn_rect.left, g_app.gal_mode_btn_rect.top,
                      g_app.gal_mode_btn_rect.right, g_app.gal_mode_btn_rect.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(242, 246, 255));
        DrawTextW(hdc, g_app.gal_tile_mode ? L"\u8868\u793A: \u30BF\u30A4\u30EB" : L"\u8868\u793A: \u6577\u304D\u8A70\u3081",
                  -1, &g_app.gal_mode_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&g_app.gal_sort_btn_rect, sort_l, 6, sort_r, top_h - 6);
        fill_alpha_rect(hdc, &g_app.gal_sort_btn_rect, RGB(38, 44, 58), 220);
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(80, 100, 135));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.gal_sort_btn_rect.left, g_app.gal_sort_btn_rect.top,
                      g_app.gal_sort_btn_rect.right, g_app.gal_sort_btn_rect.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
        _snwprintf(sort_lbl, 47, L"\u4E26\u3073: %ls\u25BE", sort_label_w());
        sort_lbl[47] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(242, 246, 255));
        DrawTextW(hdc, sort_lbl, -1, &g_app.gal_sort_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&g_app.gal_grp_btn_rect, grp_l, 6, grp_r, top_h - 6);
        fill_alpha_rect(hdc, &g_app.gal_grp_btn_rect,
            g_app.gal_group_mode != GAL_GRP_NONE ? RGB(45, 105, 185) : RGB(38, 44, 58), 220);
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(80, 100, 135));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.gal_grp_btn_rect.left, g_app.gal_grp_btn_rect.top,
                      g_app.gal_grp_btn_rect.right, g_app.gal_grp_btn_rect.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
        _snwprintf(grp_lbl, 47, L"\u30B0\u30EB\u30FC\u30D7: %ls", gal_group_mode_label());
        grp_lbl[47] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(242, 246, 255));
        DrawTextW(hdc, grp_lbl, -1, &g_app.gal_grp_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        /* Thumbnail size slider */
        SetRect(&g_app.gal_sz_bar_rect, sz_l, 4, sz_r, top_h - 4);
        SetRect(&lbl_l, sz_l, 4, sz_l + 20, top_h - 4);
        SetRect(&lbl_r, sz_r - 20, 4, sz_r, top_h - 4);
        SetTextColor(hdc, RGB(185, 198, 218));
        DrawTextW(hdc, L"\u5C0F", -1, &lbl_l, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L"\u5927", -1, &lbl_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        track_l = lbl_l.right + 6;
        track_r = lbl_r.left - 6;
        track_cy = top_h / 2;
        SetRect(&g_app.gal_sz_track_rect, track_l, 4, track_r, top_h - 4);
        SetRect(&tr, track_l, track_cy - 2, track_r, track_cy + 2);
        fill_alpha_rect(hdc, &tr, RGB(65, 74, 92), 230);

        ratio = (double)(g_app.gal_row_h - 80) / (360.0 - 80.0);
        if (ratio < 0.0) ratio = 0.0;
        if (ratio > 1.0) ratio = 1.0;
        knob_x = track_l + (int)(ratio * (double)(track_r - track_l) + 0.5);
        SetRect(&fill_r, track_l, track_cy - 2, knob_x, track_cy + 2);
        fill_alpha_rect(hdc, &fill_r, RGB(88, 172, 255), 245);

        knob_r = g_app.gal_sz_dragging ? 9 : 7;
        {
            HBRUSH br = CreateSolidBrush(g_app.gal_sz_dragging ? RGB(135, 208, 255) : RGB(238, 245, 255));
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(35, 95, 175));
            HGDIOBJ ob = SelectObject(hdc, br);
            HGDIOBJ op = SelectObject(hdc, pen);
            Ellipse(hdc, knob_x - knob_r, track_cy - knob_r, knob_x + knob_r, track_cy + knob_r);
            SelectObject(hdc, ob);
            SelectObject(hdc, op);
            DeleteObject(br);
            DeleteObject(pen);
        }
    }

    /* Clipped tile viewport */
    saved = SaveDC(hdc);
    IntersectClipRect(hdc, 0, top_h, cw, ch - bot_h);

    /* Draw group section headers */
    for (i = 0; i < g_app.gal_hdr_cnt && g_app.gal_headers; i++) {
        const GalHeader *gh = &g_app.gal_headers[i];
        int hy = top_h + gh->y - g_app.gal_scroll_y;
        RECT hr, line_r;
        if (hy + gh->h < top_h || hy > ch - bot_h)
            continue;
        SetRect(&hr, 10, hy, cw - 24, hy + gh->h);
        fill_alpha_rect(hdc, &hr, RGB(24, 30, 42), 185);
        SetRect(&line_r, 10, hy + gh->h - 1, cw - 24, hy + gh->h);
        fill_alpha_rect(hdc, &line_r, RGB(70, 110, 165), 180);
        SelectObject(hdc, g_app.hfont_ui);
        SetTextColor(hdc, RGB(220, 232, 250));
        hr.left += 10;
        DrawTextW(hdc, gh->label, -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    for (i = 0; i < g_app.gal_tile_cnt && i < g_app.dir_count; i++) {
        const GalTile *t = &g_app.gal_tiles[i];
        int di = t->dir_idx;
        int sy = top_h + t->y - g_app.gal_scroll_y;
        RECT tr;
        LoadedImage th;
        int is_foc = (i == g_app.gal_focus);
        int is_hov = (i == g_app.gal_hover);
        int is_sel = (di >= 0 && di < g_app.gal_sel_cnt && g_app.gal_sel[di]) ? 1 : 0;

        if (di < 0 || di >= g_app.dir_count)
            continue;
        if (sy + t->h < top_h || sy > ch - bot_h)
            continue;

        SetRect(&tr, t->x, sy, t->x + t->w, sy + t->h);

        if (img_cache_get_thumb(g_app.dir_entries[di].path, &th)) {
            if (!g_app.gal_tile_mode && th.w > 0 && th.h > 0 && di < g_app.gal_aspect_cnt) {
                float real_ar = (float)th.w / (float)th.h;
                if (fabsf(real_ar - g_app.gal_aspects[di]) > 0.02f) {
                    g_app.gal_aspects[di] = real_ar;
                    relayout_needed = 1;
                }
            }
            {
                BITMAPINFO bmi;
                int src_x = 0, src_y = 0, src_w = th.w, src_h = th.h;
                const uint8_t *row_ptr;
                if (g_app.gal_tile_mode && th.w > 0 && th.h > 0 && t->w > 0 && t->h > 0) {
                    /* Center-crop (object-fit: cover) to pack tile edge-to-edge */
                    double img_ar  = (double)th.w / (double)th.h;
                    double tile_ar = (double)t->w / (double)t->h;
                    if (img_ar > tile_ar) {
                        src_w = (int)((double)th.h * tile_ar + 0.5);
                        if (src_w < 1) src_w = 1;
                        if (src_w > th.w) src_w = th.w;
                        src_x = (th.w - src_w) / 2;
                    } else {
                        src_h = (int)((double)th.w / tile_ar + 0.5);
                        if (src_h < 1) src_h = 1;
                        if (src_h > th.h) src_h = th.h;
                        src_y = (th.h - src_h) / 2;
                    }
                }
                row_ptr = th.bgr + (size_t)src_y * (size_t)th.stride;
                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = th.w;
                bmi.bmiHeader.biHeight = -src_h;
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 24;
                bmi.bmiHeader.biCompression = BI_RGB;
                SetStretchBltMode(hdc, HALFTONE);
                SetBrushOrgEx(hdc, 0, 0, NULL);
                StretchDIBits(hdc, tr.left, tr.top, t->w, t->h,
                              src_x, 0, src_w, src_h, row_ptr, &bmi, DIB_RGB_COLORS, SRCCOPY);
            }
            img_loader_free(&th);
        } else {
            fill_alpha_rect(hdc, &tr, RGB(30, 34, 44), 230);
            SelectObject(hdc, g_app.hfont_small);
            SetTextColor(hdc, RGB(145, 155, 172));
            DrawTextW(hdc, basename_w(g_app.dir_entries[di].name), -1, &tr,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        /* Hover / Focus filename bar */
        if (is_hov || is_foc) {
            RECT cap_r;
            wchar_t lbl[160];
            SetRect(&cap_r, tr.left, tr.bottom - 22, tr.right, tr.bottom);
            fill_alpha_rect(hdc, &cap_r, RGB(10, 14, 22), 190);
            _snwprintf(lbl, 159, L"%d. %ls", i + 1, basename_w(g_app.dir_entries[di].name));
            lbl[159] = L'\0';
            SelectObject(hdc, g_app.hfont_small);
            SetTextColor(hdc, RGB(242, 246, 255));
            DrawTextW(hdc, lbl, -1, &cap_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        /* Border highlight */
        if (is_sel || is_foc || is_hov) {
            HPEN pen = CreatePen(PS_SOLID, is_sel ? 3 : 2,
                is_sel ? RGB(70, 185, 255) : (is_foc ? RGB(255, 200, 75) : RGB(150, 200, 255)));
            HGDIOBJ old_p = SelectObject(hdc, pen);
            HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, tr.left, tr.top, tr.right, tr.bottom);
            SelectObject(hdc, old_p);
            SelectObject(hdc, old_b);
            DeleteObject(pen);
        }

        /* Selection check badge */
        if (is_sel) {
            RECT br;
            SetRect(&br, tr.right - 24, tr.top + 5, tr.right - 5, tr.top + 24);
            fill_alpha_rect(hdc, &br, RGB(45, 145, 235), 240);
            SelectObject(hdc, g_app.hfont_small);
            SetTextColor(hdc, RGB(255, 255, 255));
            DrawTextW(hdc, L"\u2713", -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    /* Slim scrollbar on right edge */
    SetRectEmpty(&g_app.gal_sb_track);
    SetRectEmpty(&g_app.gal_sb_thumb);
    if (g_app.gal_total_h > view_h && view_h > 40) {
        int sb_x = cw - 11;
        int thumb_h = (int)((double)view_h * (double)view_h / (double)g_app.gal_total_h);
        int max_s = g_app.gal_total_h - view_h;
        int thumb_y;
        if (thumb_h < 32) thumb_h = 32;
        if (thumb_h > view_h) thumb_h = view_h;
        thumb_y = top_h + (int)((double)(view_h - thumb_h) * (double)g_app.gal_scroll_y / (double)max_s);
        SetRect(&g_app.gal_sb_track, sb_x - 3, top_h, cw, ch - bot_h);
        SetRect(&g_app.gal_sb_thumb, sb_x, thumb_y, cw - 3, thumb_y + thumb_h);
        fill_alpha_rect(hdc, &g_app.gal_sb_track, RGB(20, 24, 32), 130);
        fill_alpha_rect(hdc, &g_app.gal_sb_thumb,
            g_app.gal_sb_dragging ? RGB(115, 195, 255) : RGB(120, 135, 160), 210);
    }

    RestoreDC(hdc, saved);

    /* Non-blocking thumbnail cache progress card (bottom-right, above guide bar) */
    {
        int t_done = 0, t_total = 0, t_pending = 0;
        wchar_t t_cur[260];
        img_cache_get_thumb_progress(&t_done, &t_total, &t_pending, t_cur, 260);
        if (t_pending > 0 && t_total > 0) {
            int bw = 340, bh = 68;
            int bx = cw - bw - 22;
            int by = ch - bot_h - bh - 10;
            if (bx < 12) bx = 12;
            if (by > top_h + 8) {
                RECT card, r_title, r_file, r_bar, r_fill;
                wchar_t msg[128];
                int shown_done = t_done > t_total ? t_total : t_done;
                int pct = (t_total > 0) ? (shown_done * 100 / t_total) : 0;
                int fill_w;

                SetRect(&card, bx, by, bx + bw, by + bh);
                fill_alpha_rect(hdc, &card, RGB(18, 22, 32), 232);
                {
                    HPEN pen = CreatePen(PS_SOLID, 1, RGB(88, 140, 210));
                    HGDIOBJ op = SelectObject(hdc, pen);
                    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, card.left, card.top, card.right, card.bottom);
                    SelectObject(hdc, op);
                    SelectObject(hdc, ob);
                    DeleteObject(pen);
                }

                _snwprintf(msg, 127,
                    L"\u30B5\u30E0\u30CD\u30A4\u30EB\u751F\u6210\u4E2D...  %d / %d (%d%%)",
                    shown_done, t_total, pct);
                msg[127] = L'\0';
                SetRect(&r_title, bx + 12, by + 8, bx + bw - 12, by + 26);
                SelectObject(hdc, g_app.hfont_small);
                SetTextColor(hdc, RGB(236, 244, 255));
                DrawTextW(hdc, msg, -1, &r_title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SetRect(&r_file, bx + 12, by + 26, bx + bw - 12, by + 44);
                SetTextColor(hdc, RGB(168, 184, 208));
                DrawTextW(hdc, t_cur[0] ? t_cur : L"\u8AAD\u307F\u8FBC\u307F\u4E2D...",
                          -1, &r_file, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

                SetRect(&r_bar, bx + 12, by + 50, bx + bw - 12, by + 58);
                fill_alpha_rect(hdc, &r_bar, RGB(45, 54, 72), 240);
                fill_w = (int)((double)(r_bar.right - r_bar.left) * (double)shown_done / (double)t_total + 0.5);
                if (fill_w < 2 && shown_done > 0) fill_w = 2;
                if (fill_w > r_bar.right - r_bar.left) fill_w = r_bar.right - r_bar.left;
                if (fill_w > 0) {
                    SetRect(&r_fill, r_bar.left, r_bar.top, r_bar.left + fill_w, r_bar.bottom);
                    fill_alpha_rect(hdc, &r_fill, RGB(88, 175, 255), 245);
                }
            }
        }
    }

    /* Bottom guide bar */
    SetRect(&bot_r, 0, ch - bot_h, cw, ch);
    fill_alpha_rect(hdc, &bot_r, RGB(14, 16, 22), 225);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(205, 212, 226));
    DrawTextW(hdc,
        L"[\u30AF\u30EA\u30C3\u30AF/Enter/Tab] \u958B\u304F | [Space/\u898B\u51FA\u3057\u30AF\u30EA\u30C3\u30AF] \u9078\u629E | [G] \u30B0\u30EB\u30FC\u30D7\u5207\u66FF | [V] \u52DD\u3061\u629C\u304D | [F10/K] \u9078\u5B9A | [Esc] \u623B\u308B",
        -1, &bot_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    draw_top_right_controls(hdc, cw);
    g_app.gal_last_paint_ms = now_ms();

    if (relayout_needed) {
        g_app.gal_layout_dirty = 1;
        g_app.gal_dirty = 1;
    }
}

static void draw_crop_corner_loupe(
    HDC hdc,
    int dst_x,
    int dst_y,
    int box_sz,
    int corner_ix,
    int corner_iy,
    int is_right,
    int is_bottom,
    int active,
    const wchar_t *label)
{
    const int patch = 28; /* 28x28 source pixels -> ~4x magnification */
    int half = patch / 2;
    int pstride = (patch * 3 + 3) & ~3;
    uint8_t buf[28 * 88];
    int py, px;
    BITMAPINFO bmi;
    RECT r, lr;
    int cx = dst_x + box_sz / 2;
    int cy = dst_y + box_sz / 2;

    if (!g_app.loaded.bgr || g_app.loaded.w <= 0 || g_app.loaded.h <= 0)
        return;

    for (py = 0; py < patch; py++) {
        int sy = corner_iy - half + py;
        uint8_t *drow = buf + (size_t)py * (size_t)pstride;
        for (px = 0; px < patch; px++) {
            int sx = corner_ix - half + px;
            if (sx >= 0 && sx < g_app.loaded.w && sy >= 0 && sy < g_app.loaded.h) {
                const uint8_t *sp = g_app.loaded.bgr + (size_t)sy * (size_t)g_app.loaded.stride + (size_t)sx * 3;
                drow[px * 3 + 0] = sp[0];
                drow[px * 3 + 1] = sp[1];
                drow[px * 3 + 2] = sp[2];
            } else {
                drow[px * 3 + 0] = 24;
                drow[px * 3 + 1] = 24;
                drow[px * 3 + 2] = 28;
            }
        }
    }

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = patch;
    bmi.bmiHeader.biHeight = -patch;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, dst_x, dst_y, box_sz, box_sz,
                  0, 0, patch, patch, buf, &bmi, DIB_RGB_COLORS, SRCCOPY);

    /* Draw L-shaped crop boundary & faint crosshairs through center pixel */
    {
        HPEN pfaint = CreatePen(PS_SOLID, 1, RGB(120, 140, 160));
        HPEN pedge  = CreatePen(PS_SOLID, 2, active ? RGB(255, 230, 80) : RGB(80, 235, 255));
        HPEN pframe = CreatePen(PS_SOLID, active ? 2 : 1, active ? RGB(255, 220, 70) : RGB(190, 200, 215));
        HGDIOBJ old_p = SelectObject(hdc, pfaint);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));

        MoveToEx(hdc, dst_x, cy, NULL); LineTo(hdc, dst_x + box_sz, cy);
        MoveToEx(hdc, cx, dst_y, NULL); LineTo(hdc, cx, dst_y + box_sz);

        /* Bold L-corner indicating the kept crop interior */
        SelectObject(hdc, pedge);
        MoveToEx(hdc, cx, cy, NULL);
        LineTo(hdc, is_right ? dst_x : (dst_x + box_sz), cy);
        MoveToEx(hdc, cx, cy, NULL);
        LineTo(hdc, cx, is_bottom ? dst_y : (dst_y + box_sz));

        SelectObject(hdc, pframe);
        SetRect(&r, dst_x, dst_y, dst_x + box_sz, dst_y + box_sz);
        Rectangle(hdc, r.left, r.top, r.right, r.bottom);

        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pfaint);
        DeleteObject(pedge);
        DeleteObject(pframe);
    }

    /* Label strip with exact pixel coordinates */
    {
        wchar_t tbuf[48];
        _snwprintf(tbuf, 47, L"%ls (%d,%d)", label, corner_ix, corner_iy);
        tbuf[47] = L'\0';
        SetRect(&lr, dst_x + 1, dst_y + 1, dst_x + box_sz - 1, dst_y + 18);
        fill_alpha_rect(hdc, &lr, RGB(10, 14, 22), 190);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, active ? RGB(255, 235, 110) : RGB(230, 238, 250));
        DrawTextW(hdc, tbuf, -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void draw_help_overlay(HDC hdc, int cw, int ch)
{
    static const wchar_t *const left_col[] = {
        L"[\u57FA\u672C\u30FB\u8868\u793A]",
        L"  \u2190 / \u2192, Space    : \u524D / \u6B21\u306E\u753B\u50CF\uFF08\u30DA\u30FC\u30B8\uFF09",
        L"  Home / End       : \u5148\u982D / \u672B\u5C3E\u3078",
        L"  Z, + / X, -      : \u62E1\u5927 / \u7E2E\u5C0F\uFF08\u30DB\u30A4\u30FC\u30EB\u53EF\uFF09",
        L"  C / 0 / \u4E2D\u30AF\u30EA\u30C3\u30AF  : \u30D5\u30A3\u30C3\u30C8 \u21D4 100%\u7B49\u500D",
        L"  L / R            : \u5DE6 / \u53F3 90\u5EA6\u56DE\u8EE2",
        L"  \u53F3\u30C9\u30E9\u30C3\u30B0         : \u56F2\u3093\u3060\u9818\u57DF\u3092\u62E1\u5927",
        L"  S / D / U        : \u4E26\u3073\u66FF\u3048 / \u964D\u9806 / \u30B5\u30D6\u30D5\u30A9\u30EB\u30C0",
        L"  I / B / T / F    : \u60C5\u5831 / \u30B5\u30E0\u30CD / \u900F\u904E / \u67A0\u5207\u66FF",
        L"  O / \u7A7A\u767D\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF : \u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F",
        L"  Esc / Q          : \u7D42\u4E86",
        L"",
        L"[\u6F2B\u753B\u30FB\u66F8\u5EAB (.zip/.rar/.7z)]",
        L"  W / M / A        : \u898B\u958B\u304D / \u53F3\u7DB4\u3058 / \u3081\u304F\u308A\u6F14\u51FA",
        L"  Shift + \u2190 / \u2192   : \u898B\u958B\u304D 1\u30DA\u30FC\u30B8\u30BA\u30EC\u88DC\u6B63",
        L"  Enter / BackSpace: \u66F8\u5EAB\u306B\u5165\u308B / \u30D5\u30A9\u30EB\u30C0\u3078\u623B\u308B",
        L"  Ctrl + \u2190 / \u2192    : \u524D / \u6B21\u306E\u66F8\u5EAB\u3078\u79FB\u52D5"
    };
    static const wchar_t *const right_col[] = {
        L"[\u52B9\u679C\u30FBR\uFF21\uFF37\u30FB\u30D4\u30F3\u30C8]",
        L"  E / P            : \u7A32\u59BB\u5E38\u6642ON / 1\u56DE\u518D\u751F",
        L"  1..5 / \u2191\u2193        : \u7A32\u59BB\u6E1B\u8272\u6570 / \u901F\u5EA6",
        L"  G                : \u7591\u4F3C4\u8272\u5857\u308A (\u30C8\u30FC\u30F3\u30AB\u30FC\u30D6)",
        L"  H                : \u30D4\u30F3\u30C8\u7740\u8272 (\u30D5\u30A9\u30FC\u30AB\u30B9\u30D4\u30FC\u30AD\u30F3\u30B0)",
        L"  J                : RAW\u672C\u73FE\u50CF (libraw.dll) \u5207\u66FF",
        L"",
        L"[\u5199\u771F\u6BD4\u8F03 \u52DD\u3061\u629C\u304D\u30E2\u30FC\u30C9 (V)]",
        L"  \u2190, 1 / \u2192, 2      : \u5DE6 / \u53F3\u3092\u6B8B\u3059 (\u30AF\u30EA\u30C3\u30AF\u53EF)",
        L"  Space / U        : \u4E21\u65B9\u6B8B\u3059 / 1\u624B\u623B\u3059",
        L"  Q / W            : \u5DE6 / \u53F3\u3092 LOCK \u56FA\u5B9A",
        L"  \u30DB\u30A4\u30FC\u30EB / +/-     : \u5DE6\u53F3\u9023\u52D5\u30BA\u30FC\u30E0 (\u30C9\u30E9\u30C3\u30B0\u3067\u79FB\u52D5)",
        L"  K / Shift+K      : \u9078\u5B9A\u30D5\u30A9\u30EB\u30C0\u79FB\u52D5 / \u5168\u751F\u5B58\u79FB\u52D5",
        L"",
        L"[\u30D5\u30A1\u30A4\u30EB\u64CD\u4F5C\u30FB\u9023\u643A]",
        L"  K                : \u9078\u5B9A\u30D5\u30A9\u30EB\u30C0 (_selected) \u3078\u79FB\u52D5",
        L"  Ctrl+C / Ctrl+E  : \u30D1\u30B9\u30B3\u30D4\u30FC / \u30A8\u30AF\u30B9\u30D7\u30ED\u30FC\u30E9",
        L"  Ctrl+T / Ctrl+Y  : \u50BE\u304D\u88DC\u6B63(\u7DDA) / \u5207\u308A\u629C\u304D",
        L"  Ctrl+D / Ctrl+R  : \u63CF\u753B\u30C4\u30FC\u30EB / \u30EA\u30B5\u30A4\u30BA",
        L"  Ctrl+S / Ctrl+Z  : \u5225\u540D\u4FDD\u5B58 / \u7DE8\u96C6\u3092\u623B\u3059",
        L"  Alt + 1..3       : \u5916\u90E8\u30BD\u30D5\u30C8\u3078\u6E21\u3059"
    };
    int nl = (int)(sizeof(left_col) / sizeof(left_col[0]));
    int nr = (int)(sizeof(right_col) / sizeof(right_col[0]));
    int rows = (nl > nr) ? nl : nr;
    int line_h = 20;
    int card_w = (cw < 780) ? (cw - 32) : 748;
    int card_h = 56 + rows * line_h + 34;
    int x0, y0, col_w, i;
    RECT card, hdr_r, ftr_r;

    if (!g_app.help_overlay)
        return;
    if (card_h > ch - 24) card_h = ch - 24;
    x0 = (cw - card_w) / 2;
    y0 = (ch - card_h) / 2;
    col_w = (card_w - 40) / 2;

    SetRect(&card, x0, y0, x0 + card_w, y0 + card_h);
    fill_alpha_rect(hdc, &card, RGB(14, 16, 24), 236);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 110, 145));
        HGDIOBJ old_p = SelectObject(hdc, pen);
        HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, old_p);
        SelectObject(hdc, old_b);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    SetRect(&hdr_r, x0 + 18, y0 + 10, x0 + card_w - 18, y0 + 40);
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, L"PICathunder  \u30AD\u30FC\u64CD\u4F5C\u4E00\u89A7", -1, &hdr_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, g_app.hfont_small);
    for (i = 0; i < nl; i++) {
        RECT r;
        int is_sec = (left_col[i][0] == L'[');
        SetRect(&r, x0 + 18, y0 + 48 + i * line_h, x0 + 18 + col_w, y0 + 48 + (i + 1) * line_h);
        SetTextColor(hdc, is_sec ? RGB(130, 195, 255) : RGB(222, 228, 240));
        DrawTextW(hdc, left_col[i], -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    for (i = 0; i < nr; i++) {
        RECT r;
        int is_sec = (right_col[i][0] == L'[');
        SetRect(&r, x0 + 26 + col_w, y0 + 48 + i * line_h, x0 + card_w - 14, y0 + 48 + (i + 1) * line_h);
        SetTextColor(hdc, is_sec ? RGB(130, 195, 255) : RGB(222, 228, 240));
        DrawTextW(hdc, right_col[i], -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SetRect(&ftr_r, x0 + 18, card.bottom - 28, x0 + card_w - 18, card.bottom - 6);
    SetTextColor(hdc, RGB(165, 175, 195));
    DrawTextW(hdc, L"F1 / ? / Esc \u307E\u305F\u306F\u30AF\u30EA\u30C3\u30AF\u3067\u9589\u3058\u308B", -1, &ftr_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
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

    /* 1.4. Justified Gallery thumbnail view */
    if (g_app.gal_active) {
        paint_gallery(hMem, cw, ch);
        draw_help_overlay(hMem, cw, ch);
        if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
            SIZE sz = {0, 0};
            RECT tr;
            SelectObject(hMem, g_app.hfont_ui);
            GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
            SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 72, (cw + sz.cx) / 2 + 18, ch - 42);
            fill_alpha_rect(hMem, &tr, RGB(20, 24, 34), 220);
            SetBkMode(hMem, TRANSPARENT);
            SetTextColor(hMem, RGB(255, 225, 130));
            DrawTextW(hMem, g_app.toast_text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        BitBlt(hdc, 0, 0, cw, ch, hMem, 0, 0, SRCCOPY);
        SelectObject(hMem, old_bb);
        DeleteDC(hMem);
        EndPaint(hwnd, &ps);
        return;
    }

    /* 1.5. Tournament comparison mode renders side-by-side UI */
    if (g_app.tour_active) {
        paint_tournament(hMem, cw, ch);
        draw_help_overlay(hMem, cw, ch);
        if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
            SIZE sz = {0, 0};
            RECT tr;
            SelectObject(hMem, g_app.hfont_ui);
            GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
            SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 80, (cw + sz.cx) / 2 + 18, ch - 50);
            fill_alpha_rect(hMem, &tr, RGB(20, 24, 34), 220);
            SetBkMode(hMem, TRANSPARENT);
            SetTextColor(hMem, RGB(240, 246, 255));
            DrawTextW(hMem, g_app.toast_text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        BitBlt(hdc, 0, 0, cw, ch, hMem, 0, 0, SRCCOPY);
        SelectObject(hMem, old_bb);
        DeleteDC(hMem);
        EndPaint(hwnd, &ps);
        return;
    }

    /* 2. Draw image (with subtle drop shadow & thin frame) */
    SetRectEmpty(&g_app.last_img_rect);
    if (g_app.has_image && g_app.loaded.bgr) {
        const uint8_t *pixels = (g_app.thunder_active && g_app.thunder.canvas_bgr &&
                                 g_app.thunder.phase != PIC_PHASE_DONE)
            ? g_app.thunder.canvas_bgr
            : (((g_app.pseudo4_enabled || g_app.focus_peaking) && g_app.fx_bgr) ? g_app.fx_bgr : g_app.loaded.bgr);
        int iw = g_app.loaded.w;
        int ih = g_app.loaded.h;
        double z;
        int dw, dh, dx, dy;
        BITMAPINFO bmi;

        if (g_app.short_fit_active && cw > 0 && ch > 0 && iw > 0 && ih > 0) {
            double zx = (double)cw / (double)iw;
            double zy = (double)ch / (double)ih;
            double tx = (cw > 1) ? ((double)g_app.short_fit_mx / (double)(cw - 1)) : 0.5;
            double ty = (ch > 1) ? ((double)g_app.short_fit_my / (double)(ch - 1)) : 0.5;
            if (tx < 0.0) tx = 0.0;
            if (tx > 1.0) tx = 1.0;
            if (ty < 0.0) ty = 0.0;
            if (ty > 1.0) ty = 1.0;
            z = (zx > zy) ? zx : zy;
            if (z > 32.0) z = 32.0;
            dw = (int)((double)iw * z + 0.5);
            dh = (int)((double)ih * z + 0.5);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            dx = (dw > cw) ? -(int)((double)(dw - cw) * tx + 0.5) : ((cw - dw) / 2);
            dy = (dh > ch) ? -(int)((double)(dh - ch) * ty + 0.5) : ((ch - dh) / 2);
        } else {
            z = g_app.fit_mode ? calc_fit_zoom(cw, ch, iw, ih) : g_app.zoom;
            dw = (int)((double)iw * z + 0.5);
            dh = (int)((double)ih * z + 0.5);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            dx = (int)((double)cw * 0.5 + g_app.pan_x - (double)dw * 0.5 + 0.5);
            dy = (int)((double)ch * 0.5 + g_app.pan_y - (double)dh * 0.5 + 0.5);
        }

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
        if (g_app.dragging || g_app.short_fit_active || (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE)) {
            SetStretchBltMode(hMem, COLORONCOLOR);
        } else {
            SetStretchBltMode(hMem, HALFTONE);
            SetBrushOrgEx(hMem, 0, 0, NULL);
        }

        /* Clip destination to client viewport and offset top-down DIB pointer
         * so StretchDIBits always gets dy >= 0 and ySrc == 0 (avoids Wine/GDI
         * top-down clipping & negative-dest bugs at image edges). */
        {
            int vx0 = (dx < 0) ? 0 : dx;
            int vy0 = (dy < 0) ? 0 : dy;
            int vx1 = (dx + dw > cw) ? cw : (dx + dw);
            int vy1 = (dy + dh > ch) ? ch : (dy + dh);
            if (vx1 > vx0 && vy1 > vy0) {
                int sx0 = (int)(((double)(vx0 - dx) * (double)iw) / (double)dw);
                int sy0 = (int)(((double)(vy0 - dy) * (double)ih) / (double)dh);
                int sx1 = (int)(((double)(vx1 - dx) * (double)iw) / (double)dw + 0.9999);
                int sy1 = (int)(((double)(vy1 - dy) * (double)ih) / (double)dh + 0.9999);
                int sw, sh;
                if (sx0 < 0) sx0 = 0;
                if (sy0 < 0) sy0 = 0;
                if (sx1 > iw) sx1 = iw;
                if (sy1 > ih) sy1 = ih;
                sw = sx1 - sx0;
                sh = sy1 - sy0;
                if (sw > 0 && sh > 0) {
                    const uint8_t *row_ptr = pixels + (size_t)sy0 * (size_t)g_app.loaded.stride;
                    bmi.bmiHeader.biWidth = iw;
                    bmi.bmiHeader.biHeight = -sh;
                    StretchDIBits(
                        hMem,
                        vx0, vy0, vx1 - vx0, vy1 - vy0,
                        sx0, 0, sw, sh,
                        row_ptr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                }
            }
        }

        /* Page-flip transition (old page peels/slides off with fold highlight & shadow) */
        if (g_app.flip_active && g_app.flip_prev.bgr) {
            double elapsed = now_ms() - g_app.flip_start_ms;
            double dur = (double)(g_app.page_flip_dur_ms >= 100 ? g_app.page_flip_dur_ms : 520);
            if (elapsed >= dur) {
                g_app.flip_active = 0;
                img_loader_free(&g_app.flip_prev);
            } else {
                double t = elapsed / dur;
                double ease = 0.5 - 0.5 * cos(3.14159265358979323846 * t);
                int pw = g_app.flip_prev.w;
                int ph = g_app.flip_prev.h;
                int vis_w = (int)((double)dw * (1.0 - ease) + 0.5);
                int peel_left = (g_app.manga_rtl ? (g_app.flip_dir < 0) : (g_app.flip_dir > 0));
                if (vis_w > 2) {
                    BITMAPINFO pbmi;
                    int dst_x = peel_left ? dx : (dx + dw - vis_w);
                    int src_w = (int)((double)pw * (1.0 - ease) + 0.5);
                    int src_x = peel_left ? (pw - src_w) : 0;
                    int edge_x = peel_left ? (dx + vis_w) : (dx + dw - vis_w);
                    if (src_w < 1) src_w = 1;

                    memset(&pbmi, 0, sizeof(pbmi));
                    pbmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    pbmi.bmiHeader.biWidth = pw;
                    pbmi.bmiHeader.biHeight = -ph;
                    pbmi.bmiHeader.biPlanes = 1;
                    pbmi.bmiHeader.biBitCount = 24;
                    pbmi.bmiHeader.biCompression = BI_RGB;

                    SetStretchBltMode(hMem, COLORONCOLOR);
                    StretchDIBits(
                        hMem,
                        dst_x, dy, vis_w, dh,
                        src_x, 0, src_w, ph,
                        g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                    /* Paper fold highlight & cast shadow along the peel edge */
                    {
                        RECT fold_r, sh_r;
                        int fw = 16;
                        int sw = 28;
                        double fade = 1.0 - t * 0.75;
                        if (peel_left) {
                            SetRect(&fold_r, edge_x - fw, dy, edge_x, dy + dh);
                            SetRect(&sh_r,   edge_x,      dy, edge_x + sw, dy + dh);
                        } else {
                            SetRect(&fold_r, edge_x,      dy, edge_x + fw, dy + dh);
                            SetRect(&sh_r,   edge_x - sw, dy, edge_x,      dy + dh);
                        }
                        fill_alpha_rect(hMem, &fold_r, RGB(245, 248, 255), (BYTE)(110.0 * fade));
                        fill_alpha_rect(hMem, &sh_r,   RGB(0, 0, 0),       (BYTE)(165.0 * fade));
                    }
                }
            }
        }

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
    } else {
        RECT er;
        SetRect(&er, 20, ch / 2 - 40, cw - 20, ch / 2 + 40);
        SetBkMode(hMem, TRANSPARENT);
        SelectObject(hMem, g_app.hfont_ui);
        SetTextColor(hMem, RGB(175, 182, 198));
        DrawTextW(hMem,
            L"\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF \u307E\u305F\u306F O \u30AD\u30FC\u3067\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F\n\u30C9\u30E9\u30C3\u30B0\uFF06\u30C9\u30ED\u30C3\u30D7\u5BFE\u5FDC  /  F1 \u30AD\u30FC\u3067\u64CD\u4F5C\u30D8\u30EB\u30D7",
            -1, &er, DT_CENTER | DT_VCENTER);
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

    /* 2.6. Draw interactive crop box, draw previews, straighten line, and edit toolbar */
    if (g_app.edit_tool == EDIT_TOOL_CROP && g_app.has_image) {
        int l, t, r, b, mx, my, cw_px, ch_px;
        RECT rtop, rbot, rlef, rrig, cbox, badge;
        wchar_t sbuf[64];
        SIZE sz = {0, 0};

        img_to_screen_pt(g_app.crop_x0, g_app.crop_y0, &l, &t);
        img_to_screen_pt(g_app.crop_x1, g_app.crop_y1, &r, &b);
        if (l > r) { int tmp = l; l = r; r = tmp; }
        if (t > b) { int tmp = t; t = b; b = tmp; }
        mx = (l + r) / 2;
        my = (t + b) / 2;

        /* Dim exterior outside crop box */
        SetRect(&rtop, g_app.last_img_rect.left, g_app.last_img_rect.top, g_app.last_img_rect.right, t);
        SetRect(&rbot, g_app.last_img_rect.left, b, g_app.last_img_rect.right, g_app.last_img_rect.bottom);
        SetRect(&rlef, g_app.last_img_rect.left, t, l, b);
        SetRect(&rrig, r, t, g_app.last_img_rect.right, b);
        fill_alpha_rect(hMem, &rtop, RGB(0, 0, 0), 155);
        fill_alpha_rect(hMem, &rbot, RGB(0, 0, 0), 155);
        fill_alpha_rect(hMem, &rlef, RGB(0, 0, 0), 155);
        fill_alpha_rect(hMem, &rrig, RGB(0, 0, 0), 155);

        /* Subtle rule-of-thirds grid + bright frame */
        {
            HPEN pgrid = CreatePen(PS_SOLID, 1, RGB(140, 190, 220));
            HPEN pbox  = CreatePen(PS_SOLID, 2, RGB(245, 250, 255));
            HGDIOBJ old_p = SelectObject(hMem, pgrid);
            HGDIOBJ old_b = SelectObject(hMem, GetStockObject(NULL_BRUSH));
            if (r - l > 30 && b - t > 30) {
                MoveToEx(hMem, l + (r - l) / 3, t, NULL); LineTo(hMem, l + (r - l) / 3, b);
                MoveToEx(hMem, l + (r - l) * 2 / 3, t, NULL); LineTo(hMem, l + (r - l) * 2 / 3, b);
                MoveToEx(hMem, l, t + (b - t) / 3, NULL); LineTo(hMem, r, t + (b - t) / 3);
                MoveToEx(hMem, l, t + (b - t) * 2 / 3, NULL); LineTo(hMem, r, t + (b - t) * 2 / 3);
            }
            SelectObject(hMem, pbox);
            SetRect(&cbox, l, t, r, b);
            Rectangle(hMem, cbox.left, cbox.top, cbox.right, cbox.bottom);
            SelectObject(hMem, old_p);
            SelectObject(hMem, old_b);
            DeleteObject(pgrid);
            DeleteObject(pbox);
        }

        /* 8 corner/edge drag handles */
        {
            int hx[8] = { l, mx, r, r, r, mx, l, l };
            int hy[8] = { t, t,  t, my, b, b,  b, my };
            int hi;
            HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(20, 40, 60));
            HGDIOBJ old_p = SelectObject(hMem, pen);
            HGDIOBJ old_b = SelectObject(hMem, br);
            for (hi = 0; hi < 8; hi++)
                Rectangle(hMem, hx[hi] - 4, hy[hi] - 4, hx[hi] + 5, hy[hi] + 5);
            SelectObject(hMem, old_p);
            SelectObject(hMem, old_b);
            DeleteObject(br);
            DeleteObject(pen);
        }

        cw_px = abs(g_app.crop_x1 - g_app.crop_x0);
        ch_px = abs(g_app.crop_y1 - g_app.crop_y0);
        _snwprintf(sbuf, 63, L"%d x %d px  [Enter/\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF\u3067\u78BA\u5B9A]", cw_px, ch_px);
        sbuf[63] = L'\0';
        SelectObject(hMem, g_app.hfont_small);
        GetTextExtentPoint32W(hMem, sbuf, (int)wcslen(sbuf), &sz);
        SetRect(&badge, l, (t > 68 ? t - 26 : t + 6), l + sz.cx + 16, (t > 68 ? t - 4 : t + 28));
        fill_alpha_rect(hMem, &badge, RGB(14, 18, 28), 225);
        SetBkMode(hMem, TRANSPARENT);
        SetTextColor(hMem, RGB(255, 240, 140));
        DrawTextW(hMem, sbuf, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        /* 4-corner magnified loupes in the 4 window corners for 1-px precision */
        {
            int cx0 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1;
            int cy0 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1;
            int cx1 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x1 : g_app.crop_x0;
            int cy1 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y1 : g_app.crop_y0;
            int lsz = (cw >= 700 && ch >= 520) ? 116 : 84;
            int pad = 12;
            int top_y = 44;
            int bot_y = ch - lsz - pad;
            int m = g_app.crop_drag_mode;
            int act_tl = (m == 10 || m == 11 || m == 17 || m == 1);
            int act_tr = (m == 12 || m == 11 || m == 13 || m == 1);
            int act_bl = (m == 16 || m == 15 || m == 17 || m == 1);
            int act_br = (m == 14 || m == 15 || m == 13 || m == 1 || m == 2);

            if (bot_y > top_y + lsz + 8) {
                draw_crop_corner_loupe(hMem, pad, top_y, lsz, cx0, cy0, 0, 0, act_tl, L"\u5DE6\u4E0A");
                draw_crop_corner_loupe(hMem, cw - lsz - pad, top_y, lsz, cx1, cy0, 1, 0, act_tr, L"\u53F3\u4E0A");
                draw_crop_corner_loupe(hMem, pad, bot_y, lsz, cx0, cy1, 0, 1, act_bl, L"\u5DE6\u4E0B");
                draw_crop_corner_loupe(hMem, cw - lsz - pad, bot_y, lsz, cx1, cy1, 1, 1, act_br, L"\u53F3\u4E0B");
            }
        }
    }

    if ((g_app.edit_tool == EDIT_TOOL_LINE || g_app.edit_tool == EDIT_TOOL_FILL_RECT) && g_app.edit_dragging) {
        if (g_app.edit_tool == EDIT_TOOL_LINE) {
            HPEN pen = CreatePen(PS_SOLID, (g_app.edit_thickness > 1 ? g_app.edit_thickness : 1), g_app.edit_color);
            HGDIOBJ old_p = SelectObject(hMem, pen);
            MoveToEx(hMem, g_app.edit_p0.x, g_app.edit_p0.y, NULL);
            LineTo(hMem, g_app.edit_p1.x, g_app.edit_p1.y);
            SelectObject(hMem, old_p);
            DeleteObject(pen);
        } else {
            RECT rr;
            int x0 = g_app.edit_p0.x, y0 = g_app.edit_p0.y;
            int x1 = g_app.edit_p1.x, y1 = g_app.edit_p1.y;
            HBRUSH br = CreateSolidBrush(g_app.edit_color);
            if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
            if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
            SetRect(&rr, x0, y0, x1, y1);
            FillRect(hMem, &rr, br);
            DeleteObject(br);
        }
    }

    /* Draw interactive straighten/tilt line and live angle badge */
    if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN && g_app.straighten_dragging) {
        int is_vert = 0;
        double ang = compute_straighten_angle(g_app.straighten_p0, g_app.straighten_p1, &is_vert);
        HPEN pen_bg = CreatePen(PS_SOLID, 4, RGB(0, 0, 0));
        HPEN pen_fg = CreatePen(PS_SOLID, 2, RGB(70, 235, 255));
        HGDIOBJ old_p;
        wchar_t abuf[64];
        SIZE sz = {0, 0};
        RECT ar;
        int bx, by;

        old_p = SelectObject(hMem, pen_bg);
        MoveToEx(hMem, g_app.straighten_p0.x, g_app.straighten_p0.y, NULL);
        LineTo(hMem, g_app.straighten_p1.x, g_app.straighten_p1.y);
        SelectObject(hMem, pen_fg);
        MoveToEx(hMem, g_app.straighten_p0.x, g_app.straighten_p0.y, NULL);
        LineTo(hMem, g_app.straighten_p1.x, g_app.straighten_p1.y);
        MoveToEx(hMem, g_app.straighten_p0.x - 6, g_app.straighten_p0.y, NULL);
        LineTo(hMem, g_app.straighten_p0.x + 7, g_app.straighten_p0.y);
        MoveToEx(hMem, g_app.straighten_p0.x, g_app.straighten_p0.y - 6, NULL);
        LineTo(hMem, g_app.straighten_p0.x, g_app.straighten_p0.y + 7);
        MoveToEx(hMem, g_app.straighten_p1.x - 6, g_app.straighten_p1.y, NULL);
        LineTo(hMem, g_app.straighten_p1.x + 7, g_app.straighten_p1.y);
        MoveToEx(hMem, g_app.straighten_p1.x, g_app.straighten_p1.y - 6, NULL);
        LineTo(hMem, g_app.straighten_p1.x, g_app.straighten_p1.y + 7);
        SelectObject(hMem, old_p);
        DeleteObject(pen_bg);
        DeleteObject(pen_fg);

        _snwprintf(abuf, 63, L"%ls: %+.2f\u00B0",
            is_vert ? L"\u5782\u76F4\u88DC\u6B63" : L"\u6C34\u5E73\u88DC\u6B63", ang);
        abuf[63] = L'\0';
        SelectObject(hMem, g_app.hfont_ui);
        GetTextExtentPoint32W(hMem, abuf, (int)wcslen(abuf), &sz);
        bx = g_app.straighten_p1.x + 14;
        by = g_app.straighten_p1.y - sz.cy - 18;
        if (bx + sz.cx + 22 > cw) bx = g_app.straighten_p1.x - sz.cx - 32;
        if (by < 44) by = g_app.straighten_p1.y + 16;
        SetRect(&ar, bx, by, bx + sz.cx + 20, by + sz.cy + 10);
        fill_alpha_rect(hMem, &ar, RGB(14, 18, 28), 230);
        SetBkMode(hMem, TRANSPARENT);
        SetTextColor(hMem, RGB(255, 235, 110));
        DrawTextW(hMem, abuf, -1, &ar, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* Floating top-center Edit Toolbar when any interactive edit tool is active */
    if (g_app.edit_tool != EDIT_TOOL_NONE) {
        wchar_t sz_lbl[24];
        const wchar_t *labels[EBAR_COUNT];
        static const int widths[EBAR_COUNT] = { 62, 46, 46, 46, 62, 54, 46, 52, 58, 46, 48 };
        int total_w = 12, x, i;

        _snwprintf(sz_lbl, 23, L"\u592A\u3055:%d", g_app.edit_thickness);
        sz_lbl[23] = L'\0';
        labels[EBAR_CROP]   = L"\u5207\u308A\u629C\u304D";
        labels[EBAR_TILT]   = L"\u50BE\u304D";
        labels[EBAR_LINE]   = L"\u76F4\u7DDA";
        labels[EBAR_PEN]    = L"\u30DA\u30F3";
        labels[EBAR_RECT]   = L"\u77E9\u5F62\u5857\u308A";
        labels[EBAR_BUCKET] = L"\u30D0\u30B1\u30C4";
        labels[EBAR_TEXT]   = L"\u6587\u5B57";
        labels[EBAR_COLOR]  = L"\u8272";
        labels[EBAR_SIZE]   = sz_lbl;
        labels[EBAR_UNDO]   = L"\u623B\u3059";
        labels[EBAR_DONE]   = L"\u5B8C\u4E86";

        for (i = 0; i < EBAR_COUNT; i++) total_w += widths[i] + 3;
        SetRect(&g_app.ebar_bar_rect, (cw - total_w) / 2, 8, (cw + total_w) / 2, 36);
        fill_alpha_rect(hMem, &g_app.ebar_bar_rect, RGB(14, 18, 26), 225);

        x = g_app.ebar_bar_rect.left + 6;
        SetBkMode(hMem, TRANSPARENT);
        SelectObject(hMem, g_app.hfont_small);
        for (i = 0; i < EBAR_COUNT; i++) {
            RECT br;
            int active =
                (i == EBAR_CROP   && g_app.edit_tool == EDIT_TOOL_CROP) ||
                (i == EBAR_TILT   && g_app.edit_tool == EDIT_TOOL_STRAIGHTEN) ||
                (i == EBAR_LINE   && g_app.edit_tool == EDIT_TOOL_LINE) ||
                (i == EBAR_PEN    && g_app.edit_tool == EDIT_TOOL_PEN) ||
                (i == EBAR_RECT   && g_app.edit_tool == EDIT_TOOL_FILL_RECT) ||
                (i == EBAR_BUCKET && g_app.edit_tool == EDIT_TOOL_BUCKET) ||
                (i == EBAR_TEXT   && g_app.edit_tool == EDIT_TOOL_TEXT);
            SetRect(&br, x, 11, x + widths[i], 33);
            g_app.ebar_rects[i] = br;
            if (active)
                fill_alpha_rect(hMem, &br, RGB(45, 115, 195), 235);
            else if (i == EBAR_DONE)
                fill_alpha_rect(hMem, &br, (i == g_app.ebar_hover) ? RGB(70, 145, 95) : RGB(45, 95, 65), 225);
            else if (i == g_app.ebar_hover)
                fill_alpha_rect(hMem, &br, RGB(65, 72, 88), 215);

            if (i == EBAR_COLOR) {
                RECT sw;
                HBRUSH cbr = CreateSolidBrush(g_app.edit_color);
                SetRect(&sw, br.left + 6, br.top + 5, br.left + 18, br.bottom - 5);
                FillRect(hMem, &sw, cbr);
                DeleteObject(cbr);
                SetTextColor(hMem, RGB(240, 245, 255));
                br.left += 16;
                DrawTextW(hMem, labels[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else {
                SetTextColor(hMem, active ? RGB(255, 255, 255) : RGB(225, 232, 242));
                DrawTextW(hMem, labels[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            x += widths[i] + 3;
        }
    }

    /* 3. Draw floating HUD */
    draw_hud(hMem, cw, ch);
    draw_help_overlay(hMem, cw, ch);

    /* 4. Draw brief toast notification if active */
    if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
        SIZE sz = {0, 0};
        RECT tr;
        SelectObject(hMem, g_app.hfont_ui);
        GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
        SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 96, (cw + sz.cx) / 2 + 18, ch - 66);
        fill_alpha_rect(hMem, &tr, RGB(20, 24, 34), 220);
        SetBkMode(hMem, TRANSPARENT);
        SetTextColor(hMem, RGB(240, 246, 255));
        DrawTextW(hMem, g_app.toast_text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    BitBlt(hdc, 0, 0, cw, ch, hMem, 0, 0, SRCCOPY);
    SelectObject(hMem, old_bb);
    DeleteDC(hMem);
    EndPaint(hwnd, &ps);
}

/* -------------------------------------------------------------------------
 * Context menu & HUD button actions
 * ------------------------------------------------------------------------- */

static void show_sort_popup_menu(HWND hwnd, int sx, int sy)
{
    HMENU hSort = CreatePopupMenu();
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_NAME   ? MF_CHECKED : 0), IDM_SORT_NAME, L"\u540D\u524D\u9806 (\u81EA\u7136\u9806)");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_DATE   ? MF_CHECKED : 0), IDM_SORT_DATE, L"\u66F4\u65B0\u65E5\u6642\u9806");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_SIZE   ? MF_CHECKED : 0), IDM_SORT_SIZE, L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806");
    AppendMenuW(hSort, MF_STRING | (g_app.sort_mode == SORT_RANDOM ? MF_CHECKED : 0), IDM_SORT_RANDOM, L"\u30E9\u30F3\u30C0\u30E0");
    AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hSort, MF_STRING | (g_app.sort_desc ? MF_CHECKED : 0), IDM_SORT_DESC, L"\u964D\u9806 (D)");
    AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hSort, MF_STRING | (g_app.include_subfolders ? MF_CHECKED : 0), IDM_SUBFOLDERS, L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B (U)");
    TrackPopupMenu(hSort, TPM_RIGHTBUTTON, sx, sy, 0, hwnd, NULL);
    DestroyMenu(hSort);
}

static void set_sort(int mode, int toggle_desc_if_same)
{
    if (g_app.sort_mode == mode && toggle_desc_if_same)
        g_app.sort_desc = !g_app.sort_desc;
    else
        g_app.sort_mode = mode;
    save_settings();
    resort_dir_list();
    if (g_app.gal_active) {
        RECT rc;
        gal_free_buffers();
        g_app.gal_scroll_y = 0;
        g_app.gal_focus = 0;
        GetClientRect(g_app.hwnd, &rc);
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
    }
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

static void show_effects_menu(HWND hwnd, int sx, int sy)
{
    HMENU hm = CreatePopupMenu();
    HMENU hCol = CreatePopupMenu();

    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 16 ? MF_CHECKED : 0), IDM_COLORS_16,  L"16\u8272 (1)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 32 ? MF_CHECKED : 0), IDM_COLORS_32,  L"32\u8272 (2)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 64 ? MF_CHECKED : 0), IDM_COLORS_64,  L"64\u8272 (3)");
    AppendMenuW(hCol, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 2  ? MF_CHECKED : 0), IDM_COLORS_BW2, L"\u767D\u9ED22\u5024 (4)");
    AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 4  ? MF_CHECKED : 0), IDM_COLORS_GR4, L"4\u968E\u8ABF\u30B0\u30EC\u30FC (5)");

    AppendMenuW(hm, MF_STRING | (g_app.thunder_enabled ? MF_CHECKED : 0),
        IDM_THUNDER_ON, L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u5E38\u6642ON (E)");
    AppendMenuW(hm, MF_STRING,
        IDM_THUNDER_ONE, L"\u7A32\u59BB\u30921\u56DE\u518D\u751F (P)");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hCol, L"\u7A32\u59BB\u306E\u6E1B\u8272\u6570");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING | (g_app.pseudo4_enabled ? MF_CHECKED : 0),
        IDM_PSEUDO4, L"\u7591\u4F3C4\u8272\u5857\u308A\u30A8\u30D5\u30A7\u30AF\u30C8 (G)");
    AppendMenuW(hm, MF_STRING | (g_app.focus_peaking ? MF_CHECKED : 0),
        IDM_FOCUS_PEAK, L"\u30D4\u30F3\u30C8\u7740\u8272 / \u30D5\u30A9\u30FC\u30AB\u30B9\u30D4\u30FC\u30AD\u30F3\u30B0 (H)");
    AppendMenuW(hm, MF_STRING | (img_loader_get_raw_develop() ? MF_CHECKED : 0),
        IDM_RAW_DEVELOP, L"RAW\u672C\u73FE\u50CF\u30E2\u30FC\u30C9 [libraw.dll] (J)");
    AppendMenuW(hm, MF_STRING | (g_app.color_mgmt ? MF_CHECKED : 0),
        IDM_COLOR_MGMT, L"\u30AB\u30E9\u30FC\u30DE\u30CD\u30B8\u30E1\u30F3\u30C8 [ICC]");
    AppendMenuW(hm, MF_STRING | (g_app.page_flip_fx ? MF_CHECKED : 0),
        IDM_PAGE_FLIP, L"\u30DA\u30FC\u30B8\u3081\u304F\u308A\u6F14\u51FA (A)");

    TrackPopupMenu(hm, TPM_LEFTALIGN | TPM_BOTTOMALIGN, sx, sy, 0, hwnd, NULL);
    DestroyMenu(hm);
}

static void open_settings_dialog(HWND hwnd)
{
    PicaSettings ps;
    int old_win = g_app.windowed_mode;
    int old_icc = g_app.color_mgmt;
    int old_spread = g_app.spread_mode;
    int old_rtl = g_app.manga_rtl;
    int old_dec = g_app.decoder_order;
    wchar_t old_susie[MAX_PATH];
    wchar_t old_pri[512], old_exc[512], old_ext[2048];

    memset(&ps, 0, sizeof(ps));
    ps.windowed_mode     = g_app.windowed_mode;
    ps.backdrop_mode     = g_app.backdrop_mode;
    ps.filmstrip_enabled = g_app.filmstrip_enabled;
    ps.hud_pinned        = g_app.hud_pinned;
    ps.info_overlay      = g_app.info_overlay;
    ps.color_mgmt        = g_app.color_mgmt;
    ps.disk_thumb_cache  = g_app.disk_thumb_cache;
    ps.spread_mode         = (g_app.spread_auto_saved >= 0) ? g_app.spread_auto_saved : g_app.spread_mode;
    ps.auto_spread_archive = g_app.auto_spread_archive;
    ps.manga_rtl         = g_app.manga_rtl;
    ps.page_flip_fx          = g_app.page_flip_fx;
    ps.page_flip_spread_only = g_app.page_flip_spread_only;
    ps.page_flip_dur_ms      = g_app.page_flip_dur_ms;
    ps.thunder_enabled   = g_app.thunder_enabled;
    ps.num_colors        = g_app.num_colors;
    ps.speed_level       = g_app.speed_level;
    ps.pseudo4_enabled   = g_app.pseudo4_enabled;
    ps.decoder_order     = g_app.decoder_order;
    wcsncpy(ps.susie_priority,  g_app.susie_priority,  511);
    wcsncpy(ps.susie_exclude,   g_app.susie_exclude,   511);
    wcsncpy(ps.susie_ext_rules, g_app.susie_ext_rules, 2047);
    wcsncpy(old_pri,            g_app.susie_priority,  511);  old_pri[511]  = L'\0';
    wcsncpy(old_exc,            g_app.susie_exclude,   511);  old_exc[511]  = L'\0';
    wcsncpy(old_ext,            g_app.susie_ext_rules, 2047); old_ext[2047] = L'\0';
    wcsncpy(ps.select_folder, g_app.select_folder, MAX_PATH - 1);
    wcsncpy(ps.susie_dir,     g_app.susie_dir,     MAX_PATH - 1);
    wcsncpy(old_susie,        g_app.susie_dir,     MAX_PATH - 1);
    old_susie[MAX_PATH - 1] = L'\0';
    wcsncpy(ps.ext_app[0], g_app.ext_app[0], MAX_PATH - 1);
    wcsncpy(ps.ext_app[1], g_app.ext_app[1], MAX_PATH - 1);
    wcsncpy(ps.ext_app[2], g_app.ext_app[2], MAX_PATH - 1);

    if (!settings_dlg_show(hwnd, &ps)) {
        img_loader_set_susie_dir(g_app.susie_dir);
        img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
        return;
    }

    g_app.windowed_mode     = ps.windowed_mode;
    g_app.backdrop_mode     = ps.backdrop_mode;
    g_app.filmstrip_enabled = ps.filmstrip_enabled;
    g_app.hud_pinned        = ps.hud_pinned;
    if (g_app.hud_pinned) g_app.hud_visible = 1;
    g_app.info_overlay      = ps.info_overlay;
    g_app.color_mgmt        = ps.color_mgmt;
    g_app.disk_thumb_cache  = ps.disk_thumb_cache;
    img_cache_set_disk_cache(g_app.disk_thumb_cache);
    g_app.auto_spread_archive = ps.auto_spread_archive;
    if (g_app.zip_arc && g_app.auto_spread_archive) {
        g_app.spread_auto_saved = ps.spread_mode;
        g_app.spread_mode = 1;
    } else {
        g_app.spread_auto_saved = -1;
        g_app.spread_mode = ps.spread_mode;
    }
    g_app.manga_rtl         = ps.manga_rtl;
    g_app.page_flip_fx          = ps.page_flip_fx;
    g_app.page_flip_spread_only = ps.page_flip_spread_only;
    g_app.page_flip_dur_ms      = ps.page_flip_dur_ms;
    g_app.thunder_enabled   = ps.thunder_enabled;
    g_app.num_colors        = ps.num_colors;
    g_app.speed_level       = ps.speed_level;
    g_app.pseudo4_enabled   = ps.pseudo4_enabled;
    g_app.decoder_order     = ps.decoder_order;
    wcsncpy(g_app.susie_priority,  ps.susie_priority,  511);  g_app.susie_priority[511]  = L'\0';
    wcsncpy(g_app.susie_exclude,   ps.susie_exclude,   511);  g_app.susie_exclude[511]   = L'\0';
    wcsncpy(g_app.susie_ext_rules, ps.susie_ext_rules, 2047); g_app.susie_ext_rules[2047] = L'\0';
    wcsncpy(g_app.select_folder, ps.select_folder, MAX_PATH - 1);
    g_app.select_folder[MAX_PATH - 1] = L'\0';
    wcsncpy(g_app.susie_dir, ps.susie_dir, MAX_PATH - 1);
    g_app.susie_dir[MAX_PATH - 1] = L'\0';
    wcsncpy(g_app.ext_app[0], ps.ext_app[0], MAX_PATH - 1);
    wcsncpy(g_app.ext_app[1], ps.ext_app[1], MAX_PATH - 1);
    wcsncpy(g_app.ext_app[2], ps.ext_app[2], MAX_PATH - 1);

    save_settings();

    {
        int dec_changed = (old_dec != g_app.decoder_order ||
                           _wcsicmp(old_pri, g_app.susie_priority) != 0 ||
                           _wcsicmp(old_exc, g_app.susie_exclude) != 0 ||
                           _wcsicmp(old_ext, g_app.susie_ext_rules) != 0 ||
                           _wcsicmp(old_susie, g_app.susie_dir) != 0);
        if (_wcsicmp(old_susie, g_app.susie_dir) != 0) {
            img_loader_set_susie_dir(g_app.susie_dir);
            zip_reader_set_dll_dir(g_app.susie_dir);
        }
        if (dec_changed) {
            img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
            img_cache_clear();
        }
        if (old_icc != g_app.color_mgmt) {
            color_mgmt_set_enabled(g_app.color_mgmt);
            img_cache_clear();
        }
        if (old_win != g_app.windowed_mode)
            apply_window_mode(hwnd);

        if (g_app.has_image &&
            (dec_changed || old_icc != g_app.color_mgmt || old_spread != g_app.spread_mode ||
             (g_app.spread_mode && old_rtl != g_app.manga_rtl))) {
            load_image_file(g_app.cur_path, 0);
        } else {
            rebuild_fx_buffer();
        }
    }
    show_toast(L"\u8A2D\u5B9A\u3092\u4FDD\u5B58\u3057\u307E\u3057\u305F");
    InvalidateRect(hwnd, NULL, FALSE);
}

static void show_context_menu(HWND hwnd, int sx, int sy)
{
    HMENU hm = CreatePopupMenu();
    HMENU hSort = CreatePopupMenu();
    HMENU hCol = CreatePopupMenu();
    HMENU hEdit = CreatePopupMenu();

    AppendMenuW(hEdit, MF_STRING | (g_app.edit_tool == EDIT_TOOL_CROP ? MF_CHECKED : 0),
        IDM_EDIT_CROP,   L"\u5207\u308A\u629C\u304D (Ctrl+Y)");
    AppendMenuW(hEdit, MF_STRING | (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN ? MF_CHECKED : 0),
        IDM_EDIT_TILT,   L"\u50BE\u304D\u88DC\u6B63 (\u7DDA\u5F15\u304D\u89D2\u5EA6\u8868\u793A) (Ctrl+T)");
    AppendMenuW(hEdit, MF_STRING | (g_app.edit_tool >= EDIT_TOOL_LINE ? MF_CHECKED : 0),
        IDM_EDIT_DRAW,   L"\u63CF\u753B\u30C4\u30FC\u30EB (\u7DDA\u30FB\u5857\u308A\u3064\u3076\u3057\u30FB\u6587\u5B57) (Ctrl+D)");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_RESIZE, L"\u30EA\u30B5\u30A4\u30BA (\u89E3\u50CF\u5EA6\u5909\u66F4)... (Ctrl+R)");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_FLIP_H, L"\u5DE6\u53F3\u53CD\u8EE2");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_FLIP_V, L"\u4E0A\u4E0B\u53CD\u8EE2");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_AUTO,   L"\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (Shift+U)");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_BRI_UP, L"\u660E\u308B\u3055 +10");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_BRI_DN, L"\u660E\u308B\u3055 -10");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_CON_UP, L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 +10");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_CON_DN, L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 -10");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_SHARP,  L"\u30B7\u30E3\u30FC\u30D7");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_GRAY,   L"\u30B0\u30EC\u30FC\u30B9\u30B1\u30FC\u30EB");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hEdit, MF_STRING | (g_app.has_undo ? 0 : MF_GRAYED),
        IDM_EDIT_UNDO,   L"\u5143\u306B\u623B\u3059 (Ctrl+Z)");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_COPY,   L"\u753B\u50CF\u3092\u30AF\u30EA\u30C3\u30D7\u30DC\u30FC\u30C9\u3078\u30B3\u30D4\u30FC (Ctrl+Shift+C)");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_SAVE,   L"\u540D\u524D\u3092\u4ED8\u3051\u3066\u4FDD\u5B58... (Ctrl+S)");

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
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hEdit, L"\u7C21\u6613\u7DE8\u96C6");
    AppendMenuW(hm, MF_STRING | (g_app.include_subfolders ? MF_CHECKED : 0),
        IDM_SUBFOLDERS, L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B (U)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING | (g_app.thunder_enabled ? MF_CHECKED : 0),
        IDM_THUNDER_ON, L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u5E38\u6642ON (E)");
    AppendMenuW(hm, MF_STRING,
        IDM_THUNDER_ONE, L"\u7A32\u59BB\u30921\u56DE\u518D\u751F (P)");
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hCol, L"\u7A32\u59BB\u306E\u6E1B\u8272\u6570");
    AppendMenuW(hm, MF_STRING | (g_app.pseudo4_enabled ? MF_CHECKED : 0),
        IDM_PSEUDO4, L"\u7591\u4F3C4\u8272\u5857\u308A\u30A8\u30D5\u30A7\u30AF\u30C8 (G)");
    AppendMenuW(hm, MF_STRING | (g_app.focus_peaking ? MF_CHECKED : 0),
        IDM_FOCUS_PEAK, L"\u30D4\u30F3\u30C8\u7740\u8272 / \u30D5\u30A9\u30FC\u30AB\u30B9\u30D4\u30FC\u30AD\u30F3\u30B0 (H)");
    AppendMenuW(hm, MF_STRING | (img_loader_get_raw_develop() ? MF_CHECKED : 0),
        IDM_RAW_DEVELOP, L"RAW\u672C\u73FE\u50CF\u30E2\u30FC\u30C9 [libraw.dll] (J)");
    AppendMenuW(hm, MF_STRING | (g_app.color_mgmt ? MF_CHECKED : 0),
        IDM_COLOR_MGMT, L"\u30AB\u30E9\u30FC\u30DE\u30CD\u30B8\u30E1\u30F3\u30C8 [ICC]");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING | (g_app.spread_mode ? MF_CHECKED : 0),
        IDM_SPREAD, L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8\u8868\u793A (W)");
    AppendMenuW(hm, MF_STRING | (g_app.manga_rtl ? MF_CHECKED : 0),
        IDM_MANGA_RTL, L"\u53F3\u7DB4\u3058 (\u65E5\u672C\u6F2B\u753B\u9806) (M)");
    AppendMenuW(hm, MF_STRING | (g_app.page_flip_fx ? MF_CHECKED : 0),
        IDM_PAGE_FLIP, L"\u30DA\u30FC\u30B8\u3081\u304F\u308A\u6F14\u51FA (A)");
    AppendMenuW(hm, MF_STRING | (g_app.gal_active ? MF_CHECKED : 0),
        IDM_GALLERY, L"\u30AE\u30E3\u30E9\u30EA\u30FC\u4E00\u89A7 (Tab)");
    AppendMenuW(hm, MF_STRING | (g_app.tour_active ? MF_CHECKED : 0),
        IDM_TOURNAMENT, L"\u5199\u771F\u6BD4\u8F03 \u52DD\u3061\u629C\u304D\u30E2\u30FC\u30C9 (V)");
    if (g_app.zip_arc) {
        AppendMenuW(hm, MF_STRING, IDM_PREV_ARC, L"\u524D\u306E\u66F8\u5EAB\u3078 (Ctrl+\u2190)");
        AppendMenuW(hm, MF_STRING, IDM_NEXT_ARC, L"\u6B21\u306E\u66F8\u5EAB\u3078 (Ctrl+\u2192)");
        AppendMenuW(hm, MF_STRING, IDM_EXIT_ARC, L"\u66F8\u5EAB\u3092\u51FA\u3066\u30D5\u30A9\u30EB\u30C0\u3078 (Shift+BackSpace)");
    }
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING, IDM_FIT_ZOOM, L"\u753B\u9762\u30D5\u30A3\u30C3\u30C8 / \u7B49\u500D (C)");
    AppendMenuW(hm, MF_STRING, IDM_ROT_LEFT, L"\u5DE6\u306B90\u5EA6\u56DE\u8EE2 (L)");
    AppendMenuW(hm, MF_STRING, IDM_ROT_RIGHT, L"\u53F3\u306B90\u5EA6\u56DE\u8EE2 (R)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING, IDM_MOVE_SELECT, L"\u9078\u5B9A\u30D5\u30A9\u30EB\u30C0\u3078\u79FB\u52D5 (K)");
    AppendMenuW(hm, MF_STRING, IDM_COPY_PATH, L"\u30D1\u30B9\u3092\u30B3\u30D4\u30FC (Ctrl+C)");
    AppendMenuW(hm, MF_STRING, IDM_REVEAL_EXP, L"\u30A8\u30AF\u30B9\u30D7\u30ED\u30FC\u30E9\u3067\u8868\u793A (Ctrl+E)");
    AppendMenuW(hm, MF_STRING, IDM_OPEN_SHELL, L"\u898F\u5B9A\u306E\u30A2\u30D7\u30EA\u3067\u958B\u304F");
    if (g_app.ext_app[0][0]) AppendMenuW(hm, MF_STRING, IDM_EXT_APP1, g_app.ext_app_name[0]);
    if (g_app.ext_app[1][0]) AppendMenuW(hm, MF_STRING, IDM_EXT_APP2, g_app.ext_app_name[1]);
    if (g_app.ext_app[2][0]) AppendMenuW(hm, MF_STRING, IDM_EXT_APP3, g_app.ext_app_name[2]);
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
    AppendMenuW(hm, MF_STRING, IDM_SETTINGS, L"\u8A2D\u5B9A... (Ctrl+,)");
    AppendMenuW(hm, MF_STRING | (g_app.help_overlay ? MF_CHECKED : 0),
        IDM_HELP, L"\u30AD\u30FC\u64CD\u4F5C\u30D8\u30EB\u30D7 (F1)");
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
    case HUD_PREV:     navigate_dir(g_app.manga_rtl ? 1 : -1); break;
    case HUD_NEXT:     navigate_dir(g_app.manga_rtl ? -1 : 1); break;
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
    case HUD_FX: {
        POINT pt = { g_app.hud_btn_rects[HUD_FX].left, g_app.hud_btn_rects[HUD_FX].top };
        ClientToScreen(hwnd, &pt);
        show_effects_menu(hwnd, pt.x, pt.y);
        break;
    }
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

static int pan_by_keyboard(HWND hwnd, int dx_dir, int dy_dir)
{
    RECT rc;
    int cw, ch;
    double dw, dh, max_px, max_py, step;

    if (g_app.fit_mode || !g_app.has_image || g_app.loaded.w <= 0 || g_app.loaded.h <= 0)
        return 0;

    GetClientRect(hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    dw = (double)g_app.loaded.w * g_app.zoom;
    dh = (double)g_app.loaded.h * g_app.zoom;
    if (dw <= (double)cw + 2.0 && dh <= (double)ch + 2.0)
        return 0;

    step = (double)((cw < ch ? cw : ch) / 7);
    if (step < 72.0) step = 72.0;

    max_px = (dw > (double)cw) ? ((dw - (double)cw) * 0.5 + 48.0) : 0.0;
    max_py = (dh > (double)ch) ? ((dh - (double)ch) * 0.5 + 48.0) : 0.0;

    g_app.pan_x += (double)dx_dir * step;
    g_app.pan_y += (double)dy_dir * step;
    if (g_app.pan_x < -max_px) g_app.pan_x = -max_px;
    if (g_app.pan_x >  max_px) g_app.pan_x =  max_px;
    if (g_app.pan_y < -max_py) g_app.pan_y = -max_py;
    if (g_app.pan_y >  max_py) g_app.pan_y =  max_py;

    InvalidateRect(hwnd, NULL, FALSE);
    return 1;
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        DragAcceptFiles(hwnd, TRUE);
        SetTimer(hwnd, TIMER_ID_ANIM, 12, NULL);
        g_app.hud_hover_btn = -1;
        g_app.strip_hover_slot = -1;
        g_app.win_btn_hover = -1;
        g_app.hud_visible = g_app.hud_pinned ? 1 : 0;
        g_app.top_bar_visible = 0;
        return 0;

    case WM_APP_THUMB_READY:
        if (g_app.gal_active) {
            g_app.gal_dirty = 1;
        } else if (g_app.hud_visible && g_app.filmstrip_enabled) {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_ID_ANIM) {
            int need_paint = 0;
            double now = now_ms();
            if (g_app.gal_active && g_app.gal_dirty && (now - g_app.gal_last_paint_ms) >= 100.0) {
                g_app.gal_dirty = 0;
                g_app.gal_last_paint_ms = now;
                need_paint = 1;
            }
            if (g_app.thunder_active && g_app.has_image) {
                if (pic_thunder_tick(&g_app.thunder, g_app.speed_level))
                    need_paint = 1;
            }
            if (g_app.flip_active) {
                need_paint = 1;
            }
            if (g_app.toast_text[0] && now >= g_app.toast_until_ms) {
                g_app.toast_text[0] = L'\0';
                need_paint = 1;
            }
            if (g_app.hud_visible && g_app.filmstrip_enabled &&
                (now - g_app.strip_anim_start_ms) <= 1100.0) {
                need_paint = 1;
            }
            if (g_app.hud_visible && !g_app.hud_pinned && !g_app.seek_dragging && !g_app.seek_hover &&
                g_app.hud_hover_btn < 0 && g_app.strip_hover_slot < 0 && !g_app.dragging) {
                POINT pt;
                RECT rc;
                int keep_zone;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                GetClientRect(hwnd, &rc);
                keep_zone = g_app.filmstrip_enabled ? 136 : 92;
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
        UINT n = DragQueryFileW(hDrop, 0xFFFFFFFF, NULL, 0);
        if (n == 1) {
            wchar_t path[MAX_PATH * 2];
            if (DragQueryFileW(hDrop, 0, path, MAX_PATH * 2) > 0)
                open_path_or_list(path);
        } else if (n >= 2) {
            wchar_t **paths = (wchar_t **)malloc((size_t)n * sizeof(wchar_t *));
            if (paths) {
                UINT i;
                int cnt = 0;
                for (i = 0; i < n; i++) {
                    wchar_t path[MAX_PATH * 2];
                    if (DragQueryFileW(hDrop, i, path, MAX_PATH * 2) > 0) {
                        paths[cnt] = _wcsdup(path);
                        if (paths[cnt]) cnt++;
                    }
                }
                if (cnt > 0)
                    load_custom_path_list((const wchar_t *const *)paths, cnt);
                for (i = 0; i < (UINT)cnt; i++) free(paths[i]);
                free(paths);
            }
        }
        DragFinish(hDrop);
        return 0;
    }

    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        RECT rc;
        GetClientRect(hwnd, &rc);

        if (g_app.gal_active) {
            if (g_app.gal_sz_dragging) {
                gal_apply_size_from_x(hwnd, x);
                return 0;
            }
            if (g_app.gal_sb_dragging) {
                int view_h = (rc.bottom - rc.top) - 38 - 28;
                int track_h = g_app.gal_sb_track.bottom - g_app.gal_sb_track.top;
                int thumb_h = g_app.gal_sb_thumb.bottom - g_app.gal_sb_thumb.top;
                int avail = track_h - thumb_h;
                if (avail > 0 && g_app.gal_total_h > view_h) {
                    int dy = y - g_app.gal_sb_drag_y0;
                    g_app.gal_scroll_y = g_app.gal_sb_scroll0 +
                        (int)((double)dy * (double)(g_app.gal_total_h - view_h) / (double)avail);
                    gal_clamp_scroll(rc.bottom - rc.top);
                    gal_schedule_prefetch(rc.bottom - rc.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            {
                int hov = gal_hit_test(x, y);
                int wb = hit_test_win_btns(x, y);
                if (hov != g_app.gal_hover || wb != g_app.win_btn_hover) {
                    g_app.gal_hover = hov;
                    g_app.win_btn_hover = wb;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        }

        if (g_app.tour_active) {
            if (g_app.tour_loupe_active) {
                tour_loupe_apply_at(x, y);
                return 0;
            }
            if (g_app.tour_dragging && g_app.tour_zoom > 1.001) {
                int dx = x - g_app.tour_drag_start.x;
                int dy = y - g_app.tour_drag_start.y;
                if (abs(dx) > 4 || abs(dy) > 4)
                    g_app.tour_drag_moved = 1;
                if (g_app.tour_drag_moved) {
                    int s = (g_app.tour_drag_side == 1) ? 1 : 0;
                    const LoadedImage *img = (s == 0) ? &g_app.tour_left_img : &g_app.tour_right_img;
                    double fw, fh, dw, dh;
                    tour_calc_fit_size(&g_app.tour_img_boxes[s], img, &fw, &fh);
                    dw = fw * g_app.tour_zoom;
                    dh = fh * g_app.tour_zoom;
                    if (dw > 1.0 && dh > 1.0) {
                        g_app.tour_pan_x = g_app.tour_drag_pan_x0 + (double)dx / dw;
                        g_app.tour_pan_y = g_app.tour_drag_pan_y0 + (double)dy / dh;
                        if (g_app.tour_pan_x < -0.5) g_app.tour_pan_x = -0.5;
                        if (g_app.tour_pan_x >  0.5) g_app.tour_pan_x =  0.5;
                        if (g_app.tour_pan_y < -0.5) g_app.tour_pan_y = -0.5;
                        if (g_app.tour_pan_y >  0.5) g_app.tour_pan_y =  0.5;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }
            {
                POINT pt = { x, y };
                int side = PtInRect(&g_app.tour_left_rect, pt) ? 0
                         : (PtInRect(&g_app.tour_right_rect, pt) ? 1 : -1);
                int btn = PtInRect(&g_app.tour_lock_rects[0], pt) ? 0
                        : (PtInRect(&g_app.tour_lock_rects[1], pt) ? 1
                        : (PtInRect(&g_app.tour_move_rects[0], pt) ? 2
                        : (PtInRect(&g_app.tour_move_rects[1], pt) ? 3 : -1)));
                int wb = hit_test_win_btns(x, y);
                if (side != g_app.tour_hover_side || btn != g_app.tour_hover_btn || wb != g_app.win_btn_hover) {
                    g_app.tour_hover_side = side;
                    g_app.tour_hover_btn = btn;
                    g_app.win_btn_hover = wb;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        }

        if (g_app.edit_tool != EDIT_TOOL_NONE) {
            int eb = hit_test_ebar(x, y);
            if (eb != g_app.ebar_hover) {
                g_app.ebar_hover = eb;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            if (g_app.gal_active && (g_app.gal_sb_dragging || g_app.gal_sz_dragging)) {
            g_app.gal_sb_dragging = 0;
            g_app.gal_sz_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.seek_dragging) {
            int target = g_app.seek_preview_idx;
            g_app.seek_dragging = 0;
            ReleaseCapture();
            wake_hud();
            if (target >= 0 && target < g_app.dir_count && target != g_app.dir_index) {
                if (load_image_file(g_app.dir_entries[target].path, 0)) {
                    g_app.dir_index = target;
                    schedule_prefetch();
                    update_title();
                }
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN && g_app.straighten_dragging) {
                g_app.straighten_p1.x = x;
                g_app.straighten_p1.y = y;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_CROP && g_app.crop_drag_mode) {
                int ix, iy, ix0, iy0, dx, dy;
                screen_to_img_clamped(x, y, &ix, &iy);
                screen_to_img_clamped(g_app.edit_p0.x, g_app.edit_p0.y, &ix0, &iy0);
                dx = ix - ix0;
                dy = iy - iy0;
                if (g_app.crop_drag_mode == 1) {
                    int w = g_app.crop_orig_x1 - g_app.crop_orig_x0;
                    int h = g_app.crop_orig_y1 - g_app.crop_orig_y0;
                    int nx0 = g_app.crop_orig_x0 + dx;
                    int ny0 = g_app.crop_orig_y0 + dy;
                    if (nx0 < 0) nx0 = 0;
                    if (ny0 < 0) ny0 = 0;
                    if (nx0 + w > g_app.loaded.w) nx0 = g_app.loaded.w - w;
                    if (ny0 + h > g_app.loaded.h) ny0 = g_app.loaded.h - h;
                    g_app.crop_x0 = nx0; g_app.crop_y0 = ny0;
                    g_app.crop_x1 = nx0 + w; g_app.crop_y1 = ny0 + h;
                } else if (g_app.crop_drag_mode == 2) {
                    g_app.crop_x1 = ix; g_app.crop_y1 = iy;
                } else {
                    int m = g_app.crop_drag_mode;
                    if (m == 10 || m == 16 || m == 17) g_app.crop_x0 = ix;
                    if (m == 12 || m == 13 || m == 14) g_app.crop_x1 = ix;
                    if (m == 10 || m == 11 || m == 12) g_app.crop_y0 = iy;
                    if (m == 14 || m == 15 || m == 16) g_app.crop_y1 = iy;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_dragging) {
                g_app.edit_p1.x = x;
                g_app.edit_p1.y = y;
                if (g_app.edit_tool == EDIT_TOOL_PEN) {
                    int ix, iy;
                    screen_to_img_clamped(x, y, &ix, &iy);
                    img_edit_draw_line(&g_app.loaded, g_app.edit_last_img.x, g_app.edit_last_img.y,
                                       ix, iy, g_app.edit_color, g_app.edit_thickness);
                    g_app.edit_last_img.x = ix;
                    g_app.edit_last_img.y = iy;
                    rebuild_fx_buffer();
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }

        if (g_app.gal_active && (g_app.gal_sb_dragging || g_app.gal_sz_dragging)) {
            g_app.gal_sb_dragging = 0;
            g_app.gal_sz_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.seek_dragging) {
            int nidx = seek_x_to_index(x);
            wake_hud();
            if (nidx != g_app.seek_preview_idx) {
                g_app.seek_preview_idx = nidx;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        if (g_app.short_fit_active) {
            if (g_app.short_fit_kb_lock) {
                if (abs(x - g_app.short_fit_last_mx) < 12 && abs(y - g_app.short_fit_last_my) < 12)
                    return 0;
                g_app.short_fit_kb_lock = 0;
            }
            g_app.short_fit_mx = x;
            g_app.short_fit_my = y;
            g_app.short_fit_last_mx = x;
            g_app.short_fit_last_my = y;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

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
                ? (g_app.filmstrip_enabled ? 136 : 92)
                : 56;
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
                int hb, sh, sk;
                POINT pt_s = { x, y };
                wake_hud();
                hb = hit_test_hud(x, y);
                sh = hit_test_strip(x, y);
                sk = (!IsRectEmpty(&g_app.seek_bar_rect) && PtInRect(&g_app.seek_bar_rect, pt_s)) ? 1 : 0;
                if (!was_vis || hb != g_app.hud_hover_btn || sh != g_app.strip_hover_slot || sk != g_app.seek_hover) {
                    g_app.hud_hover_btn = hb;
                    g_app.strip_hover_slot = sh;
                    g_app.seek_hover = sk;
                    need_redraw = 1;
                }
            } else if (g_app.hud_hover_btn >= 0 || g_app.strip_hover_slot >= 0 || g_app.seek_hover) {
                g_app.hud_hover_btn = -1;
                g_app.strip_hover_slot = -1;
                g_app.seek_hover = 0;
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
        if (g_app.help_overlay) {
            g_app.help_overlay = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.edit_tool != EDIT_TOOL_NONE) {
            int eb = hit_test_ebar(x, y);
            if (eb >= 0) {
                handle_ebar_click(eb);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN) {
                g_app.straighten_dragging = 1;
                g_app.straighten_p0.x = x; g_app.straighten_p0.y = y;
                g_app.straighten_p1.x = x; g_app.straighten_p1.y = y;
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_CROP) {
                int m = hit_test_crop_handle(x, y);
                if (g_app.crop_x0 > g_app.crop_x1) { int t = g_app.crop_x0; g_app.crop_x0 = g_app.crop_x1; g_app.crop_x1 = t; }
                if (g_app.crop_y0 > g_app.crop_y1) { int t = g_app.crop_y0; g_app.crop_y0 = g_app.crop_y1; g_app.crop_y1 = t; }
                g_app.crop_drag_mode = m;
                g_app.edit_p0.x = x; g_app.edit_p0.y = y;
                g_app.crop_orig_x0 = g_app.crop_x0; g_app.crop_orig_y0 = g_app.crop_y0;
                g_app.crop_orig_x1 = g_app.crop_x1; g_app.crop_orig_y1 = g_app.crop_y1;
                if (m == 2) {
                    int ix, iy;
                    screen_to_img_clamped(x, y, &ix, &iy);
                    g_app.crop_x0 = ix; g_app.crop_y0 = iy;
                    g_app.crop_x1 = ix; g_app.crop_y1 = iy;
                }
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_BUCKET) {
                int ix, iy;
                screen_to_img_clamped(x, y, &ix, &iy);
                edit_push_undo();
                img_edit_flood_fill(&g_app.loaded, ix, iy, g_app.edit_color, 24);
                edit_finish(L"\u5857\u308A\u3064\u3076\u3057 (Ctrl+Z\u3067\u623B\u3059)", 0);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_TEXT) {
                int ix, iy;
                wchar_t txt[256];
                screen_to_img_clamped(x, y, &ix, &iy);
                if (img_edit_text_dialog(hwnd, txt, 256, &g_app.edit_font_px)) {
                    edit_push_undo();
                    img_edit_draw_text(&g_app.loaded, ix, iy, txt, g_app.edit_color, g_app.edit_font_px);
                    edit_finish(L"\u6587\u5B57\u3092\u8FFD\u52A0\u3057\u307E\u3057\u305F (Ctrl+Z\u3067\u623B\u3059)", 0);
                }
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_LINE || g_app.edit_tool == EDIT_TOOL_PEN ||
                g_app.edit_tool == EDIT_TOOL_FILL_RECT) {
                g_app.edit_dragging = 1;
                g_app.edit_p0.x = x; g_app.edit_p0.y = y;
                g_app.edit_p1.x = x; g_app.edit_p1.y = y;
                if (g_app.edit_tool == EDIT_TOOL_PEN) {
                    int ix, iy;
                    screen_to_img_clamped(x, y, &ix, &iy);
                    edit_push_undo();
                    g_app.edit_last_img.x = ix;
                    g_app.edit_last_img.y = iy;
                    img_edit_draw_line(&g_app.loaded, ix, iy, ix, iy, g_app.edit_color, g_app.edit_thickness);
                    rebuild_fx_buffer();
                }
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        if (g_app.gal_active) {
            RECT rc_g;
            POINT pt_g = { x, y };
            GetClientRect(hwnd, &rc_g);
            if (!IsRectEmpty(&g_app.gal_mode_btn_rect) && PtInRect(&g_app.gal_mode_btn_rect, pt_g)) {
                g_app.gal_tile_mode = !g_app.gal_tile_mode;
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_sort_btn_rect) && PtInRect(&g_app.gal_sort_btn_rect, pt_g)) {
                POINT sp = { g_app.gal_sort_btn_rect.left, g_app.gal_sort_btn_rect.bottom };
                ClientToScreen(hwnd, &sp);
                show_sort_popup_menu(hwnd, sp.x, sp.y);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_grp_btn_rect) && PtInRect(&g_app.gal_grp_btn_rect, pt_g)) {
                gal_cycle_group_mode(hwnd);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_sz_bar_rect) && PtInRect(&g_app.gal_sz_bar_rect, pt_g)) {
                g_app.gal_sz_dragging = 1;
                SetCapture(hwnd);
                gal_apply_size_from_x(hwnd, x);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_sb_track) && PtInRect(&g_app.gal_sb_track, pt_g)) {
                if (PtInRect(&g_app.gal_sb_thumb, pt_g)) {
                    g_app.gal_sb_dragging = 1;
                    g_app.gal_sb_drag_y0 = y;
                    g_app.gal_sb_scroll0 = g_app.gal_scroll_y;
                    SetCapture(hwnd);
                } else {
                    int view_h = (rc_g.bottom - rc_g.top) - 38 - 28;
                    int track_h = g_app.gal_sb_track.bottom - g_app.gal_sb_track.top;
                    if (track_h > 0 && g_app.gal_total_h > view_h) {
                        double ratio = (double)(y - g_app.gal_sb_track.top) / (double)track_h;
                        g_app.gal_scroll_y = (int)(ratio * (double)(g_app.gal_total_h - view_h));
                        gal_clamp_scroll(rc_g.bottom - rc_g.top);
                        gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }
            {
                int hidx = gal_hit_test_header(y);
                if (hidx >= 0 && hidx < g_app.gal_hdr_cnt && g_app.gal_headers && g_app.gal_sel) {
                    const GalHeader *gh = &g_app.gal_headers[hidx];
                    int k, all_sel = 1;
                    for (k = gh->start_pos; k < gh->end_pos && k < g_app.gal_tile_cnt; k++) {
                        int di = g_app.gal_tiles[k].dir_idx;
                        if (di >= 0 && di < g_app.gal_sel_cnt && !g_app.gal_sel[di]) {
                            all_sel = 0;
                            break;
                        }
                    }
                    for (k = gh->start_pos; k < gh->end_pos && k < g_app.gal_tile_cnt; k++) {
                        int di = g_app.gal_tiles[k].dir_idx;
                        if (di >= 0 && di < g_app.gal_sel_cnt)
                            g_app.gal_sel[di] = all_sel ? 0 : 1;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            {
                int pos = gal_hit_test(x, y);
                if (pos >= 0 && pos < g_app.gal_tile_cnt && g_app.gal_tiles) {
                    int ctrl  = (wParam & MK_CONTROL) ? 1 : 0;
                    int shift = (wParam & MK_SHIFT) ? 1 : 0;
                    g_app.gal_focus = pos;
                    if (shift && g_app.gal_anchor >= 0 && g_app.gal_sel) {
                        int a = (g_app.gal_anchor < pos) ? g_app.gal_anchor : pos;
                        int b = (g_app.gal_anchor < pos) ? pos : g_app.gal_anchor;
                        int k;
                        for (k = a; k <= b && k < g_app.gal_tile_cnt; k++) {
                            int di = g_app.gal_tiles[k].dir_idx;
                            if (di >= 0 && di < g_app.gal_sel_cnt) g_app.gal_sel[di] = 1;
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (ctrl && g_app.gal_sel) {
                        int di = g_app.gal_tiles[pos].dir_idx;
                        if (di >= 0 && di < g_app.gal_sel_cnt)
                            g_app.gal_sel[di] = !g_app.gal_sel[di];
                        g_app.gal_anchor = pos;
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else {
                        gal_close_and_open_pos(pos);
                    }
                }
            }
            return 0;
        }
        if (g_app.tour_active) {
            POINT pt = { x, y };
            if (PtInRect(&g_app.tour_lock_rects[0], pt)) { tour_toggle_lock(0); return 0; }
            if (PtInRect(&g_app.tour_lock_rects[1], pt)) { tour_toggle_lock(1); return 0; }
            if (PtInRect(&g_app.tour_move_rects[0], pt)) { tour_move_card_to_select(0); return 0; }
            if (PtInRect(&g_app.tour_move_rects[1], pt)) { tour_move_card_to_select(1); return 0; }
            if (PtInRect(&g_app.tour_left_rect, pt) || PtInRect(&g_app.tour_right_rect, pt)) {
                int side = PtInRect(&g_app.tour_left_rect, pt) ? 0 : 1;
                if (g_app.tour_zoom > 1.001) {
                    g_app.tour_dragging = 1;
                    g_app.tour_drag_side = side;
                    g_app.tour_drag_moved = 0;
                    g_app.tour_drag_start.x = x;
                    g_app.tour_drag_start.y = y;
                    g_app.tour_drag_pan_x0 = g_app.tour_pan_x;
                    g_app.tour_drag_pan_y0 = g_app.tour_pan_y;
                    SetCapture(hwnd);
                } else {
                    tour_pick(side);
                }
            }
            return 0;
        }
        if (g_app.short_fit_active) {
            g_app.short_fit_active = 0;
        }
        /* Touch-friendly: tapping bottom edge wakes HUD & seek bar immediately */
        if (!g_app.hud_visible && g_app.dir_count > 1) {
            RECT rc_b;
            GetClientRect(hwnd, &rc_b);
            if (y >= rc_b.bottom - 56) {
                wake_hud();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        /* Seek bar exit/pin buttons & scrub start */
        if (g_app.hud_visible && g_app.dir_count > 1) {
            POINT pt_s = { x, y };
            if (!IsRectEmpty(&g_app.seek_exit_rect) && PtInRect(&g_app.seek_exit_rect, pt_s)) {
                exit_zip_to_parent_folder();
                return 0;
            }
            if (!IsRectEmpty(&g_app.seek_pin_rect) && PtInRect(&g_app.seek_pin_rect, pt_s)) {
                g_app.hud_pinned = !g_app.hud_pinned;
                save_settings();
                wake_hud();
                show_toast(g_app.hud_pinned
                    ? L"\u30B7\u30FC\u30AF\u30D0\u30FC\u3092\u5E38\u6642\u8868\u793A\u306B\u56FA\u5B9A\u3057\u307E\u3057\u305F"
                    : L"\u30B7\u30FC\u30AF\u30D0\u30FC\u306E\u56FA\u5B9A\u3092\u89E3\u9664\u3057\u307E\u3057\u305F");
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (!IsRectEmpty(&g_app.seek_bar_rect) && PtInRect(&g_app.seek_bar_rect, pt_s)) {
                g_app.seek_dragging = 1;
                g_app.seek_preview_idx = seek_x_to_index(x);
                wake_hud();
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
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
        if (g_app.gal_active && (g_app.gal_sb_dragging || g_app.gal_sz_dragging)) {
            g_app.gal_sb_dragging = 0;
            g_app.gal_sz_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.seek_dragging) {
            int target = g_app.seek_preview_idx;
            g_app.seek_dragging = 0;
            ReleaseCapture();
            wake_hud();
            if (target >= 0 && target < g_app.dir_count && target != g_app.dir_index) {
                if (load_image_file(g_app.dir_entries[target].path, 0)) {
                    g_app.dir_index = target;
                    schedule_prefetch();
                    update_title();
                }
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN && g_app.straighten_dragging) {
            int dx, dy;
            g_app.straighten_dragging = 0;
            g_app.straighten_mode = 0;
            g_app.edit_tool = EDIT_TOOL_NONE;
            g_app.straighten_p1.x = x;
            g_app.straighten_p1.y = y;
            ReleaseCapture();
            dx = x - g_app.straighten_p0.x;
            dy = y - g_app.straighten_p0.y;
            if (dx * dx + dy * dy >= 64) {
                int is_vert = 0;
                double ang = compute_straighten_angle(g_app.straighten_p0, g_app.straighten_p1, &is_vert);
                if (fabs(ang) >= 0.05) {
                    edit_push_undo();
                    if (img_edit_rotate_arbitrary(&g_app.loaded, ang, 1)) {
                        wchar_t msg[128];
                        _snwprintf(msg, 127, L"%ls: %+.2f\u00B0 \u3092\u9069\u7528 (Ctrl+Z\u3067\u623B\u3059)",
                            is_vert ? L"\u5782\u76F4\u88DC\u6B63" : L"\u6C34\u5E73\u88DC\u6B63", ang);
                        msg[127] = L'\0';
                        edit_finish(msg, 1);
                        return 0;
                    }
                }
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.edit_tool == EDIT_TOOL_CROP && g_app.crop_drag_mode) {
            g_app.crop_drag_mode = 0;
            if (g_app.crop_x0 > g_app.crop_x1) { int t = g_app.crop_x0; g_app.crop_x0 = g_app.crop_x1; g_app.crop_x1 = t; }
            if (g_app.crop_y0 > g_app.crop_y1) { int t = g_app.crop_y0; g_app.crop_y0 = g_app.crop_y1; g_app.crop_y1 = t; }
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.edit_dragging) {
            int ix0, iy0, ix1, iy1;
            g_app.edit_dragging = 0;
            ReleaseCapture();
            screen_to_img_clamped(g_app.edit_p0.x, g_app.edit_p0.y, &ix0, &iy0);
            screen_to_img_clamped(x, y, &ix1, &iy1);
            if (g_app.edit_tool == EDIT_TOOL_LINE) {
                edit_push_undo();
                img_edit_draw_line(&g_app.loaded, ix0, iy0, ix1, iy1, g_app.edit_color, g_app.edit_thickness);
                edit_finish(NULL, 0);
            } else if (g_app.edit_tool == EDIT_TOOL_FILL_RECT) {
                edit_push_undo();
                img_edit_fill_rect(&g_app.loaded, ix0, iy0, ix1, iy1, g_app.edit_color);
                edit_finish(NULL, 0);
            } else if (g_app.edit_tool == EDIT_TOOL_PEN) {
                edit_finish(NULL, 0);
            }
            return 0;
        }
        if (g_app.tour_active && g_app.tour_dragging) {
            int moved = g_app.tour_drag_moved;
            int side = g_app.tour_drag_side;
            g_app.tour_dragging = 0;
            g_app.tour_drag_moved = 0;
            ReleaseCapture();
            if (!moved)
                tour_pick(side);
            return 0;
        }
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

            /* Clicking empty dark backdrop closes viewer */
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
        if (g_app.tour_active) {
            SetCapture(hwnd);
            tour_loupe_begin(2, x, y);
            return 0;
        }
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
        if (hit_test_win_btns(x, y) >= 0)
            return 0;
        if (!g_app.has_image && !g_app.tour_active) {
            open_file_dialog(hwnd);
            return 0;
        }
        if (g_app.edit_tool == EDIT_TOOL_CROP) {
            if (hit_test_crop_handle(x, y) == 1)
                edit_commit_crop();
            return 0;
        }
        if (hit_test_hud(x, y) < 0)
            toggle_fit_100();
        return 0;
    }

    case WM_MBUTTONDOWN:
        if (g_app.tour_active) {
            tour_reset_view();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        toggle_fit_100();
        return 0;

    case WM_RBUTTONUP: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (g_app.tour_active && g_app.tour_loupe_active && g_app.tour_loupe_src == 2) {
            ReleaseCapture();
            tour_loupe_end(2);
            return 0;
        }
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
        if (g_app.gal_active) {
            RECT rc_g;
            GetClientRect(hwnd, &rc_g);
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                g_app.gal_row_h += (delta > 0) ? 24 : -24;
                if (g_app.gal_row_h < 80) g_app.gal_row_h = 80;
                if (g_app.gal_row_h > 360) g_app.gal_row_h = 360;
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
            } else {
                int step = (g_app.gal_row_h * 2) / 3;
                if (step < 72) step = 72;
                g_app.gal_scroll_y += (delta > 0) ? -step : step;
                gal_clamp_scroll(rc_g.bottom - rc_g.top);
            }
            gal_schedule_prefetch(rc_g.bottom - rc_g.top);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.tour_active) {
            if (g_app.tour_loupe_active) {
                g_app.tour_loupe_pct += (delta > 0) ? 25 : -25;
                if (g_app.tour_loupe_pct < 50) g_app.tour_loupe_pct = 50;
                if (g_app.tour_loupe_pct > 400) g_app.tour_loupe_pct = 400;
                save_settings();
                tour_loupe_apply_at(pt.x, pt.y);
                return 0;
            }
            {
                int side = PtInRect(&g_app.tour_right_rect, pt) ? 1 : 0;
                if (delta > 0) tour_zoom_at(side, pt.x, pt.y, 1.22);
                else if (delta < 0) tour_zoom_at(side, pt.x, pt.y, 1.0 / 1.22);
            }
            return 0;
        }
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
            if (g_app.gal_active) {
                RECT rc;
                gal_free_buffers();
                g_app.gal_scroll_y = 0;
                g_app.gal_focus = 0;
                GetClientRect(hwnd, &rc);
                gal_rebuild_layout(rc.right - rc.left);
                gal_schedule_prefetch(rc.bottom - rc.top);
            }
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
        case IDM_FOCUS_PEAK:
            toggle_focus_peaking();
            break;
        case IDM_RAW_DEVELOP:
            toggle_raw_develop_mode();
            break;
        case IDM_COLOR_MGMT:
            g_app.color_mgmt = !g_app.color_mgmt;
            color_mgmt_set_enabled(g_app.color_mgmt);
            save_settings();
            img_cache_clear();
            if (g_app.tour_active) tour_load_pair();
            else if (g_app.has_image) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.color_mgmt
                ? L"\u30AB\u30E9\u30FC\u30DE\u30CD\u30B8\u30E1\u30F3\u30C8 [ICC] ON"
                : L"\u30AB\u30E9\u30FC\u30DE\u30CD\u30B8\u30E1\u30F3\u30C8 OFF");
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_SPREAD:
            g_app.spread_mode = !g_app.spread_mode;
            save_settings();
            if (g_app.has_image) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.spread_mode ? L"\u898B\u958B\u304D\u8868\u793A ON" : L"\u5358\u30DA\u30FC\u30B8\u8868\u793A");
            break;
        case IDM_MANGA_RTL:
            g_app.manga_rtl = !g_app.manga_rtl;
            save_settings();
            if (g_app.has_image && g_app.spread_mode) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.manga_rtl ? L"\u53F3\u7DB4\u3058 (\u65E5\u672C\u6F2B\u753B\u9806)" : L"\u5DE6\u7DB4\u3058");
            break;
        case IDM_PAGE_FLIP:
            g_app.page_flip_fx = !g_app.page_flip_fx;
            save_settings();
            show_toast(g_app.page_flip_fx ? L"\u30DA\u30FC\u30B8\u3081\u304F\u308A ON" : L"\u30DA\u30FC\u30B8\u3081\u304F\u308A OFF");
            break;
        case IDM_GALLERY:
            if (g_app.gal_active) {
                g_app.gal_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                gal_open();
            }
            break;
        case IDM_TOURNAMENT:
            if (g_app.tour_active) { tour_stop(); InvalidateRect(hwnd, NULL, FALSE); }
            else tour_start();
            break;
        case IDM_SUBFOLDERS:
            toggle_subfolders();
            update_title();
            break;
        case IDM_MOVE_SELECT: move_current_to_select_folder(); break;
        case IDM_PREV_ARC:
            if (!open_adjacent_archive(-1, 0, 0)) show_toast(L"\u524D\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093");
            break;
        case IDM_NEXT_ARC:
            if (!open_adjacent_archive(1, 0, 0)) show_toast(L"\u6B21\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093");
            break;
        case IDM_EXIT_ARC:
            exit_zip_to_parent_folder();
            break;
        case IDM_COPY_PATH:  copy_current_path_to_clipboard(); break;
        case IDM_REVEAL_EXP: reveal_in_explorer(); break;
        case IDM_OPEN_SHELL: open_with_shell(); break;
        case IDM_EXT_APP1:   launch_external_app(0); break;
        case IDM_EXT_APP2:   launch_external_app(1); break;
        case IDM_EXT_APP3:   launch_external_app(2); break;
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
        case IDM_EDIT_TILT: edit_start_straighten(); break;
        case IDM_EDIT_CROP: edit_crop_to_view(); break;
        case IDM_EDIT_DRAW:
            edit_set_tool(g_app.edit_tool >= EDIT_TOOL_LINE ? EDIT_TOOL_NONE : EDIT_TOOL_LINE);
            break;
        case IDM_EDIT_RESIZE: edit_resize_prompt(); break;
        case IDM_EDIT_FLIP_H:
            if (g_app.has_image) { edit_push_undo(); img_edit_flip(&g_app.loaded, 1); edit_finish(L"\u5DE6\u53F3\u53CD\u8EE2 (Ctrl+Z\u3067\u623B\u3059)", 0); }
            break;
        case IDM_EDIT_FLIP_V:
            if (g_app.has_image) { edit_push_undo(); img_edit_flip(&g_app.loaded, 0); edit_finish(L"\u4E0A\u4E0B\u53CD\u8EE2 (Ctrl+Z\u3067\u623B\u3059)", 0); }
            break;
        case IDM_EDIT_AUTO:
            if (g_app.has_image) { edit_push_undo(); img_edit_auto_levels(&g_app.loaded); edit_finish(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (Ctrl+Z\u3067\u623B\u3059)", 0); }
            break;
        case IDM_EDIT_BRI_UP:
            if (g_app.has_image) { edit_push_undo(); img_edit_brightness_contrast(&g_app.loaded, 10, 0); edit_finish(L"\u660E\u308B\u3055 +10", 0); }
            break;
        case IDM_EDIT_BRI_DN:
            if (g_app.has_image) { edit_push_undo(); img_edit_brightness_contrast(&g_app.loaded, -10, 0); edit_finish(L"\u660E\u308B\u3055 -10", 0); }
            break;
        case IDM_EDIT_CON_UP:
            if (g_app.has_image) { edit_push_undo(); img_edit_brightness_contrast(&g_app.loaded, 0, 12); edit_finish(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 +10", 0); }
            break;
        case IDM_EDIT_CON_DN:
            if (g_app.has_image) { edit_push_undo(); img_edit_brightness_contrast(&g_app.loaded, 0, -12); edit_finish(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 -10", 0); }
            break;
        case IDM_EDIT_SHARP:
            if (g_app.has_image) { edit_push_undo(); img_edit_sharpen(&g_app.loaded); edit_finish(L"\u30B7\u30E3\u30FC\u30D7\u9069\u7528 (Ctrl+Z\u3067\u623B\u3059)", 0); }
            break;
        case IDM_EDIT_GRAY:
            if (g_app.has_image) { edit_push_undo(); img_edit_grayscale(&g_app.loaded); edit_finish(L"\u30B0\u30EC\u30FC\u30B9\u30B1\u30FC\u30EB (Ctrl+Z\u3067\u623B\u3059)", 0); }
            break;
        case IDM_EDIT_UNDO: edit_undo(); break;
        case IDM_EDIT_COPY:
            if (g_app.has_image && img_edit_copy_to_clipboard(hwnd, &g_app.loaded))
                show_toast(L"\u753B\u50CF\u3092\u30AF\u30EA\u30C3\u30D7\u30DC\u30FC\u30C9\u3078\u30B3\u30D4\u30FC\u3057\u307E\u3057\u305F");
            break;
        case IDM_EDIT_SAVE: edit_save_as_dialog(); break;
        case IDM_SETTINGS:
            open_settings_dialog(hwnd);
            break;
        case IDM_HELP:
            g_app.help_overlay = !g_app.help_overlay;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_EXIT:      PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
        }
        return 0;

    case WM_KEYDOWN:
        if (wParam == VK_F1 || (wParam == VK_OEM_2 && (GetKeyState(VK_SHIFT) & 0x8000))) {
            g_app.help_overlay = !g_app.help_overlay;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.help_overlay) {
            if (wParam == VK_ESCAPE || wParam == VK_SPACE || wParam == VK_RETURN) {
                g_app.help_overlay = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.edit_tool != EDIT_TOOL_NONE) {
            if (wParam == VK_ESCAPE) {
                g_app.edit_tool = EDIT_TOOL_NONE;
                g_app.edit_dragging = 0;
                g_app.crop_drag_mode = 0;
                g_app.straighten_mode = 0;
                g_app.straighten_dragging = 0;
                ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wParam == VK_RETURN && g_app.edit_tool == EDIT_TOOL_CROP) {
                edit_commit_crop();
                return 0;
            }
        }
        if (g_app.gal_active) {
            RECT rc_g;
            GetClientRect(hwnd, &rc_g);
            switch (wParam) {
            case VK_ESCAPE:
                g_app.gal_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_TAB:
                gal_close_and_open_pos(g_app.gal_hover >= 0 ? g_app.gal_hover : g_app.gal_focus);
                return 0;
            case VK_RETURN:
                gal_close_and_open_pos(g_app.gal_focus);
                return 0;
            case VK_BACK:
                if (g_app.zip_arc && (GetKeyState(VK_SHIFT) & 0x8000)) {
                    exit_zip_to_parent_folder();
                    return 0;
                }
                return 0;
            case 'G':
                gal_cycle_group_mode(hwnd);
                return 0;
            case 'T':
                g_app.gal_tile_mode = !g_app.gal_tile_mode;
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_SPACE:
                if (g_app.gal_sel && g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
                    int di = g_app.gal_tiles[g_app.gal_focus].dir_idx;
                    if (di >= 0 && di < g_app.gal_sel_cnt)
                        g_app.gal_sel[di] = !g_app.gal_sel[di];
                    g_app.gal_anchor = g_app.gal_focus;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            case 'A':
                if ((GetKeyState(VK_CONTROL) & 0x8000) && g_app.gal_sel) {
                    int all_on = (gal_selected_count() == g_app.dir_count);
                    memset(g_app.gal_sel, all_on ? 0 : 1, (size_t)g_app.gal_sel_cnt);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            case 'V':
                gal_start_tournament_from_selection();
                return 0;
            case 'K':
            case VK_F10:
                gal_move_selected_to_select();
                return 0;
            case VK_LEFT:
                if (g_app.gal_focus > 0) g_app.gal_focus--;
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_RIGHT:
                if (g_app.gal_focus + 1 < g_app.dir_count) g_app.gal_focus++;
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_UP:
            case VK_DOWN:
                if (g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
                    int cur_cx = g_app.gal_tiles[g_app.gal_focus].x + g_app.gal_tiles[g_app.gal_focus].w / 2;
                    int cur_y  = g_app.gal_tiles[g_app.gal_focus].y;
                    int dir_v = (wParam == VK_DOWN) ? 1 : -1;
                    int best = -1, best_dy = 1 << 28, best_dx = 1 << 28, k;
                    for (k = 0; k < g_app.gal_tile_cnt && k < g_app.dir_count; k++) {
                        int dy = (g_app.gal_tiles[k].y - cur_y) * dir_v;
                        if (dy > 10) {
                            int dx = abs((g_app.gal_tiles[k].x + g_app.gal_tiles[k].w / 2) - cur_cx);
                            if (dy < best_dy - 10 || (abs(dy - best_dy) <= 10 && dx < best_dx)) {
                                best_dy = dy;
                                best_dx = dx;
                                best = k;
                            }
                        }
                    }
                    if (best >= 0) {
                        g_app.gal_focus = best;
                        gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                        gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            case VK_PRIOR:
            case VK_NEXT: {
                int view_h = (rc_g.bottom - rc_g.top) - 34 - 28;
                g_app.gal_scroll_y += (wParam == VK_NEXT) ? (view_h - 40) : -(view_h - 40);
                gal_clamp_scroll(rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            case VK_HOME:
                g_app.gal_focus = 0;
                g_app.gal_scroll_y = 0;
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_END:
                if (g_app.dir_count > 0) {
                    g_app.gal_focus = g_app.dir_count - 1;
                    gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                    gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            case VK_OEM_PLUS:
            case VK_ADD:
            case 'Z':
                g_app.gal_row_h += 24;
                if (g_app.gal_row_h > 360) g_app.gal_row_h = 360;
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_OEM_MINUS:
            case VK_SUBTRACT:
            case 'X':
                g_app.gal_row_h -= 24;
                if (g_app.gal_row_h < 80) g_app.gal_row_h = 80;
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }
        if (g_app.tour_active) {
            switch (wParam) {
            case VK_SHIFT:
                if (!g_app.tour_loupe_active) {
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    tour_loupe_begin(1, pt.x, pt.y);
                }
                return 0;
            case VK_RETURN:
                if (g_app.tour_solo_side >= 0) {
                    g_app.tour_solo_side = -1;
                } else {
                    g_app.tour_solo_side = (g_app.tour_hover_side == 1) ? 1 : 0;
                }
                tour_reset_view();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_TAB:
                g_app.tour_champ_mode = !g_app.tour_champ_mode;
                if (g_app.tour_champ_mode) {
                    int li = -1, ri = -1;
                    g_app.tour_champ_mode = 0;
                    tour_current_pair_indices(&li, &ri);
                    g_app.tour_champ_mode = 1;
                    g_app.tour_champ_left = li;
                    g_app.tour_champ_right = ri;
                    if (g_app.tour_pos + 2 <= g_app.tour_pool_cnt)
                        g_app.tour_pos += 2;
                    else
                        g_app.tour_pos = g_app.tour_pool_cnt;
                } else {
                    if (g_app.tour_pos >= 2)
                        g_app.tour_pos -= 2;
                    else
                        g_app.tour_pos = 0;
                }
                g_app.tour_hist_cnt = 0;
                tour_load_pair();
                show_toast(g_app.tour_champ_mode
                    ? L"\u52DD\u3061\u629C\u304D\u30E2\u30FC\u30C9 (\u9078\u3093\u3060\u65B9\u304C\u6B8B\u308B)"
                    : L"\u30E9\u30A6\u30F3\u30C9\u6226\u30E2\u30FC\u30C9 (2\u679A\u305A\u3064\u30C8\u30FC\u30CA\u30E1\u30F3\u30C8)");
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_ESCAPE:
            case 'V':
                if (wParam == VK_ESCAPE && g_app.tour_solo_side >= 0) {
                    g_app.tour_solo_side = -1;
                    tour_reset_view();
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                tour_stop();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_LEFT:
            case '1':
                tour_pick(0);
                return 0;
            case VK_RIGHT:
            case '2':
                tour_pick(1);
                return 0;
            case VK_SPACE:
            case VK_UP:
            case 'B':
                tour_pick(2);
                return 0;
            case VK_DOWN:
            case VK_DELETE:
                tour_pick(3);
                return 0;
            case 'U':
            case VK_BACK:
                tour_undo();
                return 0;
            case VK_F10:
            case 'K':
                if (wParam == 'K' && (GetKeyState(VK_SHIFT) & 0x8000)) {
                    tour_move_all_survivors();
                } else {
                    int target_side = (g_app.tour_solo_side >= 0) ? g_app.tour_solo_side
                                    : ((g_app.tour_hover_side == 1) ? 1 : 0);
                    tour_move_card_to_select(target_side);
                }
                return 0;
            case 'Q':
                tour_toggle_lock(0);
                return 0;
            case 'W':
                tour_toggle_lock(1);
                return 0;
            case 'H':
                toggle_focus_peaking();
                return 0;
            case 'J':
                toggle_raw_develop_mode();
                return 0;
            case 'C':
                if (GetKeyState(VK_CONTROL) & 0x8000) {
                    tour_copy_survivors();
                } else {
                    tour_reset_view();
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            case '0':
                if (g_app.tour_loupe_active) {
                    POINT pt;
                    g_app.tour_loupe_pct = 100;
                    save_settings();
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    tour_loupe_apply_at(pt.x, pt.y);
                    return 0;
                }
                tour_reset_view();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case 'Z':
            case VK_ADD:
            case VK_OEM_PLUS:
                if (g_app.tour_loupe_active) {
                    POINT pt;
                    g_app.tour_loupe_pct += 25;
                    if (g_app.tour_loupe_pct > 400) g_app.tour_loupe_pct = 400;
                    save_settings();
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    tour_loupe_apply_at(pt.x, pt.y);
                    return 0;
                }
                tour_zoom_at(g_app.tour_hover_side == 1 ? 1 : 0, -1, -1, 1.25);
                return 0;
            case 'X':
            case VK_SUBTRACT:
            case VK_OEM_MINUS:
                if (g_app.tour_loupe_active) {
                    POINT pt;
                    g_app.tour_loupe_pct -= 25;
                    if (g_app.tour_loupe_pct < 50) g_app.tour_loupe_pct = 50;
                    save_settings();
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    tour_loupe_apply_at(pt.x, pt.y);
                    return 0;
                }
                tour_zoom_at(g_app.tour_hover_side == 1 ? 1 : 0, -1, -1, 1.0 / 1.25);
                return 0;
            }
            return 0;
        }
        if (wParam == VK_SHIFT) {
            if (!g_app.short_fit_active && g_app.has_image && g_app.edit_tool == EDIT_TOOL_NONE) {
                RECT rc_s;
                POINT pt;
                int cw_s, ch_s;
                GetClientRect(hwnd, &rc_s);
                cw_s = rc_s.right - rc_s.left;
                ch_s = rc_s.bottom - rc_s.top;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                if (pt.x < 0 || pt.x > cw_s || pt.y < 0 || pt.y > ch_s) {
                    g_app.short_fit_mx = cw_s / 2;
                    g_app.short_fit_my = ch_s / 2;
                } else {
                    g_app.short_fit_mx = pt.x;
                    g_app.short_fit_my = pt.y;
                }
                g_app.short_fit_last_mx = pt.x;
                g_app.short_fit_last_my = pt.y;
                g_app.short_fit_kb_lock = 0;
                g_app.short_fit_active = 1;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if ((wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT) &&
            (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000) &&
            g_app.has_image && g_app.edit_tool == EDIT_TOOL_NONE) {
            RECT rc_s;
            POINT pt;
            int cw_s, ch_s;
            GetClientRect(hwnd, &rc_s);
            cw_s = rc_s.right - rc_s.left;
            ch_s = rc_s.bottom - rc_s.top;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            g_app.short_fit_last_mx = pt.x;
            g_app.short_fit_last_my = pt.y;
            g_app.short_fit_kb_lock = 1;
            if (!g_app.short_fit_active) {
                g_app.short_fit_mx = cw_s / 2;
                g_app.short_fit_my = ch_s / 2;
                g_app.short_fit_active = 1;
            }
            if (wParam == VK_UP || wParam == VK_DOWN) {
                int step = (ch_s / 6 > 40) ? (ch_s / 6) : 40;
                g_app.short_fit_my += (wParam == VK_DOWN) ? step : -step;
                if (g_app.short_fit_my < 0) g_app.short_fit_my = 0;
                if (g_app.short_fit_my > ch_s - 1) g_app.short_fit_my = ch_s - 1;
            } else {
                int step = (cw_s / 6 > 40) ? (cw_s / 6) : 40;
                g_app.short_fit_mx += (wParam == VK_RIGHT) ? step : -step;
                if (g_app.short_fit_mx < 0) g_app.short_fit_mx = 0;
                if (g_app.short_fit_mx > cw_s - 1) g_app.short_fit_mx = cw_s - 1;
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.short_fit_active) {
            g_app.short_fit_active = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        switch (wParam) {
        case VK_ESCAPE:
            if (g_app.zip_arc) {
                HMENU hm = CreatePopupMenu();
                RECT rc_e;
                POINT pt_e;
                GetClientRect(hwnd, &rc_e);
                pt_e.x = (rc_e.left + rc_e.right) / 2;
                pt_e.y = (rc_e.top + rc_e.bottom) / 2;
                ClientToScreen(hwnd, &pt_e);
                AppendMenuW(hm, MF_STRING, IDM_EXIT_ARC, L"\u4E0A\u306E\u968E\u5C64 (\u30D5\u30A9\u30EB\u30C0\u4E00\u89A7) \u3078\u623B\u308B");
                AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
                AppendMenuW(hm, MF_STRING, IDM_EXIT, L"PICathunder \u3092\u7D42\u4E86\u3059\u308B (Q)");
                TrackPopupMenu(hm, TPM_CENTERALIGN | TPM_VCENTERALIGN | TPM_RIGHTBUTTON, pt_e.x, pt_e.y, 0, hwnd, NULL);
                DestroyMenu(hm);
                return 0;
            }
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        case 'Q':
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        case VK_TAB:
            gal_open();
            return 0;
        case VK_RIGHT:
        case VK_NEXT: {
            int ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) ? 1 : 0;
            int dir = (wParam == VK_RIGHT && g_app.manga_rtl) ? -1 : 1;
            if (!ctrl && !shift && wParam == VK_RIGHT && pan_by_keyboard(hwnd, -1, 0))
                return 0;
            if (ctrl) {
                if (!open_adjacent_archive(dir, 0, 0))
                    show_toast(dir > 0 ? L"\u6B21\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093"
                                       : L"\u524D\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093");
                return 0;
            }
            navigate_dir_ex(dir, shift);
            return 0;
        }
        case VK_LEFT:
        case VK_PRIOR: {
            int ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) ? 1 : 0;
            int dir = (wParam == VK_LEFT && g_app.manga_rtl) ? 1 : -1;
            if (!ctrl && !shift && wParam == VK_LEFT && pan_by_keyboard(hwnd, 1, 0))
                return 0;
            if (ctrl) {
                if (!open_adjacent_archive(dir, 0, 0))
                    show_toast(dir > 0 ? L"\u6B21\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093"
                                       : L"\u524D\u306E\u66F8\u5EAB\u304C\u3042\u308A\u307E\u305B\u3093");
                return 0;
            }
            navigate_dir_ex(dir, shift);
            return 0;
        }
        case VK_BACK:
            if (g_app.zip_arc) {
                if (GetKeyState(VK_SHIFT) & 0x8000) {
                    exit_zip_to_parent_folder();
                    return 0;
                }
                if (g_app.dir_index <= 0) {
                    HMENU hm = CreatePopupMenu();
                    RECT rc_b;
                    POINT pt_b;
                    GetClientRect(hwnd, &rc_b);
                    pt_b.x = (rc_b.left + rc_b.right) / 2;
                    pt_b.y = (rc_b.top + rc_b.bottom) / 2;
                    ClientToScreen(hwnd, &pt_b);
                    AppendMenuW(hm, MF_STRING, IDM_EXIT_ARC, L"\u4E0A\u306E\u968E\u5C64 (\u30D5\u30A9\u30EB\u30C0\u4E00\u89A7) \u3078\u623B\u308B");
                    AppendMenuW(hm, MF_STRING, IDM_PREV_ARC, L"\u524D\u306E\u66F8\u5EAB\u3078\u79FB\u52D5\u3059\u308B");
                    TrackPopupMenu(hm, TPM_CENTERALIGN | TPM_VCENTERALIGN | TPM_RIGHTBUTTON, pt_b.x, pt_b.y, 0, hwnd, NULL);
                    DestroyMenu(hm);
                    return 0;
                }
            }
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
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_undo();
                return 0;
            }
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
            if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                if (GetKeyState(VK_SHIFT) & 0x8000) {
                    if (g_app.has_image && img_edit_copy_to_clipboard(hwnd, &g_app.loaded))
                        show_toast(L"\u753B\u50CF\u3092\u30AF\u30EA\u30C3\u30D7\u30DC\u30FC\u30C9\u3078\u30B3\u30D4\u30FC\u3057\u307E\u3057\u305F");
                } else {
                    copy_current_path_to_clipboard();
                }
                return 0;
            }
            toggle_fit_100();
            return 0;
        case 'W':
            g_app.spread_mode = !g_app.spread_mode;
            save_settings();
            if (g_app.has_image) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.spread_mode ? L"\u898B\u958B\u304D\u8868\u793A ON" : L"\u5358\u30DA\u30FC\u30B8\u8868\u793A");
            return 0;
        case 'M':
            g_app.manga_rtl = !g_app.manga_rtl;
            save_settings();
            if (g_app.has_image && g_app.spread_mode) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.manga_rtl ? L"\u53F3\u7DB4\u3058 (\u65E5\u672C\u6F2B\u753B\u9806)" : L"\u5DE6\u7DB4\u3058");
            return 0;
        case 'A':
            g_app.page_flip_fx = !g_app.page_flip_fx;
            save_settings();
            show_toast(g_app.page_flip_fx ? L"\u30DA\u30FC\u30B8\u3081\u304F\u308A ON" : L"\u30DA\u30FC\u30B8\u3081\u304F\u308A OFF");
            return 0;
        case 'V':
            tour_start();
            return 0;
        case 'K':
            move_current_to_select_folder();
            return 0;
        case 'U':
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                if (g_app.has_image) {
                    edit_push_undo();
                    img_edit_auto_levels(&g_app.loaded);
                    edit_finish(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (Ctrl+Z\u3067\u623B\u3059)", 0);
                }
                return 0;
            }
            toggle_subfolders();
            update_title();
            return 0;
        case 'Y':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_crop_to_view();
                return 0;
            }
            return 0;
        case 'S':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_save_as_dialog();
                return 0;
            }
            set_sort((g_app.sort_mode + 1) % 4, 0);
            return 0;
        case 'D':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_set_tool(g_app.edit_tool >= EDIT_TOOL_LINE ? EDIT_TOOL_NONE : EDIT_TOOL_LINE);
                return 0;
            }
            g_app.sort_desc = !g_app.sort_desc;
            save_settings();
            resort_dir_list();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case 'E':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                reveal_in_explorer();
                return 0;
            }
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
        case 'H':
            toggle_focus_peaking();
            return 0;
        case 'J':
            toggle_raw_develop_mode();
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
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_start_straighten();
                return 0;
            }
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
            if (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE) {
                pic_thunder_finish_now(&g_app.thunder);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (!g_app.zip_arc && g_app.has_image && is_zip_ext_w(g_app.cur_path)) {
                wchar_t zpath[MAX_PATH * 2];
                wcsncpy(zpath, g_app.cur_path, MAX_PATH * 2 - 1);
                zpath[MAX_PATH * 2 - 1] = L'\0';
                if (load_image_file(zpath, 1) && g_app.zip_arc) {
                    wchar_t msg[128];
                    _snwprintf(msg, 127, L"\u66F8\u5EAB\u3092\u958B\u304D\u307E\u3057\u305F (%d\u30DA\u30FC\u30B8)  [BackSpace: \u623B\u308B]",
                        g_app.dir_count);
                    msg[127] = L'\0';
                    show_toast(msg);
                } else {
                    show_toast(L"\u66F8\u5EAB\u3092\u958B\u3051\u307E\u305B\u3093\u3067\u3057\u305F");
                }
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
            if (pan_by_keyboard(hwnd, 0, 1))
                return 0;
            if (g_app.speed_level < 5) { g_app.speed_level++; save_settings(); wake_hud(); }
            return 0;
        case VK_DOWN:
            if (pan_by_keyboard(hwnd, 0, -1))
                return 0;
            if (g_app.speed_level > 1) { g_app.speed_level--; save_settings(); wake_hud(); }
            return 0;
        case 'L':
        case VK_OEM_4: /* [ */
        case VK_OEM_COMMA: /* , */
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                open_settings_dialog(hwnd);
                return 0;
            }
            rotate_current_image(0);
            return 0;
        case 'R':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_resize_prompt();
                return 0;
            }
            rotate_current_image(1);
            return 0;
        case VK_OEM_6: /* ] */
        case VK_OEM_PERIOD: /* . */
            rotate_current_image(1);
            return 0;
        case 'O':
            open_file_dialog(hwnd);
            return 0;
        }
        break;

    case WM_KEYUP:
        if (wParam == VK_SHIFT) {
            if (g_app.tour_active && g_app.tour_loupe_active && g_app.tour_loupe_src == 1) {
                tour_loupe_end(1);
                return 0;
            }
            if (g_app.short_fit_active) {
                g_app.short_fit_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        break;

    case WM_KILLFOCUS:
        if (g_app.short_fit_active) {
            g_app.short_fit_active = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (g_app.tour_active && g_app.tour_loupe_active) {
            tour_loupe_end(0);
        }
        break;

    case WM_SYSKEYDOWN:
        if (wParam == VK_F10) {
            if (g_app.gal_active) {
                gal_move_selected_to_select();
            } else if (g_app.tour_active) {
                int target_side = (g_app.tour_solo_side >= 0) ? g_app.tour_solo_side
                                : ((g_app.tour_hover_side == 1) ? 1 : 0);
                tour_move_card_to_select(target_side);
            } else {
                move_current_to_select_folder();
            }
            return 0;
        }
        if (wParam == '1') { launch_external_app(0); return 0; }
        if (wParam == '2') { launch_external_app(1); return 0; }
        if (wParam == '3') { launch_external_app(2); return 0; }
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

    /* Capture desktop BEFORE creating our overlay window for translucent backdrop */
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
    if (argv && argc == 2 && argv[1][0]) {
        open_path_or_list(argv[1]);
    } else if (argv && argc >= 3) {
        if (argv[1][0] == L'@')
            open_path_or_list(argv[1]);
        else
            load_custom_path_list((const wchar_t *const *)(argv + 1), argc - 1);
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
    tour_stop();
    free_dir_list();
    close_active_zip();
    img_loader_free(&g_app.flip_prev);
    img_loader_free(&g_app.undo_img);
    free(g_app.fx_bgr);
    pic_thunder_free(&g_app.thunder);
    img_loader_free(&g_app.loaded);
    img_loader_free(&g_app.undo_img);
    g_app.has_undo = 0;
    g_app.straighten_mode = 0;
    g_app.straighten_dragging = 0;
    g_app.edit_tool = EDIT_TOOL_NONE;
    g_app.edit_dragging = 0;
    g_app.crop_drag_mode = 0;
    img_cache_shutdown();
    img_loader_shutdown();
    return (int)msg.wParam;
}
