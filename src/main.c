#include "img_loader.h"
#include "img_cache.h"
#include "pic_thunder.h"
#include "fx_info.h"
#include "xmp_rating.h"
#include "zip_reader.h"
#include "folder_tree.h"
#include "filer_mode.h"
#include "lang.h"
#include "migemo_search.h"
#include "color_mgmt.h"
#include "d2d_renderer.h"
#include "img_edit.h"
#include "settings_dlg.h"
#include "shell_menu.h"
#include "gamepad.h"
#include <math.h>
#include <commdlg.h>
#include <objbase.h>
#include <ole2.h>
#include <shlobj.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <stdio.h>
#include <math.h>

#define TIMER_ID_ANIM 1
#define MAX_IMAGE_DIM 2048
#define GAL_ROW_H_MIN 40
#define GAL_ROW_H_MAX 560
#define WM_APP_DIR_SCAN_READY (WM_APP + 11)
#define WM_APP_RATING_READY   (WM_APP + 12)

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
    IDM_COVER_SINGLE = 2126,
    IDM_SPREAD_SHIFT = 2127,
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
    IDM_GALLERY     = 2077,
    IDM_FOLDER_TREE = 2078,
    IDM_MULTI_CMP   = 2079,
    IDM_SLIDESHOW   = 2080,
    IDM_WATCH_DIR   = 2081,
    IDM_CROP_AR_1_1   = 2090,
    IDM_CROP_AR_3_2   = 2091,
    IDM_CROP_AR_4_3   = 2092,
    IDM_CROP_AR_16_9  = 2093,
    IDM_CROP_AR_2_3   = 2094,
    IDM_RATE_0        = 2160,
    IDM_RATE_1        = 2161,
    IDM_RATE_2        = 2162,
    IDM_RATE_3        = 2163,
    IDM_RATE_4        = 2164,
    IDM_RATE_5        = 2165,
    IDM_CROP_AR_9_16  = 2095,
    IDM_CROP_SZ_640x400  = 2096,
    IDM_CROP_SZ_640x480  = 2097,
    IDM_CROP_SZ_800x600  = 2098,
    IDM_CROP_SZ_1280x720 = 2099,
    IDM_CROP_SZ_1920x1080 = 2100,
    IDM_BATCH_AUTOLEVEL  = 2101,
    IDM_FIND_SIMILAR     = 2102,
    IDM_EDIT_MODE        = 2103,
    IDM_FIT_WIN_IMG      = 2104,
    IDM_FILER_MODE       = 2105,
    IDM_VIEW_MODE        = 2106,
    IDM_BOOK_MODE        = 2107,
    IDM_SELECT_MODE      = 2108,
    IDM_FILER_COPY       = 2110,
    IDM_FILER_MOVE       = 2111,
    IDM_FILER_DEL        = 2112,
    IDM_FILER_REN        = 2113,
    IDM_FILER_MKDIR      = 2114,
    IDM_FILER_LOGDISK    = 2115,
    IDM_FILER_ATTRIB     = 2116,
    IDM_FILER_FILTER     = 2117,
    IDM_FILER_SORT       = 2118,
    IDM_FILER_REFRESH    = 2119,
    IDM_FILER_PAIR       = 2120,
    IDM_FILER_SWAP       = 2121,
    IDM_SEEKBAR_VIEW     = 2122,
    IDM_TOPMOST          = 2123,
    IDM_FITWIN_TOPMOST   = 2124,
    IDM_GAL_OPEN_FITWIN  = 2125,
    IDM_NEXT_MONITOR     = 2128,
    IDM_STRIP_DOCK       = 2129,
    IDM_AUTO_TRIM        = 2131,
    IDM_SHELL_CTXMENU    = 2132,
    IDM_BASKET_TOGGLE    = 2133,
    IDM_BASKET_ADD       = 2134,
    IDM_BASKET_OPEN      = 2135,
    IDM_BASKET_SAVE      = 2136,
    IDM_SEARCH_EXIF      = 2200,
    IDM_SEARCH_COLOR     = 2201,
    IDM_BATCH_THUMBS     = 2202,
    IDM_FOLDER_DFS_NEXT  = 2203,
    IDM_FOLDER_DFS_PREV  = 2204,
    IDM_HIST_MODE        = 2205,
    IDM_BASKET_LOAD      = 2137,
    IDM_BASKET_CLEAR     = 2138,
    IDM_SAVE_LIST        = 2139,
    IDM_SAVE_SEL_LIST    = 2140,
    IDM_HELP_HTML        = 2141
};

#define MODE_BAR_H 28

enum {
    APP_MODE_VIEW    = 0, /* 表示 (Ctrl+1) */
    APP_MODE_GALLERY = 1, /* サムネ (Ctrl+2) */
    APP_MODE_BOOK    = 2, /* 読書 (Ctrl+3) */
    APP_MODE_EDIT    = 3, /* 編集 (Ctrl+4) */
    APP_MODE_SELECT  = 4, /* 選別 (Ctrl+5) */
    APP_MODE_FILER   = 5  /* ファイラ (Ctrl+6) */
};

enum {
    EDIT_TOOL_NONE = 0,
    EDIT_TOOL_CROP,
    EDIT_TOOL_STRAIGHTEN,
    EDIT_TOOL_LINE,
    EDIT_TOOL_ARROW,
    EDIT_TOOL_PEN,
    EDIT_TOOL_ERASER,
    EDIT_TOOL_FILL_RECT,
    EDIT_TOOL_MOSAIC,
    EDIT_TOOL_BUCKET,
    EDIT_TOOL_TEXT
};

enum {
    EBAR_CROP = 0,
    EBAR_TILT,
    EBAR_LINE,
    EBAR_ARROW,
    EBAR_PEN,
    EBAR_ERASER,
    EBAR_RECT,
    EBAR_MOSAIC,
    EBAR_BUCKET,
    EBAR_TEXT,
    EBAR_COLOR,
    EBAR_SIZE,
    EBAR_UNDO,
    EBAR_REDO,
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
    uint8_t   rating_val; /* 0=not loaded, 1..6 = XMP rating (0..5) + 1 */
    int       sim_group;  /* 0=normal, >=1=cluster id from Find Similar Images */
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

#include "version_info.h"

#ifndef PICATHUNDER_VERSION
#define PICATHUNDER_VERSION "v0.1.6"
#endif
#ifndef PICATHUNDER_BUILD_DATE
#define PICATHUNDER_BUILD_DATE "unknown"
#endif
#define PIC_W2(x) L##x
#define PIC_W(x)  PIC_W2(x)

#define BACKDROP_COLORKEY RGB(1, 0, 1)

enum {
    BACKDROP_OPAQUE       = 0, /* Solid dark opaque */
    BACKDROP_CAPTURE      = 1, /* Pseudo-translucent desktop capture */
    BACKDROP_ALPHA        = 2, /* Real translucent fullscreen (Picasa-style) */
    BACKDROP_CHECKER      = 3, /* Tiled checkerboard pattern (pastel blue) */
    BACKDROP_CHECKER_PINK = 4  /* Tiled checkerboard pattern (pastel pink) */
};

typedef struct AppState {
    HWND        hwnd;
    HWND        hwnd_dim;         /* Behind-window dim layer for real translucent fullscreen */
    int         alpha_layer_active;
    LoadedImage loaded;
    AnimImage   anim;
    int         anim_frame;
    double      anim_next_ms;
    int         anim_paused;
    PicThunder  thunder;
    int         has_image;
    int         thunder_active;   /* 1 if currently animating / using thunder buffer */
    double      thunder_last_ms;  /* Last tick timestamp for real-time thunder pacing */
    wchar_t     cur_path[MAX_PATH * 2];

    /* Persistent settings (picthunder.ini) */
    int         lang_mode;        /* LANG_MODE_AUTO/JA/EN */
    int         start_monitor;    /* 0=cursor monitor, -1=primary, 1..N=fixed monitor index */
    int         cli_monitor_set;  /* 1=temporary monitor override via --monitor */
    int         cli_monitor;
    int         sort_mode;        /* SORT_* (normal folder / thumbnail) */
    int         sort_desc;        /* 0=asc, 1=desc (normal folder / thumbnail) */
    int         arc_sort_mode;    /* SORT_* (inside archive, default SORT_NAME) */
    int         arc_sort_desc;    /* 0=asc, 1=desc (inside archive, default 0) */
    int         thunder_enabled;  /* 0=instant, 1=PIC lightning */
    int         num_colors;       /* 16, 32, 64 */
    int         speed_level;      /* 1..5 */
    int         backdrop_mode;    /* 0=opaque black, 1=capture dim, 2=real translucent (Picasa-style), 3=checker blue, 4=checker pink */
    int         backdrop_alpha;   /* 26..245 (default 192 = ~75% dim) */
    int         windowed_mode;    /* 0=borderless overlay, 1=normal window */
    int         fit_window_to_image; /* 1=Susie/ViX-style auto-size window to image (capped below screen) */
    int         fitwin_topmost;   /* 1=always-on-top when opened with -fitwin (default 1) */
    int         always_on_top;    /* 1=current window pinned HWND_TOPMOST */
    int         cli_fitwin;       /* 1=temporary window override via CLI (--fitwin / --tile-right) */
    int         startup_defer_dir;/* 1=defer full folder scan to background thread on initial open */
    int         saved_windowed_mode;
    int         saved_fit_window;
    int         filmstrip_enabled;/* 1=show filmstrip above bottom bar */
    int         filmstrip_size;   /* 0=Small (42px), 1=Medium (64px), 2=Large (96px) */
    int         filmstrip_dock_zoom; /* 1=macOS Dock-style upward hover magnification */
    int         seekbar_in_view;  /* 1=show page seek bar even in View mode */
    int         mode_bar_always;  /* 1=always show mode bar in View/Book too */
    int         top_bar_always;   /* 1=always show top filename bar in View/Book */
    int         tree_vis_by_mode[6]; /* remembered folder tree visibility per APP_MODE_* */
    int         info_overlay;     /* 1=show top-left info card (I) */
    int         pseudo4_enabled;  /* 1=pseudo 4-color curve filter (G) */
    int         spread_mode;          /* 1=2-page manga spread (W) */
    int         auto_spread_archive;  /* 1=auto-enable 2-page spread when opening an archive */
    int         cover_single_page;    /* 1=keep page 0 (cover) as single page in spread mode */
    int         auto_trim_margins;    /* 1=non-destructive display-only white margin trim */
    int         spread_auto_saved;    /* -1=none, 0/1=pre-archive spread_mode to restore on exit */
    int         manga_rtl;        /* 1=right-to-left manga reading order (M) */
    int         page_flip_fx;     /* 1=page flip transition (A) */
    int         page_flip_spread_only; /* 1=only animate page flip in 2-page spread mode (default 1) */
    int         page_flip_dur_ms; /* Page flip animation duration in ms (default 520) */
    int         page_flip_style;  /* 0=book, 1=fade, 2=slide, 3=blinds, 4=zoom, 5=random */
    int         flip_cur_style;   /* resolved style for current flip animation */
    int         color_mgmt;       /* 1=ICC color management via mscms.dll */
    int         use_d2d;          /* 1=Direct2D GPU rendering (default 0=GDI) */
    int         use_builtin_pdf;  /* 1=open PDF with built-in viewer (default 1=ON) */
    uint64_t    img_ver;          /* incremented whenever loaded/fx_bgr changes */
    int         single_instance;  /* 1=prevent multiple instances (reuse existing window) */
    int         disk_thumb_cache; /* 1=persistent disk thumbnail cache in thumbcache.db */
    int         ram_cache_mb;     /* Full-image RAM cache budget in MB (32..2048, default 192) */
    int         disk_cache_mb;    /* SQLite thumbnail DB budget in MB (32..4096, default 256) */
    int         thumb_max_dim;    /* Thumbnail max dimension in px (128..768, default 384) */
    int         worker_threads;   /* Background decode threads (0=auto, 1..16=fixed) */
    wchar_t     curve_file[MAX_PATH];
    wchar_t     select_folder[MAX_PATH]; /* Destination folder for Keep/Move (default "_selected") */
    wchar_t     susie_dir[MAX_PATH];     /* Optional extra Susie plugin folder */
    wchar_t     extra_dir[MAX_PATH];     /* Optional extra files folder (7z/UnRAR/LibRaw/Migemo/curve) */
    int         decoder_order;           /* DECODER_ORDER_* */
    wchar_t     susie_priority[512];     /* Comma-separated preferred *.sph list */
    wchar_t     susie_exclude[512];      /* Comma-separated excluded *.sph list */
    wchar_t     susie_ext_rules[2048];   /* Pipe-separated "plugin.sph=*.ext;..." rules */
    wchar_t     susie_preview_only[512]; /* Comma-separated preview-only *.sph list */
    wchar_t     ext_app[3][MAX_PATH];
    wchar_t     ext_app_name[3][64];
    wchar_t     on_exit_cmd[MAX_PATH * 4];     /* INI OnExitCommand (uses %s or %1 for last file path) */
    int         on_exit_condition;             /* 0=always, 1=target running, 2=target NOT running */
    wchar_t     cli_on_exit_cmd[MAX_PATH * 4]; /* CLI --on-exit override */
    int         cli_no_on_exit;                /* CLI --no-on-exit: disable exit callback entirely */

    /* ZIP archive browsing state */
    ZipArchive *zip_arc;
    wchar_t     zip_path[MAX_PATH * 2];
    int         spread_showing_two;

    /* Session-only recursive subfolder scan (U) & focus peaking (H) & help (F1) */
    int         include_subfolders;
    wchar_t     scan_root[MAX_PATH * 2];
    int         focus_peaking;    /* 1=highlight sharp in-focus edges in red (H) */
    int         help_overlay;
    int         modal_dialog_open;
    int         popup_menu_open;
    int         ctx_sx, ctx_sy;
    int         ctx_cx, ctx_cy;
    int         win_inactive;
    double      last_nav_ms;
    int         last_nav_dir;     /* +1=forward, -1=backward for directional prefetch */
    int         rapid_nav_active;
    int         meta_pending;
    DWORD       nav_done_tick;
    int         nav_done_valid;
    DWORD       nav_keyup_tick;
    int         nav_keyup_valid;
    WPARAM      nav_hold_vk;        /* Currently held nav key driven by self-timer */
    double      nav_hold_next_ms;   /* Next repeat time in ms */
    WPARAM      nav_hold_last_vk;   /* Last released nav key */
    double      nav_hold_release_ms;/* Time when nav_hold_vk was released */
    int         nav_from_timer;     /* 1 while dispatching synthetic timer repeat */
    int         thumb_prefetch_pending;
    int         loaded_is_preview; /* 1=showing instant thumbnail preview, awaiting async full-res swap */
    wchar_t     pending_full_path[MAX_PATH * 2];
    wchar_t     loading_msg[96];   /* non-empty while synchronously loading archive / large image */
    int         arc_prompt_active;
    int         arc_prompt_dir;
    int         arc_prompt_open_end;
    ULONGLONG   arc_prompt_tick;
    wchar_t     arc_prompt_path[MAX_PATH * 2];
    RECT        arc_prompt_yes_rc;
    RECT        arc_prompt_no_rc;     /* 1=show centered one-key help card (F1 / ?) */

    /* Quick image editing, interactive crop, tilt, line/pen/fill/text tools */
#define EDIT_UNDO_MAX 16
    LoadedImage undo_stack[EDIT_UNDO_MAX];
    int         undo_cnt;
    LoadedImage redo_stack[EDIT_UNDO_MAX];
    int         redo_cnt;
    int         straighten_mode;
    int         straighten_dragging;
    POINT       straighten_p0;
    POINT       straighten_p1;
    int         edit_tool;
    int         edit_dragging;
    POINT       edit_p0;
    POINT       edit_p1;
    POINT       edit_last_img;
    int         pen_active;
    UINT32      pen_pointer_id;
    int         pen_is_eraser;
    double      pen_last_r;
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
    int         crop_show_corners;
    int         crop_lock_aspect;
    double      crop_aspect_ratio;
    int         crop_lock_center;
    double      crop_angle_deg;
    double      crop_orig_angle;
    double      crop_rot_ang0;
    RECT        crop_sub_rects[7];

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
    RECT         tour_sort_rect;     /* top-right Sort dropdown pill */
    int          tour_hover_side; /* -1=none, 0=left, 1=right */
    int          tour_hover_btn;  /* -1=none, 0=L-lock, 1=R-lock, 2=L-move, 3=R-move, 4=sort */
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
    double       gal_last_scroll_ms;
    int          gal_scrolling;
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
    RECT         gal_rate_btn_rect;
    RECT         gal_sz_bar_rect;
    RECT         gal_sz_track_rect;
    int          gal_min_rating;  /* 0=All, 1..5=★N+ filter */
    volatile LONG gal_rate_scan_gen;
    int          gal_rate_scanning;
    GalTile     *gal_tiles;
    int          gal_tile_cnt;
    int          gal_tile_cap;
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
    LoadedImage scaled_disp;      /* Area-averaged anti-moire downscaled cache for current view */
    uint64_t    scaled_disp_ver;
    int         scaled_disp_w;
    int         scaled_disp_h;
    ExifSummary cur_exif;
    int         cur_rating; /* XMP xmp:Rating 0..5 */
    uint64_t    cur_file_size;
    FILETIME    cur_file_mtime;

    /* View transform */
    int         fit_mode;         /* 1=fit to screen, 0=custom zoom */
    double      zoom;             /* 1.0 = 100% */
    double      pan_x;            /* offset from center in screen px */
    double      pan_y;
    int         short_fit_active; /* 1=Shift-hold fit-to-short-side preview */
    int         short_fit_pending;/* 1=Shift pressed, waiting hold threshold before activating short_fit */
    double      short_fit_down_ms;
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
    int         lbtn_wheel_used;  /* 1=left-button + wheel page flip used; suppress click/drag action on LBUTTONUP */
    int         rbtn_wheel_used;  /* 1=right-button + wheel zoom used; suppress context menu on RBUTTONUP */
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
    int         strip_mouse_in;   /* 1=mouse currently hovering over filmstrip */
    int         strip_mouse_x;    /* mouse X coordinate over filmstrip for Dock zoom */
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
    HBRUSH      hbr_checker;
    HBRUSH      hbr_checker_pink;
    RECT        mon_rect;
    RECT        mon_work_rect;

    /* GDI double buffer */
    HBITMAP     hbm_backbuf;
    int         backbuf_w;
    int         backbuf_h;
    HFONT       hfont_ui;
    HFONT       hfont_small;

    /* Explorer-like folder tree sidebar */
    RECT        gal_tree_btn_rect;
    FolderTree  ftree;
    int         ftree_inited;
    int         tree_visible;
    int         tree_width;
    int         tree_scroll_y;
    int         tree_hover_row;
    int         tree_selected_row;
    int         tree_resizing;
    int         tree_sb_dragging;
    int         tree_sb_drag_y0;
    int         tree_sb_scroll0;
    RECT        tree_sb_track;
    RECT        tree_sb_thumb;
    RECT        tree_btn_sync;
    RECT        tree_btn_close;

    /* Directory file list */
    DirEntry   *dir_entries;
    int         dir_count;
    int         dir_index;
    /* Histogram cache for info overlay (I) */
    uint32_t    hist_r[256];
    uint32_t    hist_g[256];
    uint32_t    hist_b[256];
    uint32_t    hist_l[256];
    const uint8_t *hist_src_ptr;
    int         hist_src_w;
    int         hist_src_h;
    int         hist_valid;
    int         hist_mode;         /* 0=RGB+Luma blended overlay, 1=RGB 3-row parade */
    wchar_t     last_exif_query[256];
    COLORREF    last_color_query;

    /* 2-4 image multi-compare mode (F8) */
    int         multi_count;      /* 0=OFF, 2, 3, 4 */
    int         multi_idx[4];
    int         multi_lock[4];
    LoadedImage multi_img[4];
    RECT        multi_rects[4];
    RECT        multi_lock_rects[4];
    int         multi_focus;      /* 0..multi_count-1 */
    int         multi_hover;
    int         multi_zoom_100;   /* 0=fit, 1=synchronized zoom */
    double      multi_zoom;       /* 1.0 = 100% when multi_zoom_100 */
    double      multi_pan_x;
    double      multi_pan_y;
    int         multi_dragging;
    POINT       multi_drag_start;
    double      multi_pan_x0;
    double      multi_pan_y0;
    int         multi_short_fit_active;  /* 1=Shift-hold fit-to-short-side preview in multi-compare */
    int         multi_short_fit_pending;
    double      multi_short_fit_down_ms;
    double      multi_short_fit_tx;      /* 0.0..1.0 normalized pan X across all panels */
    double      multi_short_fit_ty;      /* 0.0..1.0 normalized pan Y across all panels */
    int         multi_short_fit_kb_lock;
    int         multi_short_fit_last_mx;
    int         multi_short_fit_last_my;

    /* Image Basket / Favorite Tray (ACDSee / Picasa style) */
    wchar_t   **basket_paths;
    int         basket_count;
    int         basket_cap;
    int         basket_visible;    /* 1=show bottom basket tray bar */
    int         basket_scroll;     /* horizontal scroll index */
    int         basket_hover;      /* hovered item index (-1=none) */
    int         basket_hover_btn;  /* 0=none, 1=Open, 2=Save, 3=Load, 4=Clear, 5=Hide */
    RECT        basket_bar_rect;
    RECT        basket_btn_rects[6];
    RECT        basket_item_rects[64];
    int         basket_item_idx[64];
    int         basket_vis_count;

    /* Modal progress overlay (Find Similar Images / Batch operations) */
    int         busy_prog_active;
    int         busy_prog_cancel;
    int         busy_prog_done;
    int         busy_prog_total;
    double      busy_prog_last_ms;
    RECT        busy_prog_cancel_rc;
    wchar_t     busy_prog_title[160];
    wchar_t     busy_prog_sub[260];

    /* Slideshow (F6) & live folder watcher (tether / new image auto-view) */
    int         slide_active;
    int         slide_interval_ms; /* Default 3000ms */
    double      slide_last_ms;
    int         watch_enabled;    /* 1=auto-detect new images added to current folder */
    HANDLE      watch_handle;
    wchar_t     watch_dir[MAX_PATH * 2];
    double      watch_pending_ms;

    /* Before/After Edit Comparison Mode (tournament-style side-by-side UI) */
    int         edit_cmp_active;
    LoadedImage edit_orig_img;
    int         edit_cmp_loupe;     /* 1=synced loupe active on both Before & After */
    int         edit_cmp_loupe_src; /* 1=Shift, 2=RButton */
    int         edit_cmp_loupe_x;
    int         edit_cmp_loupe_y;
    RECT        edit_cmp_cards[2];  /* 0=Before, 1=After */
    RECT        edit_cmp_btns[18];
    int         edit_cmp_hover_btn;

    /* Multi-touch gesture state (WM_GESTURE) */
    int         gest_zoom_active;
    ULONGLONG   gest_zoom_last;
    int         gest_pan_active;
    int         gest_pan_x0;
    int         gest_pan_y0;
    int         gest_pan_lx;
    int         gest_pan_ly;
    int         drag_is_touch;

    /* ACDSee-style 6-Tab Mode Bar & MIEL/FD Filer Mode */
    int         book_mode;
    int         filer_active;
    int         return_to_filer;
    int         filer_inited;
    FilerState  filer;
    RECT        mode_tab_rects[6];
    int         mode_tab_hover;
    RECT        mode_tree_btn_rect;
    int         mode_tree_btn_hover;
    int         filer_drag_pending;
    int         filer_dragging_to_tree;
    POINT       filer_drag_pt0;
    POINT       filer_drag_cur;
    int         filer_drag_tree_row;
    int         mode_bar_visible_view;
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
    g_app.lang_mode       = LANG_MODE_AUTO;
    g_app.sort_mode       = SORT_NAME;
    g_app.sort_desc       = 0;
    g_app.arc_sort_mode   = SORT_NAME;
    g_app.arc_sort_desc   = 0;
    g_app.thunder_enabled = 0; /* Fast instant mode by default; toggle with L or HUD button */
    g_app.num_colors      = 32;
    g_app.speed_level     = 3;
    g_app.backdrop_mode   = BACKDROP_ALPHA;
    g_app.backdrop_alpha  = 192;
    g_app.windowed_mode   = 0;
    g_app.fit_window_to_image = 0;
    g_app.fitwin_topmost  = 1;
    g_app.always_on_top   = 0;
    g_app.filmstrip_enabled = 1;
    g_app.filmstrip_size    = 0;
    g_app.filmstrip_dock_zoom = 1;
    g_app.seekbar_in_view   = 0;
    g_app.mode_bar_always   = 0;
    g_app.top_bar_always    = 0;
    for (int mi = 0; mi < 6; mi++) g_app.tree_vis_by_mode[mi] = 0;
    g_app.tree_vis_by_mode[APP_MODE_FILER] = 1;
    g_app.info_overlay    = 0;
    g_app.pseudo4_enabled = 0;
    g_app.spread_mode     = 0;
    g_app.auto_spread_archive = 0;
    g_app.cover_single_page   = 1;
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
    g_app.tree_width      = 240;
    g_app.tree_hover_row  = -1;
    g_app.tree_selected_row = -1;
    g_app.crop_show_corners = 1;
    g_app.edit_cmp_hover_btn = -1;
    g_app.mode_tab_hover  = -1;
    g_app.multi_zoom      = 1.0;
    g_app.multi_hover     = -1;
    g_app.basket_hover    = -1;
    g_app.slide_interval_ms = 3000;
    g_app.watch_enabled   = 1;
    g_app.watch_handle    = INVALID_HANDLE_VALUE;
    g_app.color_mgmt      = 1;
    g_app.use_d2d         = 0;
    g_app.use_builtin_pdf = 1;
    g_app.single_instance = 0;
    color_mgmt_set_enabled(1);
    g_app.disk_thumb_cache = 1;
    g_app.ram_cache_mb = 192;
    g_app.disk_cache_mb = 256;
    g_app.thumb_max_dim = 384;
    g_app.worker_threads = 0;
    img_cache_set_disk_cache(1);
    img_cache_set_limits(g_app.ram_cache_mb, g_app.disk_cache_mb);
    img_cache_set_thumb_dim(g_app.thumb_max_dim);
    img_cache_set_worker_threads(g_app.worker_threads);
    g_app.curve_file[0]   = L'\0';
    wcscpy(g_app.select_folder, L"_selected");
    memset(g_app.ext_app, 0, sizeof(g_app.ext_app));
    memset(g_app.ext_app_name, 0, sizeof(g_app.ext_app_name));

    if (!get_ini_path(ini, MAX_PATH * 2)) {
        lang_set_mode(g_app.lang_mode);
        return;
    }
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
        lang_set_mode(g_app.lang_mode);
        return;
    }

    {
        wchar_t lbuf[32] = L"";
        if (GetPrivateProfileStringW(L"picathunder", L"Language", L"auto", lbuf, 31, ini) > 0) {
            if (_wcsicmp(lbuf, L"ja") == 0 || _wcsicmp(lbuf, L"jp") == 0) g_app.lang_mode = LANG_MODE_JA;
            else if (_wcsicmp(lbuf, L"en") == 0) g_app.lang_mode = LANG_MODE_EN;
            else g_app.lang_mode = LANG_MODE_AUTO;
        }
        lang_set_mode(g_app.lang_mode);
    }

    g_app.sort_mode       = (int)GetPrivateProfileIntW(L"picathunder", L"SortMode", SORT_NAME, ini);
    if (g_app.sort_mode < 0 || g_app.sort_mode > SORT_RANDOM) g_app.sort_mode = SORT_NAME;
    g_app.sort_desc       = GetPrivateProfileIntW(L"picathunder", L"SortDesc", 0, ini) ? 1 : 0;
    g_app.arc_sort_mode   = (int)GetPrivateProfileIntW(L"picathunder", L"ArchiveSortMode", SORT_NAME, ini);
    if (g_app.arc_sort_mode < 0 || g_app.arc_sort_mode > SORT_RANDOM) g_app.arc_sort_mode = SORT_NAME;
    g_app.arc_sort_desc   = GetPrivateProfileIntW(L"picathunder", L"ArchiveSortDesc", 0, ini) ? 1 : 0;
    g_app.thunder_enabled = GetPrivateProfileIntW(L"picathunder", L"ThunderEffect", 0, ini) ? 1 : 0;
    g_app.num_colors      = (int)GetPrivateProfileIntW(L"picathunder", L"ThunderColors", 32, ini);
    if (g_app.num_colors != 2 && g_app.num_colors != 4 &&
        g_app.num_colors != 16 && g_app.num_colors != 32 && g_app.num_colors != 64)
        g_app.num_colors = 32;
    g_app.speed_level     = (int)GetPrivateProfileIntW(L"picathunder", L"ThunderSpeed", 3, ini);
    if (g_app.speed_level < 1 || g_app.speed_level > 5) g_app.speed_level = 3;
    g_app.backdrop_mode   = (int)GetPrivateProfileIntW(L"picathunder", L"BackdropMode", BACKDROP_ALPHA, ini);
    if (g_app.backdrop_mode < 0 || g_app.backdrop_mode > BACKDROP_CHECKER_PINK) g_app.backdrop_mode = BACKDROP_ALPHA;
    g_app.backdrop_alpha  = (int)GetPrivateProfileIntW(L"picathunder", L"BackdropAlpha", 192, ini);
    if (g_app.backdrop_alpha < 26) g_app.backdrop_alpha = 26;
    if (g_app.backdrop_alpha > 245) g_app.backdrop_alpha = 245;
    g_app.windowed_mode   = GetPrivateProfileIntW(L"picathunder", L"WindowedMode", 0, ini) ? 1 : 0;
    g_app.start_monitor   = (int)GetPrivateProfileIntW(L"picathunder", L"StartMonitor", 0, ini);
    if (g_app.start_monitor < -1 || g_app.start_monitor > 16) g_app.start_monitor = 0;
    g_app.fit_window_to_image = GetPrivateProfileIntW(L"picathunder", L"FitWindowToImage", 0, ini) ? 1 : 0;
    g_app.fitwin_topmost  = GetPrivateProfileIntW(L"picathunder", L"FitWinTopmost", 1, ini) ? 1 : 0;
    g_app.saved_windowed_mode = g_app.windowed_mode;
    g_app.saved_fit_window    = g_app.fit_window_to_image;
    if (g_app.fit_window_to_image) {
        g_app.windowed_mode = 1;
        if (g_app.fitwin_topmost) g_app.always_on_top = 1;
    }
    g_app.filmstrip_enabled = GetPrivateProfileIntW(L"picathunder", L"Filmstrip", 1, ini) ? 1 : 0;
    g_app.filmstrip_size    = (int)GetPrivateProfileIntW(L"picathunder", L"FilmstripSize", 0, ini);
    if (g_app.filmstrip_size < 0 || g_app.filmstrip_size > 2) g_app.filmstrip_size = 0;
    g_app.filmstrip_dock_zoom = GetPrivateProfileIntW(L"picathunder", L"FilmstripDockZoom", 1, ini) ? 1 : 0;
    g_app.gal_row_h         = (int)GetPrivateProfileIntW(L"picathunder", L"GalleryThumbSize", 180, ini);
    if (g_app.gal_row_h < GAL_ROW_H_MIN) g_app.gal_row_h = GAL_ROW_H_MIN;
    if (g_app.gal_row_h > GAL_ROW_H_MAX) g_app.gal_row_h = GAL_ROW_H_MAX;
    g_app.gal_tile_mode     = GetPrivateProfileIntW(L"picathunder", L"GalleryTileMode", 0, ini) ? 1 : 0;
    g_app.seekbar_in_view   = GetPrivateProfileIntW(L"picathunder", L"SeekbarInView", 0, ini) ? 1 : 0;
    g_app.mode_bar_always   = GetPrivateProfileIntW(L"picathunder", L"ModeBarAlways", 0, ini) ? 1 : 0;
    g_app.top_bar_always    = GetPrivateProfileIntW(L"picathunder", L"TopBarAlways", 0, ini) ? 1 : 0;
    {
        wchar_t tbuf[64] = L"";
        if (GetPrivateProfileStringW(L"picathunder", L"TreeVisibleModes", L"", tbuf, 63, ini) > 0) {
            int vals[6] = {0, 0, 0, 0, 0, 1};
            if (swscanf(tbuf, L"%d,%d,%d,%d,%d,%d",
                        &vals[0], &vals[1], &vals[2], &vals[3], &vals[4], &vals[5]) == 6) {
                for (int mi = 0; mi < 6; mi++)
                    g_app.tree_vis_by_mode[mi] = vals[mi] ? 1 : 0;
            }
        }
    }
    g_app.tree_visible = g_app.tree_vis_by_mode[APP_MODE_VIEW];
    g_app.hud_pinned = GetPrivateProfileIntW(L"picathunder", L"HudPinned", 0, ini) ? 1 : 0;
    g_app.info_overlay    = GetPrivateProfileIntW(L"picathunder", L"InfoOverlay", 0, ini) ? 1 : 0;
    g_app.pseudo4_enabled = GetPrivateProfileIntW(L"picathunder", L"Pseudo4Color", 0, ini) ? 1 : 0;
    g_app.spread_mode     = 0; /* Always start in View (single-page) mode; use Book tab (Ctrl+2) or W for spread */
    g_app.auto_spread_archive = GetPrivateProfileIntW(L"picathunder", L"AutoSpreadArchive", 0, ini) ? 1 : 0;
    g_app.cover_single_page   = GetPrivateProfileIntW(L"picathunder", L"CoverSinglePage", 1, ini) ? 1 : 0;
    g_app.auto_trim_margins   = GetPrivateProfileIntW(L"picathunder", L"AutoTrimMargins", 0, ini) ? 1 : 0;
    g_app.manga_rtl       = GetPrivateProfileIntW(L"picathunder", L"MangaRTL", 1, ini) ? 1 : 0;
    g_app.page_flip_fx    = GetPrivateProfileIntW(L"picathunder", L"PageFlipEffect", 1, ini) ? 1 : 0;
    g_app.page_flip_spread_only = GetPrivateProfileIntW(L"picathunder", L"PageFlipSpreadOnly", 1, ini) ? 1 : 0;
    {
        int d = (int)GetPrivateProfileIntW(L"picathunder", L"PageFlipDurationMs", 520, ini);
        if (d < 100) d = 100;
        if (d > 2000) d = 2000;
        g_app.page_flip_dur_ms = d;
    }
    g_app.page_flip_style = (int)GetPrivateProfileIntW(L"picathunder", L"PageFlipStyle", 0, ini);
    if (g_app.page_flip_style < 0 || g_app.page_flip_style > 5) g_app.page_flip_style = 0;
    {
        int lp = (int)GetPrivateProfileIntW(L"picathunder", L"LoupeScalePct", 100, ini);
        if (lp < 50) lp = 50;
        if (lp > 400) lp = 400;
        g_app.tour_loupe_pct = lp;
    }
    g_app.color_mgmt      = GetPrivateProfileIntW(L"picathunder", L"ColorManagement", 1, ini) ? 1 : 0;
    g_app.use_d2d         = GetPrivateProfileIntW(L"picathunder", L"UseDirect2D", 0, ini) ? 1 : 0;
    g_app.use_builtin_pdf = GetPrivateProfileIntW(L"picathunder", L"UseBuiltinPdf", 1, ini) ? 1 : 0;
    img_loader_set_use_builtin_pdf(g_app.use_builtin_pdf);
    g_app.single_instance = GetPrivateProfileIntW(L"picathunder", L"SingleInstance", 0, ini) ? 1 : 0;
    color_mgmt_set_enabled(g_app.color_mgmt);
    g_app.disk_thumb_cache = GetPrivateProfileIntW(L"picathunder", L"DiskThumbCache", 1, ini);
    if (g_app.disk_thumb_cache < 0 || g_app.disk_thumb_cache > 2) g_app.disk_thumb_cache = 1;
    g_app.watch_enabled = GetPrivateProfileIntW(L"picathunder", L"WatchFolder", 1, ini) ? 1 : 0;
    {
        int si = (int)GetPrivateProfileIntW(L"picathunder", L"SlideIntervalMs", 3000, ini);
        if (si < 500) si = 500;
        if (si > 60000) si = 60000;
        g_app.slide_interval_ms = si;
    }
    img_cache_set_disk_cache(g_app.disk_thumb_cache);
    {
        int rmb = (int)GetPrivateProfileIntW(L"picathunder", L"RamCacheMB", 192, ini);
        int dmb = (int)GetPrivateProfileIntW(L"picathunder", L"DiskCacheMB", 256, ini);
        if (rmb < 32) rmb = 32;
        if (rmb > 2048) rmb = 2048;
        if (dmb < 32) dmb = 32;
        if (dmb > 4096) dmb = 4096;
        g_app.ram_cache_mb = rmb;
        g_app.disk_cache_mb = dmb;
        img_cache_set_limits(g_app.ram_cache_mb, g_app.disk_cache_mb);
    }
    {
        int tdim = (int)GetPrivateProfileIntW(L"picathunder", L"ThumbMaxDim", 384, ini);
        if (tdim < 128) tdim = 128;
        if (tdim > 768) tdim = 768;
        g_app.thumb_max_dim = tdim;
        img_cache_set_thumb_dim(g_app.thumb_max_dim);
    }
    {
        int wt = (int)GetPrivateProfileIntW(L"picathunder", L"WorkerThreads", 0, ini);
        if (wt < 0) wt = 0;
        if (wt > 16) wt = 16;
        g_app.worker_threads = wt;
        img_cache_set_worker_threads(g_app.worker_threads);
    }
    GetPrivateProfileStringW(L"picathunder", L"CurveFile", L"", g_app.curve_file, MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"SelectFolder", L"_selected", g_app.select_folder, MAX_PATH, ini);
    if (!g_app.select_folder[0]) wcscpy(g_app.select_folder, L"_selected");
    GetPrivateProfileStringW(L"picathunder", L"SusiePluginDir", L"", g_app.susie_dir, MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExtraFilesDir",  L"", g_app.extra_dir, MAX_PATH, ini);
    g_app.decoder_order = (int)GetPrivateProfileIntW(L"picathunder", L"DecoderOrder", 0, ini);
    if (g_app.decoder_order < 0 || g_app.decoder_order > DECODER_ORDER_MAX)
        g_app.decoder_order = 0;
    GetPrivateProfileStringW(L"picathunder", L"SusiePriority", L"", g_app.susie_priority, 512, ini);
    GetPrivateProfileStringW(L"picathunder", L"SusieExclude",  L"", g_app.susie_exclude,  512, ini);
    GetPrivateProfileStringW(L"picathunder", L"SusieExtRules", L"", g_app.susie_ext_rules, 2048, ini);
    GetPrivateProfileStringW(L"picathunder", L"SusiePreviewOnly", L"", g_app.susie_preview_only, 512, ini);
    img_loader_set_susie_dir(g_app.susie_dir);
    img_loader_set_extra_dir(g_app.extra_dir);
    img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
    img_loader_set_susie_preview_only(g_app.susie_preview_only);
    zip_reader_set_dll_dir(g_app.susie_dir);
    zip_reader_set_extra_dir(g_app.extra_dir);
    migemo_search_set_extra_dir(g_app.extra_dir);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp1", L"", g_app.ext_app[0], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp1Name", L"", g_app.ext_app_name[0], 64, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp2", L"", g_app.ext_app[1], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp2Name", L"", g_app.ext_app_name[1], 64, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp3", L"", g_app.ext_app[2], MAX_PATH, ini);
    GetPrivateProfileStringW(L"picathunder", L"ExternalApp3Name", L"", g_app.ext_app_name[2], 64, ini);
    GetPrivateProfileStringW(L"picathunder", L"OnExitCommand", L"", g_app.on_exit_cmd, MAX_PATH * 4, ini);
    g_app.on_exit_condition = (int)GetPrivateProfileIntW(L"picathunder", L"OnExitCondition", 0, ini);
    if (g_app.on_exit_condition < 0 || g_app.on_exit_condition > 2) g_app.on_exit_condition = 0;
}

static void init_curve_lut(void)
{
    wchar_t path[MAX_PATH * 2];
    DWORD len;

    if (g_app.curve_file[0]) {
        if (fx_curve_load_file(g_app.curve_file, &g_app.curve_lut))
            return;
        /* Try relative to extra files directory */
        if (g_app.extra_dir[0]) {
            size_t elen = wcslen(g_app.extra_dir);
            _snwprintf(path, MAX_PATH * 2 - 1, L"%ls%ls%ls",
                       g_app.extra_dir,
                       (elen > 0 && g_app.extra_dir[elen - 1] != L'\\' && g_app.extra_dir[elen - 1] != L'/') ? L"\\" : L"",
                       g_app.curve_file);
            path[MAX_PATH * 2 - 1] = L'\0';
            if (fx_curve_load_file(path, &g_app.curve_lut))
                return;
        }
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

    /* Auto-detect optional 4color4.cur in extra files directory first, then next to executable */
    if (g_app.extra_dir[0]) {
        size_t elen = wcslen(g_app.extra_dir);
        _snwprintf(path, MAX_PATH * 2 - 1, L"%ls%ls4color4.cur",
                   g_app.extra_dir,
                   (elen > 0 && g_app.extra_dir[elen - 1] != L'\\' && g_app.extra_dir[elen - 1] != L'/') ? L"\\" : L"");
        path[MAX_PATH * 2 - 1] = L'\0';
        if (fx_curve_load_file(path, &g_app.curve_lut))
            return;
    }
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
    WritePrivateProfileStringW(L"picathunder", L"Language",
        (g_app.lang_mode == LANG_MODE_JA) ? L"ja" : (g_app.lang_mode == LANG_MODE_EN ? L"en" : L"auto"), ini);
    _snwprintf(num, 15, L"%d", g_app.sort_mode);
    WritePrivateProfileStringW(L"picathunder", L"SortMode", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"SortDesc", g_app.sort_desc ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.arc_sort_mode);
    WritePrivateProfileStringW(L"picathunder", L"ArchiveSortMode", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"ArchiveSortDesc", g_app.arc_sort_desc ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"ThunderEffect", g_app.thunder_enabled ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.num_colors);
    WritePrivateProfileStringW(L"picathunder", L"ThunderColors", num, ini);
    _snwprintf(num, 15, L"%d", g_app.speed_level);
    WritePrivateProfileStringW(L"picathunder", L"ThunderSpeed", num, ini);
    _snwprintf(num, 15, L"%d", g_app.backdrop_mode);
    WritePrivateProfileStringW(L"picathunder", L"BackdropMode", num, ini);
    _snwprintf(num, 15, L"%d", g_app.backdrop_alpha);
    WritePrivateProfileStringW(L"picathunder", L"BackdropAlpha", num, ini);
    {
        int w_save = g_app.cli_fitwin ? g_app.saved_windowed_mode : g_app.windowed_mode;
        int f_save = g_app.cli_fitwin ? g_app.saved_fit_window    : g_app.fit_window_to_image;
        WritePrivateProfileStringW(L"picathunder", L"WindowedMode", w_save ? L"1" : L"0", ini);
        WritePrivateProfileStringW(L"picathunder", L"FitWindowToImage", f_save ? L"1" : L"0", ini);
        WritePrivateProfileStringW(L"picathunder", L"FitWinTopmost", g_app.fitwin_topmost ? L"1" : L"0", ini);
    }
    _snwprintf(num, 15, L"%d", g_app.start_monitor);
    WritePrivateProfileStringW(L"picathunder", L"StartMonitor", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"Filmstrip", g_app.filmstrip_enabled ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.filmstrip_size);
    WritePrivateProfileStringW(L"picathunder", L"FilmstripSize", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"FilmstripDockZoom", g_app.filmstrip_dock_zoom ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.gal_row_h);
    WritePrivateProfileStringW(L"picathunder", L"GalleryThumbSize", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"GalleryTileMode", g_app.gal_tile_mode ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"SeekbarInView", g_app.seekbar_in_view ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"ModeBarAlways", g_app.mode_bar_always ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"TopBarAlways", g_app.top_bar_always ? L"1" : L"0", ini);
    {
        wchar_t tbuf[64];
        _snwprintf(tbuf, 63, L"%d,%d,%d,%d,%d,%d",
                   g_app.tree_vis_by_mode[0] ? 1 : 0,
                   g_app.tree_vis_by_mode[1] ? 1 : 0,
                   g_app.tree_vis_by_mode[2] ? 1 : 0,
                   g_app.tree_vis_by_mode[3] ? 1 : 0,
                   g_app.tree_vis_by_mode[4] ? 1 : 0,
                   g_app.tree_vis_by_mode[5] ? 1 : 0);
        tbuf[63] = L'\0';
        WritePrivateProfileStringW(L"picathunder", L"TreeVisibleModes", tbuf, ini);
    }
    WritePrivateProfileStringW(L"picathunder", L"HudPinned", g_app.hud_pinned ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"InfoOverlay", g_app.info_overlay ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"Pseudo4Color", g_app.pseudo4_enabled ? L"1" : L"0", ini);
    {
        int save_spread = (g_app.spread_auto_saved >= 0) ? g_app.spread_auto_saved : g_app.spread_mode;
        WritePrivateProfileStringW(L"picathunder", L"SpreadMode", save_spread ? L"1" : L"0", ini);
    }
    WritePrivateProfileStringW(L"picathunder", L"AutoSpreadArchive", g_app.auto_spread_archive ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"CoverSinglePage", g_app.cover_single_page ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"AutoTrimMargins", g_app.auto_trim_margins ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"MangaRTL", g_app.manga_rtl ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipEffect", g_app.page_flip_fx ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipSpreadOnly", g_app.page_flip_spread_only ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.page_flip_dur_ms);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipDurationMs", num, ini);
    _snwprintf(num, 15, L"%d", g_app.page_flip_style);
    WritePrivateProfileStringW(L"picathunder", L"PageFlipStyle", num, ini);
    _snwprintf(num, 15, L"%d", g_app.tour_loupe_pct);
    WritePrivateProfileStringW(L"picathunder", L"LoupeScalePct", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"ColorManagement", g_app.color_mgmt ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"UseDirect2D", g_app.use_d2d ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"UseBuiltinPdf", g_app.use_builtin_pdf ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"SingleInstance", g_app.single_instance ? L"1" : L"0", ini);
    WritePrivateProfileStringW(L"picathunder", L"DiskThumbCache",
        g_app.disk_thumb_cache == 2 ? L"2" : (g_app.disk_thumb_cache == 1 ? L"1" : L"0"), ini);
    WritePrivateProfileStringW(L"picathunder", L"WatchFolder", g_app.watch_enabled ? L"1" : L"0", ini);
    _snwprintf(num, 15, L"%d", g_app.slide_interval_ms);
    WritePrivateProfileStringW(L"picathunder", L"SlideIntervalMs", num, ini);
    _snwprintf(num, 15, L"%d", g_app.ram_cache_mb);
    WritePrivateProfileStringW(L"picathunder", L"RamCacheMB", num, ini);
    _snwprintf(num, 15, L"%d", g_app.disk_cache_mb);
    WritePrivateProfileStringW(L"picathunder", L"DiskCacheMB", num, ini);
    _snwprintf(num, 15, L"%d", g_app.thumb_max_dim > 0 ? g_app.thumb_max_dim : 384);
    WritePrivateProfileStringW(L"picathunder", L"ThumbMaxDim", num, ini);
    _snwprintf(num, 15, L"%d", g_app.worker_threads);
    WritePrivateProfileStringW(L"picathunder", L"WorkerThreads", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"CurveFile", g_app.curve_file, ini);
    WritePrivateProfileStringW(L"picathunder", L"SelectFolder", g_app.select_folder, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusiePluginDir", g_app.susie_dir, ini);
    WritePrivateProfileStringW(L"picathunder", L"ExtraFilesDir",  g_app.extra_dir, ini);
    _snwprintf(num, 15, L"%d", g_app.decoder_order);
    WritePrivateProfileStringW(L"picathunder", L"DecoderOrder", num, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusiePriority", g_app.susie_priority, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusieExclude",  g_app.susie_exclude,  ini);
    WritePrivateProfileStringW(L"picathunder", L"SusieExtRules", g_app.susie_ext_rules, ini);
    WritePrivateProfileStringW(L"picathunder", L"SusiePreviewOnly", g_app.susie_preview_only, ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp1", g_app.ext_app[0], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp1Name", g_app.ext_app_name[0], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp2", g_app.ext_app[1], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp2Name", g_app.ext_app_name[1], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp3", g_app.ext_app[2], ini);
    WritePrivateProfileStringW(L"picathunder", L"ExternalApp3Name", g_app.ext_app_name[2], ini);
    WritePrivateProfileStringW(L"picathunder", L"OnExitCommand", g_app.on_exit_cmd, ini);
    _snwprintf(num, 15, L"%d", g_app.on_exit_condition);
    WritePrivateProfileStringW(L"picathunder", L"OnExitCondition", num, ini);
}

/* -------------------------------------------------------------------------
 * Pseudo-translucent desktop backdrop
 * ------------------------------------------------------------------------- */

static int parse_monitor_arg(const wchar_t *val, int *out_mon)
{
    if (!val || !val[0] || !out_mon) return 0;
    if (_wcsicmp(val, L"cursor") == 0 || _wcsicmp(val, L"auto") == 0) {
        *out_mon = 0;
        return 1;
    }
    if (_wcsicmp(val, L"primary") == 0 || _wcsicmp(val, L"main") == 0) {
        *out_mon = -1;
        return 1;
    }
    {
        wchar_t *endp = NULL;
        long v = wcstol(val, &endp, 10);
        if (endp && endp != val && *endp == L'\0' && v >= -1 && v <= 16) {
            *out_mon = (int)v;
            return 1;
        }
    }
    return 0;
}

static void resolve_target_monitor(int mon_spec, RECT *out_mon, RECT *out_work)
{
    MonitorEntry mons[16];
    int mcnt = settings_enum_monitors(mons, 16);

    if (mon_spec >= 1 && mon_spec <= mcnt) {
        *out_mon = mons[mon_spec - 1].rc_mon;
        *out_work = mons[mon_spec - 1].rc_work;
        return;
    }
    if (mon_spec == -1) {
        int i;
        for (i = 0; i < mcnt; i++) {
            if (mons[i].is_primary) {
                *out_mon = mons[i].rc_mon;
                *out_work = mons[i].rc_work;
                return;
            }
        }
    }
    {
        POINT pt;
        HMONITOR hMon;
        MONITORINFO mi;
        GetCursorPos(&pt);
        hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi)) {
            *out_mon = mi.rcMonitor;
            *out_work = mi.rcWork;
            return;
        }
    }
    SetRect(out_mon, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, out_work, 0))
        *out_work = *out_mon;
}

static void capture_monitor_backdrop(void)
{
    HDC hdcScreen, hdcMem;
    BITMAPINFO bmi;
    void *bits = NULL;
    HBITMAP hbm;
    int w, h;
    int mon_spec = g_app.cli_monitor_set ? g_app.cli_monitor : g_app.start_monitor;

    if (g_app.hbm_backdrop) {
        DeleteObject(g_app.hbm_backdrop);
        g_app.hbm_backdrop = NULL;
    }

    resolve_target_monitor(mon_spec, &g_app.mon_rect, &g_app.mon_work_rect);

    w = g_app.mon_rect.right - g_app.mon_rect.left;
    h = g_app.mon_rect.bottom - g_app.mon_rect.top;
    if (w <= 0 || h <= 0) return;

    /* Skip full-screen desktop capture unless Capture Dim backdrop is actually active */
    if (g_app.windowed_mode || g_app.backdrop_mode != BACKDROP_CAPTURE)
        return;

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
        d2d_renderer_invalidate_backdrop();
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

static int cur_sort_mode(void) { return g_app.zip_arc ? g_app.arc_sort_mode : g_app.sort_mode; }
static int cur_sort_desc(void) { return g_app.zip_arc ? g_app.arc_sort_desc : g_app.sort_desc; }
static void set_cur_sort_mode(int m) { if (g_app.zip_arc) g_app.arc_sort_mode = m; else g_app.sort_mode = m; }
static void set_cur_sort_desc(int d) { if (g_app.zip_arc) g_app.arc_sort_desc = d; else g_app.sort_desc = d; }

static int cmp_dir_entry(const void *pa, const void *pb)
{
    const DirEntry *a = (const DirEntry *)pa;
    const DirEntry *b = (const DirEntry *)pb;
    int r = 0;

    switch (cur_sort_mode()) {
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

    return cur_sort_desc() ? -r : r;
}

static void gal_free_buffers(void)
{
    free(g_app.gal_tiles);   g_app.gal_tiles = NULL;   g_app.gal_tile_cnt = 0; g_app.gal_tile_cap = 0;
    free(g_app.gal_headers); g_app.gal_headers = NULL; g_app.gal_hdr_cnt = 0;
    free(g_app.gal_aspects); g_app.gal_aspects = NULL; g_app.gal_aspect_cnt = 0;
    free(g_app.gal_sel);     g_app.gal_sel = NULL;     g_app.gal_sel_cnt = 0;
    g_app.gal_total_h = 0;
    g_app.gal_hover = -1;
}

static void cancel_async_dir_scan(void);

static void free_dir_entries_only(void)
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
    InterlockedIncrement(&g_app.gal_rate_scan_gen);
    g_app.gal_rate_scanning = 0;
    g_app.gal_min_rating = 0;
    gal_free_buffers();
}

static void free_dir_list(void)
{
    cancel_async_dir_scan();
    free_dir_entries_only();
}

static void schedule_prefetch(void)
{
    const wchar_t *jobs[9];
    int nj = 0;
    static const int fwd_single[6] = { 1, 2, 3, 4, 5, -1 };
    static const int bwd_single[6] = { -1, -2, -3, -4, -5, 1 };
    static const int fwd_spread[8] = { 2, 3, 4, 5, 6, 7, -2, -1 };
    static const int bwd_spread[8] = { -2, -1, -4, -3, -6, -5, 2, 3 };
    const int *offsets = g_app.spread_showing_two
        ? ((g_app.last_nav_dir < 0) ? bwd_spread : fwd_spread)
        : ((g_app.last_nav_dir < 0) ? bwd_single : fwd_single);
    int n_off = g_app.spread_showing_two ? 8 : 6;
    int is_7z = zip_reader_is_7z(g_app.zip_arc);
    int k;

    if (g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    for (k = 0; k < n_off && nj < 9; k++) {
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

    /* Schedule filmstrip thumbnails (skip inside archives, and defer during rapid flipping) */
    if (g_app.filmstrip_enabled && !g_app.zip_arc) {
        if (g_app.rapid_nav_active) {
            g_app.thumb_prefetch_pending = 1;
        } else {
            const wchar_t *tjobs[52];
            int nt = 0;
            int max_d = is_7z ? 4 : 25;
            int d;
            g_app.thumb_prefetch_pending = 0;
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
}

static void resort_dir_list(void)
{
    int i;
    if (g_app.dir_count <= 1)
        return;

    if (cur_sort_mode() == SORT_RANDOM) {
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

/* -------------------------------------------------------------------------
 * Startup parallel image preload & deferred background folder scan
 * ------------------------------------------------------------------------- */

typedef struct StartupPreload {
    wchar_t     path[MAX_PATH * 2];
    LoadedImage img;
    int         ok;
    int         active;
    HANDLE      thread;
} StartupPreload;

static StartupPreload g_startup_preload;

static DWORD WINAPI startup_preload_thread(LPVOID param)
{
    StartupPreload *p = (StartupPreload *)param;
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    p->ok = img_loader_load(p->path, MAX_IMAGE_DIM, &p->img);
    if (SUCCEEDED(hr))
        CoUninitialize();
    return 0;
}

static void startup_preload_begin(const wchar_t *path)
{
    if (!path || !path[0] || g_startup_preload.active)
        return;
    memset(&g_startup_preload, 0, sizeof(g_startup_preload));
    wcsncpy(g_startup_preload.path, path, MAX_PATH * 2 - 1);
    g_startup_preload.path[MAX_PATH * 2 - 1] = L'\0';
    g_startup_preload.thread = CreateThread(NULL, 0, startup_preload_thread, &g_startup_preload, 0, NULL);
    if (g_startup_preload.thread)
        g_startup_preload.active = 1;
}

static int startup_preload_take(const wchar_t *path, LoadedImage *out)
{
    int matched = 0;
    if (!g_startup_preload.active)
        return 0;
    if (g_startup_preload.thread) {
        WaitForSingleObject(g_startup_preload.thread, INFINITE);
        CloseHandle(g_startup_preload.thread);
        g_startup_preload.thread = NULL;
    }
    g_startup_preload.active = 0;
    if (g_startup_preload.ok && path && _wcsicmp(g_startup_preload.path, path) == 0) {
        *out = g_startup_preload.img;
        memset(&g_startup_preload.img, 0, sizeof(g_startup_preload.img));
        matched = 1;
    } else {
        img_loader_free(&g_startup_preload.img);
    }
    g_startup_preload.ok = 0;
    g_startup_preload.path[0] = L'\0';
    return matched;
}

static void startup_preload_cleanup(void)
{
    LoadedImage dummy;
    memset(&dummy, 0, sizeof(dummy));
    if (startup_preload_take(NULL, &dummy))
        img_loader_free(&dummy);
}

typedef struct AsyncDirScan {
    wchar_t       file_path[MAX_PATH * 2];
    wchar_t       root_dir[MAX_PATH * 2];
    wchar_t       select_folder[128];
    int           include_subfolders;
    HWND          notify_hwnd;
    DirEntry     *entries;
    int           count;
    HANDLE        thread;
    volatile LONG done;
    volatile LONG cancel;
} AsyncDirScan;

static AsyncDirScan *g_async_dir_scan = NULL;
static void update_title(void);
static void build_dir_list(const wchar_t *file_path);

static void scan_dir_recursive_into(
    DirEntry **entries_ptr,
    int *count_ptr,
    int *cap_ptr,
    int include_subfolders,
    const wchar_t *select_folder,
    volatile LONG *cancel_flag,
    const wchar_t *root_dir,
    const wchar_t *rel_prefix,
    const wchar_t *cur_file_path,
    int depth,
    uint32_t *seed)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    const int MAX_SCAN_ENTRIES = 50000;
    const int MAX_SCAN_DEPTH   = 16;

    if (*count_ptr >= MAX_SCAN_ENTRIES)
        return;
    if (cancel_flag && InterlockedCompareExchange(cancel_flag, 0, 0))
        return;

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls%ls*", root_dir, rel_prefix);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do {
        if (*count_ptr >= MAX_SCAN_ENTRIES)
            break;
        if (cancel_flag && InterlockedCompareExchange(cancel_flag, 0, 0))
            break;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!include_subfolders || depth >= MAX_SCAN_DEPTH)
                continue;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT))
                continue;
            if (select_folder && select_folder[0] && _wcsicmp(fd.cFileName, select_folder) == 0)
                continue;
            {
                wchar_t next_rel[MAX_PATH * 2];
                size_t need = wcslen(rel_prefix) + wcslen(fd.cFileName) + 2;
                if (need < MAX_PATH * 2) {
                    _snwprintf(next_rel, MAX_PATH * 2 - 1, L"%ls%ls\\", rel_prefix, fd.cFileName);
                    next_rel[MAX_PATH * 2 - 1] = L'\0';
                    scan_dir_recursive_into(entries_ptr, count_ptr, cap_ptr,
                                            include_subfolders, select_folder, cancel_flag,
                                            root_dir, next_rel, cur_file_path, depth + 1, seed);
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

            if (*count_ptr >= *cap_ptr) {
                int new_cap = (*cap_ptr) * 2;
                DirEntry *ne = (DirEntry *)realloc(*entries_ptr, (size_t)new_cap * sizeof(DirEntry));
                if (!ne) break;
                *entries_ptr = ne;
                *cap_ptr = new_cap;
            }
            *seed = (*seed) * 1664525u + 1013904223u;
            {
                DirEntry *e = &(*entries_ptr)[*count_ptr];
                e->path = _wcsdup(full);
                e->name = _wcsdup(rel_name);
                e->size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
                e->mtime = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) |
                           (uint64_t)fd.ftLastWriteTime.dwLowDateTime;
                e->rand_key = *seed;
                e->rating_val = 0;
                if (e->path && e->name)
                    (*count_ptr)++;
                else {
                    free(e->path);
                    free(e->name);
                }
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static void free_scan_entries(DirEntry *entries, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        free(entries[i].path);
        free(entries[i].name);
    }
    free(entries);
}

static void cancel_async_dir_scan(void)
{
    AsyncDirScan *scan = g_async_dir_scan;
    if (!scan)
        return;
    g_async_dir_scan = NULL;
    InterlockedExchange(&scan->cancel, 1);
    if (scan->thread) {
        WaitForSingleObject(scan->thread, INFINITE);
        CloseHandle(scan->thread);
    }
    free_scan_entries(scan->entries, scan->count);
    free(scan);
}

static DWORD WINAPI async_dir_scan_thread(LPVOID param)
{
    AsyncDirScan *scan = (AsyncDirScan *)param;
    int cap = 128;
    uint32_t seed = (uint32_t)GetTickCount();

    scan->entries = (DirEntry *)malloc((size_t)cap * sizeof(DirEntry));
    scan->count = 0;
    if (scan->entries) {
        scan_dir_recursive_into(&scan->entries, &scan->count, &cap,
                                scan->include_subfolders, scan->select_folder,
                                &scan->cancel, scan->root_dir, L"", scan->file_path,
                                0, &seed);
    }
    InterlockedExchange(&scan->done, 1);
    if (!InterlockedCompareExchange(&scan->cancel, 0, 0) && scan->notify_hwnd && IsWindow(scan->notify_hwnd))
        PostMessageW(scan->notify_hwnd, WM_APP_DIR_SCAN_READY, 0, 0);
    return 0;
}

static void seed_single_dir_entry(const wchar_t *file_path)
{
    wchar_t dir[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;
    WIN32_FILE_ATTRIBUTE_DATA fad;

    free_dir_list();

    base = basename_w(file_path);
    dlen = (size_t)(base - file_path);
    if (dlen >= MAX_PATH * 2 - 4)
        return;
    memcpy(dir, file_path, dlen * sizeof(wchar_t));
    dir[dlen] = L'\0';

    wcsncpy(g_app.scan_root, dir, MAX_PATH * 2 - 1);
    g_app.scan_root[MAX_PATH * 2 - 1] = L'\0';

    g_app.dir_entries = (DirEntry *)calloc(1, sizeof(DirEntry));
    if (!g_app.dir_entries)
        return;
    g_app.dir_entries[0].path = _wcsdup(file_path);
    g_app.dir_entries[0].name = _wcsdup(base);
    if (GetFileAttributesExW(file_path, GetFileExInfoStandard, &fad)) {
        g_app.dir_entries[0].size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
        g_app.dir_entries[0].mtime = ((uint64_t)fad.ftLastWriteTime.dwHighDateTime << 32) |
                                     (uint64_t)fad.ftLastWriteTime.dwLowDateTime;
    }
    g_app.dir_entries[0].rand_key = (uint32_t)GetTickCount();
    if (g_app.dir_entries[0].path && g_app.dir_entries[0].name) {
        g_app.dir_count = 1;
        g_app.dir_index = 0;
    } else {
        free_dir_entries_only();
    }
}

static void start_async_dir_scan(const wchar_t *file_path)
{
    AsyncDirScan *scan;
    const wchar_t *base;
    size_t dlen;

    cancel_async_dir_scan();

    base = basename_w(file_path);
    dlen = (size_t)(base - file_path);
    if (dlen >= MAX_PATH * 2 - 4)
        return;

    scan = (AsyncDirScan *)calloc(1, sizeof(AsyncDirScan));
    if (!scan)
        return;
    wcsncpy(scan->file_path, file_path, MAX_PATH * 2 - 1);
    memcpy(scan->root_dir, file_path, dlen * sizeof(wchar_t));
    scan->root_dir[dlen] = L'\0';
    wcsncpy(scan->select_folder, g_app.select_folder, 127);
    scan->include_subfolders = g_app.include_subfolders;
    scan->notify_hwnd = g_app.hwnd;

    g_async_dir_scan = scan;
    scan->thread = CreateThread(NULL, 0, async_dir_scan_thread, scan, 0, NULL);
    if (!scan->thread) {
        g_async_dir_scan = NULL;
        free(scan);
        build_dir_list(file_path);
    }
}

static int apply_async_dir_scan(int wait_if_running)
{
    AsyncDirScan *scan = g_async_dir_scan;
    if (!scan)
        return 0;
    if (!wait_if_running && !InterlockedCompareExchange(&scan->done, 0, 0))
        return 0;

    g_async_dir_scan = NULL;
    if (scan->thread) {
        WaitForSingleObject(scan->thread, INFINITE);
        CloseHandle(scan->thread);
    }

    if (!InterlockedCompareExchange(&scan->cancel, 0, 0) &&
        !g_app.zip_arc &&
        _wcsicmp(g_app.scan_root, scan->root_dir) == 0 &&
        scan->entries && scan->count > 0) {
        free_dir_entries_only();
        g_app.dir_entries = scan->entries;
        g_app.dir_count = scan->count;
        scan->entries = NULL;
        scan->count = 0;
        resort_dir_list();
        if (g_app.dir_count == 1) {
            g_app.dir_index = 0;
            schedule_prefetch();
        }
        update_title();
        if (g_app.hwnd && IsWindow(g_app.hwnd))
            InvalidateRect(g_app.hwnd, NULL, FALSE);
        free(scan);
        return 1;
    }

    free_scan_entries(scan->entries, scan->count);
    free(scan);
    return 0;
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

    scan_dir_recursive_into(&g_app.dir_entries, &g_app.dir_count, &cap,
                            g_app.include_subfolders, g_app.select_folder, NULL,
                            dir, L"", file_path, 0, &seed);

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

static int is_fitwin_image_only(void)
{
    return (g_app.windowed_mode && g_app.fit_window_to_image &&
            !g_app.gal_active && !g_app.filer_active && !g_app.tour_active &&
            !g_app.edit_cmp_active && g_app.multi_count == 0);
}

static int mode_bar_is_pinned(void)
{
    if (is_fitwin_image_only())
        return 0;
    if (g_app.mode_bar_always)
        return 1;
    /* Pin mode bar in Thumbs / Edit / Select / Filer / Multi-compare;
       auto-hide on top-edge hover in View & Book modes. */
    return (g_app.gal_active || g_app.filer_active || g_app.tour_active ||
            g_app.edit_cmp_active || g_app.multi_count > 0) ? 1 : 0;
}

static int view_top_offset(void)
{
    return mode_bar_is_pinned() ? MODE_BAR_H : 0;
}

static double calc_fit_zoom(int cw, int ch, int iw, int ih)
{
    double margin = (g_app.windowed_mode && !g_app.fit_window_to_image) ? 0.98 : 1.0;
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

static void tour_current_pair_indices(int *out_l, int *out_r);

static void copy_current_path_to_clipboard(void)
{
    const wchar_t *p = NULL;
    size_t len;
    HGLOBAL hMem;
    wchar_t *dst;

    if (g_app.tour_active) {
        int li = -1, ri = -1, idx = -1;
        tour_current_pair_indices(&li, &ri);
        if (g_app.tour_solo_side == 1 && ri >= 0 && ri < g_app.dir_count) idx = ri;
        else if (li >= 0 && li < g_app.dir_count) idx = li;
        else if (ri >= 0 && ri < g_app.dir_count) idx = ri;
        if (idx >= 0) p = g_app.dir_entries[idx].path;
    } else if (g_app.gal_active && g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
        int di = g_app.gal_tiles[g_app.gal_focus].dir_idx;
        if (di >= 0 && di < g_app.dir_count)
            p = g_app.dir_entries[di].path;
    }
    if (!p || !p[0] || wcsncmp(p, L"zip://", 6) == 0)
        p = get_real_current_path();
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
        /* Multi-stage choice folder: if already inside "<select>" or "<select><N>",
           create "<select><N+1>" subfolder (e.g. _selected -> _selected2 -> _selected3) */
        wchar_t next_sub[MAX_PATH];
        size_t slen = wcslen(g_app.select_folder);
        dlen = (size_t)(base - src_path);
        wcsncpy(next_sub, g_app.select_folder, MAX_PATH - 1);
        next_sub[MAX_PATH - 1] = L'\0';
        if (dlen > 1) {
            wchar_t parent_dir[MAX_PATH * 2];
            const wchar_t *pbase;
            size_t pd = dlen;
            while (pd > 1 && (src_path[pd - 1] == L'\\' || src_path[pd - 1] == L'/')) pd--;
            if (pd < MAX_PATH * 2) {
                memcpy(parent_dir, src_path, pd * sizeof(wchar_t));
                parent_dir[pd] = L'\0';
                pbase = basename_w(parent_dir);
                if (slen > 0 && _wcsnicmp(pbase, g_app.select_folder, slen) == 0) {
                    const wchar_t *tail = pbase + slen;
                    if (*tail == L'\0') {
                        _snwprintf(next_sub, MAX_PATH - 1, L"%ls2", g_app.select_folder);
                        next_sub[MAX_PATH - 1] = L'\0';
                    } else {
                        const wchar_t *q = tail;
                        int all_digits = 1;
                        while (*q) { if (!iswdigit(*q)) { all_digits = 0; break; } q++; }
                        if (all_digits) {
                            int stage = _wtoi(tail) + 1;
                            if (stage < 2) stage = 2;
                            _snwprintf(next_sub, MAX_PATH - 1, L"%ls%d", g_app.select_folder, stage);
                            next_sub[MAX_PATH - 1] = L'\0';
                        }
                    }
                }
            }
        }
        if (dlen + wcslen(next_sub) + 4 >= MAX_PATH * 2) return 0;
        memcpy(dst_dir, src_path, dlen * sizeof(wchar_t));
        dst_dir[dlen] = L'\0';
        wcscat(dst_dir, next_sub);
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

static void watch_update_for_current(void);
static void edit_cmp_clear(void);
static void edit_clear_undo(void);
static void fit_window_to_current_image(HWND hwnd);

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

static void format_ext_app_menu_label(int slot, wchar_t *out, size_t cap)
{
    const wchar_t *custom;
    const wchar_t *p;
    wchar_t exe[MAX_PATH];
    const wchar_t *base, *dot;
    size_t len;

    if (!out || cap < 2) return;
    out[0] = L'\0';
    if (slot < 0 || slot >= 3) return;

    custom = g_app.ext_app_name[slot];
    if (custom[0] &&
        wcscmp(custom, L"\u5916\u90E8\u30BD\u30D5\u30C81") != 0 &&
        wcscmp(custom, L"\u5916\u90E8\u30BD\u30D5\u30C82") != 0 &&
        wcscmp(custom, L"\u5916\u90E8\u30BD\u30D5\u30C83") != 0) {
        wcsncpy(out, custom, cap - 1);
        out[cap - 1] = L'\0';
        return;
    }

    p = g_app.ext_app[slot];
    while (*p == L' ' || *p == L'\t') p++;
    if (*p == L'"') {
        const wchar_t *q = wcschr(p + 1, L'"');
        len = q ? (size_t)(q - (p + 1)) : wcslen(p + 1);
        p++;
    } else {
        len = wcslen(p);
    }
    if (len >= MAX_PATH) len = MAX_PATH - 1;
    memcpy(exe, p, len * sizeof(wchar_t));
    exe[len] = L'\0';

    base = basename_w(exe);
    dot = wcsrchr(base, L'.');
    if (dot && (_wcsicmp(dot, L".exe") == 0 || _wcsicmp(dot, L".bat") == 0 || _wcsicmp(dot, L".cmd") == 0)) {
        wchar_t stem[MAX_PATH];
        size_t slen = (size_t)(dot - base);
        if (slen >= MAX_PATH) slen = MAX_PATH - 1;
        memcpy(stem, base, slen * sizeof(wchar_t));
        stem[slen] = L'\0';
        _snwprintf(out, cap - 1, L_(L"%ls \u3067\u958B\u304F", L"Open with %ls"), stem);
    } else if (base[0]) {
        _snwprintf(out, cap - 1, L_(L"%ls \u3067\u958B\u304F", L"Open with %ls"), base);
    } else {
        _snwprintf(out, cap - 1, L_(L"\u5916\u90E8\u30BD\u30D5\u30C8%d", L"External App %d"), slot + 1);
    }
    out[cap - 1] = L'\0';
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
        L"zip", L"cbz", L"rar", L"cbr", L"7z", L"cb7", L"tar", L"cbt", L"lzh", L"lha", L"pdf"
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
        L"gif", L"webp", L"tif", L"tiff", L"ico", L"avif", L"heic", L"heif", L"jxl",
        L"jp2", L"j2k"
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

    {
        unsigned int arc_gen = img_loader_set_zip(z);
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
            _snwprintf(vpath, 63, L"zip://%u/%zu", arc_gen, i);
            vpath[63] = L'\0';
            seed = seed * 1664525u + 1013904223u;
            {
                DirEntry *de = &g_app.dir_entries[g_app.dir_count];
                de->path = _wcsdup(vpath);
                de->name = _wcsdup(e->path);
                de->size = e->uncomp_size;
                de->mtime = (uint64_t)i;
                de->rand_key = seed;
                de->rating_val = 0;
                if (de->path && de->name)
                    g_app.dir_count++;
                else {
                    free(de->path);
                    free(de->name);
                }
            }
        }
    }

    if (g_app.dir_count == 0) {
        img_loader_set_zip(NULL);
        free_dir_list();
        zip_reader_close(z);
        return 0;
    }

    g_app.zip_arc = z;
    wcsncpy(g_app.zip_path, zip_file, MAX_PATH * 2 - 1);
    g_app.zip_path[MAX_PATH * 2 - 1] = L'\0';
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

/* Non-destructive white margin trim for display (especially manga/scans).
   Returns 1 if trimmed into *out, 0 if no significant trim needed. */
static int trim_white_margins_copy(const LoadedImage *src, LoadedImage *out)
{
    int w, h, top = 0, bot, left = 0, right;
    int max_x_trim, max_y_trim, y, x, nw, nh, nstride;
    uint8_t *buf;

    if (!src || !src->bgr || src->w < 64 || src->h < 64 || !out)
        return 0;
    w = src->w;
    h = src->h;
    bot = h - 1;
    right = w - 1;
    max_x_trim = (w * 30) / 100;
    max_y_trim = (h * 30) / 100;

    for (y = 0; y < max_y_trim; y++) {
        const uint8_t *row = src->bgr + (size_t)y * (size_t)src->stride;
        int nonw = 0, samp = 0;
        for (x = 0; x < w; x += 2) {
            if (row[x * 3 + 0] < 238 || row[x * 3 + 1] < 238 || row[x * 3 + 2] < 238)
                nonw++;
            samp++;
        }
        if (nonw * 100 > samp) break;
        top = y + 1;
    }
    for (y = h - 1; y >= h - max_y_trim && y > top; y--) {
        const uint8_t *row = src->bgr + (size_t)y * (size_t)src->stride;
        int nonw = 0, samp = 0;
        for (x = 0; x < w; x += 2) {
            if (row[x * 3 + 0] < 238 || row[x * 3 + 1] < 238 || row[x * 3 + 2] < 238)
                nonw++;
            samp++;
        }
        if (nonw * 100 > samp) break;
        bot = y - 1;
    }
    for (x = 0; x < max_x_trim; x++) {
        int nonw = 0, samp = 0;
        for (y = top; y <= bot; y += 2) {
            const uint8_t *p = src->bgr + (size_t)y * (size_t)src->stride + (size_t)x * 3u;
            if (p[0] < 238 || p[1] < 238 || p[2] < 238)
                nonw++;
            samp++;
        }
        if (nonw * 100 > samp) break;
        left = x + 1;
    }
    for (x = w - 1; x >= w - max_x_trim && x > left; x--) {
        int nonw = 0, samp = 0;
        for (y = top; y <= bot; y += 2) {
            const uint8_t *p = src->bgr + (size_t)y * (size_t)src->stride + (size_t)x * 3u;
            if (p[0] < 238 || p[1] < 238 || p[2] < 238)
                nonw++;
            samp++;
        }
        if (nonw * 100 > samp) break;
        right = x - 1;
    }

    /* Keep 2px breathing margin */
    if (top > 2) top -= 2; else top = 0;
    if (left > 2) left -= 2; else left = 0;
    if (bot + 2 < h) bot += 2; else bot = h - 1;
    if (right + 2 < w) right += 2; else right = w - 1;

    nw = right - left + 1;
    nh = bot - top + 1;
    if (nw < w * 40 / 100 || nh < h * 40 / 100)
        return 0;
    if ((w - nw) + (h - nh) < 8)
        return 0;

    nstride = (nw * 3 + 3) & ~3;
    buf = (uint8_t *)malloc((size_t)nstride * (size_t)nh);
    if (!buf) return 0;
    for (y = 0; y < nh; y++) {
        const uint8_t *srow = src->bgr + (size_t)(top + y) * (size_t)src->stride + (size_t)left * 3u;
        uint8_t *drow = buf + (size_t)y * (size_t)nstride;
        memcpy(drow, srow, (size_t)nw * 3u);
    }
    memset(out, 0, sizeof(*out));
    out->w = nw;
    out->h = nh;
    out->stride = nstride;
    out->bgr = buf;
    wcsncpy(out->source_info, src->source_info, 127);
    out->source_info[127] = L'\0';
    return 1;
}

/* 2D area-averaging (box filter) downscale to eliminate manga screentone moire */
static int build_area_downscale(const uint8_t *src, int sw, int sh, int sstride, int dw, int dh, LoadedImage *out)
{
    int dstride, y, x;
    uint8_t *buf;

    if (!src || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0 || dw >= sw || dh >= sh || !out)
        return 0;
    dstride = (dw * 3 + 3) & ~3;
    buf = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!buf) return 0;

    for (y = 0; y < dh; y++) {
        int sy0 = (int)(((int64_t)y * sh) / dh);
        int sy1 = (int)(((int64_t)(y + 1) * sh) / dh);
        uint8_t *drow = buf + (size_t)y * (size_t)dstride;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > sh) sy1 = sh;
        for (x = 0; x < dw; x++) {
            int sx0 = (int)(((int64_t)x * sw) / dw);
            int sx1 = (int)(((int64_t)(x + 1) * sw) / dw);
            uint32_t sb = 0, sg = 0, sr = 0, cnt = 0;
            int sy, sx;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > sw) sx1 = sw;
            for (sy = sy0; sy < sy1; sy++) {
                const uint8_t *srow = src + (size_t)sy * (size_t)sstride;
                for (sx = sx0; sx < sx1; sx++) {
                    sb += srow[sx * 3 + 0];
                    sg += srow[sx * 3 + 1];
                    sr += srow[sx * 3 + 2];
                    cnt++;
                }
            }
            if (cnt > 0) {
                drow[x * 3 + 0] = (uint8_t)((sb + (cnt >> 1)) / cnt);
                drow[x * 3 + 1] = (uint8_t)((sg + (cnt >> 1)) / cnt);
                drow[x * 3 + 2] = (uint8_t)((sr + (cnt >> 1)) / cnt);
            }
        }
    }

    img_loader_free(out);
    out->w = dw;
    out->h = dh;
    out->stride = dstride;
    out->bgr = buf;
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

typedef struct GalRateScanJob {
    HWND      hwnd;
    LONG      gen;
    int       count;
    wchar_t **paths;
    uint8_t  *ratings; /* 1..6 (rating 0..5 + 1) */
} GalRateScanJob;

static void gal_rate_scan_job_free(GalRateScanJob *job)
{
    int i;
    if (!job) return;
    if (job->paths) {
        for (i = 0; i < job->count; i++) free(job->paths[i]);
        free(job->paths);
    }
    free(job->ratings);
    free(job);
}

static DWORD WINAPI gal_rate_scan_thread(LPVOID param)
{
    GalRateScanJob *job = (GalRateScanJob *)param;
    int i;
    if (!job) return 0;
    for (i = 0; i < job->count; i++) {
        int r;
        if (g_app.gal_rate_scan_gen != job->gen) {
            gal_rate_scan_job_free(job);
            return 0;
        }
        r = (job->paths[i] && job->paths[i][0]) ? xmp_read_rating(job->paths[i]) : 0;
        if (r < 0) r = 0;
        if (r > 5) r = 5;
        job->ratings[i] = (uint8_t)(r + 1);
    }
    if (!PostMessageW(job->hwnd, WM_APP_RATING_READY, 0, (LPARAM)job)) {
        gal_rate_scan_job_free(job);
    }
    return 0;
}

static int gal_ratings_all_loaded(void)
{
    int i;
    if (g_app.zip_arc || !g_app.dir_entries) return 1;
    for (i = 0; i < g_app.dir_count; i++) {
        if (g_app.dir_entries[i].rating_val == 0)
            return 0;
    }
    return 1;
}

static void gal_start_rating_scan(HWND hwnd)
{
    GalRateScanJob *job;
    HANDLE th;
    int i, n = g_app.dir_count;
    if (g_app.zip_arc || n <= 0 || !g_app.dir_entries || g_app.gal_rate_scanning)
        return;
    if (gal_ratings_all_loaded())
        return;

    job = (GalRateScanJob *)calloc(1, sizeof(GalRateScanJob));
    if (!job) return;
    job->hwnd = hwnd;
    job->gen = InterlockedIncrement(&g_app.gal_rate_scan_gen);
    job->count = n;
    job->paths = (wchar_t **)calloc((size_t)n, sizeof(wchar_t *));
    job->ratings = (uint8_t *)calloc((size_t)n, sizeof(uint8_t));
    if (!job->paths || !job->ratings) {
        gal_rate_scan_job_free(job);
        return;
    }
    for (i = 0; i < n; i++) {
        if (g_app.dir_entries[i].path)
            job->paths[i] = _wcsdup(g_app.dir_entries[i].path);
    }
    g_app.gal_rate_scanning = 1;
    th = CreateThread(NULL, 0, gal_rate_scan_thread, job, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        g_app.gal_rate_scanning = 0;
        gal_rate_scan_job_free(job);
    }
}

static int dir_entry_get_rating_cached(int di)
{
    if (di < 0 || di >= g_app.dir_count || !g_app.dir_entries) return 0;
    if (g_app.zip_arc) return 0;
    if (g_app.dir_entries[di].rating_val == 0 || g_app.dir_entries[di].rating_val > 6) return -1; /* not loaded yet */
    return (int)g_app.dir_entries[di].rating_val - 1;
}

static int dir_entry_get_rating(int di)
{
    int r = dir_entry_get_rating_cached(di);
    return (r >= 0) ? r : 0;
}

static void update_title(void)
{
    wchar_t title[512];
    wchar_t rate_tag[16] = L"";
    if (!g_app.has_image) {
        SetWindowTextW(g_app.hwnd, L"PICathunder");
        return;
    }
    if (g_app.cur_rating > 0) {
        wchar_t stars[8];
        xmp_format_stars(g_app.cur_rating, stars, 8);
        _snwprintf(rate_tag, 15, L" [%ls]", stars);
        rate_tag[15] = L'\0';
    }
    if (g_app.zip_arc && g_app.zip_path[0]) {
        _snwprintf(title, 511, L"[\u66F8\u5EAB: %ls] %ls (%d/%d) [%dx%d]%ls%ls - PICathunder",
            basename_w(g_app.zip_path),
            get_display_name(),
            g_app.dir_index + 1,
            g_app.dir_count > 0 ? g_app.dir_count : 1,
            g_app.loaded.w, g_app.loaded.h,
            g_app.spread_showing_two ? L" [2P]" : L"",
            rate_tag);
    } else {
        _snwprintf(title, 511, L"%ls (%d/%d) [%dx%d]%ls%ls - PICathunder",
            get_display_name(),
            g_app.dir_index + 1,
            g_app.dir_count > 0 ? g_app.dir_count : 1,
            g_app.loaded.w, g_app.loaded.h,
            g_app.spread_showing_two ? L" [2P]" : L"",
            rate_tag);
    }
    title[511] = L'\0';
    SetWindowTextW(g_app.hwnd, title);
}

static void trigger_thunder_once(void)
{
    pic_thunder_free(&g_app.thunder);
    g_app.thunder_active = 0;

    if (g_app.has_image && g_app.loaded.bgr) {
        if (pic_thunder_init(&g_app.thunder, &g_app.loaded, g_app.num_colors)) {
            /* Restrict lightning scan range to currently visible vertical slice when zoomed in */
            if (g_app.hwnd && (!g_app.fit_mode || g_app.short_fit_active)) {
                RECT rc;
                GetClientRect(g_app.hwnd, &rc);
                int cw = rc.right - rc.left;
                int ch = rc.bottom - rc.top;
                int iw = g_app.loaded.w;
                int ih = g_app.loaded.h;
                if (cw > 0 && ch > 0 && iw > 0 && ih > 0) {
                    double z;
                    int dh, dy;
                    if (g_app.short_fit_active) {
                        double zx = (double)cw / (double)iw;
                        double zy = (double)ch / (double)ih;
                        double ty = (ch > 1) ? ((double)g_app.short_fit_my / (double)(ch - 1)) : 0.5;
                        if (ty < 0.0) ty = 0.0;
                        if (ty > 1.0) ty = 1.0;
                        z = (zx > zy) ? zx : zy;
                        if (z > 32.0) z = 32.0;
                        dh = (int)((double)ih * z + 0.5);
                        if (dh < 1) dh = 1;
                        dy = (dh > ch) ? -(int)((double)(dh - ch) * ty + 0.5) : ((ch - dh) / 2);
                    } else {
                        z = g_app.zoom;
                        dh = (int)((double)ih * z + 0.5);
                        if (dh < 1) dh = 1;
                        dy = (int)((double)ch * 0.5 + g_app.pan_y - (double)dh * 0.5 + 0.5);
                    }
                    {
                        int vy0 = (dy < 0) ? 0 : dy;
                        int vy1 = (dy + dh > ch) ? ch : (dy + dh);
                        if (vy1 > vy0) {
                            int sy0 = (int)(((double)(vy0 - dy) * (double)ih) / (double)dh);
                            int sy1 = (int)(((double)(vy1 - dy) * (double)ih) / (double)dh + 0.9999);
                            if (sy0 < 0) sy0 = 0;
                            if (sy1 > ih) sy1 = ih;
                            if (sy1 > sy0 && (sy0 > 0 || sy1 < ih)) {
                                pic_thunder_set_view_range(&g_app.thunder, sy0, sy1);
                            }
                        }
                    }
                }
            }
            g_app.thunder_last_ms = now_ms();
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

static void watch_update_for_current(void);
static void edit_cmp_clear(void);
static void edit_clear_undo(void);
static void fit_window_to_current_image(HWND hwnd);

static void refresh_cur_metadata(void)
{
    const wchar_t *stat_path = get_real_current_path();
    WIN32_FILE_ATTRIBUTE_DATA fad;
    g_app.cur_file_size = 0;
    memset(&g_app.cur_file_mtime, 0, sizeof(g_app.cur_file_mtime));
    if (g_app.zip_arc && g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count) {
        g_app.cur_file_size = g_app.dir_entries[g_app.dir_index].size;
        memset(&g_app.cur_exif, 0, sizeof(g_app.cur_exif));
        g_app.cur_rating = 0;
    } else if (GetFileAttributesExW(stat_path, GetFileExInfoStandard, &fad)) {
        g_app.cur_file_size = ((uint64_t)fad.nFileSizeHigh << 32) | (uint64_t)fad.nFileSizeLow;
        g_app.cur_file_mtime = fad.ftLastWriteTime;
        g_app.cur_rating = xmp_read_rating(stat_path);
        if (g_app.info_overlay)
            fx_read_jpeg_exif(stat_path, &g_app.cur_exif);
        else
            memset(&g_app.cur_exif, 0, sizeof(g_app.cur_exif));
    } else {
        g_app.cur_rating = 0;
    }
}

static int load_image_file(const wchar_t *path, int rebuild_dir)
{
    LoadedImage tmp;
    const wchar_t *load_path = path;
    int just_opened_archive = 0;
    int used_preview = 0;

    /* If user opens an archive file directly, browse pages inside it */
    if (rebuild_dir && is_zip_ext_w(path)) {
        if (g_app.hwnd && IsWindow(g_app.hwnd)) {
            wcsncpy(g_app.loading_msg, L_(L"\u66F8\u5EAB\u3092\u8AAD\u307F\u8FBC\u307F\u4E2D...", L"Loading archive..."), 95);
            InvalidateRect(g_app.hwnd, NULL, FALSE);
            UpdateWindow(g_app.hwnd);
        }
        if (open_zip_archive_list(path)) {
            int i, loaded_ok = 0;
            for (i = 0; i < g_app.dir_count; i++) {
                if (img_cache_load(g_app.dir_entries[i].path, &tmp)) {
                    load_path = g_app.dir_entries[i].path;
                    loaded_ok = 1;
                    break;
                }
            }
            g_app.loading_msg[0] = L'\0';
            if (!loaded_ok) {
                close_active_zip();
                build_dir_list(path);
                return 0;
            }
            rebuild_dir = 0;
            just_opened_archive = 1;
            goto loaded_image_ok;
        }
        g_app.loading_msg[0] = L'\0';
    } else if (rebuild_dir && wcsncmp(path, L"zip://", 6) != 0) {
        close_active_zip();
    }

    /* FlyPhotos-style instant display: on RAM miss during rapid navigation,
       show cached thumbnail immediately and swap in full-res asynchronously. */
    if (!rebuild_dir && !g_app.zip_arc && !g_app.spread_mode &&
        !g_app.thunder_enabled && !g_app.fit_window_to_image &&
        !is_zip_ext_w(load_path)) {
        if (img_cache_get(load_path, &tmp)) {
            goto loaded_image_ok;
        }
        if (img_cache_get_thumb(load_path, &tmp)) {
            used_preview = 1;
            goto loaded_image_ok;
        }
    }

    if (startup_preload_take(load_path, &tmp)) {
        goto loaded_image_ok;
    }

    if (!img_cache_get(load_path, &tmp)) {
        if (g_app.hwnd && IsWindow(g_app.hwnd) && g_app.has_image) {
            wcsncpy(g_app.loading_msg, L_(L"\u8AAD\u307F\u8FBC\u307F\u4E2D...", L"Loading..."), 95);
            InvalidateRect(g_app.hwnd, NULL, FALSE);
            UpdateWindow(g_app.hwnd);
        }
        if (!img_cache_load(load_path, &tmp)) {
            g_app.loading_msg[0] = L'\0';
            return 0;
        }
        g_app.loading_msg[0] = L'\0';
    }

loaded_image_ok:
    if (rebuild_dir) {
        if (g_app.startup_defer_dir && !g_app.spread_mode && !g_app.zip_arc &&
            wcsncmp(load_path, L"zip://", 6) != 0) {
            seed_single_dir_entry(load_path);
            start_async_dir_scan(load_path);
        } else {
            build_dir_list(load_path);
        }
    }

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

    /* Manga 2-page spread composition (skip if cover is single-page, or current/next page is landscape) */
    g_app.spread_showing_two = 0;
    if (g_app.spread_mode && tmp.w <= tmp.h &&
        !(g_app.cover_single_page && g_app.dir_index == 0) &&
        g_app.dir_index >= 0 && g_app.dir_index + 1 < g_app.dir_count) {
        LoadedImage next_img;
        if (img_cache_load(g_app.dir_entries[g_app.dir_index + 1].path, &next_img)) {
            if (next_img.w <= next_img.h) {
                LoadedImage t_a, t_b, combined;
                const LoadedImage *pa = &tmp, *pb = &next_img;
                int has_ta = 0, has_tb = 0;
                if (g_app.auto_trim_margins && !g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE) {
                    if (trim_white_margins_copy(&tmp, &t_a)) { pa = &t_a; has_ta = 1; }
                    if (trim_white_margins_copy(&next_img, &t_b)) { pb = &t_b; has_tb = 1; }
                }
                if (compose_spread_images(pa, pb, g_app.manga_rtl, &combined)) {
                    img_loader_free(&tmp);
                    tmp = combined;
                    g_app.spread_showing_two = 1;
                }
                if (has_ta) img_loader_free(&t_a);
                if (has_tb) img_loader_free(&t_b);
            }
            img_loader_free(&next_img);
        }
    }
    if (!g_app.spread_showing_two && g_app.auto_trim_margins &&
        !g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE && !used_preview) {
        LoadedImage trimmed;
        if (trim_white_margins_copy(&tmp, &trimmed)) {
            img_loader_free(&tmp);
            tmp = trimmed;
        }
    }

    pic_thunder_free(&g_app.thunder);
    img_loader_free_anim(&g_app.anim);
    g_app.anim_frame = 0;
    g_app.anim_next_ms = 0.0;
    g_app.anim_paused = 0;
    img_loader_free(&g_app.loaded);
    edit_clear_undo();
    edit_cmp_clear();
    g_app.straighten_mode = 0;
    g_app.straighten_dragging = 0;
    g_app.edit_tool = EDIT_TOOL_NONE;
    g_app.edit_dragging = 0;
    g_app.crop_drag_mode = 0;

    g_app.loaded = tmp;
    g_app.has_image = 1;
    g_app.img_ver++;
    if (g_app.use_d2d && !g_app.spread_showing_two && !g_app.auto_trim_margins && !used_preview)
        d2d_renderer_promote_preuploaded(load_path, g_app.img_ver);
    g_app.loaded_is_preview = used_preview;
    if (used_preview) {
        wcsncpy(g_app.pending_full_path, load_path, MAX_PATH * 2 - 1);
        g_app.pending_full_path[MAX_PATH * 2 - 1] = L'\0';
        img_cache_request_urgent(load_path);
    } else {
        g_app.pending_full_path[0] = L'\0';
        img_cache_cancel_urgent();
    }

    /* Native animated GIF / multi-frame WebP playback via WIC */
    if (!g_app.spread_showing_two && img_loader_load_anim(load_path, MAX_IMAGE_DIM, &g_app.anim) &&
        g_app.anim.frame_count >= 2 && g_app.anim.w > 0 && g_app.anim.h > 0) {
        size_t fbytes = (size_t)g_app.anim.stride * (size_t)g_app.anim.h;
        uint8_t *copy = (uint8_t *)malloc(fbytes);
        if (copy) {
            memcpy(copy, g_app.anim.frames[0].bgr, fbytes);
            img_loader_free(&g_app.loaded);
            g_app.loaded.w = g_app.anim.w;
            g_app.loaded.h = g_app.anim.h;
            g_app.loaded.stride = g_app.anim.stride;
            g_app.loaded.bgr = copy;
            _snwprintf(g_app.loaded.source_info, 127, L"WIC Anim (%df)", g_app.anim.frame_count);
            g_app.loaded.source_info[127] = L'\0';
            g_app.loaded_is_preview = 0;
            g_app.pending_full_path[0] = L'\0';
            g_app.anim_frame = 0;
            g_app.anim_paused = 0;
            g_app.anim_next_ms = now_ms() + (double)g_app.anim.frames[0].delay_ms;
            g_app.img_ver++;
        } else {
            img_loader_free_anim(&g_app.anim);
        }
    }

    if (g_app.rapid_nav_active) {
        /* Skip per-image disk I/O (stat / XMP / EXIF) while key-repeat flipping; refresh once it settles */
        g_app.meta_pending = 1;
        g_app.cur_rating = 0;
    } else {
        refresh_cur_metadata();
    }

    rebuild_fx_buffer();
    reset_view_transform();
    if (g_app.flip_active) {
        g_app.flip_start_ms = now_ms();
        g_app.flip_cur_style = (g_app.page_flip_style == 5)
            ? (int)((GetTickCount() / 17u) % 5u)
            : g_app.page_flip_style;
    }
    start_or_skip_thunder();
    schedule_prefetch();

    update_title();
    watch_update_for_current();
    fit_window_to_current_image(g_app.hwnd);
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
        g_app.arc_prompt_active   = 1;
        g_app.arc_prompt_dir      = dir;
        g_app.arc_prompt_open_end = open_at_end;
        g_app.arc_prompt_tick     = GetTickCount64();
        wcsncpy(g_app.arc_prompt_path, target_path, MAX_PATH * 2 - 1);
        g_app.arc_prompt_path[MAX_PATH * 2 - 1] = L'\0';
        InvalidateRect(g_app.hwnd, NULL, FALSE);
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
        _snwprintf(msg, 511, L_(L"%ls: %ls (%d\u30DA\u30FC\u30B8)", L"%ls: %ls (%d pages)"),
            dir > 0 ? L_(L"\u6B21\u306E\u66F8\u5EAB", L"Next archive") : L_(L"\u524D\u306E\u66F8\u5EAB", L"Prev archive"),
            basename_w(target_path), g_app.dir_count);
        msg[511] = L'\0';
        show_toast(msg);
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

static int is_nav_repeat_key(WPARAM vk)
{
    return (vk == VK_RIGHT || vk == VK_LEFT || vk == VK_SPACE || vk == VK_BACK ||
            vk == VK_NEXT  || vk == VK_PRIOR);
}

static int nav_keyup_pending(HWND hwnd, WPARAM vk)
{
    MSG m;
    if (PeekMessageW(&m, hwnd, WM_KEYUP, WM_KEYUP, PM_NOREMOVE))
        return m.wParam == vk;
    return 0;
}

static void flush_nav_keydown_queue(HWND hwnd, WPARAM only_vk)
{
    MSG qmsg;
    while (PeekMessageW(&qmsg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_NOREMOVE)) {
        if ((only_vk ? (qmsg.wParam == only_vk) : is_nav_repeat_key(qmsg.wParam))) {
            PeekMessageW(&qmsg, hwnd, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE);
        } else {
            break;
        }
    }
    while (PeekMessageW(&qmsg, hwnd, WM_CHAR, WM_CHAR, PM_NOREMOVE)) {
        if (qmsg.wParam == L' ' || qmsg.wParam == L'\b') {
            PeekMessageW(&qmsg, hwnd, WM_CHAR, WM_CHAR, PM_REMOVE);
        } else {
            break;
        }
    }
}

static void navigate_dir_ex(int delta, int force_single)
{
    int step = 1;
    int target;
    int tried = 0;

    apply_async_dir_scan(1);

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

    {
        double now = now_ms();
        g_app.last_nav_dir = (delta >= 0) ? 1 : -1;
        if (now - g_app.last_nav_ms < 250.0)
            g_app.rapid_nav_active = 1;
        g_app.last_nav_ms = now;
    }
    save_flip_snapshot(delta > 0 ? 1 : -1);
    if (target < 0) target = (g_app.dir_index == 0) ? (g_app.dir_count - 1) : 0;
    if (target >= g_app.dir_count) target = 0;

    while (tried < g_app.dir_count) {
        if (load_image_file(g_app.dir_entries[target].path, 0)) {
            /* Force immediate paint and drop all buffered auto-repeat nav keydowns */
            UpdateWindow(g_app.hwnd);
            flush_nav_keydown_queue(g_app.hwnd, 0);
            return;
        }
        target = (target + (delta > 0 ? 1 : -1) + g_app.dir_count) % g_app.dir_count;
        tried++;
    }
}

static void navigate_dir(int delta)
{
    navigate_dir_ex(delta, 0);
}

static void tour_stop(void);
static void multi_stop(void);

static void edit_cmp_clear(void)
{
    img_loader_free(&g_app.edit_orig_img);
    g_app.edit_cmp_active = 0;
    g_app.edit_cmp_loupe = 0;
    g_app.edit_cmp_loupe_src = 0;
    g_app.edit_cmp_hover_btn = -1;
}

static void edit_cmp_enter(void)
{
    if (!g_app.has_image || !g_app.loaded.bgr) return;
    if (!g_app.edit_orig_img.bgr) {
        img_edit_clone(&g_app.loaded, &g_app.edit_orig_img);
    }
    g_app.gal_active = 0;
    g_app.slide_active = 0;
    tour_stop();
    multi_stop();
    g_app.edit_cmp_active = 1;
    g_app.edit_cmp_loupe = 0;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void edit_clear_redo(void)
{
    int i;
    for (i = 0; i < g_app.redo_cnt; i++)
        img_loader_free(&g_app.redo_stack[i]);
    g_app.redo_cnt = 0;
}

static void edit_clear_undo(void)
{
    int i;
    for (i = 0; i < g_app.undo_cnt; i++)
        img_loader_free(&g_app.undo_stack[i]);
    g_app.undo_cnt = 0;
    edit_clear_redo();
}

static void edit_cmp_exit(int apply)
{
    if (!apply && g_app.edit_orig_img.bgr) {
        img_loader_free(&g_app.loaded);
        g_app.loaded = g_app.edit_orig_img;
        memset(&g_app.edit_orig_img, 0, sizeof(g_app.edit_orig_img));
        edit_clear_undo();
        g_app.img_ver++;
        rebuild_fx_buffer();
        reset_view_transform();
        show_toast(L"\u7DE8\u96C6\u3092\u7834\u68C4\u3057\u3066\u5143\u306E\u753B\u50CF\u306B\u623B\u3057\u307E\u3057\u305F");
    } else if (apply) {
        show_toast(L"\u7DE8\u96C6\u3092\u78BA\u5B9A\u3057\u307E\u3057\u305F (Ctrl+S\u3067\u4FDD\u5B58\u53EF\u80FD)");
    }
    edit_cmp_clear();
    update_title();
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void edit_push_undo(void)
{
    LoadedImage snap;
    if (!g_app.has_image || !g_app.loaded.bgr) return;
    if (!g_app.edit_orig_img.bgr) {
        img_edit_clone(&g_app.loaded, &g_app.edit_orig_img);
    }
    edit_clear_redo();
    memset(&snap, 0, sizeof(snap));
    if (!img_edit_clone(&g_app.loaded, &snap))
        return;
    if (g_app.undo_cnt >= EDIT_UNDO_MAX) {
        img_loader_free(&g_app.undo_stack[0]);
        memmove(&g_app.undo_stack[0], &g_app.undo_stack[1], (size_t)(EDIT_UNDO_MAX - 1) * sizeof(LoadedImage));
        g_app.undo_cnt = EDIT_UNDO_MAX - 1;
    }
    g_app.undo_stack[g_app.undo_cnt++] = snap;
}

static void edit_finish(const wchar_t *toast_msg, int reset_view)
{
    pic_thunder_free(&g_app.thunder);
    g_app.thunder_active = 0;
    g_app.img_ver++;
    if (reset_view) reset_view_transform();
    rebuild_fx_buffer();
    if (g_app.edit_tool == EDIT_TOOL_NONE && g_app.edit_orig_img.bgr) {
        g_app.edit_cmp_active = 1;
        g_app.gal_active = 0;
        g_app.slide_active = 0;
    }
    update_title();
    if (toast_msg) show_toast(toast_msg);
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void edit_undo(void)
{
    wchar_t msg[64];
    if (g_app.undo_cnt <= 0 || !g_app.undo_stack[g_app.undo_cnt - 1].bgr) {
        show_toast(L"\u623B\u305B\u308B\u7DE8\u96C6\u5C65\u6B74\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    if (g_app.has_image && g_app.loaded.bgr) {
        if (g_app.redo_cnt >= EDIT_UNDO_MAX) {
            img_loader_free(&g_app.redo_stack[0]);
            memmove(&g_app.redo_stack[0], &g_app.redo_stack[1], (size_t)(EDIT_UNDO_MAX - 1) * sizeof(LoadedImage));
            g_app.redo_cnt = EDIT_UNDO_MAX - 1;
        }
        g_app.redo_stack[g_app.redo_cnt++] = g_app.loaded;
        memset(&g_app.loaded, 0, sizeof(g_app.loaded));
    } else {
        img_loader_free(&g_app.loaded);
    }
    g_app.loaded = g_app.undo_stack[--g_app.undo_cnt];
    memset(&g_app.undo_stack[g_app.undo_cnt], 0, sizeof(LoadedImage));
    _snwprintf(msg, 63, L"\u5143\u306B\u623B\u3057\u307E\u3057\u305F (\u6B8B\u308A %d)", g_app.undo_cnt);
    msg[63] = L'\0';
    edit_finish(msg, 0);
}

static void edit_redo(void)
{
    wchar_t msg[64];
    if (g_app.redo_cnt <= 0 || !g_app.redo_stack[g_app.redo_cnt - 1].bgr) {
        show_toast(L"\u3084\u308A\u76F4\u305B\u308B\u5C65\u6B74\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    if (g_app.has_image && g_app.loaded.bgr) {
        if (g_app.undo_cnt >= EDIT_UNDO_MAX) {
            img_loader_free(&g_app.undo_stack[0]);
            memmove(&g_app.undo_stack[0], &g_app.undo_stack[1], (size_t)(EDIT_UNDO_MAX - 1) * sizeof(LoadedImage));
            g_app.undo_cnt = EDIT_UNDO_MAX - 1;
        }
        g_app.undo_stack[g_app.undo_cnt++] = g_app.loaded;
        memset(&g_app.loaded, 0, sizeof(g_app.loaded));
    } else {
        img_loader_free(&g_app.loaded);
    }
    g_app.loaded = g_app.redo_stack[--g_app.redo_cnt];
    memset(&g_app.redo_stack[g_app.redo_cnt], 0, sizeof(LoadedImage));
    _snwprintf(msg, 63, L"\u3084\u308A\u76F4\u3057\u307E\u3057\u305F (\u6B8B\u308A %d)", g_app.redo_cnt);
    msg[63] = L'\0';
    edit_finish(msg, 0);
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
        g_app.edit_cmp_active = 0;
        edit_init_crop_box();
        g_app.crop_angle_deg = 0.0;
        if (g_app.crop_x1 > g_app.crop_x0 && g_app.crop_y1 > g_app.crop_y0)
            g_app.crop_aspect_ratio = (double)(g_app.crop_x1 - g_app.crop_x0) / (double)(g_app.crop_y1 - g_app.crop_y0);
        show_toast(L"\u30C8\u30EA\u30DF\u30F3\u30B0: \u77E2\u5370=1px\u79FB\u52D5 / Ctrl+\u77E2\u5370=\u30B5\u30A4\u30BA / Ctrl+\u30C9\u30E9\u30C3\u30B0=\u56DE\u8EE2 / Enter=\u5B9F\u884C");
    } else if (tool == EDIT_TOOL_STRAIGHTEN) {
        g_app.edit_cmp_active = 0;
        show_toast(L"\u6C34\u5E73\u30FB\u5782\u76F4\u306B\u3057\u305F\u3044\u8F2A\u90ED\u306B\u6CBF\u3063\u3066\u7DDA\u3092\u30C9\u30E9\u30C3\u30B0 [Esc:\u30AD\u30E3\u30F3\u30BB\u30EB]");
    } else if (tool >= EDIT_TOOL_LINE) {
        g_app.edit_cmp_active = 0;
    } else if (tool == EDIT_TOOL_NONE && g_app.edit_orig_img.bgr) {
        g_app.edit_cmp_active = 1;
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void crop_apply_aspect_preset(double ar)
{
    int x0 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1;
    int y0 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1;
    int x1 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x1 : g_app.crop_x0;
    int y1 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y1 : g_app.crop_y0;
    int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    int w = x1 - x0;
    int nw = w, nh = (int)((double)w / ar + 0.5);
    if (nh > g_app.loaded.h) {
        nh = g_app.loaded.h;
        nw = (int)((double)nh * ar + 0.5);
    }
    if (nw > g_app.loaded.w) {
        nw = g_app.loaded.w;
        nh = (int)((double)nw / ar + 0.5);
    }
    if (nw < 2) nw = 2;
    if (nh < 2) nh = 2;
    x0 = cx - nw / 2; y0 = cy - nh / 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 + nw > g_app.loaded.w) x0 = g_app.loaded.w - nw;
    if (y0 + nh > g_app.loaded.h) y0 = g_app.loaded.h - nh;
    g_app.crop_x0 = x0; g_app.crop_y0 = y0;
    g_app.crop_x1 = x0 + nw; g_app.crop_y1 = y0 + nh;
    g_app.crop_aspect_ratio = ar;
    g_app.crop_lock_aspect = 1;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void crop_apply_size_preset(int pw, int ph)
{
    int x0 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1;
    int y0 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1;
    int x1 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x1 : g_app.crop_x0;
    int y1 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y1 : g_app.crop_y0;
    int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    if (pw > g_app.loaded.w) pw = g_app.loaded.w;
    if (ph > g_app.loaded.h) ph = g_app.loaded.h;
    if (pw < 2) pw = 2;
    if (ph < 2) ph = 2;
    x0 = cx - pw / 2; y0 = cy - ph / 2;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 + pw > g_app.loaded.w) x0 = g_app.loaded.w - pw;
    if (y0 + ph > g_app.loaded.h) y0 = g_app.loaded.h - ph;
    g_app.crop_x0 = x0; g_app.crop_y0 = y0;
    g_app.crop_x1 = x0 + pw; g_app.crop_y1 = y0 + ph;
    g_app.crop_aspect_ratio = (double)pw / (double)ph;
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void crop_open_rect_dialog(HWND hwnd)
{
    int cx = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1;
    int cy = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1;
    int cw_i = abs(g_app.crop_x1 - g_app.crop_x0);
    int ch_i = abs(g_app.crop_y1 - g_app.crop_y0);
    if (img_edit_crop_rect_dialog(hwnd, g_app.loaded.w, g_app.loaded.h, &cx, &cy, &cw_i, &ch_i)) {
        g_app.crop_x0 = cx; g_app.crop_y0 = cy;
        g_app.crop_x1 = cx + cw_i; g_app.crop_y1 = cy + ch_i;
        if (ch_i > 0) g_app.crop_aspect_ratio = (double)cw_i / (double)ch_i;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void crop_show_preset_menu(HWND hwnd, int sx, int sy)
{
    HMENU hm = CreatePopupMenu();
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_1_1,       L"\u6BD4\u7387 1:1 (\u6B63\u65B9\u5F62)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_3_2,       L"\u6BD4\u7387 3:2 (\u5199\u771F)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_4_3,       L"\u6BD4\u7387 4:3");
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_16_9,      L"\u6BD4\u7387 16:9 (\u30EF\u30A4\u30C9)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_2_3,       L"\u6BD4\u7387 2:3 (\u7E26\u5199\u771F)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_AR_9_16,      L"\u6BD4\u7387 9:16 (\u7E26\u30EF\u30A4\u30C9)");
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hm, MF_STRING, IDM_CROP_SZ_640x400,   L"\u30B5\u30A4\u30BA 640 x 400 (PC-98 / X68k)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_SZ_640x480,   L"\u30B5\u30A4\u30BA 640 x 480 (VGA)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_SZ_800x600,   L"\u30B5\u30A4\u30BA 800 x 600 (SVGA)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_SZ_1280x720,  L"\u30B5\u30A4\u30BA 1280 x 720 (HD)");
    AppendMenuW(hm, MF_STRING, IDM_CROP_SZ_1920x1080, L"\u30B5\u30A4\u30BA 1920 x 1080 (FullHD)");
    TrackPopupMenu(hm, TPM_LEFTALIGN | TPM_TOPALIGN, sx, sy, 0, hwnd, NULL);
    DestroyMenu(hm);
}

static void edit_commit_crop(void)
{
    int x0 = g_app.crop_x0, y0 = g_app.crop_y0;
    int x1 = g_app.crop_x1, y1 = g_app.crop_y1;
    int ok;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x1 - x0 < 2 || y1 - y0 < 2) return;

    edit_push_undo();
    if (fabs(g_app.crop_angle_deg) >= 0.05) {
        ok = img_edit_crop_rotated(&g_app.loaded,
            ((double)x0 + (double)x1) * 0.5,
            ((double)y0 + (double)y1) * 0.5,
            x1 - x0, y1 - y0, g_app.crop_angle_deg);
    } else {
        ok = img_edit_crop(&g_app.loaded, x0, y0, x1, y1);
    }
    if (ok) {
        wchar_t msg[128];
        g_app.edit_tool = EDIT_TOOL_NONE;
        g_app.crop_drag_mode = 0;
        g_app.crop_angle_deg = 0.0;
        _snwprintf(msg, 127, L"\u5207\u308A\u629C\u304D: %dx%d (Ctrl+Z\u3067\u623B\u3059)", g_app.loaded.w, g_app.loaded.h);
        msg[127] = L'\0';
        edit_finish(msg, 1);
    }
}

static void modal_begin(HWND hwnd);
static void modal_end(HWND hwnd);

static void edit_pick_color(void)
{
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_app.hwnd;
    cc.rgbResult = g_app.edit_color;
    cc.lpCustColors = g_app.edit_custom_colors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    modal_begin(g_app.hwnd);
    if (ChooseColorW(&cc)) {
        g_app.edit_color = cc.rgbResult;
        InvalidateRect(g_app.hwnd, NULL, FALSE);
    }
    modal_end(g_app.hwnd);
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

/* -------------------------------------------------------------------------
 * Dynamic Windows Ink / Stylus Pen (WM_POINTER) Support (Win8/10/11+)
 * ------------------------------------------------------------------------- */
#ifndef WM_POINTERUPDATE
#define WM_POINTERUPDATE         0x0245
#define WM_POINTERDOWN           0x0246
#define WM_POINTERUP             0x0247
#define WM_POINTERCAPTURECHANGED 0x024C
#endif
#define PICA_PT_TOUCH            2u
#define PICA_PT_PEN              3u
#define PICA_PEN_FLAG_INVERTED   0x00000002u
#define PICA_PEN_FLAG_ERASER     0x00000004u
#define PICA_PEN_MASK_PRESSURE   0x00000001u

typedef struct PicaPointerInfo {
    DWORD  pointerType;
    UINT32 pointerId;
    UINT32 frameId;
    UINT32 pointerFlags;
    HANDLE sourceDevice;
    HWND   hwndTarget;
    POINT  ptPixelLocation;
    POINT  ptHimetricLocation;
    POINT  ptPixelLocationRaw;
    POINT  ptHimetricLocationRaw;
    DWORD  dwTime;
    UINT32 historyCount;
    INT32  InputData;
    DWORD  dwKeyStates;
    UINT64 PerformanceCount;
    INT32  ButtonChangeType;
} PicaPointerInfo;

typedef struct PicaPointerPenInfo {
    PicaPointerInfo pointerInfo;
    UINT32 penFlags;
    UINT32 penMask;
    UINT32 pressure;
    UINT32 rotation;
    INT32  tiltX;
    INT32  tiltY;
} PicaPointerPenInfo;

typedef BOOL (WINAPI *GetPointerType_fn)(UINT32, DWORD *);
typedef BOOL (WINAPI *GetPointerPenInfo_fn)(UINT32, PicaPointerPenInfo *);

static int pica_query_pointer_type(UINT32 pid, DWORD *out_type)
{
    static int init = 0;
    static GetPointerType_fn fn = NULL;
    if (!init) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) fn = (GetPointerType_fn)GetProcAddress(u32, "GetPointerType");
        init = 1;
    }
    if (!fn) return 0;
    return fn(pid, out_type) ? 1 : 0;
}

static int pica_query_pen_info(UINT32 pid, PicaPointerPenInfo *out_info)
{
    static int init = 0;
    static GetPointerPenInfo_fn fn = NULL;
    if (!init) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) fn = (GetPointerPenInfo_fn)GetProcAddress(u32, "GetPointerPenInfo");
        init = 1;
    }
    if (!fn) return 0;
    memset(out_info, 0, sizeof(*out_info));
    return fn(pid, out_info) ? 1 : 0;
}

static double pica_pen_radius_from_pressure(const PicaPointerPenInfo *pi, int is_eraser)
{
    double base_r = (g_app.edit_thickness > 1 ? (double)g_app.edit_thickness : 2.0) * 0.5;
    double norm = 0.75;
    if (is_eraser) base_r *= 1.8;
    if (pi && (pi->penMask & PICA_PEN_MASK_PRESSURE)) {
        norm = (double)pi->pressure / 1024.0;
        if (norm < 0.05) norm = 0.05;
        if (norm > 1.0) norm = 1.0;
    }
    return base_r * (0.25 + 1.15 * norm);
}

static void handle_ebar_click(int btn)
{
    switch (btn) {
    case EBAR_CROP:   edit_set_tool(EDIT_TOOL_CROP); break;
    case EBAR_TILT:   edit_set_tool(EDIT_TOOL_STRAIGHTEN); break;
    case EBAR_LINE:   edit_set_tool(EDIT_TOOL_LINE); break;
    case EBAR_ARROW:  edit_set_tool(EDIT_TOOL_ARROW); break;
    case EBAR_PEN:    edit_set_tool(EDIT_TOOL_PEN); break;
    case EBAR_ERASER: edit_set_tool(EDIT_TOOL_ERASER); break;
    case EBAR_RECT:   edit_set_tool(EDIT_TOOL_FILL_RECT); break;
    case EBAR_MOSAIC: edit_set_tool(EDIT_TOOL_MOSAIC); break;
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
    case EBAR_REDO: edit_redo(); break;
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

static void edit_border_prompt(void)
{
    static int last_px = 2;
    static COLORREF last_col = RGB(0, 0, 0);
    int ok;

    if (!g_app.has_image || !g_app.loaded.bgr) return;
    modal_begin(g_app.hwnd);
    ok = img_edit_border_dialog(g_app.hwnd, &last_px, &last_col);
    modal_end(g_app.hwnd);
    if (ok) {
        edit_push_undo();
        if (img_edit_add_border(&g_app.loaded, last_px, last_col)) {
            wchar_t msg[96];
            _snwprintf(msg, 95, L"\u67A0\u30FB\u4F59\u767D\u3092\u8FFD\u52A0\u3057\u307E\u3057\u305F (%dpx)", last_px);
            msg[95] = L'\0';
            edit_finish(msg, 1);
        }
    }
}

static void edit_save_as_dialog(void)
{
    static int last_jpg_q = 92;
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

    modal_begin(g_app.hwnd);
    if (GetSaveFileNameW(&ofn)) {
        int do_save = 1;
        const wchar_t *ext = wcsrchr(buf, L'.');
        if (ext && (_wcsicmp(ext, L".jpg") == 0 || _wcsicmp(ext, L".jpeg") == 0 || _wcsicmp(ext, L".jpe") == 0)) {
            if (!img_edit_jpeg_quality_dialog(g_app.hwnd, &last_jpg_q))
                do_save = 0;
        }
        if (do_save) {
            if (img_edit_save_file(&g_app.loaded, buf, last_jpg_q)) {
                wchar_t msg[128];
                _snwprintf(msg, 127, L"\u4FDD\u5B58\u3057\u307E\u3057\u305F: %ls", basename_w(buf));
                msg[127] = L'\0';
                show_toast(msg);
            } else {
                show_toast(L"\u4FDD\u5B58\u306B\u5931\u6557\u3057\u307E\u3057\u305F");
            }
        }
    }
    modal_end(g_app.hwnd);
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

static void fit_window_to_scaled_size(HWND hwnd, int img_w, int img_h, int clamp_work_pct);

static void zoom_at_point(int mx, int my, double factor)
{
    RECT rc;
    int cw, ch, eff_w, eff_h, tree_ox;
    double old_z, new_z, rel_x, rel_y;

    if (!g_app.has_image) return;
    GetClientRect(g_app.hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    eff_w = (cw - tree_ox > 64) ? (cw - tree_ox) : cw;
    {
        int top_oy = view_top_offset();
        eff_h = (ch - top_oy > 64) ? (ch - top_oy) : ch;
    }

    old_z = g_app.fit_mode ? calc_fit_zoom(eff_w, eff_h, g_app.loaded.w, g_app.loaded.h) : g_app.zoom;
    new_z = old_z * factor;
    if (new_z < 0.08) new_z = 0.08;
    if (new_z > 32.0) new_z = 32.0;

    /* In Susie/ViX fit-window mode, shrink/grow the window to hug the scaled image */
    if (is_fitwin_image_only()) {
        HMONITOR hMon = MonitorFromWindow(g_app.hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi;
        RECT test_wr;
        int work_w, work_h, target_w, target_h, ww, wh;
        int top_oy = view_top_offset();
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(hMon, &mi)) mi.rcWork = g_app.mon_rect;
        work_w = mi.rcWork.right - mi.rcWork.left;
        work_h = mi.rcWork.bottom - mi.rcWork.top;

        target_w = (int)((double)g_app.loaded.w * new_z + 0.5);
        target_h = (int)((double)g_app.loaded.h * new_z + 0.5);
        SetRect(&test_wr, 0, 0, target_w + tree_ox, target_h + top_oy);
        AdjustWindowRectEx(&test_wr, (DWORD)GetWindowLongPtrW(g_app.hwnd, GWL_STYLE), FALSE,
                           (DWORD)GetWindowLongPtrW(g_app.hwnd, GWL_EXSTYLE));
        ww = test_wr.right - test_wr.left;
        wh = test_wr.bottom - test_wr.top;

        if (ww <= work_w && wh <= work_h && target_w >= 120 && target_h >= 90) {
            fit_window_to_scaled_size(g_app.hwnd, target_w, target_h, 100);
            InvalidateRect(g_app.hwnd, NULL, FALSE);
            return;
        }
    }

    rel_x = (double)mx - ((double)tree_ox + (double)eff_w * 0.5 + g_app.pan_x);
    rel_y = (double)my - ((double)view_top_offset() + (double)eff_h * 0.5 + g_app.pan_y);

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

static LRESULT CALLBACK dim_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        if (g_app.hwnd && IsWindow(g_app.hwnd)) {
            SetForegroundWindow(g_app.hwnd);
            return SendMessageW(g_app.hwnd, msg, wParam, lParam);
        }
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONUP:
    case WM_MOUSEWHEEL:
    case WM_XBUTTONDOWN:
    case WM_DROPFILES:
    case 0x0119: /* WM_GESTURE */
        if (g_app.hwnd && IsWindow(g_app.hwnd))
            return SendMessageW(g_app.hwnd, msg, wParam, lParam);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static int g_in_sync_dim = 0;

static void hide_dim_window(HWND hwnd)
{
    (void)hwnd;
    if (g_app.hwnd_dim && IsWindow(g_app.hwnd_dim)) {
        ShowWindow(g_app.hwnd_dim, SW_HIDE);
    }
}

static void sync_dim_window_zorder(HWND hwnd)
{
    if (g_in_sync_dim) return;
    if (!g_app.alpha_layer_active || !g_app.hwnd_dim || !IsWindow(g_app.hwnd_dim))
        return;
    if (g_app.popup_menu_open)
        return;
    if (g_app.modal_dialog_open || g_app.win_inactive || !IsWindowVisible(hwnd) || IsIconic(hwnd) ||
        g_app.filer_active || g_app.gal_active || g_app.tour_active || g_app.edit_cmp_active) {
        hide_dim_window(hwnd);
        return;
    }
    g_in_sync_dim = 1;
    SetWindowPos(g_app.hwnd_dim, hwnd,
        g_app.mon_rect.left, g_app.mon_rect.top,
        g_app.mon_rect.right - g_app.mon_rect.left,
        g_app.mon_rect.bottom - g_app.mon_rect.top,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_in_sync_dim = 0;
}

static void modal_begin(HWND hwnd)
{
    g_app.modal_dialog_open = 1;
    hide_dim_window(hwnd);
    if (hwnd && IsWindow(hwnd) && g_app.always_on_top) {
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static void modal_end(HWND hwnd)
{
    g_app.modal_dialog_open = 0;
    if (hwnd && IsWindow(hwnd) && g_app.always_on_top) {
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    if (hwnd && IsWindow(hwnd))
        sync_dim_window_zorder(hwnd);
}

static void init_touch_gestures_for_hwnd(HWND hwnd);

static void apply_backdrop_window_state(HWND hwnd)
{
    int want_alpha = (g_app.backdrop_mode == BACKDROP_ALPHA && !g_app.windowed_mode);
    int keep_layered = (!g_app.windowed_mode && !g_app.use_d2d);
    LONG_PTR ex;

    if (!hwnd || !IsWindow(hwnd))
        return;

    if (want_alpha) {
        d2d_renderer_discard_target();
        if (!g_app.hwnd_dim || !IsWindow(g_app.hwnd_dim)) {
            g_app.hwnd_dim = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                L"PicathunderDimClass", L"",
                WS_POPUP,
                g_app.mon_rect.left, g_app.mon_rect.top,
                g_app.mon_rect.right - g_app.mon_rect.left,
                g_app.mon_rect.bottom - g_app.mon_rect.top,
                NULL, NULL, GetModuleHandleW(NULL), NULL);
            if (g_app.hwnd_dim) {
                DragAcceptFiles(g_app.hwnd_dim, TRUE);
                init_touch_gestures_for_hwnd(g_app.hwnd_dim);
            }
        }

        ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if (!(ex & WS_EX_LAYERED)) {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
            SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }

        if (g_app.hwnd_dim &&
            SetLayeredWindowAttributes(g_app.hwnd_dim, 0, (BYTE)g_app.backdrop_alpha, LWA_ALPHA) &&
            SetLayeredWindowAttributes(hwnd, BACKDROP_COLORKEY, 255, LWA_COLORKEY)) {
            g_app.alpha_layer_active = 1;
            sync_dim_window_zorder(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }

        /* Fallback if layered windows are unsupported */
        want_alpha = 0;
    }

    g_app.alpha_layer_active = 0;
    hide_dim_window(hwnd);
    ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((ex & WS_EX_LAYERED) && !keep_layered) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static HBRUSH create_gingham_brush(HDC hdc, COLORREF c_base, COLORREF c_mid, COLORREF c_cross)
{
    HBRUSH hbr = NULL;
    if (hdc) {
        const int cell = 20;
        const int sz = cell * 2;
        HDC hTileDC = CreateCompatibleDC(hdc);
        if (hTileDC) {
            HBITMAP hbm = CreateCompatibleBitmap(hdc, sz, sz);
            if (hbm) {
                HGDIOBJ old = SelectObject(hTileDC, hbm);
                HBRUSH br_base  = CreateSolidBrush(c_base);
                HBRUSH br_mid   = CreateSolidBrush(c_mid);
                HBRUSH br_cross = CreateSolidBrush(c_cross);
                RECT r;
                SetRect(&r, 0, 0, cell, cell);         FillRect(hTileDC, &r, br_base);
                SetRect(&r, cell, 0, sz, cell);        FillRect(hTileDC, &r, br_mid);
                SetRect(&r, 0, cell, cell, sz);        FillRect(hTileDC, &r, br_mid);
                SetRect(&r, cell, cell, sz, sz);       FillRect(hTileDC, &r, br_cross);
                DeleteObject(br_base);
                DeleteObject(br_mid);
                DeleteObject(br_cross);
                SelectObject(hTileDC, old);
                hbr = CreatePatternBrush(hbm);
                DeleteObject(hbm);
            }
            DeleteDC(hTileDC);
        }
    }
    return hbr;
}

static HBRUSH ensure_checker_brush(HDC hdc, int mode)
{
    if (mode == BACKDROP_CHECKER_PINK) {
        if (!g_app.hbr_checker_pink) {
            g_app.hbr_checker_pink = create_gingham_brush(
                hdc, RGB(254, 249, 250), RGB(252, 212, 224), RGB(244, 178, 200));
        }
        return g_app.hbr_checker_pink;
    }
    if (!g_app.hbr_checker) {
        g_app.hbr_checker = create_gingham_brush(
            hdc, RGB(252, 250, 242), RGB(206, 234, 252), RGB(168, 214, 246));
    }
    return g_app.hbr_checker;
}

static void cycle_backdrop_mode(HWND hwnd)
{
    if (g_app.backdrop_mode == BACKDROP_ALPHA)
        g_app.backdrop_mode = BACKDROP_CAPTURE;
    else if (g_app.backdrop_mode == BACKDROP_CAPTURE)
        g_app.backdrop_mode = BACKDROP_CHECKER;
    else if (g_app.backdrop_mode == BACKDROP_CHECKER)
        g_app.backdrop_mode = BACKDROP_CHECKER_PINK;
    else if (g_app.backdrop_mode == BACKDROP_CHECKER_PINK)
        g_app.backdrop_mode = BACKDROP_OPAQUE;
    else
        g_app.backdrop_mode = BACKDROP_ALPHA;

    save_settings();
    apply_backdrop_window_state(hwnd);
    if (g_app.backdrop_mode == BACKDROP_ALPHA)
        show_toast(L_(L"\u80CC\u666F: \u534A\u900F\u660E (Picasa\u98A8)", L"Backdrop: Translucent (Picasa)"));
    else if (g_app.backdrop_mode == BACKDROP_CAPTURE)
        show_toast(L_(L"\u80CC\u666F: \u900F\u904E\u98A8 (\u30AD\u30E3\u30D7\u30C1\u30E3)", L"Backdrop: Capture Dim"));
    else if (g_app.backdrop_mode == BACKDROP_CHECKER)
        show_toast(L_(L"\u80CC\u666F: \u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D6\u30EB\u30FC)", L"Backdrop: Checkerboard (Blue)"));
    else if (g_app.backdrop_mode == BACKDROP_CHECKER_PINK)
        show_toast(L_(L"\u80CC\u666F: \u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D4\u30F3\u30AF)", L"Backdrop: Checkerboard (Pink)"));
    else
        show_toast(L_(L"\u80CC\u666F: \u4E0D\u900F\u660E (\u9ED2)", L"Backdrop: Opaque (Black)"));
    wake_hud();
    InvalidateRect(hwnd, NULL, FALSE);
}

static void fit_window_to_scaled_size(HWND hwnd, int img_w, int img_h, int clamp_work_pct)
{
    HMONITOR hMon;
    MONITORINFO mi;
    RECT wr, cur_wr, frame_r;
    int work_w, work_h, frame_w, frame_h, max_cw, max_ch;
    int cw, ch, ww, wh, nx, ny;
    int tree_ox;

    if (!hwnd || !IsWindow(hwnd) || !g_app.windowed_mode || !g_app.fit_window_to_image)
        return;
    if (img_w <= 0 || img_h <= 0)
        return;

    hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        mi.rcWork = g_app.mon_rect;
    }

    work_w = mi.rcWork.right - mi.rcWork.left;
    work_h = mi.rcWork.bottom - mi.rcWork.top;
    if (work_w < 320) work_w = 800;
    if (work_h < 240) work_h = 600;

    SetRect(&frame_r, 0, 0, 0, 0);
    AdjustWindowRectEx(&frame_r, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE,
                       (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
    frame_w = frame_r.right - frame_r.left;
    frame_h = frame_r.bottom - frame_r.top;

    tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    {
        int top_oy = view_top_offset();
        max_cw = (int)((double)work_w * ((double)clamp_work_pct / 100.0)) - frame_w - tree_ox;
        max_ch = (int)((double)work_h * ((double)clamp_work_pct / 100.0)) - frame_h - top_oy;
        if (max_cw < 160) max_cw = 160;
        if (max_ch < 120) max_ch = 120;

        if (img_w <= max_cw && img_h <= max_ch) {
            cw = img_w;
            ch = img_h;
        } else {
            double sx = (double)max_cw / (double)img_w;
            double sy = (double)max_ch / (double)img_h;
            double sc = (sx < sy) ? sx : sy;
            cw = (int)((double)img_w * sc + 0.5);
            ch = (int)((double)img_h * sc + 0.5);
        }
        if (cw < 120) cw = 120;
        if (ch < 90)  ch = 90;

        SetRect(&wr, 0, 0, cw + tree_ox, ch + top_oy);
    }
    AdjustWindowRectEx(&wr, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE,
                       (DWORD)GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
    ww = wr.right - wr.left;
    wh = wr.bottom - wr.top;
    if (ww > work_w) ww = work_w;
    if (wh > work_h) wh = work_h;

    if (GetWindowRect(hwnd, &cur_wr)) {
        nx = cur_wr.left;
        ny = cur_wr.top;
    } else {
        nx = mi.rcWork.left + (work_w - ww) / 2;
        ny = mi.rcWork.top  + (work_h - wh) / 2;
    }
    if (nx + ww > mi.rcWork.right)  nx = mi.rcWork.right - ww;
    if (ny + wh > mi.rcWork.bottom) ny = mi.rcWork.bottom - wh;
    if (nx < mi.rcWork.left) nx = mi.rcWork.left;
    if (ny < mi.rcWork.top)  ny = mi.rcWork.top;

    SetWindowPos(hwnd, g_app.always_on_top ? HWND_TOPMOST : NULL,
                 nx, ny, ww, wh,
                 (g_app.always_on_top ? 0 : SWP_NOZORDER) | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    g_app.fit_mode = 1;
    g_app.pan_x = 0.0;
    g_app.pan_y = 0.0;
}

static void fit_window_to_current_image(HWND hwnd)
{
    if (!hwnd || !IsWindow(hwnd) || !g_app.windowed_mode || !g_app.fit_window_to_image)
        return;
    if (!g_app.has_image || g_app.loaded.w <= 0 || g_app.loaded.h <= 0)
        return;
    if (g_app.gal_active || g_app.tour_active || g_app.multi_count > 0 || g_app.edit_cmp_active)
        return;
    fit_window_to_scaled_size(hwnd, g_app.loaded.w, g_app.loaded.h, 78);
}

static void apply_window_mode(HWND hwnd)
{
    if (g_app.windowed_mode) {
        SetWindowLongPtrW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST,
            g_app.mon_rect.left + 80, g_app.mon_rect.top + 60,
            1024, 720, SWP_FRAMECHANGED);
        if (g_app.fit_window_to_image)
            fit_window_to_current_image(hwnd);
    } else {
        SetWindowLongPtrW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP,
            g_app.mon_rect.left, g_app.mon_rect.top,
            g_app.mon_rect.right - g_app.mon_rect.left,
            g_app.mon_rect.bottom - g_app.mon_rect.top,
            SWP_FRAMECHANGED);
    }
    apply_backdrop_window_state(hwnd);
    d2d_renderer_discard_target();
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

static void gal_rebuild_layout(int cw);
static void gal_schedule_prefetch(int ch);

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
            e->rating_val = 0;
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
            if (g_app.gal_active && g_app.hwnd) {
                RECT rc_g;
                g_app.gal_group_mode = GAL_GRP_NONE;
                gal_free_buffers();
                g_app.gal_scroll_y = 0;
                g_app.gal_focus = 0;
                g_app.gal_anchor = -1;
                GetClientRect(g_app.hwnd, &rc_g);
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
            }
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

static int parse_list_file_paths(const wchar_t *rsp_path, wchar_t ***out_paths, int *out_count)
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
    int pcount = 0, pcap = 64;

    if (out_paths) *out_paths = NULL;
    if (out_count) *out_count = 0;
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
    }

    free(wtext);
    if (pcount > 0) {
        if (out_paths) *out_paths = paths;
        else {
            int i;
            for (i = 0; i < pcount; i++) free(paths[i]);
            free(paths);
        }
        if (out_count) *out_count = pcount;
        return 1;
    }
    free(paths);
    return 0;
}

static int load_response_file(const wchar_t *rsp_path)
{
    wchar_t **paths = NULL;
    int pcount = 0, i, ok = 0;
    if (!parse_list_file_paths(rsp_path, &paths, &pcount))
        return 0;
    ok = load_custom_path_list((const wchar_t *const *)paths, pcount);
    for (i = 0; i < pcount; i++) free(paths[i]);
    free(paths);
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
    modal_begin(g_app.hwnd);
    if (GetOpenFileNameW(&ofn)) {
        modal_end(g_app.hwnd);
        open_path_or_list(buf);
    } else {
        modal_end(g_app.hwnd);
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
    int sm = cur_sort_mode();
    const wchar_t *name = L_(L"\u540D\u524D", L"Name"); /* 名前 */
    if (sm == SORT_DATE) name = L_(L"\u65E5\u4ED8", L"Date"); /* 日付 */
    else if (sm == SORT_SIZE) name = L_(L"\u30B5\u30A4\u30BA", L"Size"); /* サイズ */
    else if (sm == SORT_RANDOM) name = L_(L"\u30E9\u30F3\u30C0\u30E0", L"Random"); /* ランダム */
    _snwprintf(buf, 31, L"%ls%ls", name, cur_sort_desc() ? L"\u2193" : L"\u2191");
    buf[31] = L'\0';
    return buf;
}

static void draw_filmstrip(HDC hdc, int cw, int bar_top)
{
    int thumb_w = (g_app.filmstrip_size == 2) ? 96 : (g_app.filmstrip_size == 1 ? 64 : 42);
    int thumb_h = (g_app.filmstrip_size == 2) ? 76 : (g_app.filmstrip_size == 1 ? 52 : 34);
    int gap = 0;
    int cur_w = (g_app.filmstrip_size == 2) ? 112 : (g_app.filmstrip_size == 1 ? 76 : 50);
    int cur_h = (g_app.filmstrip_size == 2) ? 88  : (g_app.filmstrip_size == 1 ? 60 : 40);
    int half = (cw - cur_w) / (2 * thumb_w) + 1;
    int center_x = cw / 2;
    int base_bottom = bar_top - 4;
    double now = now_ms();
    int off, count = 0;
    const wchar_t *miss_jobs[52];
    int miss_cnt = 0;
    static int s_last_pf_idx = -999;
    static double s_last_pf_ms = 0.0;
    int hover_dir_idx = (g_app.strip_hover_slot >= 0 && g_app.strip_hover_slot < g_app.strip_count)
        ? g_app.strip_dir_indices[g_app.strip_hover_slot] : -1;

    g_app.strip_count = 0;
    SetRectEmpty(&g_app.strip_area_rect);

    if (!g_app.filmstrip_enabled || g_app.dir_count <= 1 || g_app.dir_index < 0)
        return;

    if (half < 1) half = 1;
    if (half > (MAX_STRIP_ITEMS - 1) / 2) half = (MAX_STRIP_ITEMS - 1) / 2;

    /* Draw outer to inner (or smallest to largest when Dock-zooming) so hovered/center tiles overlap cleanly */
    {
        int order[MAX_STRIP_ITEMS];
        double ord_scale[MAX_STRIP_ITEMS];
        int n_ord = 0, d;
        int dock_active = (g_app.filmstrip_dock_zoom && g_app.strip_mouse_in) ? 1 : 0;
        double max_zoom = (g_app.filmstrip_size == 2) ? 1.45 : (g_app.filmstrip_size == 1 ? 1.75 : 2.15);
        double dock_rad = (double)thumb_w * 2.6;
        int max_h_area = dock_active ? (int)((double)cur_h * max_zoom + 0.5) : cur_h;

        for (d = half; d >= 1; d--) {
            order[n_ord++] = -d;
            order[n_ord++] =  d;
        }
        order[n_ord++] = 0;

        for (d = 0; d < n_ord; d++) {
            int vis_off = g_app.manga_rtl ? -order[d] : order[d];
            int cx_d;
            double sc = 1.0;
            if (vis_off == 0)
                cx_d = center_x;
            else if (vis_off > 0)
                cx_d = center_x + cur_w / 2 + gap + (vis_off - 1) * (thumb_w + gap) + thumb_w / 2;
            else
                cx_d = center_x - cur_w / 2 - gap + (vis_off + 1) * (thumb_w + gap) - thumb_w / 2;

            if (dock_active) {
                double dx = fabs((double)(cx_d - g_app.strip_mouse_x));
                if (dx < dock_rad) {
                    double u = 1.0 - dx / dock_rad;
                    double bell = u * u * (3.0 - 2.0 * u);
                    sc = 1.0 + (max_zoom - 1.0) * bell;
                }
            }
            ord_scale[d] = sc;
        }

        if (dock_active) {
            /* Insertion sort by ascending magnification so cursor-nearest thumbnail is always drawn on top */
            int j;
            for (d = 1; d < n_ord; d++) {
                int ko = order[d];
                double ks = ord_scale[d];
                j = d - 1;
                while (j >= 0 && ord_scale[j] > ks) {
                    order[j + 1] = order[j];
                    ord_scale[j + 1] = ord_scale[j];
                    j--;
                }
                order[j + 1] = ko;
                ord_scale[j + 1] = ks;
            }
        }

        SetRect(&g_app.strip_area_rect,
            0,
            base_bottom - max_h_area - 12,
            cw,
            base_bottom + 4);

        /* Picasa-style symmetric center-outward smooth slide-up (no vertical squashing, clipped cleanly at bottom) */
        {
            int clip_saved = SaveDC(hdc);
            IntersectClipRect(hdc, 0, 0, cw, base_bottom + 3);

            for (d = 0; d < n_ord; d++) {
                int dir_idx;
                int dist;
                double elapsed, delay_ms, dur_ms, t, ease, dock_sc;
                int base_w, base_h, w, h, cx, x, y, slide_px;
                RECT r, hit_r;
                LoadedImage th;
                int is_cur, is_hov;

                off = order[d];
                dock_sc = ord_scale[d];
                dir_idx = g_app.dir_index + off;
                if (dir_idx < 0 || dir_idx >= g_app.dir_count)
                    continue;

                dist = (off < 0) ? -off : off;
                elapsed = now - g_app.strip_anim_start_ms;
                delay_ms = (double)dist * 48.0;
                dur_ms = 140.0;
                t = (elapsed - delay_ms) / dur_ms;
                if (t <= 0.0)
                    continue;
                if (t > 1.0)
                    t = 1.0;

                /* Smooth ease-out cubic (silky deceleration, no cartoon bounce) */
                {
                    double u = 1.0 - t;
                    ease = 1.0 - u * u * u;
                }

                is_cur = (off == 0);
                is_hov = (hover_dir_idx >= 0 && hover_dir_idx == dir_idx);
                base_w = is_cur ? cur_w : thumb_w;
                base_h = is_cur ? cur_h : thumb_h;
                if (dock_active && dock_sc > 1.001) {
                    w = (int)((double)base_w * dock_sc + 0.5);
                    h = (int)((double)base_h * dock_sc + 0.5);
                } else {
                    w = is_cur ? cur_w : (is_hov ? (thumb_w + 8) : thumb_w);
                    h = is_cur ? cur_h : (is_hov ? (thumb_h + 6) : thumb_h);
                }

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

                /* Keep full aspect-correct card height and slide cleanly up from below base_bottom */
                slide_px = (int)((1.0 - ease) * (double)(h + 14) + 0.5);
                x = cx - w / 2;
                y = base_bottom - h + slide_px;
                if (is_hov && !is_cur && !dock_active)
                    y -= 4;

                SetRect(&r, x, y, x + w, y + h);
                /* Keep click hit-box fixed at unmagnified X slot so clicks never drift during Dock zoom */
                SetRect(&hit_r, cx - base_w / 2, y, cx + base_w / 2, base_bottom + 2);

                if (count < MAX_STRIP_ITEMS) {
                    g_app.strip_rects[count] = dock_active ? hit_r : r;
                    g_app.strip_dir_indices[count] = dir_idx;
                    count++;
                }

                /* Subtle drop shadow beneath each thumbnail card */
                {
                    RECT sh;
                    SetRect(&sh, r.left + 3, r.top + 4, r.right + 4, r.bottom + 3);
                    fill_alpha_rect(hdc, &sh, RGB(0, 0, 0), (BYTE)(110.0 * ease));
                }

                if (img_cache_get_thumb_fitted(g_app.dir_entries[dir_idx].path, w, h, &th, NULL, NULL) && th.bgr && th.w > 0 && th.h > 0) {
                    /* Center-crop (object-fit: cover) with true undistorted height */
                    int src_x = 0, src_y = 0, src_w = th.w, src_h = th.h;
                    double tile_aspect = (double)w / (double)h;
                    double img_aspect = (double)th.w / (double)th.h;
                    const uint8_t *row_ptr;
                    BITMAPINFO bmi;

                    if (img_aspect > tile_aspect) {
                        src_w = (int)((double)th.h * tile_aspect + 0.5);
                        if (src_w < 1) src_w = 1;
                        if (src_w > th.w) src_w = th.w;
                        src_x = (th.w - src_w) / 2;
                    } else {
                        src_h = (int)((double)th.w / tile_aspect + 0.5);
                        if (src_h < 1) src_h = 1;
                        if (src_h > th.h) src_h = th.h;
                        src_y = (th.h - src_h) / 2;
                    }

                    row_ptr = th.bgr + (size_t)src_y * (size_t)th.stride;
                    memset(&bmi, 0, sizeof(bmi));
                    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    bmi.bmiHeader.biWidth = th.w;
                    bmi.bmiHeader.biHeight = -src_h; /* top-down */
                    bmi.bmiHeader.biPlanes = 1;
                    bmi.bmiHeader.biBitCount = 24;
                    bmi.bmiHeader.biCompression = BI_RGB;

                    SetStretchBltMode(hdc, HALFTONE);
                    SetBrushOrgEx(hdc, 0, 0, NULL);
                    StretchDIBits(
                        hdc,
                        x, y, w, h,
                        src_x, 0, src_w, src_h,
                        row_ptr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                    img_loader_free(&th);

                    /* Subtle edge-distance dim + smooth fade-in veil like Picasa */
                    {
                        double edge_dim = (is_cur || is_hov) ? 0.0 : ((double)dist / (double)(half + 2)) * 90.0;
                        double fade_dim = (1.0 - ease) * 140.0;
                        int dim_a = (int)(edge_dim + fade_dim);
                        if (dim_a > 190) dim_a = 190;
                        if (dim_a > 6)
                            fill_alpha_rect(hdc, &r, RGB(10, 12, 16), (BYTE)dim_a);
                    }
                } else {
                    img_loader_free(&th);
                    if (miss_cnt < 52)
                        miss_jobs[miss_cnt++] = g_app.dir_entries[dir_idx].path;
                    fill_alpha_rect(hdc, &r, RGB(34, 38, 46), (BYTE)(200.0 * ease));
                }

                /* Picasa-style crisp white/silver frame */
                {
                    COLORREF bcol = is_cur ? RGB(255, 255, 255)
                                  : (is_hov ? RGB(175, 220, 255) : RGB(115, 122, 138));
                    HPEN pen = CreatePen(PS_SOLID, (is_cur || is_hov) ? 2 : 1, bcol);
                    HGDIOBJ old_p = SelectObject(hdc, pen);
                    HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                    Rectangle(hdc, r.left, r.top, r.right, r.bottom);
                    SelectObject(hdc, old_p);
                    SelectObject(hdc, old_b);
                    DeleteObject(pen);
                }
            }

            RestoreDC(hdc, clip_saved);
        }
    }

    if (miss_cnt > 0 && (s_last_pf_idx != g_app.dir_index || (now - s_last_pf_ms) > 450.0)) {
        s_last_pf_idx = g_app.dir_index;
        s_last_pf_ms = now;
        img_cache_set_thumb_prefetch(miss_jobs, miss_cnt);
    }

    g_app.strip_count = count;
}

static void ensure_histogram_computed(void)
{
    const uint8_t *bgr = g_app.loaded.bgr;
    int w = g_app.loaded.w;
    int h = g_app.loaded.h;
    int stride = g_app.loaded.stride;
    int step, y, x;

    if (!bgr || w <= 0 || h <= 0) {
        g_app.hist_valid = 0;
        return;
    }
    if (g_app.hist_valid && g_app.hist_src_ptr == bgr &&
        g_app.hist_src_w == w && g_app.hist_src_h == h)
        return;

    memset(g_app.hist_r, 0, sizeof(g_app.hist_r));
    memset(g_app.hist_g, 0, sizeof(g_app.hist_g));
    memset(g_app.hist_b, 0, sizeof(g_app.hist_b));
    memset(g_app.hist_l, 0, sizeof(g_app.hist_l));

    step = (w * h > 1500000) ? 4 : ((w * h > 400000) ? 2 : 1);
    for (y = 0; y < h; y += step) {
        const uint8_t *row = bgr + (size_t)y * (size_t)stride;
        for (x = 0; x < w; x += step) {
            uint8_t b = row[x * 3 + 0];
            uint8_t g = row[x * 3 + 1];
            uint8_t r = row[x * 3 + 2];
            uint8_t l = (uint8_t)((r * 77u + g * 150u + b * 29u) >> 8);
            g_app.hist_b[b]++;
            g_app.hist_g[g]++;
            g_app.hist_r[r]++;
            g_app.hist_l[l]++;
        }
    }
    g_app.hist_src_ptr = bgr;
    g_app.hist_src_w = w;
    g_app.hist_src_h = h;
    g_app.hist_valid = 1;
}

static void draw_info_overlay(HDC hdc, int cw, int ch)
{
    wchar_t lines[10][160];
    int nlines = 0;
    int max_w = 0, i;
    int line_h = 18;
    int pad_x = 12, pad_y = 9;
    int hist_h = 68;
    int card_x = (g_app.tree_visible ? g_app.tree_width : 0) + 14;
    RECT card;
    double cur_z;

    if (!g_app.info_overlay || !g_app.has_image)
        return;

    ensure_histogram_computed();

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

    if (g_app.cur_rating > 0 && nlines < 10) {
        wchar_t stars[8];
        xmp_format_stars(g_app.cur_rating, stars, 8);
        _snwprintf(lines[nlines++], 159, L"%ls: %ls (%d/5) [XMP]",
            L_(L"\u30EC\u30FC\u30C6\u30A3\u30F3\u30B0", L"Rating"), stars, g_app.cur_rating);
    }

    if (g_app.cur_exif.valid) {
        if (g_app.cur_exif.model[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"\u30AB\u30E1\u30E9: %ls", g_app.cur_exif.model);
        if (g_app.cur_exif.datetime[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"\u64AE\u5F71: %ls", g_app.cur_exif.datetime);
        if (g_app.cur_exif.exposure[0] && nlines < 10)
            _snwprintf(lines[nlines++], 159, L"EXIF: %ls", g_app.cur_exif.exposure);
        if (g_app.cur_exif.comment[0] && nlines < 10) {
            wchar_t cprev[140];
            size_t ci;
            wcsncpy(cprev, g_app.cur_exif.comment, 139);
            cprev[139] = L'\0';
            for (ci = 0; cprev[ci]; ci++) {
                if (cprev[ci] == L'\r' || cprev[ci] == L'\n' || cprev[ci] == L'\t') cprev[ci] = L' ';
            }
            _snwprintf(lines[nlines++], 159, L"WinComment: %ls", cprev);
        }
    }

    SelectObject(hdc, g_app.hfont_small);
    for (i = 0; i < nlines; i++) {
        SIZE sz = {0, 0};
        lines[i][159] = L'\0';
        GetTextExtentPoint32W(hdc, lines[i], (int)wcslen(lines[i]), &sz);
        if (sz.cx > max_w) max_w = sz.cx;
    }
    if (max_w > cw - card_x - 24) max_w = cw - card_x - 24;
    if (max_w < 256) max_w = 256;

    SetRect(&card, card_x, 30, card_x + max_w + pad_x * 2,
            30 + nlines * line_h + pad_y * 2 + (g_app.hist_valid ? ((g_app.hist_mode ? (hist_h + 24) : hist_h) + 10) : 0));
    fill_alpha_rect(hdc, &card, RGB(14, 16, 22), 210);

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

    /* Enhanced RGB + Luminance histogram (mode 0: additive RGB blend, mode 1: 3-row RGB parade; Shift+I to toggle) */
    if (g_app.hist_valid) {
        RECT hr;
        uint32_t max_v = 1;
        int bx, by, k, hw, hh;
        int h_draw = g_app.hist_mode ? (hist_h + 24) : hist_h;
        SetRect(&hr, card.left + pad_x, card.top + pad_y + nlines * line_h + 6,
                card.left + pad_x + 256, card.top + pad_y + nlines * line_h + 6 + h_draw);
        if (hr.right > card.right - pad_x) hr.right = card.right - pad_x;
        hw = hr.right - hr.left;
        hh = hr.bottom - hr.top;

        for (k = 2; k < 254; k++) {
            if (g_app.hist_r[k] > max_v) max_v = g_app.hist_r[k];
            if (g_app.hist_g[k] > max_v) max_v = g_app.hist_g[k];
            if (g_app.hist_b[k] > max_v) max_v = g_app.hist_b[k];
            if (g_app.hist_l[k] > max_v) max_v = g_app.hist_l[k];
        }

        if (hw > 8 && hh > 8) {
            BITMAPINFO bmi;
            uint32_t *pix = (uint32_t *)calloc((size_t)hw * (size_t)hh, sizeof(uint32_t));
            if (pix) {
                for (by = 0; by < hh; by++) {
                    for (bx = 0; bx < hw; bx++) {
                        int is_grid = (bx == hw / 4 || bx == hw / 2 || bx == (hw * 3) / 4);
                        pix[by * hw + bx] = is_grid ? 0x001E222Cu : 0x000A0C12u;
                    }
                }
                if (g_app.hist_mode == 0) {
                    for (bx = 0; bx < hw; bx++) {
                        int bin = (bx * 255) / (hw > 1 ? (hw - 1) : 1);
                        int bh_r = (int)((uint64_t)g_app.hist_r[bin] * (uint64_t)(hh - 3) / max_v);
                        int bh_g = (int)((uint64_t)g_app.hist_g[bin] * (uint64_t)(hh - 3) / max_v);
                        int bh_b = (int)((uint64_t)g_app.hist_b[bin] * (uint64_t)(hh - 3) / max_v);
                        int bh_l = (int)((uint64_t)g_app.hist_l[bin] * (uint64_t)(hh - 3) / max_v);
                        if (bh_r > hh - 2) bh_r = hh - 2;
                        if (bh_g > hh - 2) bh_g = hh - 2;
                        if (bh_b > hh - 2) bh_b = hh - 2;
                        if (bh_l > hh - 2) bh_l = hh - 2;
                        for (by = 0; by < hh; by++) {
                            int y_from_bot = hh - 1 - by;
                            uint32_t c = pix[by * hw + bx];
                            int r = (int)((c >> 16) & 0xFF);
                            int g = (int)((c >> 8) & 0xFF);
                            int b = (int)(c & 0xFF);
                            if (y_from_bot <= bh_r) r = (r + 175 > 255) ? 255 : (r + 175);
                            if (y_from_bot <= bh_g) g = (g + 165 > 255) ? 255 : (g + 165);
                            if (y_from_bot <= bh_b) b = (b + 190 > 255) ? 255 : (b + 190);
                            if (y_from_bot == bh_l || y_from_bot == bh_l + 1) {
                                r = (r + 90 > 255) ? 255 : (r + 90);
                                g = (g + 90 > 255) ? 255 : (g + 90);
                                b = (b + 90 > 255) ? 255 : (b + 90);
                            }
                            pix[by * hw + bx] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
                        }
                    }
                } else {
                    int band_h = (hh - 4) / 3;
                    if (band_h < 6) band_h = 6;
                    for (bx = 0; bx < hw; bx++) {
                        int bin = (bx * 255) / (hw > 1 ? (hw - 1) : 1);
                        int bh_r = (int)((uint64_t)g_app.hist_r[bin] * (uint64_t)(band_h - 2) / max_v);
                        int bh_g = (int)((uint64_t)g_app.hist_g[bin] * (uint64_t)(band_h - 2) / max_v);
                        int bh_b = (int)((uint64_t)g_app.hist_b[bin] * (uint64_t)(band_h - 2) / max_v);
                        int y0_r = band_h - 1;
                        int y0_g = band_h * 2 + 1;
                        int y0_b = hh - 1;
                        for (k = 0; k <= bh_r && y0_r - k >= 0; k++) pix[(y0_r - k) * hw + bx] = 0x00D84848u;
                        for (k = 0; k <= bh_g && y0_g - k >= band_h + 1; k++) pix[(y0_g - k) * hw + bx] = 0x0048C868u;
                        for (k = 0; k <= bh_b && y0_b - k >= band_h * 2 + 2; k++) pix[(y0_b - k) * hw + bx] = 0x004C8AE8u;
                    }
                }
                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = hw;
                bmi.bmiHeader.biHeight = -hh;
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 32;
                bmi.bmiHeader.biCompression = BI_RGB;
                SetDIBitsToDevice(hdc, hr.left, hr.top, (DWORD)hw, (DWORD)hh,
                                  0, 0, 0, (UINT)hh, pix, &bmi, DIB_RGB_COLORS);
                free(pix);
            }
        }
        {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(58, 66, 82));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, hr.left, hr.top, hr.right, hr.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
    }
}

static void draw_top_right_controls(HDC hdc, int cw)
{
    int close_w = 34, btn_h = 22;
    int mode_w = g_app.windowed_mode ? 54 : 34;
    int y0 = 3;
    int count, i;

    if (is_fitwin_image_only()) {
        SetRectEmpty(&g_app.win_btn_rects[0]);
        SetRectEmpty(&g_app.win_btn_rects[1]);
        return;
    }

    if (g_app.windowed_mode) {
        int x_mode = cw - mode_w - 6;
        SetRect(&g_app.win_btn_rects[0], x_mode, y0, x_mode + mode_w, y0 + btn_h);
        SetRectEmpty(&g_app.win_btn_rects[1]);
        count = 1;
    } else {
        int x_close = cw - close_w - 6;
        int x_mode  = x_close - mode_w - 3;
        SetRect(&g_app.win_btn_rects[0], x_mode,  y0, x_mode  + mode_w,  y0 + btn_h);
        SetRect(&g_app.win_btn_rects[1], x_close, y0, x_close + close_w, y0 + btn_h);
        count = 2;
    }

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);

    for (i = 0; i < count; i++) {
        RECT r = g_app.win_btn_rects[i];
        int hov = (g_app.win_btn_hover == i);
        COLORREF bg = (i == 1 && hov) ? RGB(200, 48, 56)
                    : (hov ? RGB(68, 82, 108) : RGB(18, 22, 30));
        BYTE alpha = hov ? 232 : (g_app.windowed_mode ? 165 : 145);
        COLORREF fg = hov ? RGB(255, 255, 255) : RGB(220, 226, 236);
        fill_alpha_rect(hdc, &r, bg, alpha);

        {
            HPEN pen = CreatePen(PS_SOLID, 1, hov ? RGB(145, 160, 188) : RGB(68, 76, 94));
            HGDIOBJ old_p = SelectObject(hdc, pen);
            HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, r.left, r.top, r.right, r.bottom);
            SelectObject(hdc, old_p);
            SelectObject(hdc, old_b);
            DeleteObject(pen);
        }

        if (i == 0) {
            if (g_app.windowed_mode) {
                const wchar_t *lbl = L_(L"\u5168\u753B\u9762", L"Full");
                SetTextColor(hdc, fg);
                DrawTextW(hdc, lbl, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else {
                /* Compact window-frame restore icon in fullscreen */
                int cx = (r.left + r.right) / 2;
                int cy = (r.top + r.bottom) / 2;
                HPEN pen = CreatePen(PS_SOLID, 1, fg);
                HGDIOBJ old_p = SelectObject(hdc, pen);
                HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, cx - 6, cy - 4, cx + 6, cy + 5);
                MoveToEx(hdc, cx - 5, cy - 2, NULL);
                LineTo(hdc, cx + 5, cy - 2);
                SelectObject(hdc, old_p);
                SelectObject(hdc, old_b);
                DeleteObject(pen);
            }
        } else {
            /* Crisp X close icon */
            int cx = (r.left + r.right) / 2;
            int cy = (r.top + r.bottom) / 2;
            HPEN pen = CreatePen(PS_SOLID, 1, fg);
            HGDIOBJ old_p = SelectObject(hdc, pen);
            MoveToEx(hdc, cx - 4, cy - 4, NULL); LineTo(hdc, cx + 5, cy + 5);
            MoveToEx(hdc, cx + 4, cy - 4, NULL); LineTo(hdc, cx - 5, cy + 5);
            SelectObject(hdc, old_p);
            DeleteObject(pen);
        }
    }

    /* Hover tooltip pill below the hovered top-right button */
    if (g_app.win_btn_hover >= 0 && g_app.win_btn_hover < count) {
        const wchar_t *tip = NULL;
        SIZE ts = { 0, 0 };
        RECT tr;
        int tw, th = 22, tx, ty = y0 + btn_h + 4;
        if (g_app.win_btn_hover == 0) {
            tip = g_app.windowed_mode
                ? L_(L"\u5168\u753B\u9762\u8868\u793A\u306B\u5207\u66FF (F)", L"Switch to Fullscreen (F)")
                : L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u8868\u793A\u306B\u5207\u66FF (F)", L"Switch to Windowed (F)");
        } else if (g_app.win_btn_hover == 1) {
            tip = L_(L"\u9589\u3058\u308B (Esc)", L"Close (Esc)");
        }
        if (tip) {
            GetTextExtentPoint32W(hdc, tip, (int)wcslen(tip), &ts);
            tw = ts.cx + 16;
            tx = g_app.win_btn_rects[g_app.win_btn_hover].right - tw;
            if (tx < 6) tx = 6;
            if (tx + tw > cw - 6) tx = cw - 6 - tw;
            SetRect(&tr, tx, ty, tx + tw, ty + th);
            fill_alpha_rect(hdc, &tr, RGB(14, 18, 26), 235);
            {
                HPEN pen = CreatePen(PS_SOLID, 1, RGB(105, 130, 170));
                HGDIOBJ old_p = SelectObject(hdc, pen);
                HGDIOBJ old_b = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, tr.left, tr.top, tr.right, tr.bottom);
                SelectObject(hdc, old_p);
                SelectObject(hdc, old_b);
                DeleteObject(pen);
            }
            SetTextColor(hdc, RGB(238, 244, 255));
            DrawTextW(hdc, tip, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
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

    if ((!g_app.zip_arc && !g_app.spread_mode && !g_app.seekbar_in_view) || g_app.dir_count <= 1 || g_app.dir_index < 0)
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
    int top_shown = (!is_fitwin_image_only() && (g_app.top_bar_visible || g_app.top_bar_always));

    /* Top info strip: shown below mode bar when pointer approaches top edge (or always if TopBarAlways=1) */
    if (top_shown) {
        int ty = (mode_bar_is_pinned() || g_app.mode_bar_visible_view)
               ? MODE_BAR_H : 0;
        SetRect(&top_r, 0, ty, cw, ty + 24);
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
            } else if (g_app.cur_rating > 0) {
                wchar_t stars[8];
                xmp_format_stars(g_app.cur_rating, stars, 8);
                _snwprintf(info, 511,
                    L"  %ls   |   %ls   |   %d / %d   |   %dx%d   |   %ls   |   Cache: %d",
                    get_display_name(),
                    stars,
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
    if (!top_shown && g_app.cur_rating > 0 && g_app.has_image && !g_app.zip_arc &&
        !g_app.filer_active && !g_app.gal_active && !is_fitwin_image_only()) {
        wchar_t stars[8];
        RECT rb;
        xmp_format_stars(g_app.cur_rating, stars, 8);
        SetRect(&rb, cw - 118, 34, cw - 16, 58);
        fill_alpha_rect(hdc, &rb, RGB(14, 16, 24), 190);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(255, 214, 64));
        DrawTextW(hdc, stars, -1, &rb, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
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
                           ? L_(L"\u52B9\u679C\u25CF", L"FX\u25CF") : L_(L"\u52B9\u679C\u25BE", L"FX\u25BE");
    labels[HUD_SORT]     = sort_label_w();
    labels[HUD_BACKDROP] = (g_app.backdrop_mode == BACKDROP_ALPHA)        ? L_(L"\u534A\u900F\u660E", L"Alpha")
                         : (g_app.backdrop_mode == BACKDROP_CAPTURE)      ? L_(L"\u900F\u904E\u98A8", L"Dim")
                         : (g_app.backdrop_mode == BACKDROP_CHECKER)      ? L_(L"\u6C34\u8272", L"Blue")
                         : (g_app.backdrop_mode == BACKDROP_CHECKER_PINK) ? L_(L"\u30D4\u30F3\u30AF", L"Pink")
                                                                          : L_(L"\u9ED2", L"Black");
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
    SetRectEmpty(&g_app.tour_sort_rect);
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

static void tour_start_from(int start_idx)
{
    int i;
    apply_async_dir_scan(1);
    if (g_app.dir_count < 2) {
        show_toast(L"\u6BD4\u8F03\u3059\u308B\u753B\u50CF\u304C2\u679A\u4EE5\u4E0A\u5FC5\u8981\u3067\u3059");
        return;
    }
    if (start_idx < 0 || start_idx >= g_app.dir_count)
        start_idx = 0;
    tour_stop();
    g_app.tour_pool = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    g_app.tour_next = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    if (!g_app.tour_pool || !g_app.tour_next) {
        tour_stop();
        return;
    }
    for (i = 0; i < g_app.dir_count; i++)
        g_app.tour_pool[i] = (start_idx + i) % g_app.dir_count;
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

static void tour_start(void)
{
    int start_idx = (g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count) ? g_app.dir_index : 0;
    tour_start_from(start_idx);
}

static void tour_exit_and_sync(void)
{
    int li = -1, ri = -1, sync_idx = -1;
    if (!g_app.tour_active) return;
    tour_current_pair_indices(&li, &ri);
    if ((g_app.tour_solo_side == 1 || (g_app.tour_solo_side < 0 && g_app.tour_hover_side == 1)) &&
        ri >= 0 && ri < g_app.dir_count) {
        sync_idx = ri;
    } else if (li >= 0 && li < g_app.dir_count) {
        sync_idx = li;
    } else if (ri >= 0 && ri < g_app.dir_count) {
        sync_idx = ri;
    }
    tour_stop();
    if (sync_idx >= 0 && sync_idx < g_app.dir_count && sync_idx != g_app.dir_index) {
        load_image_file(g_app.dir_entries[sync_idx].path, 0);
    }
}

static void tour_restart_for_sort(void)
{
    int saved_champ = g_app.tour_champ_mode;
    wchar_t msg[96];
    tour_start_from(0);
    if (g_app.tour_active && !saved_champ) {
        g_app.tour_champ_mode = 0;
        g_app.tour_pos = 0;
        tour_load_pair();
    }
    _snwprintf(msg, 95, L_(L"\u4E26\u3073\u9806: %ls", L"Sort: %ls"), sort_label_w());
    msg[95] = L'\0';
    show_toast(msg);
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
    int is_shift_full = (g_app.tour_loupe_active && g_app.tour_loupe_src == 1);

    if (!is_shift_full) {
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
        DrawTextW(hdc,
            is_locked ? (side == 0 ? L"LOCKED(Q)" : L"LOCKED(W)")
                      : (side == 0 ? L"LOCK(Q)"   : L"LOCK(W)"),
            -1, &lock_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L_(L"\u9078\u5B9A(F10/K)", L"Pick(F10/K)"), -1, &move_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&img_box, box->left + pad, box->top + top_btn_h + 7, box->right - pad, box->bottom - label_h - 4);
    } else {
        SetRectEmpty(&g_app.tour_lock_rects[side]);
        SetRectEmpty(&g_app.tour_move_rects[side]);
        img_box = *box;
    }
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
    if (!is_shift_full) {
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
    int y0 = MODE_BAR_H;
    int top_h = y0 + 32, bot_h = 30;
    int card_w = (cw - margin * 2 - gap) / 2;
    int card_y0 = top_h + 4;
    int card_y1 = ch - bot_h - 4;
    int li = -1, ri = -1;
    int remaining;
    wchar_t hdr[256];

    tour_current_pair_indices(&li, &ri);

    /* Shift-hold: full-bleed 2-up synchronized zoom comparison (no bars/borders) */
    if (g_app.tour_loupe_active && g_app.tour_loupe_src == 1) {
        int fgap = 2;
        int fcard_w = (cw - fgap) / 2;
        SetRectEmpty(&g_app.tour_sort_rect);
        if (g_app.tour_solo_side == 0) {
            SetRect(&g_app.tour_left_rect, 0, 0, cw, ch);
            SetRectEmpty(&g_app.tour_right_rect);
            draw_tour_card(hdc, 0, &g_app.tour_left_rect, &g_app.tour_left_img, li, L"", 1);
        } else if (g_app.tour_solo_side == 1) {
            SetRectEmpty(&g_app.tour_left_rect);
            SetRect(&g_app.tour_right_rect, 0, 0, cw, ch);
            draw_tour_card(hdc, 1, &g_app.tour_right_rect, &g_app.tour_right_img, ri, L"", 1);
        } else {
            SetRect(&g_app.tour_left_rect, 0, 0, fcard_w, ch);
            SetRect(&g_app.tour_right_rect, fcard_w + fgap, 0, cw, ch);
            draw_tour_card(hdc, 0, &g_app.tour_left_rect,  &g_app.tour_left_img,  li, L"", 0);
            draw_tour_card(hdc, 1, &g_app.tour_right_rect, &g_app.tour_right_img, ri, L"", 0);
        }
        return;
    }

    remaining = g_app.tour_champ_mode
        ? (g_app.tour_next_cnt + (g_app.tour_pool_cnt - g_app.tour_pos) + (li >= 0 ? 1 : 0) + (ri >= 0 ? 1 : 0))
        : (g_app.tour_next_cnt + (g_app.tour_pool_cnt - g_app.tour_pos));

    SetRect(&top_r, 0, y0, cw, top_h);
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
    {
        RECT hdr_r = top_r;
        int sbtn_w = 124;
        if (cw > sbtn_w + 180) {
            RECT sr;
            wchar_t slbl[64];
            SetRect(&sr, cw - sbtn_w - 8, y0 + 4, cw - 8, top_h - 4);
            g_app.tour_sort_rect = sr;
            hdr_r.right = sr.left - 8;
            fill_alpha_rect(hdc, &sr,
                g_app.tour_hover_btn == 4 ? RGB(68, 92, 132) : RGB(36, 44, 62), 235);
            {
                HPEN hp = CreatePen(PS_SOLID, 1,
                    g_app.tour_hover_btn == 4 ? RGB(125, 175, 245) : RGB(75, 90, 118));
                HGDIOBJ op = SelectObject(hdc, hp);
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, sr.left, sr.top, sr.right, sr.bottom);
                SelectObject(hdc, ob);
                SelectObject(hdc, op);
                DeleteObject(hp);
            }
            SelectObject(hdc, g_app.hfont_small);
            SetTextColor(hdc, RGB(230, 240, 255));
            _snwprintf(slbl, 63, L_(L"\u4E26\u3073: %ls \u25BE", L"Sort: %ls \u25BE"), sort_label_w());
            slbl[63] = L'\0';
            DrawTextW(hdc, slbl, -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, g_app.hfont_ui);
            SetTextColor(hdc, g_app.tour_loupe_active ? RGB(130, 215, 255) : RGB(240, 245, 255));
        } else {
            SetRectEmpty(&g_app.tour_sort_rect);
        }
        DrawTextW(hdc, hdr, -1, &hdr_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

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
        draw_tour_card(hdc, 0, &g_app.tour_left_rect,  &g_app.tour_left_img,  li, L_(L"[\u2190 / 1: \u6B8B\u3059]", L"[Left / 1: Keep]"), g_app.tour_hover_side == 0);
        draw_tour_card(hdc, 1, &g_app.tour_right_rect, &g_app.tour_right_img, ri, L_(L"[\u2192 / 2: \u6B8B\u3059]", L"[Right / 2: Keep]"), g_app.tour_hover_side == 1);
    }

    SetRect(&bot_r, 0, ch - bot_h, cw, ch);
    fill_alpha_rect(hdc, &bot_r, RGB(14, 16, 22), 220);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(205, 212, 226));
    DrawTextW(hdc,
        L_(L"[\u2190/\u2192] \u6B8B\u3059\u5074\u3092\u9078\u629E | [Q/W] LOCK | [Shift] \u5168\u753B\u97622\u753B\u9762\u7B49\u500D | [\u53F3\u9577\u62BC\u3057] 100%\u7B49\u500D | [Enter] \u5358\u72EC\u78BA\u8A8D | [Space] \u4E21\u65B9\u6B8B\u3059 | [\u2193/Del] \u4E21\u65B9\u30DC\u30C4 | [F10/K] \u9078\u5B9A | [S/D] \u4E26\u3073\u9806 | [Tab] \u65B9\u5F0F\u5207\u66FF | [U] \u623B\u3059",
           L"[Left/Right] Keep Side | [Q/W] LOCK | [Shift] Fullscreen 2-Up Loupe | [R-Hold] 100% Loupe | [Enter] Solo | [Space] Keep Both | [Down/Del] Drop Both | [F10/K] Move | [S/D] Sort | [Tab] Mode | [U] Undo"),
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
    if (g_app.gal_tile_cap != n) {
        free(g_app.gal_tiles);
        g_app.gal_tiles = (GalTile *)calloc((size_t)n, sizeof(GalTile));
        g_app.gal_tile_cap = g_app.gal_tiles ? n : 0;
        g_app.gal_tile_cnt = g_app.gal_tile_cap;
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
    case GAL_GRP_YEAR:   return L_(L"\u5E74\u3054\u3068", L"Year");
    case GAL_GRP_MONTH:  return L_(L"\u6708\u3054\u3068", L"Month");
    case GAL_GRP_DAY:    return L_(L"\u65E5\u3054\u3068", L"Day");
    case GAL_GRP_FOLDER: return L_(L"\u30D5\u30A9\u30EB\u30C0", L"Folder");
    default:             return L_(L"\u306A\u3057", L"None");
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
        if (tile_w < 32) tile_w = 32;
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
            if (ih < 28) ih = 28;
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
    int tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    int left_x = tree_ox + margin;
    int avail_w = (cw - tree_ox) - margin * 2 - sb_w;
    int target_h = g_app.gal_row_h;
    int y = margin;
    int i;

    if (target_h < GAL_ROW_H_MIN) target_h = GAL_ROW_H_MIN;
    if (target_h > GAL_ROW_H_MAX) target_h = GAL_ROW_H_MAX;
    gap = (target_h <= 64) ? 2 : (target_h <= 100) ? 4 : 6;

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

    if (g_app.gal_group_mode == GAL_GRP_NONE) {
        int vis = 0;
        for (i = 0; i < n; i++) {
            if (g_app.gal_min_rating > 0 && dir_entry_get_rating(i) < g_app.gal_min_rating)
                continue;
            g_app.gal_tiles[vis++].dir_idx = i;
        }
        g_app.gal_tile_cnt = vis;
        if (vis > 0)
            gal_layout_range(0, vis, avail_w, left_x, gap, target_h, &y);
    } else {
        GalSortItem *items = (GalSortItem *)malloc((size_t)n * sizeof(GalSortItem));
        int hdr_cap = 32;
        int pos = 0, vis = 0;
        if (!items) {
            for (i = 0; i < n; i++) {
                if (g_app.gal_min_rating > 0 && dir_entry_get_rating(i) < g_app.gal_min_rating)
                    continue;
                g_app.gal_tiles[vis++].dir_idx = i;
            }
            g_app.gal_tile_cnt = vis;
            if (vis > 0)
                gal_layout_range(0, vis, avail_w, left_x, gap, target_h, &y);
            g_app.gal_total_h = y + margin;
            return;
        }
        for (i = 0; i < n; i++) {
            if (g_app.gal_min_rating > 0 && dir_entry_get_rating(i) < g_app.gal_min_rating)
                continue;
            items[vis].dir_idx = i;
            gal_make_group_key(i, items[vis].key, 64, &items[vis].sort_num);
            vis++;
        }
        if (vis > 1)
            qsort(items, (size_t)vis, sizeof(GalSortItem), cmp_gal_sort_item);
        for (i = 0; i < vis; i++)
            g_app.gal_tiles[i].dir_idx = items[i].dir_idx;
        g_app.gal_tile_cnt = vis;

        g_app.gal_headers = (GalHeader *)malloc((size_t)hdr_cap * sizeof(GalHeader));
        while (pos < vis) {
            int end = pos + 1;
            while (end < vis && wcscmp(items[end].key, items[pos].key) == 0)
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
            gal_layout_range(pos, end, avail_w, left_x, gap, target_h, &y);
            pos = end;
        }
        free(items);
    }

    if (g_app.gal_focus >= g_app.gal_tile_cnt)
        g_app.gal_focus = g_app.gal_tile_cnt > 0 ? g_app.gal_tile_cnt - 1 : 0;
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

static int is_remote_or_unc_path(const wchar_t *path)
{
    wchar_t root[4];
    if (!path || !path[0]) return 0;
    if ((path[0] == L'\\' && path[1] == L'\\') || (path[0] == L'/' && path[1] == L'/'))
        return 1;
    if (path[1] == L':') {
        root[0] = path[0]; root[1] = L':'; root[2] = L'\\'; root[3] = L'\0';
        if (GetDriveTypeW(root) == DRIVE_REMOTE)
            return 1;
    }
    return 0;
}

static void gal_schedule_prefetch(int ch)
{
    const wchar_t *jobs[256];
    int nj = 0, i;
    int is_heavy_src = (zip_reader_is_7z(g_app.zip_arc) ||
                        g_app.dir_count >= 1000 ||
                        (g_app.dir_count > 0 && is_remote_or_unc_path(g_app.dir_entries[0].path))) ? 1 : 0;
    int max_jobs = is_heavy_src ? 64 : 200;
    int view_h = ch - 38 - 28;
    /* During active fast scroll, focus workers strictly on visible tiles only */
    int pad_top = (g_app.gal_scrolling || is_heavy_src) ? 0 : ((g_app.gal_row_h <= 72) ? 80 : 240);
    int pad_bot = (g_app.gal_scrolling || is_heavy_src) ? 80 : ((g_app.gal_row_h <= 72) ? 120 : 480);
    int y0 = g_app.gal_scroll_y - pad_top;
    int y1 = g_app.gal_scroll_y + view_h + pad_bot;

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
    int top_h = MODE_BAR_H + 38;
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
    int top_h = MODE_BAR_H + 38;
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
    nh = GAL_ROW_H_MIN + (int)(t * (double)(GAL_ROW_H_MAX - GAL_ROW_H_MIN) + 0.5);
    if (nh != g_app.gal_row_h) {
        g_app.gal_row_h = nh;
        GetClientRect(hwnd, &rc);
        gal_rebuild_layout(rc.right - rc.left);
        gal_ensure_visible(g_app.gal_focus, rc.bottom - rc.top);
        if (!g_app.gal_sz_dragging)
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
    apply_async_dir_scan(1);
    if (g_app.dir_count <= 0) {
        show_toast(L"\u8868\u793A\u3059\u308B\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    if (g_app.tour_active)
        tour_stop();
    g_app.gal_active = 1;
    g_app.tree_visible = g_app.tree_vis_by_mode[APP_MODE_GALLERY] ? 1 : 0;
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

static void gal_open_pos_fitwin(int pos)
{
    int idx = (pos >= 0 && pos < g_app.gal_tile_cnt && g_app.gal_tiles)
        ? g_app.gal_tiles[pos].dir_idx : -1;
    wchar_t exe[MAX_PATH * 2];
    wchar_t cmd[MAX_PATH * 4];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;

    if (idx < 0 || idx >= g_app.dir_count)
        return;
    if (g_app.zip_arc || wcsncmp(g_app.dir_entries[idx].path, L"zip://", 6) == 0) {
        show_toast(L"\u66F8\u5EAB\u5185\u30DA\u30FC\u30B8\u306F\u5225\u7A93\u8D77\u52D5\u3067\u304D\u307E\u305B\u3093");
        return;
    }
    if (GetModuleFileNameW(NULL, exe, MAX_PATH * 2) == 0)
        return;
    _snwprintf(cmd, MAX_PATH * 4 - 1, L"\"%ls\" --new-window --fitwin --no-on-exit \"%ls\"",
               exe, g_app.dir_entries[idx].path);
    cmd[MAX_PATH * 4 - 1] = L'\0';
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

static void gal_close_and_open_pos(int pos)
{
    int idx = (pos >= 0 && pos < g_app.gal_tile_cnt && g_app.gal_tiles)
        ? g_app.gal_tiles[pos].dir_idx : -1;
    if (idx >= 0 && idx < g_app.dir_count && !g_app.zip_arc &&
        !(GetKeyState(VK_SHIFT) & 0x8000) &&
        img_loader_is_preview_only_ext(g_app.dir_entries[idx].path)) {
        ShellExecuteW(g_app.hwnd, L"open", g_app.dir_entries[idx].path, NULL, NULL, SW_SHOWNORMAL);
        return;
    }
    g_app.gal_active = 0;
    g_app.tree_visible = g_app.tree_vis_by_mode[g_app.book_mode || g_app.spread_mode ? APP_MODE_BOOK : APP_MODE_VIEW] ? 1 : 0;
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
    int y0 = MODE_BAR_H;
    int top_h = y0 + 38, bot_h = 28;
    int view_h = ch - top_h - bot_h;
    int tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    int i, saved, relayout_needed = 0;
    RECT top_r, bot_r, title_r;
    wchar_t hdr[256];

    if (g_app.gal_layout_cw != cw || g_app.gal_tile_cap != g_app.dir_count ||
        (g_app.gal_layout_dirty && !g_app.gal_scrolling))
        gal_rebuild_layout(cw);
    gal_clamp_scroll(ch);

    /* Solid dark viewport backdrop (prevents colorkey/alpha-bleed flicker during scroll) */
    {
        RECT vp_r;
        HBRUSH vbr = CreateSolidBrush(RGB(18, 20, 26));
        SetRect(&vp_r, tree_ox, top_h, cw, ch - bot_h);
        FillRect(hdc, &vp_r, vbr);
        DeleteObject(vbr);
    }

    /* Top header bar with Tree button, Group button, and Thumbnail Size slider */
    SetRect(&top_r, tree_ox, y0, cw, top_h);
    fill_alpha_rect(hdc, &top_r, RGB(14, 16, 22), 232);

    SetRect(&g_app.gal_tree_btn_rect, tree_ox + 8, y0 + 6, tree_ox + 72, top_h - 6);
    fill_alpha_rect(hdc, &g_app.gal_tree_btn_rect,
        g_app.tree_visible ? RGB(45, 105, 185) : RGB(38, 44, 58), 220);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(80, 100, 135));
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, g_app.gal_tree_btn_rect.left, g_app.gal_tree_btn_rect.top,
                  g_app.gal_tree_btn_rect.right, g_app.gal_tree_btn_rect.bottom);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(pen);
    }
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(242, 246, 255));
    DrawTextW(hdc, L_(L"\u30C4\u30EA\u30FC(N)", L"Tree(N)"), -1, &g_app.gal_tree_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&title_r, tree_ox + 80, y0, cw, top_h);
    _snwprintf(hdr, 255,
        L_(L"\u30AE\u30E3\u30E9\u30EA\u30FC%ls   |   %d / %d \u679A   |   \u9078\u629E: %d",
           L"Gallery%ls   |   %d / %d items   |   Selected: %d"),
        g_app.zip_arc ? L_(L" [\u66F8\u5EAB]", L" [Archive]") : L"",
        g_app.gal_tile_cnt, g_app.dir_count, gal_selected_count());
    hdr[255] = L'\0';
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(238, 244, 255));
    DrawTextW(hdc, hdr, -1, &title_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Right-side controls in header: [★フィルタ] [表示: XX] [並び: XX] [グループ: XX] [小 ──●── 大] */
    {
        int right_margin = g_app.windowed_mode ? 12 : 96;
        int sz_w = (cw >= 1100) ? 260 : (cw >= 900 ? 200 : 150);
        int grp_w = 108, sort_w = 100, mode_w = 92, rate_w = 68;
        int sz_r = cw - right_margin;
        int sz_l = sz_r - sz_w;
        int grp_r = sz_l - 8;
        int grp_l = grp_r - grp_w;
        int sort_r = grp_l - 8;
        int sort_l = sort_r - sort_w;
        int mode_r = sort_l - 8;
        int mode_l = mode_r - mode_w;
        int rate_r = mode_l - 8;
        int rate_l = rate_r - rate_w;
        RECT tr, fill_r, lbl_l, lbl_r;
        int track_l, track_r, track_cy, knob_x, knob_r;
        double ratio;
        wchar_t grp_lbl[48], sort_lbl[48], rate_lbl[24];

        SetRect(&g_app.gal_rate_btn_rect, rate_l, y0 + 6, rate_r, top_h - 6);
        fill_alpha_rect(hdc, &g_app.gal_rate_btn_rect,
            g_app.gal_min_rating > 0 ? RGB(118, 86, 22) : RGB(38, 44, 58), 225);
        {
            HPEN pen = CreatePen(PS_SOLID, 1,
                g_app.gal_min_rating > 0 ? RGB(235, 192, 64) : RGB(80, 100, 135));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.gal_rate_btn_rect.left, g_app.gal_rate_btn_rect.top,
                      g_app.gal_rate_btn_rect.right, g_app.gal_rate_btn_rect.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
        if (g_app.gal_min_rating > 0) {
            if (g_app.gal_rate_scanning)
                _snwprintf(rate_lbl, 23, L"\u2605%d+...", g_app.gal_min_rating);
            else
                _snwprintf(rate_lbl, 23, g_app.gal_min_rating == 5 ? L"\u26055" : L"\u2605%d+", g_app.gal_min_rating);
        } else {
            wcsncpy(rate_lbl, L_(L"\u2605\u3059\u3079\u3066", L"\u2605All"), 23);
        }
        rate_lbl[23] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, g_app.gal_min_rating > 0 ? RGB(255, 224, 96) : RGB(220, 228, 242));
        DrawTextW(hdc, rate_lbl, -1, &g_app.gal_rate_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&g_app.gal_mode_btn_rect, mode_l, y0 + 6, mode_r, top_h - 6);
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
        DrawTextW(hdc, g_app.gal_tile_mode
            ? L_(L"\u8868\u793A: \u30BF\u30A4\u30EB", L"View: Tile")
            : L_(L"\u8868\u793A: \u6577\u304D\u8A70\u3081", L"View: Grid"),
                  -1, &g_app.gal_mode_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&g_app.gal_sort_btn_rect, sort_l, y0 + 6, sort_r, top_h - 6);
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
        _snwprintf(sort_lbl, 47, L_(L"\u4E26\u3073: %ls\u25BE", L"Sort: %ls\u25BE"), sort_label_w());
        sort_lbl[47] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(242, 246, 255));
        DrawTextW(hdc, sort_lbl, -1, &g_app.gal_sort_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SetRect(&g_app.gal_grp_btn_rect, grp_l, y0 + 6, grp_r, top_h - 6);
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
        _snwprintf(grp_lbl, 47, L_(L"\u30B0\u30EB\u30FC\u30D7: %ls", L"Group: %ls"), gal_group_mode_label());
        grp_lbl[47] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(242, 246, 255));
        DrawTextW(hdc, grp_lbl, -1, &g_app.gal_grp_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        /* Thumbnail size slider */
        SetRect(&g_app.gal_sz_bar_rect, sz_l, y0 + 4, sz_r, top_h - 4);
        SetRect(&lbl_l, sz_l, y0 + 4, sz_l + 20, top_h - 4);
        SetRect(&lbl_r, sz_r - 20, y0 + 4, sz_r, top_h - 4);
        SetTextColor(hdc, RGB(185, 198, 218));
        DrawTextW(hdc, L_(L"\u5C0F", L"S"), -1, &lbl_l, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L_(L"\u5927", L"L"), -1, &lbl_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        track_l = lbl_l.right + 6;
        track_r = lbl_r.left - 6;
        track_cy = y0 + 19;
        SetRect(&g_app.gal_sz_track_rect, track_l, y0 + 4, track_r, top_h - 4);
        SetRect(&tr, track_l, track_cy - 2, track_r, track_cy + 2);
        fill_alpha_rect(hdc, &tr, RGB(65, 74, 92), 230);

        ratio = (double)(g_app.gal_row_h - GAL_ROW_H_MIN) / (double)(GAL_ROW_H_MAX - GAL_ROW_H_MIN);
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

    {
        HBRUSH pbr_empty = CreateSolidBrush(RGB(24, 27, 35));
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

        {
            int orig_w = 0, orig_h = 0;
            if (img_cache_get_thumb_fitted(g_app.dir_entries[di].path, t->w, t->h, &th, &orig_w, &orig_h)) {
                if (!g_app.gal_tile_mode && orig_w > 0 && orig_h > 0 && di < g_app.gal_aspect_cnt) {
                    float real_ar = (float)orig_w / (float)orig_h;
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
                if (g_app.gal_scrolling || t->w <= 110 || t->h <= 110) {
                    SetStretchBltMode(hdc, COLORONCOLOR);
                } else {
                    SetStretchBltMode(hdc, HALFTONE);
                    SetBrushOrgEx(hdc, 0, 0, NULL);
                }
                StretchDIBits(hdc, tr.left, tr.top, t->w, t->h,
                              src_x, 0, src_w, src_h, row_ptr, &bmi, DIB_RGB_COLORS, SRCCOPY);
            }
            img_loader_free(&th);
        } else {
            FillRect(hdc, &tr, pbr_empty);
            if (t->w >= 64 && t->h >= 52) {
                SelectObject(hdc, g_app.hfont_small);
                SetTextColor(hdc, RGB(125, 134, 150));
                DrawTextW(hdc, basename_w(g_app.dir_entries[di].name), -1, &tr,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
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

        /* XMP rating badge: only peek when thumbnails are enlarged */
        if (g_app.gal_row_h >= 200 && t->w >= 140 && t->h >= 120) {
            int rt = dir_entry_get_rating_cached(di);
            if (rt < 0) {
                gal_start_rating_scan(g_app.hwnd);
                rt = 0;
            }
            if (rt > 0) {
                wchar_t stars[8];
                int j, bw = rt * 11 + 10;
                RECT sr;
                if (bw > t->w - 12) bw = t->w - 12;
                for (j = 0; j < rt && j < 5; j++) stars[j] = L'\u2605';
                stars[j] = L'\0';
                SetRect(&sr, tr.left + 5, tr.top + 5, tr.left + 5 + bw, tr.top + 22);
                fill_alpha_rect(hdc, &sr, RGB(14, 16, 24), 195);
                SelectObject(hdc, g_app.hfont_small);
                SetTextColor(hdc, RGB(255, 214, 64));
                DrawTextW(hdc, stars, -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }
        DeleteObject(pbr_empty);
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

static void open_html_help(HWND hwnd)
{
    wchar_t exe[MAX_PATH * 2], path[MAX_PATH * 2];
    wchar_t *sl;
    const wchar_t *primary = lang_is_en() ? L"help_en.html" : L"help_ja.html";
    const wchar_t *fallback = lang_is_en() ? L"help_ja.html" : L"help_en.html";
    const wchar_t *candidates[3];
    int i, found = 0;

    if (!GetModuleFileNameW(NULL, exe, MAX_PATH * 2))
        return;
    sl = wcsrchr(exe, L'\\');
    if (sl) sl[1] = L'\0';

    candidates[0] = primary;
    candidates[1] = fallback;
    candidates[2] = L"help.html";
    for (i = 0; i < 3 && !found; i++) {
        _snwprintf(path, MAX_PATH * 2 - 1, L"%ls%ls", exe, candidates[i]);
        path[MAX_PATH * 2 - 1] = L'\0';
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
            found = 1;
            break;
        }
        /* Fallback: parent directory (e.g. build/picathunder.exe -> ../help_ja.html) */
        _snwprintf(path, MAX_PATH * 2 - 1, L"%ls..\\%ls", exe, candidates[i]);
        path[MAX_PATH * 2 - 1] = L'\0';
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
            found = 1;
            break;
        }
    }
    if (!found) {
        show_toast(L_(L"help_ja.html \u304C\u898B\u3064\u304B\u308A\u307E\u305B\u3093",
                      L"help_en.html not found"));
        return;
    }
    ShellExecuteW(hwnd, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}

static void draw_help_overlay(HDC hdc, int cw, int ch)
{
    static const wchar_t *const left_col_ja[] = {
        L"[\u57FA\u672C\u30FB\u8868\u793A]",
        L"  \u2190 / \u2192, Space    : \u524D / \u6B21\u306E\u753B\u50CF\uFF08\u30DA\u30FC\u30B8\uFF09",
        L"  Home / End       : \u5148\u982D / \u672B\u5C3E\u3078",
        L"  Z, + / X, -      : \u62E1\u5927 / \u7E2E\u5C0F\uFF08\u30DB\u30A4\u30FC\u30EB\u53EF\uFF09",
        L"  C / 0 / \u4E2D\u30AF\u30EA\u30C3\u30AF  : \u30D5\u30A3\u30C3\u30C8 \u21D4 100%\u7B49\u500D",
        L"  Shift \u9577\u62BC\u3057     : \u77ED\u8FBA\u5408\u308F\u305B\u62E1\u5927 (\u30DE\u30EB\u30C1\u6BD4\u8F03\u3082\u5BFE\u5FDC)",
        L"  F / L / R        : \u5168\u753B\u9762\u5207\u66FF / \u5DE6\u53F3 90\u5EA6\u56DE\u8EE2",
        L"  \u53F3\u30C9\u30E9\u30C3\u30B0         : \u56F2\u3093\u3060\u9818\u57DF\u3092\u62E1\u5927",
        L"  S / D / U        : \u4E26\u3073\u66FF\u3048 / \u964D\u9806 / \u30B5\u30D6\u30D5\u30A9\u30EB\u30C0",
        L"  I / B / T / N    : \u60C5\u5831 / \u30D5\u30A3\u30EB\u30E0 / \u80CC\u666F / \u30C4\u30EA\u30FC",
        L"  Tab / Ctrl+1..6  : \u30B5\u30E0\u30CD\u30A4\u30EB\u5207\u66FF / 6\u30E2\u30FC\u30C9\u5207\u66FF",
        L"  O / Ctrl+, / Esc : \u958B\u304F / \u8A2D\u5B9A / \u7D42\u4E86",
        L"",
        L"[\u30D0\u30B9\u30B1\u30C3\u30C8\u30FB\u6BD4\u8F03\u30FB\u30D5\u30A1\u30F3\u30AF\u30B7\u30E7\u30F3]",
        L"  Insert / Shift+B : \u30D0\u30B9\u30B1\u30C3\u30C8\u8FFD\u52A0\u89E3\u9664 / \u30D0\u30FC\u8868\u793A",
        L"  F1 / ?           : \u30AD\u30FC\u64CD\u4F5C\u4E00\u89A7\u30D8\u30EB\u30D7",
        L"  F6 / F8          : \u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC / 2\uFF5E4\u679A\u30DE\u30EB\u30C1\u6BD4\u8F03",
        L"  F10 / K          : \u9078\u5B9A\u30D5\u30A9\u30EB\u30C0 (_selected) \u79FB\u52D5",
        L"",
        L"[\u6F2B\u753B\u30FB\u66F8\u5EAB (.zip/.rar/.7z)]",
        L"  W / M / A        : \u898B\u958B\u304D / \u53F3\u7DB4\u3058 / \u3081\u304F\u308A\u6F14\u51FA",
        L"  Shift + \u2190 / \u2192   : \u898B\u958B\u304D 1\u30DA\u30FC\u30B8\u30BA\u30EC\u88DC\u6B63",
        L"  Enter / BackSpace: \u66F8\u5EAB\u306B\u5165\u308B / \u30D5\u30A9\u30EB\u30C0\u3078\u623B\u308B",
        L"  Ctrl + \u2190 / \u2192    : \u524D / \u6B21\u306E\u66F8\u5EAB\u3078\u79FB\u52D5"
    };
    static const wchar_t *const right_col_ja[] = {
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
        L"[\u30D5\u30A1\u30A4\u30EB\u64CD\u4F5C\u30FB\u7DE8\u96C6\u30FB\u9023\u643A]",
        L"  Ctrl+C / Ctrl+E  : \u30D1\u30B9\u30B3\u30D4\u30FC / \u30A8\u30AF\u30B9\u30D7\u30ED\u30FC\u30E9",
        L"  Ctrl+T / Ctrl+Y  : \u50BE\u304D\u88DC\u6B63(\u7DDA) / \u5207\u308A\u629C\u304D",
        L"  Ctrl+D / Ctrl+R  : \u63CF\u753B\u30C4\u30FC\u30EB / \u30EA\u30B5\u30A4\u30BA",
        L"  Ctrl+S / Ctrl+Z  : \u5225\u540D\u4FDD\u5B58 / \u7DE8\u96C6\u3092\u623B\u3059",
        L"  Alt + 1..3       : \u5916\u90E8\u30BD\u30D5\u30C8\u3078\u6E21\u3059"
    };
    static const wchar_t *const left_col_en[] = {
        L"[Basic / View]",
        L"  \u2190 / \u2192, Space    : Prev / Next image (page)",
        L"  Home / End       : First / Last",
        L"  Z, + / X, -      : Zoom in / out (or Wheel)",
        L"  C / 0 / MidClick : Fit \u21D4 100% Actual size",
        L"  Shift (hold)     : Short-edge fit (View / Multi)",
        L"  F / L / R        : Fullscreen / Rotate 90\u00B0",
        L"  Right-drag       : Zoom to selected area",
        L"  S / D / U        : Sort / Descending / Subfolders",
        L"  I / B / T / N    : Info / Strip / BG / Tree",
        L"  Tab / Ctrl+1..6  : Thumbs / Switch 6 Modes",
        L"  O / Ctrl+, / Esc : Open / Settings / Quit",
        L"",
        L"[Basket / Compare / Function]",
        L"  Insert / Shift+B : Toggle Basket / Show Tray",
        L"  F1 / ?           : Keyboard Shortcuts Help",
        L"  F6 / F8          : Slideshow / Multi-Compare",
        L"  F10 / K          : Move to _selected folder",
        L"",
        L"[Book / Archive (.zip/.rar/.7z)]",
        L"  W / M / A        : Spread / RTL / Page-turn FX",
        L"  Shift + \u2190 / \u2192   : Shift spread by 1 page",
        L"  Enter / BackSpace: Enter archive / Return",
        L"  Ctrl + \u2190 / \u2192    : Prev / Next archive"
    };
    static const wchar_t *const right_col_en[] = {
        L"[Effects / RAW / Focus]",
        L"  E / P            : Thunder FX ON / Play once",
        L"  1..5 / \u2191\u2193        : Thunder colors / Speed",
        L"  G                : 4-Color Tone Curve",
        L"  H                : Focus Peaking",
        L"  J                : Toggle RAW Decode (libraw.dll)",
        L"",
        L"[Select / Tournament Mode (V)]",
        L"  \u2190, 1 / \u2192, 2      : Keep Left / Right (or Click)",
        L"  Space / U        : Keep Both / Undo",
        L"  Q / W            : LOCK Left / Right",
        L"  Wheel / +/-      : Synced Zoom (Drag to pan)",
        L"  K / Shift+K      : Pick / Move all kept",
        L"",
        L"[File / Edit / Tools]",
        L"  Ctrl+C / Ctrl+E  : Copy path / Explorer",
        L"  Ctrl+T / Ctrl+Y  : Straighten / Crop",
        L"  Ctrl+D / Ctrl+R  : Draw tools / Resize",
        L"  Ctrl+S / Ctrl+Z  : Save As / Undo edit",
        L"  Alt + 1..3       : Send to external app"
    };
    const wchar_t *const *left_col  = lang_is_en() ? left_col_en  : left_col_ja;
    const wchar_t *const *right_col = lang_is_en() ? right_col_en : right_col_ja;
    int nl = (int)(sizeof(left_col_ja) / sizeof(left_col_ja[0]));
    int nr = (int)(sizeof(right_col_ja) / sizeof(right_col_ja[0]));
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
    DrawTextW(hdc, L_(L"PICathunder  \u30AD\u30FC\u64CD\u4F5C\u4E00\u89A7", L"PICathunder  Keyboard Shortcuts"),
              -1, &hdr_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(160, 178, 208));
    DrawTextW(hdc, PIC_W(PICATHUNDER_VERSION) L" (" PIC_W(PICATHUNDER_BUILD_DATE) L")",
              -1, &hdr_r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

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
    DrawTextW(hdc, L_(L"[H] \u8A73\u7D30\u30D8\u30EB\u30D7 (help_ja.html) \u3092\u958B\u304F   |   F1 / ? / Esc \u307E\u305F\u306F\u30AF\u30EA\u30C3\u30AF\u3067\u9589\u3058\u308B",
                      L"[H] Open Full Help (help_en.html)   |   Press F1 / ? / Esc or click to close"),
              -1, &ftr_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void draw_arc_prompt_overlay(HDC hdc, int cw, int ch)
{
    int card_w = (cw < 480) ? (cw - 32) : 440;
    int card_h = 148;
    int x0, y0;
    RECT dim_r, card, hdr_r, name_r;
    const wchar_t *title;

    if (!g_app.arc_prompt_active) {
        SetRectEmpty(&g_app.arc_prompt_yes_rc);
        SetRectEmpty(&g_app.arc_prompt_no_rc);
        return;
    }

    SetRect(&dim_r, 0, 0, cw, ch);
    fill_alpha_rect(hdc, &dim_r, RGB(0, 0, 0), 110);

    x0 = (cw - card_w) / 2;
    y0 = (ch - card_h) / 2;
    SetRect(&card, x0, y0, x0 + card_w, y0 + card_h);
    fill_alpha_rect(hdc, &card, RGB(18, 22, 32), 248);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(96, 130, 185));
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    title = (g_app.arc_prompt_dir > 0)
        ? L_(L"\u6B21\u306E\u66F8\u5EAB\u3078\u79FB\u52D5\u3057\u307E\u3059\u304B\uFF1F", L"Move to the next archive?")
        : L_(L"\u524D\u306E\u66F8\u5EAB\u3078\u79FB\u52D5\u3057\u307E\u3059\u304B\uFF1F", L"Move to the previous archive?");
    SetRect(&hdr_r, x0 + 18, y0 + 16, x0 + card_w - 18, y0 + 44);
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(245, 248, 255));
    DrawTextW(hdc, title, -1, &hdr_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&name_r, x0 + 18, y0 + 48, x0 + card_w - 18, y0 + 82);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(170, 208, 255));
    DrawTextW(hdc, basename_w(g_app.arc_prompt_path), -1, &name_r,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

    SetRect(&g_app.arc_prompt_yes_rc, x0 + card_w / 2 - 146, y0 + 96, x0 + card_w / 2 - 10, y0 + 128);
    SetRect(&g_app.arc_prompt_no_rc,  x0 + card_w / 2 + 10,  y0 + 96, x0 + card_w / 2 + 146, y0 + 128);

    fill_alpha_rect(hdc, &g_app.arc_prompt_yes_rc, RGB(42, 108, 200), 245);
    fill_alpha_rect(hdc, &g_app.arc_prompt_no_rc,  RGB(48, 54, 68),   240);
    {
        HPEN p1 = CreatePen(PS_SOLID, 1, RGB(120, 178, 255));
        HPEN p2 = CreatePen(PS_SOLID, 1, RGB(95, 105, 125));
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        HGDIOBJ op = SelectObject(hdc, p1);
        Rectangle(hdc, g_app.arc_prompt_yes_rc.left, g_app.arc_prompt_yes_rc.top,
                  g_app.arc_prompt_yes_rc.right, g_app.arc_prompt_yes_rc.bottom);
        SelectObject(hdc, p2);
        Rectangle(hdc, g_app.arc_prompt_no_rc.left, g_app.arc_prompt_no_rc.top,
                  g_app.arc_prompt_no_rc.right, g_app.arc_prompt_no_rc.bottom);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(p1);
        DeleteObject(p2);
    }
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(255, 255, 255));
    DrawTextW(hdc, L_(L"\u306F\u3044 (Enter / \u30DB\u30A4\u30FC\u30EB)", L"Yes (Enter / Wheel)"), -1, &g_app.arc_prompt_yes_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextColor(hdc, RGB(220, 226, 238));
    DrawTextW(hdc, L_(L"\u3044\u3044\u3048 (Esc / \u9006\u56DE\u8EE2)", L"No (Esc / Reverse)"), -1, &g_app.arc_prompt_no_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* -------------------------------------------------------------------------
 * Explorer-like Folder Tree Sidebar
 * ------------------------------------------------------------------------- */

#define TREE_HEADER_H 38
#define TREE_ROW_H    24

static int tree_top_y(void)
{
    return mode_bar_is_pinned() ? MODE_BAR_H : 0;
}

static void tree_ensure_inited(void)
{
    if (!g_app.ftree_inited) {
        folder_tree_init(&g_app.ftree);
        g_app.ftree_inited = 1;
    }
}

static void tree_clamp_scroll(int ch)
{
    int view_h = ch - (tree_top_y() + TREE_HEADER_H);
    int total_h = folder_tree_row_count(&g_app.ftree) * TREE_ROW_H + 8;
    int max_sc = total_h - view_h;
    if (max_sc < 0) max_sc = 0;
    if (g_app.tree_scroll_y < 0) g_app.tree_scroll_y = 0;
    if (g_app.tree_scroll_y > max_sc) g_app.tree_scroll_y = max_sc;
}

static void tree_ensure_row_visible(int row_idx, int ch)
{
    int view_h = ch - (tree_top_y() + TREE_HEADER_H);
    int ry;
    if (row_idx < 0 || view_h <= 0) return;
    ry = row_idx * TREE_ROW_H;
    if (ry < g_app.tree_scroll_y)
        g_app.tree_scroll_y = ry;
    else if (ry + TREE_ROW_H > g_app.tree_scroll_y + view_h)
        g_app.tree_scroll_y = ry + TREE_ROW_H - view_h;
    tree_clamp_scroll(ch);
}

static void tree_sync_to_current(HWND hwnd)
{
    const wchar_t *ref = g_app.filer_active ? g_app.filer.cur_dir
                       : (g_app.zip_arc ? g_app.zip_path : g_app.cur_path);
    RECT rc;
    int row;
    tree_ensure_inited();
    if (!ref || !ref[0]) return;
    row = folder_tree_expand_to_path(&g_app.ftree, ref);
    if (row >= 0) {
        g_app.tree_selected_row = row;
        GetClientRect(hwnd, &rc);
        tree_ensure_row_visible(row, rc.bottom - rc.top);
    }
}

static int get_current_app_mode(void);

static void apply_tree_visibility_for_mode(HWND hwnd, int mode)
{
    int want;
    if (mode < 0 || mode >= 6) return;
    want = g_app.tree_vis_by_mode[mode] ? 1 : 0;
    g_app.tree_visible = want;
    if (want) {
        tree_sync_to_current(hwnd);
    }
    if (g_app.gal_active && hwnd && IsWindow(hwnd)) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        g_app.gal_layout_dirty = 1;
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
    }
}

static void toggle_folder_tree(HWND hwnd)
{
    RECT rc;
    int mode = get_current_app_mode();
    GetClientRect(hwnd, &rc);
    g_app.tree_visible = !g_app.tree_visible;
    if (mode >= 0 && mode < 6) {
        g_app.tree_vis_by_mode[mode] = g_app.tree_visible ? 1 : 0;
        save_settings();
    }
    if (g_app.tree_visible) {
        tree_sync_to_current(hwnd);
    }
    if (g_app.gal_active) {
        g_app.gal_layout_dirty = 1;
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void open_folder_from_tree(HWND hwnd, int row_idx)
{
    const FolderTreeRow *r = folder_tree_get_row(&g_app.ftree, row_idx);
    wchar_t probe[MAX_PATH * 2];
    size_t plen;
    RECT rc;
    int i, loaded = 0;

    if (!r || !r->path || !r->path[0])
        return;

    g_app.tree_selected_row = row_idx;
    if (g_app.filer_active) {
        filer_set_dir(&g_app.filer, r->path, NULL);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    plen = wcslen(r->path);
    if (plen >= MAX_PATH * 2 - 16)
        return;

    if (r->path[plen - 1] == L'\\' || r->path[plen - 1] == L'/')
        _snwprintf(probe, MAX_PATH * 2 - 1, L"%ls__picathunder_dir__", r->path);
    else
        _snwprintf(probe, MAX_PATH * 2 - 1, L"%ls\\__picathunder_dir__", r->path);
    probe[MAX_PATH * 2 - 1] = L'\0';

    img_cache_clear_thumb_prefetch();
    close_active_zip();
    build_dir_list(probe);

    GetClientRect(hwnd, &rc);
    if (g_app.dir_count <= 0) {
        folder_tree_expand(&g_app.ftree, row_idx);
        show_toast(L"\u3053\u306E\u30D5\u30A9\u30EB\u30C0\u306B\u306F\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        if (g_app.gal_active) {
            gal_free_buffers();
            g_app.gal_scroll_y = 0;
            g_app.gal_focus = 0;
            g_app.gal_anchor = -1;
            gal_rebuild_layout(rc.right - rc.left);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    if (g_app.gal_active) {
        wcsncpy(g_app.cur_path, g_app.dir_entries[0].path, MAX_PATH * 2 - 1);
        g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';
        g_app.dir_index = 0;
        gal_free_buffers();
        g_app.gal_scroll_y = 0;
        g_app.gal_focus = 0;
        g_app.gal_anchor = -1;
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
        update_title();
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    for (i = 0; i < g_app.dir_count && i < 16; i++) {
        if (load_image_file(g_app.dir_entries[i].path, 0)) {
            g_app.dir_index = i;
            loaded = 1;
            break;
        }
    }
    if (!loaded) {
        show_toast(L"\u753B\u50CF\u3092\u958B\u3051\u307E\u305B\u3093\u3067\u3057\u305F");
    } else {
        schedule_prefetch();
        update_title();
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static int tree_hit_row(int x, int y)
{
    int row;
    int hdr_bot = tree_top_y() + TREE_HEADER_H;
    if (!g_app.tree_visible || x < 0 || x >= g_app.tree_width - 10 || y < hdr_bot)
        return -1;
    row = (y - hdr_bot + g_app.tree_scroll_y) / TREE_ROW_H;
    if (row < 0 || row >= folder_tree_row_count(&g_app.ftree))
        return -1;
    return row;
}

static void paint_folder_tree(HDC hdc, int ch)
{
    int tw = g_app.tree_width;
    int top0 = tree_top_y();
    int hdr_bot = top0 + TREE_HEADER_H;
    int view_h = ch - hdr_bot;
    int row_cnt, first_row, last_row, i, saved;
    RECT bg_r, hdr_r, title_r;

    if (!g_app.tree_visible || tw <= 0 || ch <= 0)
        return;

    tree_ensure_inited();
    tree_clamp_scroll(ch);
    row_cnt = folder_tree_row_count(&g_app.ftree);

    /* Solid dark sidebar background */
    SetRect(&bg_r, 0, top0, tw, ch);
    {
        HBRUSH br = CreateSolidBrush(RGB(22, 25, 33));
        FillRect(hdc, &bg_r, br);
        DeleteObject(br);
    }

    /* Header bar */
    SetRect(&hdr_r, 0, top0, tw, hdr_bot);
    {
        HBRUSH br = CreateSolidBrush(RGB(16, 19, 26));
        FillRect(hdc, &hdr_r, br);
        DeleteObject(br);
    }
    SetRect(&title_r, 10, top0, tw - 54, hdr_bot);
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(230, 238, 250));
    DrawTextW(hdc, L_(L"\u30D5\u30A9\u30EB\u30C0\u30C4\u30EA\u30FC", L"Folders"), -1, &title_r,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* [◎] sync button & [×] close button */
    SetRect(&g_app.tree_btn_sync,  tw - 50, top0 + 7, tw - 28, top0 + 31);
    SetRect(&g_app.tree_btn_close, tw - 26, top0 + 7, tw - 4,  top0 + 31);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(180, 200, 230));
    DrawTextW(hdc, L"\u25CE", -1, &g_app.tree_btn_sync, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SetTextColor(hdc, RGB(205, 210, 222));
    DrawTextW(hdc, L"\u00D7", -1, &g_app.tree_btn_close, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    /* Header bottom separator */
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(46, 52, 66));
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, 0, hdr_bot - 1, NULL);
        LineTo(hdc, tw, hdr_bot - 1);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }

    /* Rows clipped to body area */
    saved = SaveDC(hdc);
    IntersectClipRect(hdc, 0, hdr_bot, tw - 10, ch);

    first_row = g_app.tree_scroll_y / TREE_ROW_H;
    last_row = (g_app.tree_scroll_y + view_h) / TREE_ROW_H + 1;
    if (first_row < 0) first_row = 0;
    if (last_row > row_cnt) last_row = row_cnt;

    SelectObject(hdc, g_app.hfont_small);
    for (i = first_row; i < last_row; i++) {
        const FolderTreeRow *r = folder_tree_get_row(&g_app.ftree, i);
        int ry = hdr_bot + i * TREE_ROW_H - g_app.tree_scroll_y;
        int indent = 6 + r->depth * 14;
        RECT rr, arrow_r, txt_r;
        if (!r) continue;

        SetRect(&rr, 2, ry, tw - 11, ry + TREE_ROW_H);
        if (g_app.filer_dragging_to_tree && i == g_app.filer_drag_tree_row) {
            HBRUSH br = CreateSolidBrush((GetKeyState(VK_CONTROL) & 0x8000) ? RGB(40, 128, 82) : RGB(180, 115, 32));
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(255, 232, 110));
            HGDIOBJ op, ob;
            FillRect(hdc, &rr, br);
            DeleteObject(br);
            op = SelectObject(hdc, pen);
            ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rr.left, rr.top, rr.right, rr.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        } else if (i == g_app.tree_selected_row) {
            HBRUSH br = CreateSolidBrush(RGB(44, 92, 158));
            FillRect(hdc, &rr, br);
            DeleteObject(br);
        } else if (i == g_app.tree_hover_row) {
            HBRUSH br = CreateSolidBrush(RGB(36, 42, 56));
            FillRect(hdc, &rr, br);
            DeleteObject(br);
        }

        /* Expand/collapse arrow */
        SetRect(&arrow_r, indent, ry, indent + 14, ry + TREE_ROW_H);
        if (r->has_children) {
            SetTextColor(hdc, (i == g_app.tree_selected_row) ? RGB(230, 240, 255) : RGB(150, 162, 184));
            DrawTextW(hdc, r->expanded ? L"\u25BE" : L"\u25B8", -1, &arrow_r,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        /* Mini folder/drive icon */
        {
            int ix = indent + 16;
            int iy = ry + 6;
            HBRUSH fbr = CreateSolidBrush(r->is_drive ? RGB(130, 175, 225) : RGB(225, 185, 85));
            RECT ir1, ir2;
            if (r->is_drive) {
                SetRect(&ir1, ix, iy + 2, ix + 13, iy + 11);
                FillRect(hdc, &ir1, fbr);
            } else {
                SetRect(&ir1, ix, iy, ix + 6, iy + 3);
                SetRect(&ir2, ix, iy + 2, ix + 13, iy + 11);
                FillRect(hdc, &ir1, fbr);
                FillRect(hdc, &ir2, fbr);
            }
            DeleteObject(fbr);
        }

        /* Folder name */
        SetRect(&txt_r, indent + 34, ry, tw - 14, ry + TREE_ROW_H);
        SetTextColor(hdc, (i == g_app.tree_selected_row) ? RGB(255, 255, 255) : RGB(220, 228, 240));
        DrawTextW(hdc, r->name ? r->name : L"", -1, &txt_r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    RestoreDC(hdc, saved);

    /* Slim scrollbar */
    SetRectEmpty(&g_app.tree_sb_track);
    SetRectEmpty(&g_app.tree_sb_thumb);
    {
        int total_h = row_cnt * TREE_ROW_H + 8;
        if (view_h > 20 && total_h > view_h) {
            int th_h = (int)((double)view_h * (double)view_h / (double)total_h);
            int max_sc = total_h - view_h;
            int ty;
            if (th_h < 24) th_h = 24;
            if (th_h > view_h) th_h = view_h;
            ty = hdr_bot + (int)((double)g_app.tree_scroll_y * (double)(view_h - th_h) / (double)max_sc);
            SetRect(&g_app.tree_sb_track, tw - 9, hdr_bot + 2, tw - 2, ch - 2);
            SetRect(&g_app.tree_sb_thumb, tw - 8, ty, tw - 3, ty + th_h);
            {
                HBRUSH br = CreateSolidBrush(g_app.tree_sb_dragging ? RGB(130, 165, 220) : RGB(75, 86, 108));
                FillRect(hdc, &g_app.tree_sb_thumb, br);
                DeleteObject(br);
            }
        }
    }

    /* Right resize border */
    {
        HPEN pen = CreatePen(PS_SOLID, 1, g_app.tree_resizing ? RGB(95, 160, 245) : RGB(52, 60, 78));
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, tw - 1, 0, NULL);
        LineTo(hdc, tw - 1, ch);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

/* -------------------------------------------------------------------------
 * 2-4 Image Multi-Compare Mode (F8: LOCK + Synchronized 100% Zoom/Pan)
 * & Slideshow (F6) & Live Folder Watcher (Tether / Auto-View)
 * ------------------------------------------------------------------------- */

static void multi_stop(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        img_loader_free(&g_app.multi_img[i]);
        g_app.multi_idx[i] = -1;
        g_app.multi_lock[i] = 0;
    }
    g_app.multi_count = 0;
    g_app.multi_dragging = 0;
    g_app.multi_zoom_100 = 0;
    g_app.multi_zoom = 1.0;
    g_app.multi_pan_x = 0.0;
    g_app.multi_pan_y = 0.0;
    g_app.multi_short_fit_active = 0;
    g_app.multi_short_fit_pending = 0;
}

static int multi_calc_short_fit_norm(int mx, int my, double *out_tx, double *out_ty)
{
    int i;
    POINT pt = { mx, my };
    for (i = 0; i < g_app.multi_count; i++) {
        if (PtInRect(&g_app.multi_rects[i], pt)) {
            int x0 = g_app.multi_rects[i].left + 2;
            int y0 = g_app.multi_rects[i].top + 26 + 2;
            int x1 = g_app.multi_rects[i].right - 2;
            int y1 = g_app.multi_rects[i].bottom - 2;
            int vw = x1 - x0;
            int vh = y1 - y0;
            double tx = (vw > 1) ? ((double)(mx - x0) / (double)(vw - 1)) : 0.5;
            double ty = (vh > 1) ? ((double)(my - y0) / (double)(vh - 1)) : 0.5;
            if (tx < 0.0) tx = 0.0;
            if (tx > 1.0) tx = 1.0;
            if (ty < 0.0) ty = 0.0;
            if (ty > 1.0) ty = 1.0;
            if (out_tx) *out_tx = tx;
            if (out_ty) *out_ty = ty;
            return 1;
        }
    }
    return 0;
}

static void multi_load_slot(int slot)
{
    int di;
    if (slot < 0 || slot >= 4) return;
    img_loader_free(&g_app.multi_img[slot]);
    di = g_app.multi_idx[slot];
    if (di >= 0 && di < g_app.dir_count) {
        img_cache_load(g_app.dir_entries[di].path, &g_app.multi_img[slot]);
    }
}

static int multi_is_idx_used(int idx, int ignore_slot)
{
    int i;
    for (i = 0; i < g_app.multi_count; i++) {
        if (i != ignore_slot && g_app.multi_idx[i] == idx)
            return 1;
    }
    return 0;
}

static void multi_start(int count)
{
    int i, cur;
    if (count < 2) count = 2;
    if (count > 4) count = 4;
    if (g_app.dir_count < 2) {
        show_toast(L"\u6BD4\u8F03\u3059\u308B\u753B\u50CF\u304C2\u679A\u4EE5\u4E0A\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    if (count > g_app.dir_count) count = g_app.dir_count;

    g_app.gal_active = 0;
    tour_stop();
    g_app.slide_active = 0;

    if (g_app.multi_count == 0) {
        cur = (g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count) ? g_app.dir_index : 0;
        for (i = 0; i < 4; i++) {
            g_app.multi_lock[i] = 0;
            g_app.multi_idx[i] = -1;
        }
        g_app.multi_count = count;
        for (i = 0; i < count; i++) {
            g_app.multi_idx[i] = (cur + i) % g_app.dir_count;
            multi_load_slot(i);
        }
        g_app.multi_focus = 0;
        g_app.multi_zoom_100 = 0;
        g_app.multi_zoom = 1.0;
        g_app.multi_pan_x = 0.0;
        g_app.multi_pan_y = 0.0;
    } else {
        int old_cnt = g_app.multi_count;
        g_app.multi_count = count;
        for (i = count; i < 4; i++) {
            img_loader_free(&g_app.multi_img[i]);
            g_app.multi_idx[i] = -1;
            g_app.multi_lock[i] = 0;
        }
        for (i = old_cnt; i < count; i++) {
            int base = (i > 0 && g_app.multi_idx[i - 1] >= 0) ? g_app.multi_idx[i - 1] : 0;
            int cand = (base + 1) % g_app.dir_count;
            int tries = 0;
            while (multi_is_idx_used(cand, i) && tries < g_app.dir_count) {
                cand = (cand + 1) % g_app.dir_count;
                tries++;
            }
            g_app.multi_idx[i] = cand;
            g_app.multi_lock[i] = 0;
            multi_load_slot(i);
        }
        if (g_app.multi_focus >= count) g_app.multi_focus = 0;
    }

    {
        wchar_t msg[96];
        _snwprintf(msg, 95, L"\u30DE\u30EB\u30C1\u6BD4\u8F03: %d\u679A\u8868\u793A (F8: \u5207\u66FF / Shift+\u30AF\u30EA\u30C3\u30AF: \u4E00\u6589\u7B49\u500D)", count);
        msg[95] = L'\0';
        show_toast(msg);
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void multi_cycle_layout(void)
{
    if (g_app.multi_count == 0) multi_start(2);
    else if (g_app.multi_count == 2 && g_app.dir_count >= 3) multi_start(3);
    else if (g_app.multi_count == 3 && g_app.dir_count >= 4) multi_start(4);
    else {
        int focus_idx = (g_app.multi_focus >= 0 && g_app.multi_focus < g_app.multi_count)
            ? g_app.multi_idx[g_app.multi_focus] : -1;
        multi_stop();
        if (focus_idx >= 0 && focus_idx < g_app.dir_count) {
            load_image_file(g_app.dir_entries[focus_idx].path, 0);
        }
        show_toast(L"\u30DE\u30EB\u30C1\u6BD4\u8F03\u3092\u7D42\u4E86\u3057\u307E\u3057\u305F");
        InvalidateRect(g_app.hwnd, NULL, FALSE);
    }
}

static void multi_step(int dir)
{
    int i;
    if (g_app.multi_count <= 0 || g_app.dir_count <= 0) return;
    for (i = 0; i < g_app.multi_count; i++) {
        int idx, tries = 0;
        if (g_app.multi_lock[i]) continue;
        idx = g_app.multi_idx[i];
        if (idx < 0) idx = 0;
        do {
            idx = (idx + dir + g_app.dir_count) % g_app.dir_count;
            tries++;
        } while (multi_is_idx_used(idx, i) && tries < g_app.dir_count);
        g_app.multi_idx[i] = idx;
        multi_load_slot(i);
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void multi_select_slot(int slot)
{
    int di, i;
    wchar_t moved[MAX_PATH * 2];
    if (slot < 0 || slot >= g_app.multi_count) return;
    di = g_app.multi_idx[slot];
    if (di < 0 || di >= g_app.dir_count || g_app.zip_arc) {
        show_toast(L"\u66F8\u5EAB\u5185\u30D5\u30A1\u30A4\u30EB\u306F\u79FB\u52D5\u3067\u304D\u307E\u305B\u3093");
        return;
    }
    if (!move_file_to_select_folder(g_app.dir_entries[di].path, moved, MAX_PATH * 2)) {
        show_toast(L"\u9078\u5B9A\u30D5\u30A9\u30EB\u30C0\u3078\u306E\u79FB\u52D5\u306B\u5931\u6557\u3057\u307E\u3057\u305F");
        return;
    }
    free(g_app.dir_entries[di].path);
    free(g_app.dir_entries[di].name);
    if (di < g_app.dir_count - 1) {
        memmove(&g_app.dir_entries[di], &g_app.dir_entries[di + 1],
                (size_t)(g_app.dir_count - 1 - di) * sizeof(DirEntry));
    }
    g_app.dir_count--;
    if (g_app.dir_count < 2) {
        multi_stop();
        if (g_app.dir_count == 1) load_image_file(g_app.dir_entries[0].path, 0);
        else { g_app.has_image = 0; img_loader_free(&g_app.loaded); }
        InvalidateRect(g_app.hwnd, NULL, FALSE);
        return;
    }
    for (i = 0; i < g_app.multi_count; i++) {
        if (g_app.multi_idx[i] > di) g_app.multi_idx[i]--;
    }
    g_app.multi_lock[slot] = 0;
    {
        int cand = (di < g_app.dir_count) ? di : 0;
        int tries = 0;
        while (multi_is_idx_used(cand, slot) && tries < g_app.dir_count) {
            cand = (cand + 1) % g_app.dir_count;
            tries++;
        }
        g_app.multi_idx[slot] = cand;
        multi_load_slot(slot);
    }
    {
        wchar_t msg[128];
        _snwprintf(msg, 127, L"\u9078\u5B9A\u79FB\u52D5: %ls", basename_w(moved));
        msg[127] = L'\0';
        show_toast(msg);
    }
    InvalidateRect(g_app.hwnd, NULL, FALSE);
}

static void paint_multi_compare(HDC hdc, int cw, int ch)
{
    int tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    int bot_h = 28;
    int avail_w = cw - tree_ox;
    int avail_h = ch - bot_h;
    int cols = (g_app.multi_count == 4) ? 2 : g_app.multi_count;
    int rows = (g_app.multi_count == 4) ? 2 : 1;
    int gap = 6;
    int cell_w, cell_h, i;
    RECT bot_r;

    if (cols < 1 || rows < 1 || avail_w < 64 || avail_h < 64) return;
    cell_w = (avail_w - gap * (cols + 1)) / cols;
    cell_h = (avail_h - gap * (rows + 1)) / rows;

    for (i = 0; i < g_app.multi_count; i++) {
        int c = i % cols;
        int r = i / cols;
        int x0 = tree_ox + gap + c * (cell_w + gap);
        int y0 = gap + r * (cell_h + gap);
        int hdr_h = 26;
        RECT pr, hdr_r, img_r, lr;
        const LoadedImage *im = &g_app.multi_img[i];

        SetRect(&pr, x0, y0, x0 + cell_w, y0 + cell_h);
        g_app.multi_rects[i] = pr;

        /* Panel background */
        fill_alpha_rect(hdc, &pr, RGB(16, 18, 24), 235);

        /* Header bar with filename + [LOCK] button */
        SetRect(&hdr_r, x0, y0, x0 + cell_w, y0 + hdr_h);
        fill_alpha_rect(hdc, &hdr_r,
            (i == g_app.multi_focus) ? RGB(36, 62, 102) : RGB(24, 28, 38), 240);

        SetRect(&lr, x0 + cell_w - 58, y0 + 3, x0 + cell_w - 4, y0 + hdr_h - 3);
        g_app.multi_lock_rects[i] = lr;
        fill_alpha_rect(hdc, &lr, g_app.multi_lock[i] ? RGB(200, 115, 30) : RGB(48, 54, 68), 235);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, g_app.multi_lock[i] ? L"LOCK" : L"FREE", -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        {
            RECT tr;
            wchar_t lbl[256];
            const wchar_t *nm = (g_app.multi_idx[i] >= 0 && g_app.multi_idx[i] < g_app.dir_count)
                ? basename_w(g_app.dir_entries[g_app.multi_idx[i]].name) : L"-";
            SetRect(&tr, x0 + 8, y0, lr.left - 6, y0 + hdr_h);
            _snwprintf(lbl, 255, L"[%d] %ls (%d/%d)", i + 1, nm, g_app.multi_idx[i] + 1, g_app.dir_count);
            lbl[255] = L'\0';
            SetTextColor(hdc, RGB(235, 242, 252));
            DrawTextW(hdc, lbl, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }

        /* Image viewport */
        SetRect(&img_r, x0 + 2, y0 + hdr_h + 2, x0 + cell_w - 2, y0 + cell_h - 2);
        if (im->bgr && im->w > 0 && im->h > 0 && img_r.right > img_r.left && img_r.bottom > img_r.top) {
            int vw = img_r.right - img_r.left;
            int vh = img_r.bottom - img_r.top;
            double z;
            int dw, dh, dx, dy, saved;
            BITMAPINFO bmi;

            if (g_app.multi_short_fit_active) {
                double zx = (double)vw / (double)im->w;
                double zy = (double)vh / (double)im->h;
                double tx = g_app.multi_short_fit_tx;
                double ty = g_app.multi_short_fit_ty;
                if (tx < 0.0) tx = 0.0;
                if (tx > 1.0) tx = 1.0;
                if (ty < 0.0) ty = 0.0;
                if (ty > 1.0) ty = 1.0;
                z = (zx > zy) ? zx : zy;
                if (z > 32.0) z = 32.0;
                dw = (int)((double)im->w * z + 0.5);
                dh = (int)((double)im->h * z + 0.5);
                if (dw < 1) dw = 1;
                if (dh < 1) dh = 1;
                dx = img_r.left + ((dw > vw) ? -(int)((double)(dw - vw) * tx + 0.5) : ((vw - dw) / 2));
                dy = img_r.top  + ((dh > vh) ? -(int)((double)(dh - vh) * ty + 0.5) : ((vh - dh) / 2));
            } else {
                if (g_app.multi_zoom_100) {
                    z = g_app.multi_zoom;
                } else {
                    double zx = (double)vw / (double)im->w;
                    double zy = (double)vh / (double)im->h;
                    z = (zx < zy) ? zx : zy;
                }
                dw = (int)((double)im->w * z + 0.5);
                dh = (int)((double)im->h * z + 0.5);
                if (dw < 1) dw = 1;
                if (dh < 1) dh = 1;
                dx = img_r.left + (vw - dw) / 2 + (g_app.multi_zoom_100 ? (int)g_app.multi_pan_x : 0);
                dy = img_r.top  + (vh - dh) / 2 + (g_app.multi_zoom_100 ? (int)g_app.multi_pan_y : 0);
            }

            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = im->w;
            bmi.bmiHeader.biHeight = -im->h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 24;
            bmi.bmiHeader.biCompression = BI_RGB;

            saved = SaveDC(hdc);
            IntersectClipRect(hdc, img_r.left, img_r.top, img_r.right, img_r.bottom);
            SetStretchBltMode(hdc, (g_app.multi_dragging || g_app.multi_short_fit_active) ? COLORONCOLOR : HALFTONE);
            if (!g_app.multi_dragging && !g_app.multi_short_fit_active) SetBrushOrgEx(hdc, 0, 0, NULL);
            StretchDIBits(hdc, dx, dy, dw, dh, 0, 0, im->w, im->h,
                          im->bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
            RestoreDC(hdc, saved);
        }

        /* Focus/lock border */
        {
            COLORREF bc = g_app.multi_lock[i] ? RGB(220, 130, 40)
                        : (i == g_app.multi_focus ? RGB(80, 155, 245) : RGB(52, 58, 72));
            HPEN pen = CreatePen(PS_SOLID, (i == g_app.multi_focus || g_app.multi_lock[i]) ? 2 : 1, bc);
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, pr.left, pr.top, pr.right, pr.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
    }

    /* Bottom status/help bar */
    SetRect(&bot_r, tree_ox, ch - bot_h, cw, ch);
    fill_alpha_rect(hdc, &bot_r, RGB(14, 16, 22), 235);
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(195, 206, 224));
    {
        wchar_t hint[256];
        const wchar_t *mode_lbl = g_app.multi_short_fit_active
            ? L"\u77ED\u8FBA\u30D5\u30A3\u30C3\u30C8\u4E2D"
            : (g_app.multi_zoom_100 ? L"\u540C\u671F\u7B49\u500D\u4E2D" : L"\u30D5\u30A3\u30C3\u30C8\u8868\u793A");
        _snwprintf(hint, 255,
            L"  \u30DE\u30EB\u30C1\u6BD4\u8F03 (%d\u679A)  |  %ls  |  [F8/2/3/4] \u679A\u6570  [\u2190/\u2192/\u30DB\u30A4\u30FC\u30EB] \u9001\u308A  [Shift\u9577\u62BC\u3057] \u77ED\u8FBA\u62E1\u5927  [Shift+\u30AF\u30EA\u30C3\u30AF/C] \u4E00\u6589\u7B49\u500D  [Q/W/E/R] LOCK  [K/F10] \u9078\u5B9A  [Enter/Esc] \u7D42\u4E86",
            g_app.multi_count, mode_lbl);
        hint[255] = L'\0';
        DrawTextW(hdc, hint, -1, &bot_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

static void watch_close(void)
{
    if (g_app.watch_handle != INVALID_HANDLE_VALUE && g_app.watch_handle != NULL) {
        FindCloseChangeNotification(g_app.watch_handle);
        g_app.watch_handle = INVALID_HANDLE_VALUE;
    }
    g_app.watch_dir[0] = L'\0';
    g_app.watch_pending_ms = 0.0;
}

static void watch_update_for_current(void)
{
    wchar_t dir[MAX_PATH * 2];
    const wchar_t *base;
    size_t dlen;

    if (!g_app.watch_enabled || g_app.zip_arc || g_app.include_subfolders || !g_app.cur_path[0] ||
        wcsncmp(g_app.cur_path, L"zip://", 6) == 0) {
        watch_close();
        return;
    }

    base = basename_w(g_app.cur_path);
    dlen = (size_t)(base - g_app.cur_path);
    if (dlen == 0 || dlen >= MAX_PATH * 2) {
        watch_close();
        return;
    }
    memcpy(dir, g_app.cur_path, dlen * sizeof(wchar_t));
    dir[dlen] = L'\0';
    if (dlen > 3 && (dir[dlen - 1] == L'\\' || dir[dlen - 1] == L'/'))
        dir[dlen - 1] = L'\0';

    if (g_app.watch_handle != INVALID_HANDLE_VALUE && _wcsicmp(g_app.watch_dir, dir) == 0)
        return;

    watch_close();
    g_app.watch_handle = FindFirstChangeNotificationW(
        dir, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
    if (g_app.watch_handle != INVALID_HANDLE_VALUE && g_app.watch_handle != NULL) {
        wcsncpy(g_app.watch_dir, dir, MAX_PATH * 2 - 1);
        g_app.watch_dir[MAX_PATH * 2 - 1] = L'\0';
    } else {
        g_app.watch_handle = INVALID_HANDLE_VALUE;
    }
}

static void watch_poll_timer(HWND hwnd, double now)
{
    if (!g_app.watch_enabled || g_app.watch_handle == INVALID_HANDLE_VALUE || g_app.zip_arc)
        return;

    if (WaitForSingleObject(g_app.watch_handle, 0) == WAIT_OBJECT_0) {
        FindNextChangeNotification(g_app.watch_handle);
        g_app.watch_pending_ms = now + 350.0; /* Wait briefly for writer to finish */
    }

    if (g_app.watch_pending_ms > 0.0 && now >= g_app.watch_pending_ms) {
        wchar_t pattern[MAX_PATH * 2];
        WIN32_FIND_DATAW fd;
        HANDLE hf;
        wchar_t newest_path[MAX_PATH * 2] = L"";
        uint64_t newest_mt = 0;

        g_app.watch_pending_ms = 0.0;
        /* Never run synchronous FindFirstFileW dir scans in Gallery or on network/NAS drives */
        if (g_app.gal_active || g_app.tour_active || g_app.multi_count > 0 ||
            g_app.edit_tool != EDIT_TOOL_NONE || is_remote_or_unc_path(g_app.watch_dir))
            return;

        _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls\\*", g_app.watch_dir);
        pattern[MAX_PATH * 2 - 1] = L'\0';
        hf = FindFirstFileW(pattern, &fd);
        if (hf == INVALID_HANDLE_VALUE)
            return;

        {
            int fs_count = 0;
            int has_added = 0;
            do {
                wchar_t full[MAX_PATH * 2];
                int i, known = 0;
                uint64_t mt;
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                if (!is_candidate_file(fd.cFileName)) continue;
                fs_count++;
                _snwprintf(full, MAX_PATH * 2 - 1, L"%ls\\%ls", g_app.watch_dir, fd.cFileName);
                full[MAX_PATH * 2 - 1] = L'\0';
                for (i = 0; i < g_app.dir_count; i++) {
                    if (_wcsicmp(g_app.dir_entries[i].path, full) == 0) {
                        known = 1;
                        break;
                    }
                }
                if (!known) {
                    has_added = 1;
                    mt = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
                    if (mt >= newest_mt) {
                        newest_mt = mt;
                        wcsncpy(newest_path, full, MAX_PATH * 2 - 1);
                        newest_path[MAX_PATH * 2 - 1] = L'\0';
                    }
                }
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);

            if (g_app.gal_active) {
                /* Reflect additions, deletions, and renames in Gallery automatically */
                if (has_added || fs_count != g_app.dir_count) {
                    wchar_t probe[MAX_PATH * 2];
                    RECT rc;
                    _snwprintf(probe, MAX_PATH * 2 - 1, L"%ls\\__picathunder_dir__", g_app.watch_dir);
                    probe[MAX_PATH * 2 - 1] = L'\0';
                    build_dir_list(probe);
                    GetClientRect(hwnd, &rc);
                    gal_free_buffers();
                    gal_rebuild_layout(rc.right - rc.left);
                    gal_schedule_prefetch(rc.bottom - rc.top);
                    update_title();
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            } else if (newest_path[0]) {
                if (load_image_file(newest_path, 1)) {
                    wchar_t msg[160];
                    _snwprintf(msg, 159, L"\u65B0\u898F\u753B\u50CF\u3092\u691C\u51FA: %ls", basename_w(newest_path));
                    msg[159] = L'\0';
                    show_toast(msg);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            } else if (fs_count != g_app.dir_count && g_app.cur_path[0]) {
                /* File deleted/renamed externally in view mode: refresh directory list */
                build_dir_list(g_app.cur_path);
                update_title();
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
    }
}

static int uf_find(int *par, int x)
{
    while (par[x] != x) {
        par[x] = par[par[x]];
        x = par[x];
    }
    return x;
}

static void busy_progress_begin(HWND hwnd, const wchar_t *title, int total)
{
    g_app.busy_prog_active = 1;
    g_app.busy_prog_cancel = 0;
    g_app.busy_prog_done = 0;
    g_app.busy_prog_total = total;
    g_app.busy_prog_last_ms = 0.0;
    SetRectEmpty(&g_app.busy_prog_cancel_rc);
    GetAsyncKeyState(VK_ESCAPE); /* clear prior Esc latched bit */
    wcsncpy(g_app.busy_prog_title, title ? title : L"", 159);
    g_app.busy_prog_title[159] = L'\0';
    g_app.busy_prog_sub[0] = L'\0';
    if (hwnd) {
        InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
    }
}

static int busy_progress_pump(HWND hwnd, const wchar_t *title, const wchar_t *sub, int done, int total, int force)
{
    MSG msg;
    double now = now_ms();

    if (title) {
        wcsncpy(g_app.busy_prog_title, title, 159);
        g_app.busy_prog_title[159] = L'\0';
    }
    if (sub) {
        wcsncpy(g_app.busy_prog_sub, sub, 259);
        g_app.busy_prog_sub[259] = L'\0';
    }
    g_app.busy_prog_done = done;
    g_app.busy_prog_total = total;

    if (hwnd && GetForegroundWindow() == hwnd && (GetAsyncKeyState(VK_ESCAPE) & 0x8001)) {
        g_app.busy_prog_cancel = 1;
    }

    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            PostQuitMessage((int)msg.wParam);
            g_app.busy_prog_cancel = 1;
            break;
        }
        if ((msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) && msg.wParam == VK_ESCAPE) {
            g_app.busy_prog_cancel = 1;
            continue;
        }
        if (msg.message == WM_CLOSE) {
            g_app.busy_prog_cancel = 1;
            continue;
        }
        if ((msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP) && msg.hwnd == hwnd) {
            POINT pt = { (short)LOWORD(msg.lParam), (short)HIWORD(msg.lParam) };
            if (PtInRect(&g_app.busy_prog_cancel_rc, pt)) {
                g_app.busy_prog_cancel = 1;
                continue;
            }
        }
        if (msg.message == WM_PAINT || msg.message == WM_ERASEBKGND || msg.message == WM_TIMER ||
            msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (hwnd && (force || (now - g_app.busy_prog_last_ms) >= 60.0)) {
        wchar_t wtitle[256];
        int pct = (total > 0) ? (done * 100 / total) : 0;
        g_app.busy_prog_last_ms = now;
        _snwprintf(wtitle, 255, L"PICathunder - %ls (%d / %d, %d%%)", g_app.busy_prog_title, done, total, pct);
        wtitle[255] = L'\0';
        SetWindowTextW(hwnd, wtitle);
        InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
    }
    return g_app.busy_prog_cancel;
}

static void busy_progress_end(HWND hwnd)
{
    g_app.busy_prog_active = 0;
    g_app.busy_prog_cancel = 0;
    g_app.busy_prog_sub[0] = L'\0';
    if (hwnd) {
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void paint_busy_progress(HDC hdc, int cw, int ch)
{
    int bw = 440, bh = 104;
    int bx, by, pct, fill_w;
    RECT bg, card, r_title, r_sub, r_bar, r_fill, r_hint;
    wchar_t hdr[220];

    if (!g_app.busy_prog_active || cw < 120 || ch < 120) return;
    if (bw > cw - 32) bw = cw - 32;
    bx = (cw - bw) / 2;
    by = (ch - bh) / 2;

    SetRect(&bg, 0, 0, cw, ch);
    fill_alpha_rect(hdc, &bg, RGB(0, 0, 0), 115);

    SetRect(&card, bx, by, bx + bw, by + bh);
    fill_alpha_rect(hdc, &card, RGB(18, 22, 34), 245);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(88, 155, 240));
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    pct = (g_app.busy_prog_total > 0) ? (g_app.busy_prog_done * 100 / g_app.busy_prog_total) : 0;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    _snwprintf(hdr, 219, L"%ls  %d / %d (%d%%)",
               g_app.busy_prog_title, g_app.busy_prog_done, g_app.busy_prog_total, pct);
    hdr[219] = L'\0';

    SelectObject(hdc, g_app.hfont_ui);
    SetTextColor(hdc, RGB(240, 246, 255));
    SetRect(&r_title, bx + 16, by + 12, bx + bw - 16, by + 34);
    DrawTextW(hdc, hdr, -1, &r_title, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(175, 192, 218));
    SetRect(&r_sub, bx + 16, by + 36, bx + bw - 16, by + 54);
    DrawTextW(hdc, g_app.busy_prog_sub[0] ? g_app.busy_prog_sub : L"...",
              -1, &r_sub, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    SetRect(&r_bar, bx + 16, by + 62, bx + bw - 16, by + 74);
    fill_alpha_rect(hdc, &r_bar, RGB(42, 50, 68), 245);
    if (g_app.busy_prog_total > 0) {
        fill_w = (int)((double)(r_bar.right - r_bar.left) * (double)g_app.busy_prog_done / (double)g_app.busy_prog_total + 0.5);
        if (fill_w < 2 && g_app.busy_prog_done > 0) fill_w = 2;
        if (fill_w > r_bar.right - r_bar.left) fill_w = r_bar.right - r_bar.left;
        if (fill_w > 0) {
            SetRect(&r_fill, r_bar.left, r_bar.top, r_bar.left + fill_w, r_bar.bottom);
            fill_alpha_rect(hdc, &r_fill, RGB(88, 175, 255), 250);
        }
    }

    SetRect(&r_hint, bx + bw - 138, by + 78, bx + bw - 16, by + 99);
    g_app.busy_prog_cancel_rc = r_hint;
    fill_alpha_rect(hdc, &r_hint, RGB(58, 66, 86), 245);
    {
        HPEN bp = CreatePen(PS_SOLID, 1, RGB(120, 140, 175));
        HGDIOBJ op = SelectObject(hdc, bp);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, r_hint.left, r_hint.top, r_hint.right, r_hint.bottom);
        SelectObject(hdc, op);
        SelectObject(hdc, ob);
        DeleteObject(bp);
    }
    SetTextColor(hdc, RGB(230, 238, 250));
    DrawTextW(hdc, L_(L"\u30AD\u30E3\u30F3\u30BB\u30EB (Esc)", L"Cancel (Esc)"),
              -1, &r_hint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void batch_apply_auto_levels(HWND hwnd)
{
    int *targets = NULL;
    int tcnt = 0, i, ok_cnt = 0;
    int use_sel = (g_app.gal_active && gal_selected_count() > 0);
    wchar_t msg[256];

    if (g_app.zip_arc || g_app.dir_count <= 0) {
        show_toast(L"\u66F8\u5EAB\u5185\u3067\u306F\u4E00\u62EC\u9069\u7528\u3067\u304D\u307E\u305B\u3093");
        return;
    }

    targets = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    if (!targets) return;

    for (i = 0; i < g_app.dir_count; i++) {
        if (use_sel && (!g_app.gal_sel || i >= g_app.gal_sel_cnt || !g_app.gal_sel[i]))
            continue;
        if (is_zip_ext_w(g_app.dir_entries[i].path))
            continue;
        targets[tcnt++] = i;
    }
    if (tcnt == 0) {
        free(targets);
        show_toast(L"\u5BFE\u8C61\u306E\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }

    _snwprintf(msg, 255,
        L"%d \u679A\u306E\u753B\u50CF\u306B\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (\u4E2D\u592E\u91CD\u70B9\uFF0B\u6697\u90E8\u88DC\u6B63)\u3092\u4E00\u62EC\u9069\u7528\u3057\u3001\n"
        L"\u5143\u30D5\u30A9\u30EB\u30C0\u5185\u306E \"_autolevel\" \u30D5\u30A9\u30EB\u30C0\u3078\u4FDD\u5B58\u3057\u307E\u3059\u3002\n\u5B9F\u884C\u3057\u307E\u3059\u304B\uFF1F",
        tcnt);
    msg[255] = L'\0';
    if (MessageBoxW(hwnd, msg, L_(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u4E00\u62EC\u9069\u7528", L"Batch Auto-Level"),
                    MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) != IDYES) {
        free(targets);
        return;
    }

    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    busy_progress_begin(hwnd, L_(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u4E00\u62EC\u51E6\u7406", L"Batch Auto-Level"), tcnt);
    for (i = 0; i < tcnt; i++) {
        const wchar_t *src = g_app.dir_entries[targets[i]].path;
        const wchar_t *base = basename_w(src);
        size_t dlen = (size_t)(base - src);
        wchar_t out_dir[MAX_PATH * 2], out_path[MAX_PATH * 2];
        LoadedImage im;

        if (busy_progress_pump(hwnd, NULL, base, i + 1, tcnt, (i == 0 || i + 1 == tcnt)))
            break;

        if (dlen + 16 >= MAX_PATH * 2) continue;
        memcpy(out_dir, src, dlen * sizeof(wchar_t));
        out_dir[dlen] = L'\0';
        wcscat(out_dir, L"_autolevel");
        CreateDirectoryW(out_dir, NULL);

        if (img_loader_load(src, 0, &im)) {
            const wchar_t *dot = wcsrchr(base, L'.');
            img_edit_auto_levels(&im);
            if (dot && (_wcsicmp(dot, L".png") == 0 || _wcsicmp(dot, L".bmp") == 0 ||
                        _wcsicmp(dot, L".jpg") == 0 || _wcsicmp(dot, L".jpeg") == 0)) {
                _snwprintf(out_path, MAX_PATH * 2 - 1, L"%ls\\%ls", out_dir, base);
            } else {
                _snwprintf(out_path, MAX_PATH * 2 - 1, L"%ls\\%ls.jpg", out_dir, base);
            }
            out_path[MAX_PATH * 2 - 1] = L'\0';
            if (img_edit_save_file(&im, out_path, 92))
                ok_cnt++;
            img_loader_free(&im);
        }
    }
    busy_progress_end(hwnd);
    free(targets);
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    update_title();

    _snwprintf(msg, 255, L"%d / %d \u679A\u306B\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63\u3092\u9069\u7528\u3057\u307E\u3057\u305F (_autolevel)", ok_cnt, tcnt);
    msg[255] = L'\0';
    show_toast(msg);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void find_similar_images(HWND hwnd)
{
    int n = g_app.dir_count;
    int limit = (n > 4000) ? 4000 : n;
    uint64_t *hashes = NULL;
    uint8_t *valid = NULL;
    int *par = NULL, *gsize = NULL, *order = NULL, *grp_ids = NULL;
    int i, j, grp_cnt = 0, sim_total = 0, canceled = 0;
    wchar_t msg[256];

    if (limit < 2) {
        show_toast(L"\u6BD4\u8F03\u3059\u308B\u753B\u50CF\u304C2\u679A\u4EE5\u4E0A\u3042\u308A\u307E\u305B\u3093");
        return;
    }

    hashes  = (uint64_t *)calloc((size_t)limit, sizeof(uint64_t));
    valid   = (uint8_t *)calloc((size_t)limit, 1);
    par     = (int *)malloc((size_t)limit * sizeof(int));
    gsize   = (int *)calloc((size_t)limit, sizeof(int));
    order   = (int *)malloc((size_t)limit * sizeof(int));
    grp_ids = (int *)malloc((size_t)limit * sizeof(int));
    if (!hashes || !valid || !par || !gsize || !order || !grp_ids) {
        free(hashes); free(valid); free(par); free(gsize); free(order); free(grp_ids);
        return;
    }

    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    busy_progress_begin(hwnd, L_(L"\u985E\u4F3C\u753B\u50CF\u3092\u89E3\u6790\u4E2D (1/2)...", L"Analyzing images (1/2)..."), limit);
    for (i = 0; i < limit; i++) {
        LoadedImage im;
        par[i] = i;
        if ((i & 7) == 0 || i + 1 == limit) {
            if (busy_progress_pump(hwnd, NULL, basename_w(g_app.dir_entries[i].path), i + 1, limit, (i == 0 || i + 1 == limit))) {
                canceled = 1;
                break;
            }
        }
        if (is_zip_ext_w(g_app.dir_entries[i].path))
            continue;
        memset(&im, 0, sizeof(im));
        if (img_cache_get_thumb(g_app.dir_entries[i].path, &im) ||
            img_loader_load(g_app.dir_entries[i].path, 64, &im)) {
            hashes[i] = img_edit_compute_dhash64(&im);
            valid[i] = 1;
            img_loader_free(&im);
        }
    }

    /* Cluster images with Hamming distance <= 8 (64-bit dHash, >=87.5% perceptual similarity) */
    if (!canceled) {
        busy_progress_pump(hwnd, L_(L"\u985E\u4F3C\u5EA6\u3092\u6BD4\u8F03\u4E2D (2/2)...", L"Comparing similarity (2/2)..."),
                           L_(L"\u30B0\u30EB\u30FC\u30D7\u5316\u3057\u3066\u3044\u307E\u3059...", L"Clustering matches..."),
                           0, limit, 1);
        for (i = 0; i < limit; i++) {
            if ((i & 63) == 0 || i + 1 == limit) {
                if (busy_progress_pump(hwnd, NULL, NULL, i + 1, limit, (i + 1 == limit))) {
                    canceled = 1;
                    break;
                }
            }
            if (!valid[i]) continue;
            for (j = i + 1; j < limit; j++) {
                uint64_t diff;
                if (!valid[j]) continue;
                diff = hashes[i] ^ hashes[j];
                if (__builtin_popcountll(diff) <= 8) {
                    int ri = uf_find(par, i);
                    int rj = uf_find(par, j);
                    if (ri != rj) par[rj] = ri;
                }
            }
        }
    }

    busy_progress_end(hwnd);
    if (canceled) {
        SetCursor(LoadCursorW(NULL, IDC_ARROW));
        free(hashes); free(valid); free(par); free(gsize); free(order); free(grp_ids);
        update_title();
        show_toast(L"\u985E\u4F3C\u753B\u50CF\u691C\u7D22\u3092\u30AD\u30E3\u30F3\u30BB\u30EB\u3057\u307E\u3057\u305F");
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    for (i = 0; i < limit; i++) {
        if (valid[i]) gsize[uf_find(par, i)]++;
    }

    /* Collect all images belonging to clusters of size >= 2, grouped together */
    for (i = 0; i < limit; i++) {
        if (valid[i] && uf_find(par, i) == i && gsize[i] >= 2) {
            grp_cnt++;
            for (j = 0; j < limit; j++) {
                if (valid[j] && uf_find(par, j) == i) {
                    order[sim_total] = j;
                    grp_ids[sim_total] = grp_cnt;
                    sim_total++;
                }
            }
        }
    }

    SetCursor(LoadCursorW(NULL, IDC_ARROW));

    if (sim_total < 2) {
        free(hashes); free(valid); free(par); free(gsize); free(order); free(grp_ids);
        update_title();
        show_toast(L"\u985E\u4F3C\u753B\u50CF\u306F\u898B\u3064\u304B\u308A\u307E\u305B\u3093\u3067\u3057\u305F");
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    /* Build a filtered list of similar groups and open in Gallery for instant side-by-side review */
    {
        DirEntry *ne = (DirEntry *)calloc((size_t)sim_total, sizeof(DirEntry));
        if (ne) {
            RECT rc;
            for (i = 0; i < sim_total; i++) {
                const DirEntry *src = &g_app.dir_entries[order[i]];
                ne[i].path = _wcsdup(src->path);
                ne[i].name = _wcsdup(src->name);
                ne[i].size = src->size;
                ne[i].mtime = src->mtime;
                ne[i].rand_key = src->rand_key;
                ne[i].rating_val = src->rating_val;
                ne[i].sim_group = grp_ids[i];
            }
            free_dir_list();
            g_app.dir_entries = ne;
            g_app.dir_count = sim_total;
            g_app.dir_index = 0;
            g_app.gal_group_mode = GAL_GRP_NONE;
            gal_free_buffers();
            g_app.gal_active = 1;
            g_app.gal_scroll_y = 0;
            g_app.gal_focus = 0;
            g_app.gal_anchor = -1;
            GetClientRect(hwnd, &rc);
            gal_rebuild_layout(rc.right - rc.left);
            gal_schedule_prefetch(rc.bottom - rc.top);
            update_title();
            _snwprintf(msg, 255, L"\u985E\u4F3C\u753B\u50CF: %d \u30B0\u30EB\u30FC\u30D7 (%d \u679A) \u3092\u691C\u51FA [F8:\u30DE\u30EB\u30C1\u6BD4\u8F03 / V:\u52DD\u3061\u629C\u304D / \u53F3\u30AF\u30EA\u30C3\u30AF:\u30EA\u30B9\u30C8\u4FDD\u5B58]",
                       grp_cnt, sim_total);
            msg[255] = L'\0';
            show_toast(msg);
        }
    }

    free(hashes); free(valid); free(par); free(gsize); free(order); free(grp_ids);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* -------------------------------------------------------------------------
 * ViX-style Depth-First (DFS) Folder Traversal (Ctrl+Up / Ctrl+Down)
 * ------------------------------------------------------------------------- */

static int dir_has_media_file(const wchar_t *dir)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hf;
    size_t dlen;
    if (!dir || !dir[0]) return 0;
    dlen = wcslen(dir);
    if (dlen >= MAX_PATH * 2 - 4) return 0;
    if (dir[dlen - 1] == L'\\' || dir[dlen - 1] == L'/')
        _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*", dir);
    else
        _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls\\*", dir);
    pattern[MAX_PATH * 2 - 1] = L'\0';
    hf = FindFirstFileW(pattern, &fd);
    if (hf == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (is_candidate_file(fd.cFileName)) {
            FindClose(hf);
            return 1;
        }
    } while (FindNextFileW(hf, &fd));
    FindClose(hf);
    return 0;
}

static void step_folder_dfs(HWND hwnd, int dir_step)
{
    wchar_t cur_dir[MAX_PATH * 2] = L"";
    wchar_t next_dir[MAX_PATH * 2] = L"";
    wchar_t probe[MAX_PATH * 2];
    RECT rc;
    int i;

    if (g_app.filer_active && g_app.filer.cur_dir[0]) {
        wcsncpy(cur_dir, g_app.filer.cur_dir, MAX_PATH * 2 - 1);
    } else if (g_app.zip_arc && g_app.zip_path[0]) {
        const wchar_t *sep = wcsrchr(g_app.zip_path, L'\\');
        if (!sep) sep = wcsrchr(g_app.zip_path, L'/');
        if (sep && sep > g_app.zip_path) {
            size_t n = (size_t)(sep - g_app.zip_path);
            if (n >= MAX_PATH * 2) n = MAX_PATH * 2 - 1;
            memcpy(cur_dir, g_app.zip_path, n * sizeof(wchar_t));
            cur_dir[n] = L'\0';
        }
    } else if (g_app.cur_path[0]) {
        const wchar_t *sep = wcsrchr(g_app.cur_path, L'\\');
        if (!sep) sep = wcsrchr(g_app.cur_path, L'/');
        if (sep && sep > g_app.cur_path) {
            size_t n = (size_t)(sep - g_app.cur_path);
            if (n >= MAX_PATH * 2) n = MAX_PATH * 2 - 1;
            memcpy(cur_dir, g_app.cur_path, n * sizeof(wchar_t));
            cur_dir[n] = L'\0';
        }
    }
    if (!cur_dir[0]) return;

    if (!folder_tree_step_dfs(cur_dir, dir_step, g_app.filer_active ? NULL : dir_has_media_file,
                              next_dir, MAX_PATH * 2)) {
        show_toast(dir_step > 0
            ? L_(L"\u3053\u308C\u4EE5\u4E0A\u6B21\u306E\u30D5\u30A9\u30EB\u30C0\u306F\u3042\u308A\u307E\u305B\u3093", L"No next folder")
            : L_(L"\u3053\u308C\u4EE5\u4E0A\u524D\u306E\u30D5\u30A9\u30EB\u30C0\u306F\u3042\u308A\u307E\u305B\u3093", L"No previous folder"));
        return;
    }

    img_cache_clear_thumb_prefetch();

    if (g_app.tree_visible) {
        int r = folder_tree_expand_to_path(&g_app.ftree, next_dir);
        if (r >= 0) g_app.tree_selected_row = r;
    }

    if (g_app.filer_active) {
        filer_set_dir(&g_app.filer, next_dir, NULL);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    _snwprintf(probe, MAX_PATH * 2 - 1, L"%ls\\__picathunder_dir__", next_dir);
    probe[MAX_PATH * 2 - 1] = L'\0';
    close_active_zip();
    build_dir_list(probe);
    GetClientRect(hwnd, &rc);

    if (g_app.dir_count <= 0) {
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    if (g_app.gal_active) {
        wcsncpy(g_app.cur_path, g_app.dir_entries[0].path, MAX_PATH * 2 - 1);
        g_app.cur_path[MAX_PATH * 2 - 1] = L'\0';
        g_app.dir_index = 0;
        gal_free_buffers();
        g_app.gal_scroll_y = 0;
        g_app.gal_focus = 0;
        g_app.gal_anchor = -1;
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
        update_title();
    } else {
        for (i = 0; i < g_app.dir_count && i < 16; i++) {
            if (load_image_file(g_app.dir_entries[i].path, 0)) {
                g_app.dir_index = i;
                break;
            }
        }
    }
    watch_update_for_current();
    {
        wchar_t msg[256];
        _snwprintf(msg, 255, L"[%ls] %ls (%d)",
            dir_step > 0 ? L"DFS \u2193" : L"DFS \u2191", basename_w(next_dir), g_app.dir_count);
        msg[255] = L'\0';
        show_toast(msg);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

/* -------------------------------------------------------------------------
 * Batch Pre-generate Thumbnails for Current Folder
 * ------------------------------------------------------------------------- */

static void batch_generate_thumbs(HWND hwnd)
{
    int i, done = 0, canceled = 0;
    wchar_t msg[256];
    if (g_app.dir_count <= 0 || g_app.zip_arc) {
        show_toast(L_(L"\u5BFE\u8C61\u306E\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093", L"No images to cache"));
        return;
    }
    busy_progress_begin(hwnd,
        L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u3092\u4E00\u62EC\u4F5C\u6210\u4E2D...", L"Batch-building thumbnails..."),
        g_app.dir_count);
    for (i = 0; i < g_app.dir_count; i++) {
        if (busy_progress_pump(hwnd, NULL, g_app.dir_entries[i].name, i + 1, g_app.dir_count, (i == 0 || i + 1 == g_app.dir_count))) {
            canceled = 1;
            break;
        }
        if (img_cache_generate_thumb_sync(g_app.dir_entries[i].path, 1))
            done++;
    }
    busy_progress_end(hwnd);
    if (canceled) {
        _snwprintf(msg, 255,
            L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u4E00\u62EC\u4F5C\u6210\u3092\u30AD\u30E3\u30F3\u30BB\u30EB\u3057\u307E\u3057\u305F: %d / %d \u679A",
               L"Batch thumbnails canceled: %d / %d"), done, g_app.dir_count);
    } else {
        _snwprintf(msg, 255,
            L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u4E00\u62EC\u4F5C\u6210\u5B8C\u4E86: %d / %d \u679A",
               L"Batch thumbnails done: %d / %d"), done, g_app.dir_count);
    }
    msg[255] = L'\0';
    show_toast(msg);
    update_title();
    InvalidateRect(hwnd, NULL, FALSE);
}

/* -------------------------------------------------------------------------
 * Exif / WinComment (XPComment) / UserComment / PNG Metadata Text Search
 * ------------------------------------------------------------------------- */

typedef struct SimplePromptState {
    const wchar_t *title;
    const wchar_t *label;
    wchar_t       *buf;
    int            cap;
    int            ok;
    HWND           hEdit;
} SimplePromptState;

static LRESULT CALLBACK simple_prompt_wndproc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    SimplePromptState *st = (SimplePromptState *)GetWindowLongPtrW(hDlg, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        HFONT hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HWND hLbl, hOk, hCan;
        st = (SimplePromptState *)cs->lpCreateParams;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)st);
        hLbl = CreateWindowW(L"STATIC", st->label, WS_CHILD | WS_VISIBLE,
                             14, 12, 392, 20, hDlg, NULL, cs->hInstance, NULL);
        st->hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", st->buf,
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                    14, 36, 392, 24, hDlg, (HMENU)101, cs->hInstance, NULL);
        hOk  = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                             238, 72, 80, 26, hDlg, (HMENU)IDOK, cs->hInstance, NULL);
        hCan = CreateWindowW(L"BUTTON", L_(L"\u30AD\u30E3\u30F3\u30BB\u30EB", L"Cancel"),
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                             326, 72, 80, 26, hDlg, (HMENU)IDCANCEL, cs->hInstance, NULL);
        SendMessageW(hLbl, WM_SETFONT, (WPARAM)hf, FALSE);
        SendMessageW(st->hEdit, WM_SETFONT, (WPARAM)hf, FALSE);
        SendMessageW(hOk, WM_SETFONT, (WPARAM)hf, FALSE);
        SendMessageW(hCan, WM_SETFONT, (WPARAM)hf, FALSE);
        SendMessageW(st->hEdit, EM_SETSEL, 0, -1);
        SetFocus(st->hEdit);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK && st) {
            GetWindowTextW(st->hEdit, st->buf, st->cap);
            st->ok = 1;
            DestroyWindow(hDlg);
            return 0;
        } else if (LOWORD(wp) == IDCANCEL) {
            DestroyWindow(hDlg);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hDlg);
        return 0;
    }
    return DefWindowProcW(hDlg, msg, wp, lp);
}

static int prompt_simple_text(HWND owner, const wchar_t *title, const wchar_t *label, wchar_t *buf, int cap)
{
    static int cls_reg = 0;
    SimplePromptState st;
    HWND hDlg;
    RECT rc_o;
    int dw = 432, dh = 144, x, y;
    MSG msg;

    if (!cls_reg) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = simple_prompt_wndproc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicaThunderPromptDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    st.title = title;
    st.label = label;
    st.buf = buf;
    st.cap = cap;
    st.ok = 0;
    st.hEdit = NULL;

    GetWindowRect(owner, &rc_o);
    x = rc_o.left + ((rc_o.right - rc_o.left) - dw) / 2;
    y = rc_o.top  + ((rc_o.bottom - rc_o.top) - dh) / 2;

    EnableWindow(owner, FALSE);
    hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"PicaThunderPromptDlg", title,
                           WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                           x, y, dw, dh, owner, NULL, GetModuleHandleW(NULL), &st);
    while (IsWindow(hDlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(hDlg, WM_COMMAND, IDOK, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            SendMessageW(hDlg, WM_COMMAND, IDCANCEL, 0);
            continue;
        }
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    return st.ok;
}

static int wcsistr_contains(const wchar_t *hay, const wchar_t *needle)
{
    size_t nlen;
    if (!hay || !needle || !needle[0]) return 0;
    nlen = wcslen(needle);
    for (; *hay; hay++) {
        size_t i = 0;
        while (i < nlen && hay[i] && towlower(hay[i]) == towlower(needle[i]))
            i++;
        if (i == nlen) return 1;
    }
    return 0;
}

static void search_exif_text_dialog(HWND hwnd)
{
    wchar_t query[256];
    wchar_t *tokens[16];
    wchar_t qcopy[256];
    int ntok = 0, i, hit_cnt = 0;
    int *hits = NULL;
    wchar_t *meta_buf = NULL;
    wchar_t *p;

    if (g_app.dir_count <= 0 || g_app.zip_arc) {
        show_toast(L_(L"\u691C\u7D22\u5BFE\u8C61\u306E\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093", L"No images to search"));
        return;
    }

    wcsncpy(query, g_app.last_exif_query, 255);
    query[255] = L'\0';
    if (!prompt_simple_text(hwnd,
            L_(L"Exif / WinComment \u6587\u5B57\u691C\u7D22", L"Search Exif / WinComment Text"),
            L_(L"\u30AD\u30FC\u30EF\u30FC\u30C9\uFF08\u30B9\u30DA\u30FC\u30B9\u533A\u5207\u308A AND / XPComment\u30FBUserComment\u30FBPNG\u5BFE\u5FDC\uFF09:",
               L"Keywords (space-separated AND; searches WinComment/UserComment/Exif/PNG):"),
            query, 256))
        return;

    wcsncpy(g_app.last_exif_query, query, 255);
    g_app.last_exif_query[255] = L'\0';

    wcsncpy(qcopy, query, 255);
    qcopy[255] = L'\0';
    p = qcopy;
    while (*p && ntok < 16) {
        while (*p == L' ' || *p == L'\t' || *p == L'\u3000') p++;
        if (!*p) break;
        tokens[ntok++] = p;
        while (*p && *p != L' ' && *p != L'\t' && *p != L'\u3000') p++;
        if (*p) *p++ = L'\0';
    }
    if (ntok == 0) return;

    hits = (int *)malloc((size_t)g_app.dir_count * sizeof(int));
    meta_buf = (wchar_t *)malloc(16384 * sizeof(wchar_t));
    if (!hits || !meta_buf) { free(hits); free(meta_buf); return; }

    busy_progress_begin(hwnd,
        L_(L"Exif / WinComment \u3092\u691C\u7D22\u4E2D...", L"Searching Exif / WinComment..."),
        g_app.dir_count);
    for (i = 0; i < g_app.dir_count; i++) {
        if (busy_progress_pump(hwnd, NULL, g_app.dir_entries[i].name, i + 1, g_app.dir_count, (i == 0 || i + 1 == g_app.dir_count)))
            break;
        if (fx_extract_metadata_text(g_app.dir_entries[i].path, meta_buf, 16384)) {
            int t, ok = 1;
            for (t = 0; t < ntok; t++) {
                if (!wcsistr_contains(meta_buf, tokens[t])) { ok = 0; break; }
            }
            if (ok) hits[hit_cnt++] = i;
        }
    }
    busy_progress_end(hwnd);

    if (hit_cnt <= 0) {
        free(hits); free(meta_buf);
        show_toast(L_(L"\u4E00\u81F4\u3059\u308B\u753B\u50CF\u306F\u898B\u3064\u304B\u308A\u307E\u305B\u3093\u3067\u3057\u305F", L"No matching images found"));
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    {
        DirEntry *ne = (DirEntry *)calloc((size_t)hit_cnt, sizeof(DirEntry));
        if (ne) {
            RECT rc;
            wchar_t msg[256];
            for (i = 0; i < hit_cnt; i++) {
                const DirEntry *src = &g_app.dir_entries[hits[i]];
                ne[i].path = _wcsdup(src->path);
                ne[i].name = _wcsdup(src->name);
                ne[i].size = src->size;
                ne[i].mtime = src->mtime;
                ne[i].rand_key = src->rand_key;
                ne[i].rating_val = src->rating_val;
            }
            free_dir_list();
            g_app.dir_entries = ne;
            g_app.dir_count = hit_cnt;
            g_app.dir_index = 0;
            g_app.gal_group_mode = GAL_GRP_NONE;
            gal_free_buffers();
            g_app.gal_active = 1;
            g_app.gal_scroll_y = 0;
            g_app.gal_focus = 0;
            g_app.gal_anchor = -1;
            GetClientRect(hwnd, &rc);
            gal_rebuild_layout(rc.right - rc.left);
            gal_schedule_prefetch(rc.bottom - rc.top);
            update_title();
            _snwprintf(msg, 255,
                L_(L"Exif/WinComment \u691C\u7D22: \"%ls\" \u2192 %d \u679A\u30D2\u30C3\u30C8",
                   L"Exif/WinComment search: \"%ls\" -> %d match(es)"), query, hit_cnt);
            msg[255] = L'\0';
            show_toast(msg);
        }
    }
    free(hits);
    free(meta_buf);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* -------------------------------------------------------------------------
 * Color-Based Image Search (HSV similarity using cached thumbnails)
 * ------------------------------------------------------------------------- */

static void rgb_to_hsv_f(int r, int g, int b, float *h, float *s, float *v)
{
    float rf = (float)r / 255.0f, gf = (float)g / 255.0f, bf = (float)b / 255.0f;
    float mx = rf > gf ? (rf > bf ? rf : bf) : (gf > bf ? gf : bf);
    float mn = rf < gf ? (rf < bf ? rf : bf) : (gf < bf ? gf : bf);
    float d = mx - mn;
    *v = mx;
    *s = (mx > 1e-4f) ? (d / mx) : 0.0f;
    if (d < 1e-4f) {
        *h = 0.0f;
    } else if (mx == rf) {
        *h = 60.0f * fmodf(((gf - bf) / d), 6.0f);
        if (*h < 0.0f) *h += 360.0f;
    } else if (mx == gf) {
        *h = 60.0f * (((bf - rf) / d) + 2.0f);
    } else {
        *h = 60.0f * (((rf - gf) / d) + 4.0f);
    }
}

typedef struct ColorMatchItem {
    int   idx;
    float score;
} ColorMatchItem;

static int cmp_color_match_desc(const void *pa, const void *pb)
{
    const ColorMatchItem *a = (const ColorMatchItem *)pa;
    const ColorMatchItem *b = (const ColorMatchItem *)pb;
    if (b->score > a->score) return 1;
    if (b->score < a->score) return -1;
    return a->idx - b->idx;
}

static float compute_color_match_score(const LoadedImage *img, float th, float ts, float tv)
{
    int y, x, step_y, step_x;
    int total = 0;
    float acc = 0.0f;
    int target_achrom = (ts < 0.18f);

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0) return 0.0f;
    step_y = (img->h > 48) ? (img->h / 48) : 1;
    step_x = (img->w > 48) ? (img->w / 48) : 1;

    for (y = 0; y < img->h; y += step_y) {
        const uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = 0; x < img->w; x += step_x) {
            const uint8_t *p = row + x * 3;
            float ph, ps, pv;
            rgb_to_hsv_f(p[2], p[1], p[0], &ph, &ps, &pv);
            total++;
            if (target_achrom) {
                if (ps < 0.24f) {
                    float dv = fabsf(pv - tv);
                    if (dv < 0.26f) acc += (1.0f - dv / 0.26f);
                }
            } else {
                if (ps >= 0.18f && pv >= 0.12f) {
                    float dh = fabsf(ph - th);
                    if (dh > 180.0f) dh = 360.0f - dh;
                    if (dh < 34.0f) {
                        float w_h = 1.0f - (dh / 34.0f);
                        float w_sv = 1.0f - 0.35f * fabsf(ps - ts) - 0.35f * fabsf(pv - tv);
                        if (w_sv < 0.2f) w_sv = 0.2f;
                        acc += w_h * w_sv;
                    }
                }
            }
        }
    }
    return total > 0 ? (acc / (float)total) : 0.0f;
}

static void search_by_color_dialog(HWND hwnd)
{
    static COLORREF cust_colors[16] = {
        RGB(220, 40, 40),  RGB(240, 128, 30), RGB(240, 215, 40), RGB(50, 180, 75),
        RGB(40, 185, 215), RGB(45, 95, 225),  RGB(145, 65, 210), RGB(235, 95, 165),
        RGB(140, 90, 50),  RGB(245, 245, 245),RGB(140, 140, 140),RGB(25, 25, 25),
        RGB(255, 200, 160),RGB(170, 220, 255),RGB(180, 235, 180),RGB(255, 240, 170)
    };
    CHOOSECOLORW cc;
    float th, ts, tv;
    ColorMatchItem *matches = NULL;
    int mcnt = 0, i;

    if (g_app.dir_count <= 0 || g_app.zip_arc) {
        show_toast(L_(L"\u691C\u7D22\u5BFE\u8C61\u306E\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093", L"No images to search"));
        return;
    }

    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd;
    cc.lpCustColors = cust_colors;
    cc.rgbResult = g_app.last_color_query ? g_app.last_color_query : RGB(45, 95, 225);
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc))
        return;

    g_app.last_color_query = cc.rgbResult;
    rgb_to_hsv_f(GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult), &th, &ts, &tv);

    matches = (ColorMatchItem *)malloc((size_t)g_app.dir_count * sizeof(ColorMatchItem));
    if (!matches) return;

    busy_progress_begin(hwnd,
        L_(L"\u8272\u3067\u753B\u50CF\u3092\u691C\u7D22\u4E2D...", L"Searching images by color..."),
        g_app.dir_count);
    for (i = 0; i < g_app.dir_count; i++) {
        LoadedImage tmp;
        int ok = 0;
        if (busy_progress_pump(hwnd, NULL, g_app.dir_entries[i].name, i + 1, g_app.dir_count, (i == 0 || i + 1 == g_app.dir_count)))
            break;
        memset(&tmp, 0, sizeof(tmp));
        if (img_cache_get_thumb(g_app.dir_entries[i].path, &tmp)) {
            ok = 1;
        } else if (img_loader_load(g_app.dir_entries[i].path, 128, &tmp)) {
            ok = 1;
        }
        if (ok) {
            float sc = compute_color_match_score(&tmp, th, ts, tv);
            img_loader_free(&tmp);
            if (sc >= 0.08f) {
                matches[mcnt].idx = i;
                matches[mcnt].score = sc;
                mcnt++;
            }
        }
    }
    busy_progress_end(hwnd);

    if (mcnt <= 0) {
        free(matches);
        show_toast(L_(L"\u6307\u5B9A\u8272\u306B\u8FD1\u3044\u753B\u50CF\u306F\u898B\u3064\u304B\u308A\u307E\u305B\u3093\u3067\u3057\u305F", L"No color-matching images found"));
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }

    qsort(matches, (size_t)mcnt, sizeof(ColorMatchItem), cmp_color_match_desc);

    {
        DirEntry *ne = (DirEntry *)calloc((size_t)mcnt, sizeof(DirEntry));
        if (ne) {
            RECT rc;
            wchar_t msg[256];
            for (i = 0; i < mcnt; i++) {
                const DirEntry *src = &g_app.dir_entries[matches[i].idx];
                ne[i].path = _wcsdup(src->path);
                ne[i].name = _wcsdup(src->name);
                ne[i].size = src->size;
                ne[i].mtime = src->mtime;
                ne[i].rand_key = src->rand_key;
                ne[i].rating_val = src->rating_val;
            }
            free_dir_list();
            g_app.dir_entries = ne;
            g_app.dir_count = mcnt;
            g_app.dir_index = 0;
            g_app.gal_group_mode = GAL_GRP_NONE;
            gal_free_buffers();
            g_app.gal_active = 1;
            g_app.gal_scroll_y = 0;
            g_app.gal_focus = 0;
            g_app.gal_anchor = -1;
            GetClientRect(hwnd, &rc);
            gal_rebuild_layout(rc.right - rc.left);
            gal_schedule_prefetch(rc.bottom - rc.top);
            update_title();
            _snwprintf(msg, 255,
                L_(L"\u8272\u691C\u7D22: %d \u679A\u30D2\u30C3\u30C8\uFF08\u4E00\u81F4\u5EA6\u9806\uFF09",
                   L"Color search: %d match(es) (sorted by similarity)"), mcnt);
            msg[255] = L'\0';
            show_toast(msg);
        }
    }
    free(matches);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* -------------------------------------------------------------------------
 * Gamepad Input Polling (XInput + winmm joyGetPosEx)
 * ------------------------------------------------------------------------- */

static void poll_gamepad_input(HWND hwnd, double now)
{
    GamepadSnapshot gp;
    if (GetForegroundWindow() != hwnd) return;
    if (!gamepad_poll(now, &gp) || !gp.connected) return;

    /* Right stick smooth pan when zoomed in view/book mode */
    if (!g_app.gal_active && !g_app.filer_active && !g_app.tour_active &&
        g_app.has_image && g_app.fit_mode == 0 && (fabsf(gp.rx) > 0.01f || fabsf(gp.ry) > 0.01f)) {
        g_app.pan_x -= (double)gp.rx * 22.0;
        g_app.pan_y += (double)gp.ry * 22.0;
        InvalidateRect(hwnd, NULL, FALSE);
    }

    if (g_app.tour_active) {
        if (gp.pressed & (GP_BTN_LEFT | GP_BTN_LB))  SendMessageW(hwnd, WM_KEYDOWN, VK_LEFT, 0);
        if (gp.pressed & (GP_BTN_RIGHT | GP_BTN_RB)) SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 0);
        if (gp.pressed & GP_BTN_A) SendMessageW(hwnd, WM_KEYDOWN, 'K', 0);
        if (gp.pressed & GP_BTN_B) SendMessageW(hwnd, WM_KEYDOWN, 'U', 0);
        if (gp.pressed & GP_BTN_X) SendMessageW(hwnd, WM_KEYDOWN, 'Q', 0);
        if (gp.pressed & GP_BTN_Y) SendMessageW(hwnd, WM_KEYDOWN, 'W', 0);
        if (gp.pressed & GP_BTN_START) SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
        return;
    }

    if (g_app.gal_active) {
        if (gp.pressed & GP_BTN_UP)    SendMessageW(hwnd, WM_KEYDOWN, VK_UP, 0);
        if (gp.pressed & GP_BTN_DOWN)  SendMessageW(hwnd, WM_KEYDOWN, VK_DOWN, 0);
        if (gp.pressed & GP_BTN_LEFT)  SendMessageW(hwnd, WM_KEYDOWN, VK_LEFT, 0);
        if (gp.pressed & GP_BTN_RIGHT) SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 0);
        if (gp.pressed & GP_BTN_A)     SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
        if (gp.pressed & GP_BTN_B)     SendMessageW(hwnd, WM_KEYDOWN, VK_TAB, 0);
        if (gp.pressed & GP_BTN_LB)    step_folder_dfs(hwnd, -1);
        if (gp.pressed & GP_BTN_RB)    step_folder_dfs(hwnd, +1);
        if (gp.pressed & GP_BTN_LT)    SendMessageW(hwnd, WM_KEYDOWN, VK_OEM_MINUS, 0);
        if (gp.pressed & GP_BTN_RT)    SendMessageW(hwnd, WM_KEYDOWN, VK_OEM_PLUS, 0);
        return;
    }

    /* View / Book mode */
    if (gp.pressed & (GP_BTN_RIGHT | GP_BTN_RB)) SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 0);
    if (gp.pressed & (GP_BTN_LEFT  | GP_BTN_LB)) SendMessageW(hwnd, WM_KEYDOWN, VK_LEFT, 0);
    if (gp.pressed & GP_BTN_UP)    SendMessageW(hwnd, WM_KEYDOWN, VK_UP, 0);
    if (gp.pressed & GP_BTN_DOWN)  SendMessageW(hwnd, WM_KEYDOWN, VK_DOWN, 0);
    if (gp.pressed & GP_BTN_A)     SendMessageW(hwnd, WM_KEYDOWN, VK_SPACE, 0);
    if (gp.pressed & GP_BTN_B)     SendMessageW(hwnd, WM_KEYDOWN, VK_TAB, 0);
    if (gp.pressed & GP_BTN_X)     SendMessageW(hwnd, WM_KEYDOWN, 'W', 0);
    if (gp.pressed & GP_BTN_Y)     SendMessageW(hwnd, WM_KEYDOWN, 'I', 0);
    if (gp.pressed & GP_BTN_LT)    SendMessageW(hwnd, WM_KEYDOWN, 'X', 0);
    if (gp.pressed & GP_BTN_RT)    SendMessageW(hwnd, WM_KEYDOWN, 'Z', 0);
    if (gp.pressed & GP_BTN_START) SendMessageW(hwnd, WM_KEYDOWN, 'C', 0);
    if (gp.pressed & GP_BTN_BACK)  SendMessageW(hwnd, WM_KEYDOWN, 'F', 0);
}

/* -------------------------------------------------------------------------
 * List File Export & Image Basket (ACDSee / Picasa style Favorite Tray)
 * ------------------------------------------------------------------------- */

static int save_path_list_dialog(HWND hwnd, const wchar_t *const *paths, const int *groups,
                                 int count, const wchar_t *default_name)
{
    OPENFILENAMEW ofn;
    wchar_t buf[MAX_PATH * 2];
    HANDLE h;
    int i, prev_grp = 0;
    DWORD wr = 0;
    char hdr[128];

    if (!paths || count <= 0) {
        show_toast(L"\u4FDD\u5B58\u3059\u308B\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        return 0;
    }

    wcsncpy(buf, (default_name && default_name[0]) ? default_name : L"image_list.lst", MAX_PATH * 2 - 1);
    buf[MAX_PATH * 2 - 1] = L'\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrFilter =
        L"List Files (*.lst)\0*.lst\0"
        L"Text List (*.txt)\0*.txt\0"
        L"M3U8 Playlist (*.m3u8)\0*.m3u8\0"
        L"All Files (*.*)\0*.*\0";
    ofn.lpstrDefExt = L"lst";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    modal_begin(g_app.hwnd);
    if (!GetSaveFileNameW(&ofn)) {
        modal_end(g_app.hwnd);
        return 0;
    }
    modal_end(g_app.hwnd);

    h = CreateFileW(buf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        show_toast(L"\u30EA\u30B9\u30C8\u30D5\u30A1\u30A4\u30EB\u306E\u4FDD\u5B58\u306B\u5931\u6557\u3057\u307E\u3057\u305F");
        return 0;
    }

    /* UTF-8 header comment (ignored by PICathunder & PPx ListFile) */
    snprintf(hdr, sizeof(hdr), "# PICathunder Image List (%d files)\r\n", count);
    WriteFile(h, hdr, (DWORD)strlen(hdr), &wr, NULL);

    for (i = 0; i < count; i++) {
        int u8len;
        char *u8;
        if (!paths[i] || !paths[i][0]) continue;
        if (groups && groups[i] > 0 && groups[i] != prev_grp) {
            char gline[64];
            prev_grp = groups[i];
            snprintf(gline, sizeof(gline), "# Group %d\r\n", prev_grp);
            WriteFile(h, gline, (DWORD)strlen(gline), &wr, NULL);
        }
        u8len = WideCharToMultiByte(CP_UTF8, 0, paths[i], -1, NULL, 0, NULL, NULL);
        if (u8len > 1) {
            u8 = (char *)malloc((size_t)u8len + 4);
            if (u8) {
                WideCharToMultiByte(CP_UTF8, 0, paths[i], -1, u8, u8len, NULL, NULL);
                u8[u8len - 1] = '\r';
                u8[u8len]     = '\n';
                WriteFile(h, u8, (DWORD)(u8len + 1), &wr, NULL);
                free(u8);
            }
        }
    }
    CloseHandle(h);

    {
        wchar_t msg[256];
        _snwprintf(msg, 255, L"\u30EA\u30B9\u30C8\u4FDD\u5B58: %ls (%d\u679A)", basename_w(buf), count);
        msg[255] = L'\0';
        show_toast(msg);
    }
    return 1;
}

static void save_current_list_dialog(HWND hwnd)
{
    const wchar_t **paths;
    int *groups;
    int i, has_grp = 0;
    if (g_app.dir_count <= 0) {
        show_toast(L"\u4FDD\u5B58\u3059\u308B\u753B\u50CF\u304C\u3042\u308A\u307E\u305B\u3093");
        return;
    }
    paths = (const wchar_t **)malloc((size_t)g_app.dir_count * sizeof(wchar_t *));
    groups = (int *)calloc((size_t)g_app.dir_count, sizeof(int));
    if (!paths || !groups) { free(paths); free(groups); return; }
    for (i = 0; i < g_app.dir_count; i++) {
        paths[i] = g_app.dir_entries[i].path;
        groups[i] = g_app.dir_entries[i].sim_group;
        if (groups[i] > 0) has_grp = 1;
    }
    save_path_list_dialog(hwnd, paths, has_grp ? groups : NULL, g_app.dir_count,
                          has_grp ? L"similar_images.lst" : L"image_list.lst");
    free(paths);
    free(groups);
}

static void save_selected_list_dialog(HWND hwnd)
{
    int sel_cnt = gal_selected_count();
    const wchar_t **paths;
    int i, k = 0;
    if (!g_app.gal_active || sel_cnt <= 0 || !g_app.gal_sel) {
        save_current_list_dialog(hwnd);
        return;
    }
    paths = (const wchar_t **)malloc((size_t)sel_cnt * sizeof(wchar_t *));
    if (!paths) return;
    for (i = 0; i < g_app.dir_count && i < g_app.gal_sel_cnt; i++) {
        if (g_app.gal_sel[i] && g_app.dir_entries[i].path)
            paths[k++] = g_app.dir_entries[i].path;
    }
    save_path_list_dialog(hwnd, paths, NULL, k, L"selected_images.lst");
    free(paths);
}

static void basket_free_all(void)
{
    int i;
    for (i = 0; i < g_app.basket_count; i++)
        free(g_app.basket_paths[i]);
    free(g_app.basket_paths);
    g_app.basket_paths = NULL;
    g_app.basket_count = 0;
    g_app.basket_cap = 0;
    g_app.basket_scroll = 0;
    g_app.basket_hover = -1;
    g_app.basket_hover_btn = 0;
    g_app.basket_vis_count = 0;
}

static int basket_find(const wchar_t *path)
{
    int i;
    if (!path || !path[0]) return -1;
    for (i = 0; i < g_app.basket_count; i++) {
        if (g_app.basket_paths[i] && _wcsicmp(g_app.basket_paths[i], path) == 0)
            return i;
    }
    return -1;
}

static int basket_add(const wchar_t *path)
{
    wchar_t *dup;
    if (!path || !path[0]) return 0;
    if (basket_find(path) >= 0) return 0;
    if (g_app.basket_count >= g_app.basket_cap) {
        int ncap = (g_app.basket_cap > 0) ? (g_app.basket_cap * 2) : 32;
        wchar_t **np = (wchar_t **)realloc(g_app.basket_paths, (size_t)ncap * sizeof(wchar_t *));
        if (!np) return 0;
        g_app.basket_paths = np;
        g_app.basket_cap = ncap;
    }
    dup = _wcsdup(path);
    if (!dup) return 0;
    g_app.basket_paths[g_app.basket_count++] = dup;
    g_app.basket_visible = 1;
    img_cache_set_thumb_prefetch((const wchar_t *const *)&g_app.basket_paths[g_app.basket_count - 1], 1);
    return 1;
}

static void basket_remove_at(int idx)
{
    int i;
    if (idx < 0 || idx >= g_app.basket_count) return;
    free(g_app.basket_paths[idx]);
    for (i = idx; i + 1 < g_app.basket_count; i++)
        g_app.basket_paths[i] = g_app.basket_paths[i + 1];
    g_app.basket_count--;
    if (g_app.basket_scroll > g_app.basket_count - 1)
        g_app.basket_scroll = (g_app.basket_count > 0) ? (g_app.basket_count - 1) : 0;
    if (g_app.basket_hover >= g_app.basket_count)
        g_app.basket_hover = -1;
}

static void basket_toggle_path(HWND hwnd, const wchar_t *path)
{
    int idx;
    wchar_t msg[160];
    if (!path || !path[0]) return;
    idx = basket_find(path);
    if (idx >= 0) {
        basket_remove_at(idx);
        _snwprintf(msg, 159, L"\u30D0\u30B9\u30B1\u30C3\u30C8\u304B\u3089\u9664\u5916 (%d\u679A)", g_app.basket_count);
    } else {
        basket_add(path);
        _snwprintf(msg, 159, L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u8FFD\u52A0 (%d\u679A)", g_app.basket_count);
    }
    msg[159] = L'\0';
    show_toast(msg);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void basket_add_selected_or_current(HWND hwnd)
{
    if (g_app.multi_count > 0) {
        int slot = (g_app.multi_focus >= 0 && g_app.multi_focus < g_app.multi_count) ? g_app.multi_focus : 0;
        int di = g_app.multi_idx[slot];
        if (di >= 0 && di < g_app.dir_count)
            basket_toggle_path(hwnd, g_app.dir_entries[di].path);
        return;
    }
    if (g_app.gal_active) {
        int sel_cnt = gal_selected_count();
        if (sel_cnt > 0 && g_app.gal_sel) {
            int i, added = 0;
            wchar_t msg[160];
            for (i = 0; i < g_app.dir_count && i < g_app.gal_sel_cnt; i++) {
                if (g_app.gal_sel[i] && g_app.dir_entries[i].path) {
                    if (basket_add(g_app.dir_entries[i].path))
                        added++;
                }
            }
            if (added > 0)
                _snwprintf(msg, 159, L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B %d\u679A \u8FFD\u52A0 (\u5408\u8A08 %d\u679A)", added, g_app.basket_count);
            else
                _snwprintf(msg, 159, L"\u9078\u629E\u753B\u50CF\u306F\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u767B\u9332\u6E08\u307F (%d\u679A)", g_app.basket_count);
            msg[159] = L'\0';
            show_toast(msg);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
            int di = g_app.gal_tiles[g_app.gal_focus].dir_idx;
            if (di >= 0 && di < g_app.dir_count)
                basket_toggle_path(hwnd, g_app.dir_entries[di].path);
        }
        return;
    }
    if (g_app.has_image && g_app.cur_path[0]) {
        basket_toggle_path(hwnd, g_app.cur_path);
    }
}

static void basket_add_only_path(HWND hwnd, const wchar_t *path)
{
    wchar_t msg[160];
    if (!path || !path[0]) return;
    if (basket_find(path) >= 0) {
        _snwprintf(msg, 159, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u767B\u9332\u6E08\u307F (%d\u679A)",
                                L"Already in Basket (%d)"), g_app.basket_count);
    } else {
        basket_add(path);
        _snwprintf(msg, 159, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u8FFD\u52A0 (%d\u679A)",
                                L"Added to Basket (%d)"), g_app.basket_count);
    }
    msg[159] = L'\0';
    show_toast(msg);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void basket_add_only_selected_or_current(HWND hwnd)
{
    if (g_app.multi_count > 0) {
        int slot = (g_app.multi_focus >= 0 && g_app.multi_focus < g_app.multi_count) ? g_app.multi_focus : 0;
        int di = g_app.multi_idx[slot];
        if (di >= 0 && di < g_app.dir_count)
            basket_add_only_path(hwnd, g_app.dir_entries[di].path);
        return;
    }
    if (g_app.gal_active) {
        int sel_cnt = gal_selected_count();
        if (sel_cnt > 0 && g_app.gal_sel) {
            int i, added = 0;
            wchar_t msg[160];
            for (i = 0; i < g_app.dir_count && i < g_app.gal_sel_cnt; i++) {
                if (g_app.gal_sel[i] && g_app.dir_entries[i].path) {
                    if (basket_add(g_app.dir_entries[i].path))
                        added++;
                }
            }
            if (added > 0)
                _snwprintf(msg, 159, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B %d\u679A \u8FFD\u52A0 (\u5408\u8A08 %d\u679A)",
                                        L"Added %d to Basket (Total %d)"), added, g_app.basket_count);
            else
                _snwprintf(msg, 159, L_(L"\u9078\u629E\u753B\u50CF\u306F\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u767B\u9332\u6E08\u307F (%d\u679A)",
                                        L"Selected images already in Basket (%d)"), g_app.basket_count);
            msg[159] = L'\0';
            show_toast(msg);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
        if (g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
            int di = g_app.gal_tiles[g_app.gal_focus].dir_idx;
            if (di >= 0 && di < g_app.dir_count)
                basket_add_only_path(hwnd, g_app.dir_entries[di].path);
        }
        return;
    }
    if (g_app.has_image && g_app.cur_path[0]) {
        basket_add_only_path(hwnd, g_app.cur_path);
    }
}

static void basket_clear(HWND hwnd)
{
    int had = g_app.basket_count;
    basket_free_all();
    if (had > 0)
        show_toast(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u30AF\u30EA\u30A2\u3057\u307E\u3057\u305F");
    InvalidateRect(hwnd, NULL, FALSE);
}

static void basket_open_as_list(HWND hwnd)
{
    RECT rc;
    if (g_app.basket_count <= 0) {
        show_toast(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306F\u7A7A\u3067\u3059");
        return;
    }
    tour_stop();
    multi_stop();
    g_app.slide_active = 0;
    g_app.filer_active = 0;
    g_app.edit_cmp_active = 0;
    if (load_custom_path_list((const wchar_t *const *)g_app.basket_paths, g_app.basket_count)) {
        g_app.gal_group_mode = GAL_GRP_NONE;
        gal_free_buffers();
        g_app.gal_active = 1;
        g_app.gal_scroll_y = 0;
        g_app.gal_focus = 0;
        g_app.gal_anchor = -1;
        GetClientRect(hwnd, &rc);
        gal_rebuild_layout(rc.right - rc.left);
        gal_schedule_prefetch(rc.bottom - rc.top);
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void basket_save_list_dialog(HWND hwnd)
{
    if (g_app.basket_count <= 0) {
        show_toast(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306F\u7A7A\u3067\u3059");
        return;
    }
    save_path_list_dialog(hwnd, (const wchar_t *const *)g_app.basket_paths, NULL,
                          g_app.basket_count, L"favorites.lst");
}

static void basket_load_list_dialog(HWND hwnd)
{
    OPENFILENAMEW ofn;
    wchar_t buf[MAX_PATH * 2];
    wchar_t **paths = NULL;
    int pcount = 0, i, added = 0;

    buf[0] = L'\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrFilter =
        L"List Files (*.lst;*.txt;*.m3u;*.m3u8;*.flist;*.rsp)\0*.lst;*.txt;*.m3u;*.m3u8;*.flist;*.rsp\0"
        L"All Files (*.*)\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    modal_begin(g_app.hwnd);
    if (!GetOpenFileNameW(&ofn)) {
        modal_end(g_app.hwnd);
        return;
    }
    modal_end(g_app.hwnd);

    if (parse_list_file_paths(buf, &paths, &pcount)) {
        for (i = 0; i < pcount; i++) {
            WIN32_FILE_ATTRIBUTE_DATA fad;
            if (paths[i] && GetFileAttributesExW(paths[i], GetFileExInfoStandard, &fad) &&
                !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                if (basket_add(paths[i])) added++;
            }
            free(paths[i]);
        }
        free(paths);
        if (g_app.basket_count > 0)
            img_cache_set_thumb_prefetch((const wchar_t *const *)g_app.basket_paths,
                                         g_app.basket_count < 64 ? g_app.basket_count : 64);
        {
            wchar_t msg[160];
            _snwprintf(msg, 159, L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B %d\u679A \u8AAD\u307F\u8FBC\u307F (\u5408\u8A08 %d\u679A)", added, g_app.basket_count);
            msg[159] = L'\0';
            show_toast(msg);
        }
        InvalidateRect(hwnd, NULL, FALSE);
    } else {
        show_toast(L"\u30EA\u30B9\u30C8\u30D5\u30A1\u30A4\u30EB\u3092\u8AAD\u307F\u8FBC\u3081\u307E\u305B\u3093\u3067\u3057\u305F");
    }
}

static void paint_basket_bar(HDC hdc, int cw, int ch)
{
    int tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
    int bot_off = g_app.gal_active ? 28 : 0;
    int bar_h = 64;
    int y0 = ch - bot_off - bar_h;
    int x0 = tree_ox;
    int w = cw - x0;
    int bx, by, i, thumb_sz = 48, gap = 6;
    const wchar_t *btn_lbls[6] = {
        L"\u00D7",
        L_(L"\u30AF\u30EA\u30A2", L"Clear"),
        L_(L"\u4FDD\u5B58", L"Save"),
        L_(L"\u8AAD\u8FBC", L"Load"),
        L_(L"\u4E00\u89A7", L"Open"),
        L_(L"+\u8FFD\u52A0", L"+Add")
    };
    int btn_ws[6] = { 22, 46, 42, 42, 44, 48 };
    RECT tr;

    if (!g_app.basket_visible || w < 280 || y0 < 60) {
        SetRectEmpty(&g_app.basket_bar_rect);
        g_app.basket_vis_count = 0;
        return;
    }

    SetRect(&g_app.basket_bar_rect, x0, y0, cw, y0 + bar_h);
    fill_alpha_rect(hdc, &g_app.basket_bar_rect, RGB(14, 18, 28), 238);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(66, 118, 198));
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, x0, y0, NULL);
        LineTo(hdc, cw, y0);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }

    /* Left header + 6 action buttons */
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    {
        wchar_t hdr[64];
        SetRect(&tr, x0 + 10, y0 + 5, x0 + 276, y0 + 24);
        _snwprintf(hdr, 63, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8 (%d\u679A)  [Insert:\u8FFD\u52A0/\u89E3\u9664]", L"Basket (%d)  [Insert:Toggle]"), g_app.basket_count);
        hdr[63] = L'\0';
        SetTextColor(hdc, RGB(170, 210, 255));
        DrawTextW(hdc, hdr, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    bx = x0 + 10;
    by = y0 + 30;
    for (i = 0; i < 6; i++) {
        RECT br;
        COLORREF bg = (g_app.basket_hover_btn == i + 1) ? RGB(58, 98, 162) : RGB(34, 42, 58);
        if (i == 5 && g_app.basket_hover_btn != 6)
            bg = RGB(36, 86, 72);
        else if (i == 4 && g_app.basket_count > 0 && g_app.basket_hover_btn != 5)
            bg = RGB(36, 76, 132);
        SetRect(&br, bx, by, bx + btn_ws[i], by + 24);
        g_app.basket_btn_rects[i] = br;
        fill_alpha_rect(hdc, &br, bg, 240);
        SetTextColor(hdc, RGB(238, 244, 255));
        DrawTextW(hdc, btn_lbls[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        bx += btn_ws[i] + ((i == 1) ? 13 : 5);
    }

    /* Right thumbnail strip */
    bx += 8;
    g_app.basket_vis_count = 0;
    if (g_app.basket_count <= 0) {
        RECT er;
        SetRect(&er, bx, y0 + 8, cw - 12, y0 + bar_h - 8);
        SetTextColor(hdc, RGB(130, 142, 165));
        DrawTextW(hdc,
            L_(L"Insert\u30FB+\u8FFD\u52A0\u30FB\u7A7A\u767D\u306E\u53F3\u30AF\u30EA\u30C3\u30AF\u3067\u8FFD\u52A0\uFF08\u30B5\u30E0\u30CD\u53F3\u30AF\u30EA\u30C3\u30AF\u3067\u9664\u5916 / \u30DB\u30A4\u30FC\u30EB\u3067\u30B9\u30AF\u30ED\u30FC\u30EB\uFF09",
               L"Press Insert, +Add, or right-click empty area to add (Right-click item to remove / Wheel to scroll)"),
            -1, &er, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        return;
    }

    if (g_app.basket_scroll < 0) g_app.basket_scroll = 0;
    if (g_app.basket_scroll >= g_app.basket_count) g_app.basket_scroll = g_app.basket_count - 1;

    {
        const wchar_t *need_pf[64];
        int need_cnt = 0;
        for (i = g_app.basket_scroll; i < g_app.basket_count && g_app.basket_vis_count < 64; i++) {
            RECT ir;
            LoadedImage th;
            int ty = y0 + (bar_h - thumb_sz) / 2;
            if (bx + thumb_sz > cw - 8) break;
            SetRect(&ir, bx, ty, bx + thumb_sz, ty + thumb_sz);
            g_app.basket_item_rects[g_app.basket_vis_count] = ir;
            g_app.basket_item_idx[g_app.basket_vis_count] = i;
            g_app.basket_vis_count++;

            fill_alpha_rect(hdc, &ir, RGB(28, 32, 44), 245);
            memset(&th, 0, sizeof(th));
            if (img_cache_get_thumb_fitted(g_app.basket_paths[i], thumb_sz, thumb_sz, &th, NULL, NULL) && th.bgr) {
                BITMAPINFO bmi;
                int dx = ir.left + (thumb_sz - th.w) / 2;
                int dy = ir.top + (thumb_sz - th.h) / 2;
                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = th.w;
                bmi.bmiHeader.biHeight = -th.h;
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 24;
                bmi.bmiHeader.biCompression = BI_RGB;
                StretchDIBits(hdc, dx, dy, th.w, th.h, 0, 0, th.w, th.h,
                              th.bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                img_loader_free(&th);
            } else if (need_cnt < 64) {
                need_pf[need_cnt++] = g_app.basket_paths[i];
            }

            if (i == g_app.basket_hover) {
                HPEN hp = CreatePen(PS_SOLID, 2, RGB(110, 185, 255));
                HGDIOBJ op = SelectObject(hdc, hp);
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, ir.left, ir.top, ir.right, ir.bottom);
                SelectObject(hdc, op);
                SelectObject(hdc, ob);
                DeleteObject(hp);
            }
            bx += thumb_sz + gap;
        }
        if (need_cnt > 0 && !g_app.gal_active)
            img_cache_set_thumb_prefetch(need_pf, need_cnt);
    }
}

static int basket_handle_mousemove(HWND hwnd, int x, int y)
{
    POINT pt = { x, y };
    int i, hov = -1, hbtn = 0;
    if (!g_app.basket_visible || !PtInRect(&g_app.basket_bar_rect, pt)) {
        if (g_app.basket_hover != -1 || g_app.basket_hover_btn != 0) {
            g_app.basket_hover = -1;
            g_app.basket_hover_btn = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    for (i = 0; i < 6; i++) {
        if (PtInRect(&g_app.basket_btn_rects[i], pt)) { hbtn = i + 1; break; }
    }
    for (i = 0; i < g_app.basket_vis_count; i++) {
        if (PtInRect(&g_app.basket_item_rects[i], pt)) { hov = g_app.basket_item_idx[i]; break; }
    }
    if (hov != g_app.basket_hover || hbtn != g_app.basket_hover_btn) {
        g_app.basket_hover = hov;
        g_app.basket_hover_btn = hbtn;
        InvalidateRect(hwnd, NULL, FALSE);
    }
    return 1;
}

static int basket_handle_lbuttondown(HWND hwnd, int x, int y)
{
    POINT pt = { x, y };
    int i;
    if (!g_app.basket_visible || !PtInRect(&g_app.basket_bar_rect, pt))
        return 0;
    for (i = 0; i < 6; i++) {
        if (PtInRect(&g_app.basket_btn_rects[i], pt)) {
            if (i == 0) { g_app.basket_visible = 0; InvalidateRect(hwnd, NULL, FALSE); }
            else if (i == 1) basket_clear(hwnd);
            else if (i == 2) basket_save_list_dialog(hwnd);
            else if (i == 3) basket_load_list_dialog(hwnd);
            else if (i == 4) basket_open_as_list(hwnd);
            else if (i == 5) basket_add_only_selected_or_current(hwnd);
            return 1;
        }
    }
    for (i = 0; i < g_app.basket_vis_count; i++) {
        if (PtInRect(&g_app.basket_item_rects[i], pt)) {
            int bi = g_app.basket_item_idx[i];
            if (bi >= 0 && bi < g_app.basket_count) {
                if (GetKeyState(VK_CONTROL) & 0x8000) {
                    basket_remove_at(bi);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    g_app.gal_active = 0;
                    tour_stop();
                    multi_stop();
                    load_image_file(g_app.basket_paths[bi], 1);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 1;
        }
    }
    return 1;
}

static int basket_handle_rbuttondown(HWND hwnd, int x, int y)
{
    POINT pt = { x, y };
    int i;
    if (!g_app.basket_visible || !PtInRect(&g_app.basket_bar_rect, pt))
        return 0;
    for (i = 0; i < g_app.basket_vis_count; i++) {
        if (PtInRect(&g_app.basket_item_rects[i], pt)) {
            int bi = g_app.basket_item_idx[i];
            if (bi >= 0 && bi < g_app.basket_count) {
                wchar_t msg[128];
                basket_remove_at(bi);
                _snwprintf(msg, 127, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u304B\u3089\u9664\u5916 (%d\u679A)",
                                        L"Removed from Basket (%d)"), g_app.basket_count);
                msg[127] = L'\0';
                show_toast(msg);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 1;
        }
    }
    for (i = 0; i < 6; i++) {
        if (PtInRect(&g_app.basket_btn_rects[i], pt))
            return 1;
    }
    /* Right-click on empty area / header of basket bar: add current or selected images */
    basket_add_only_selected_or_current(hwnd);
    return 1;
}

static int basket_handle_wheel(HWND hwnd, int x, int y, short delta)
{
    POINT pt = { x, y };
    if (!g_app.basket_visible || !PtInRect(&g_app.basket_bar_rect, pt))
        return 0;
    if (g_app.basket_count > 0) {
        g_app.basket_scroll += (delta > 0) ? -2 : 2;
        if (g_app.basket_scroll < 0) g_app.basket_scroll = 0;
        if (g_app.basket_scroll >= g_app.basket_count) g_app.basket_scroll = g_app.basket_count - 1;
        InvalidateRect(hwnd, NULL, FALSE);
    }
    return 1;
}

static void toggle_slideshow(HWND hwnd)
{
    if (g_app.slide_active) {
        g_app.slide_active = 0;
        show_toast(L"\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC\u3092\u505C\u6B62\u3057\u307E\u3057\u305F");
    } else {
        if (g_app.dir_count < 2) {
            show_toast(L"\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC\u3059\u308B\u753B\u50CF\u304C2\u679A\u4EE5\u4E0A\u3042\u308A\u307E\u305B\u3093");
            return;
        }
        g_app.gal_active = 0;
        tour_stop();
        multi_stop();
        g_app.slide_active = 1;
        g_app.slide_last_ms = now_ms();
        {
            wchar_t msg[128];
            _snwprintf(msg, 127, L"\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC\u958B\u59CB (%.1f\u79D2\u9593\u9694 / F6\u30FB\u0045sc\u3067\u505C\u6B62)",
                       (double)g_app.slide_interval_ms / 1000.0);
            msg[127] = L'\0';
            show_toast(msg);
        }
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void edit_cmp_handle_btn(HWND hwnd, int btn)
{
    if (!g_app.has_image) return;
    switch (btn) {
    case 0:
        edit_push_undo();
        img_edit_auto_levels(&g_app.loaded);
        edit_finish(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (\u4E2D\u592E\u91CD\u70B9\uFF0B\u6697\u90E8\u88DC\u6B63)", 0);
        break;
    case 1:
        edit_push_undo();
        img_edit_brightness_contrast(&g_app.loaded, 10, 0);
        edit_finish(L"\u660E\u308B\u3055 +10", 0);
        break;
    case 2:
        edit_push_undo();
        img_edit_brightness_contrast(&g_app.loaded, -10, 0);
        edit_finish(L"\u660E\u308B\u3055 -10", 0);
        break;
    case 3:
        edit_push_undo();
        img_edit_brightness_contrast(&g_app.loaded, 0, 10);
        edit_finish(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 +10", 0);
        break;
    case 4:
        edit_push_undo();
        img_edit_brightness_contrast(&g_app.loaded, 0, -10);
        edit_finish(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 -10", 0);
        break;
    case 5:
        edit_push_undo();
        img_edit_sharpen(&g_app.loaded);
        edit_finish(L"\u30B7\u30E3\u30FC\u30D7", 0);
        break;
    case 6:
        edit_push_undo();
        img_edit_grayscale(&g_app.loaded);
        edit_finish(L"\u30B0\u30EC\u30FC\u30B9\u30B1\u30FC\u30EB", 0);
        break;
    case 7:
        edit_push_undo();
        img_edit_flip(&g_app.loaded, 1);
        edit_finish(L"\u5DE6\u53F3\u53CD\u8EE2", 0);
        break;
    case 8:  edit_set_tool(EDIT_TOOL_CROP); break;
    case 9:  edit_start_straighten(); break;
    case 10: edit_resize_prompt(); break;
    case 11: edit_border_prompt(); break;
    case 12: edit_set_tool(EDIT_TOOL_TEXT); show_toast(L"\u6587\u5B57\u3092\u5165\u308C\u305F\u3044\u4F4D\u7F6E\u3092\u30AF\u30EA\u30C3\u30AF\uFF08\u4E0A\u90E8\u30D0\u30FC\u3067\u8272\u3084\u30C4\u30FC\u30EB\u5207\u66FF\u53EF\uFF09"); break;
    case 13: edit_undo(); break;
    case 14:
        if (g_app.edit_orig_img.bgr) {
            edit_push_undo();
            img_edit_clone(&g_app.edit_orig_img, &g_app.loaded);
            edit_finish(L"\u7DE8\u96C6\u524D\u306E\u72B6\u614B\u306B\u30EA\u30BB\u30C3\u30C8\u3057\u307E\u3057\u305F", 1);
        }
        break;
    case 15: (void)hwnd; edit_save_as_dialog(); break;
    case 16: edit_cmp_exit(1); break;
    case 17: edit_cmp_exit(0); break;
    }
}

static void paint_edit_compare(HDC hdc, int cw, int ch)
{
    int y0 = MODE_BAR_H;
    int top_h = y0 + 42, bot_h = 30, gap = 14, pad = 14;
    int card_w = (cw - pad * 2 - gap) / 2;
    int card_h = ch - top_h - bot_h - 16;
    RECT top_r, bot_r;
    int i;
    static const int bw[18] = { 62, 44, 44, 52, 52, 48, 36, 40, 52, 40, 50, 52, 52, 40, 50, 46, 46, 46 };
    const wchar_t *blbl[18] = {
        L"\u81EA\u52D5\u30EC\u30D9\u30EB",
        L"\u660E\u308B\u3055+", L"\u660E\u308B\u3055-",
        L"\u30B3\u30F3\u30C8+", L"\u30B3\u30F3\u30C8-",
        L"\u30B7\u30E3\u30FC\u30D7", L"\u767D\u9ED2", L"\u53CD\u8EE2",
        L"\u5207\u308A\u629C\u304D", L"\u50BE\u304D", L"\u30EA\u30B5\u30A4\u30BA",
        L"\u67A0\u30FB\u4F59\u767D", L"\u63CF\u753B\u30FB\u6587\u5B57",
        L"\u623B\u3059", L"\u30EA\u30BB\u30C3\u30C8",
        L"\u4FDD\u5B58", L"\u78BA\u5B9A", L"\u7834\u68C4"
    };

    SetRect(&top_r, 0, y0, cw, top_h);
    fill_alpha_rect(hdc, &top_r, RGB(14, 17, 24), 240);
    {
        int x = 8;
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_app.hfont_small);
        for (i = 0; i < 18; i++) {
            RECT br;
            int w = bw[i];
            if (i == 15) {
                int right_need = bw[15] + bw[16] + bw[17] + 20 + (g_app.windowed_mode ? 0 : 84);
                int rx = cw - right_need;
                if (rx > x + 6) x = rx;
            }
            SetRect(&br, x, y0 + 8, x + w, y0 + 34);
            g_app.edit_cmp_btns[i] = br;
            if (i == 12) fill_alpha_rect(hdc, &br, (i == g_app.edit_cmp_hover_btn) ? RGB(75, 130, 210) : RGB(45, 85, 145), 235);
            else if (i == 15) fill_alpha_rect(hdc, &br, (i == g_app.edit_cmp_hover_btn) ? RGB(55, 155, 90) : RGB(40, 120, 70), 235);
            else if (i == 16) fill_alpha_rect(hdc, &br, (i == g_app.edit_cmp_hover_btn) ? RGB(65, 135, 225) : RGB(45, 105, 190), 235);
            else if (i == 17) fill_alpha_rect(hdc, &br, (i == g_app.edit_cmp_hover_btn) ? RGB(195, 70, 70) : RGB(150, 52, 52), 235);
            else fill_alpha_rect(hdc, &br, (i == g_app.edit_cmp_hover_btn) ? RGB(62, 74, 96) : RGB(36, 42, 56), 225);
            SetTextColor(hdc, RGB(242, 246, 255));
            DrawTextW(hdc, blbl[i], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            x += w + 3;
        }
    }

    {
        double rel_x = 0.5, rel_y = 0.5;
        if (g_app.edit_cmp_loupe) {
            int src_card = (g_app.edit_cmp_loupe_x >= pad + card_w + gap / 2) ? 1 : 0;
            RECT cr;
            int cx0 = pad + src_card * (card_w + gap);
            SetRect(&cr, cx0 + 4, top_h + 34, cx0 + card_w - 4, top_h + 8 + card_h - 4);
            if (cr.right > cr.left && cr.bottom > cr.top) {
                rel_x = (double)(g_app.edit_cmp_loupe_x - cr.left) / (double)(cr.right - cr.left);
                rel_y = (double)(g_app.edit_cmp_loupe_y - cr.top)  / (double)(cr.bottom - cr.top);
                if (rel_x < 0.0) rel_x = 0.0;
                if (rel_x > 1.0) rel_x = 1.0;
                if (rel_y < 0.0) rel_y = 0.0;
                if (rel_y > 1.0) rel_y = 1.0;
            }
        }

        for (i = 0; i < 2; i++) {
            const LoadedImage *im = (i == 0 && g_app.edit_orig_img.bgr) ? &g_app.edit_orig_img : &g_app.loaded;
            int x0 = pad + i * (card_w + gap);
            int y0 = top_h + 8;
            int hdr_h = 26;
            RECT pr, hdr_r, img_r;
            wchar_t hdr[128];

            SetRect(&pr, x0, y0, x0 + card_w, y0 + card_h);
            g_app.edit_cmp_cards[i] = pr;
            fill_alpha_rect(hdc, &pr, RGB(18, 20, 27), 235);

            SetRect(&hdr_r, x0, y0, x0 + card_w, y0 + hdr_h);
            fill_alpha_rect(hdc, &hdr_r, (i == 0) ? RGB(42, 46, 58) : RGB(36, 78, 138), 240);
            _snwprintf(hdr, 127, L"  %ls   (%d x %d px)",
                       (i == 0) ? L"\u7DE8\u96C6\u524D (Before)" : L"\u7DE8\u96C6\u5F8C (After)",
                       im->w, im->h);
            hdr[127] = L'\0';
            SetBkMode(hdc, TRANSPARENT);
            SelectObject(hdc, g_app.hfont_ui);
            SetTextColor(hdc, RGB(245, 248, 255));
            DrawTextW(hdc, hdr, -1, &hdr_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            SetRect(&img_r, x0 + 4, y0 + hdr_h + 4, x0 + card_w - 4, y0 + card_h - 4);
            if (im->bgr && im->w > 0 && im->h > 0 && img_r.right > img_r.left && img_r.bottom > img_r.top) {
                int vw = img_r.right - img_r.left;
                int vh = img_r.bottom - img_r.top;
                double z;
                int dw, dh, dx, dy, saved;
                BITMAPINFO bmi;

                memset(&bmi, 0, sizeof(bmi));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = im->w;
                bmi.bmiHeader.biHeight = -im->h;
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 24;
                bmi.bmiHeader.biCompression = BI_RGB;

                if (g_app.edit_cmp_loupe) {
                    z = (double)g_app.tour_loupe_pct / 100.0;
                    if (z < 0.5) z = 0.5;
                    dw = (int)((double)im->w * z + 0.5);
                    dh = (int)((double)im->h * z + 0.5);
                    dx = img_r.left + vw / 2 - (int)(rel_x * (double)dw + 0.5);
                    dy = img_r.top  + vh / 2 - (int)(rel_y * (double)dh + 0.5);
                } else {
                    double zx = (double)vw / (double)im->w;
                    double zy = (double)vh / (double)im->h;
                    z = (zx < zy) ? zx : zy;
                    dw = (int)((double)im->w * z + 0.5);
                    dh = (int)((double)im->h * z + 0.5);
                    dx = img_r.left + (vw - dw) / 2;
                    dy = img_r.top  + (vh - dh) / 2;
                }
                if (dw < 1) dw = 1;
                if (dh < 1) dh = 1;

                saved = SaveDC(hdc);
                IntersectClipRect(hdc, img_r.left, img_r.top, img_r.right, img_r.bottom);
                SetStretchBltMode(hdc, g_app.edit_cmp_loupe ? COLORONCOLOR : HALFTONE);
                if (!g_app.edit_cmp_loupe) SetBrushOrgEx(hdc, 0, 0, NULL);
                StretchDIBits(hdc, dx, dy, dw, dh, 0, 0, im->w, im->h,
                              im->bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                RestoreDC(hdc, saved);
            }

            {
                HPEN pen = CreatePen(PS_SOLID, (i == 1) ? 2 : 1, (i == 1) ? RGB(75, 145, 235) : RGB(62, 68, 84));
                HGDIOBJ op = SelectObject(hdc, pen);
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, pr.left, pr.top, pr.right, pr.bottom);
                SelectObject(hdc, op);
                SelectObject(hdc, ob);
                DeleteObject(pen);
            }
        }
    }

    if (g_app.edit_cmp_loupe) {
        RECT lr;
        wchar_t lbuf[64];
        SetRect(&lr, cw / 2 - 72, top_h + 14, cw / 2 + 72, top_h + 38);
        fill_alpha_rect(hdc, &lr, RGB(20, 26, 40), 230);
        _snwprintf(lbuf, 63, L"\u540C\u6642\u30EB\u30FC\u30DA %d%%", g_app.tour_loupe_pct);
        lbuf[63] = L'\0';
        SelectObject(hdc, g_app.hfont_small);
        SetTextColor(hdc, RGB(255, 225, 120));
        DrawTextW(hdc, lbuf, -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SetRect(&bot_r, 0, ch - bot_h, cw, ch);
    fill_alpha_rect(hdc, &bot_r, RGB(14, 16, 22), 238);
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);
    SetTextColor(hdc, RGB(195, 206, 224));
    DrawTextW(hdc,
        L"  \u7DE8\u96C6\u30E2\u30FC\u30C9 (\u30D3\u30D5\u30A9\u30FC/\u30A2\u30D5\u30BF\u30FC\u6BD4\u8F03)  |  [Shift/\u53F3\u62BC\u3057] \u5DE6\u53F3\u540C\u6642\u62E1\u5927\u30EB\u30FC\u30DA (\u30DB\u30A4\u30FC\u30EB\u3067\u500D\u7387)  |  [Shift+U] \u81EA\u52D5\u30EC\u30D9\u30EB  [Ctrl+Z] \u623B\u3059  [Ctrl+S] \u4FDD\u5B58  [Enter] \u78BA\u5B9A  [Esc] \u7834\u68C4",
        -1, &bot_r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

/* -------------------------------------------------------------------------
 * ACDSee-style 4-Tab Mode Bar (表示 / ギャラリー / 編集 / ファイラ)
 * ------------------------------------------------------------------------- */

static int get_current_app_mode(void)
{
    if (g_app.filer_active) return APP_MODE_FILER;
    if (g_app.gal_active)   return APP_MODE_GALLERY;
    if (g_app.tour_active)  return APP_MODE_SELECT;
    if (g_app.edit_cmp_active || g_app.edit_tool != EDIT_TOOL_NONE) return APP_MODE_EDIT;
    if (g_app.book_mode || g_app.spread_mode) return APP_MODE_BOOK;
    return APP_MODE_VIEW;
}

static void get_current_dir_for_ipc(wchar_t *out, size_t cap)
{
    const wchar_t *src;
    wchar_t *sl;
    if (!out || cap == 0) return;
    out[0] = L'\0';
    if (g_app.filer_active && g_app.filer.cur_dir[0]) {
        wcsncpy(out, g_app.filer.cur_dir, cap - 1);
        out[cap - 1] = L'\0';
        return;
    }
    src = g_app.zip_arc ? g_app.zip_path : g_app.cur_path;
    if (src && src[0]) {
        wcsncpy(out, src, cap - 1);
        out[cap - 1] = L'\0';
        sl = wcsrchr(out, L'\\');
        if (!sl) sl = wcsrchr(out, L'/');
        if (sl) {
            if (sl == out + 2 && out[1] == L':') sl[1] = L'\0';
            else *sl = L'\0';
        }
        return;
    }
    GetCurrentDirectoryW((DWORD)(cap - 1), out);
    out[cap - 1] = L'\0';
}

/* -------------------------------------------------------------------------
 * Minimal Win32 OLE Drag-and-Drop (CF_HDROP) for dragging files from Filer mode
 * ------------------------------------------------------------------------- */

typedef struct OleDropSource {
    IDropSource iface;
    LONG        ref;
} OleDropSource;

static HRESULT STDMETHODCALLTYPE ods_qi(IDropSource *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDropSource)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE ods_addref(IDropSource *This)
{
    OleDropSource *s = (OleDropSource *)This;
    return (ULONG)InterlockedIncrement(&s->ref);
}

static ULONG STDMETHODCALLTYPE ods_release(IDropSource *This)
{
    OleDropSource *s = (OleDropSource *)This;
    ULONG r = (ULONG)InterlockedDecrement(&s->ref);
    if (r == 0) free(s);
    return r;
}

static HRESULT STDMETHODCALLTYPE ods_query_continue(IDropSource *This, BOOL fEsc, DWORD grfKeyState)
{
    (void)This;
    if (fEsc) return DRAGDROP_S_CANCEL;
    if (!(grfKeyState & MK_LBUTTON)) return DRAGDROP_S_DROP;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ods_give_feedback(IDropSource *This, DWORD dwEffect)
{
    (void)This;
    (void)dwEffect;
    return DRAGDROP_S_USEDEFAULTCURSORS;
}

static IDropSourceVtbl g_ods_vtbl = {
    ods_qi, ods_addref, ods_release, ods_query_continue, ods_give_feedback
};

typedef struct OleEnumFmt {
    IEnumFORMATETC iface;
    LONG           ref;
    ULONG          idx;
} OleEnumFmt;

static IEnumFORMATETCVtbl g_oef_vtbl;

static HRESULT STDMETHODCALLTYPE oef_qi(IEnumFORMATETC *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumFORMATETC)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE oef_addref(IEnumFORMATETC *This)
{
    OleEnumFmt *e = (OleEnumFmt *)This;
    return (ULONG)InterlockedIncrement(&e->ref);
}

static ULONG STDMETHODCALLTYPE oef_release(IEnumFORMATETC *This)
{
    OleEnumFmt *e = (OleEnumFmt *)This;
    ULONG r = (ULONG)InterlockedDecrement(&e->ref);
    if (r == 0) free(e);
    return r;
}

static HRESULT STDMETHODCALLTYPE oef_next(IEnumFORMATETC *This, ULONG celt, FORMATETC *rgelt, ULONG *pceltFetched)
{
    OleEnumFmt *e = (OleEnumFmt *)This;
    if (!rgelt) return E_POINTER;
    if (pceltFetched) *pceltFetched = 0;
    if (celt == 0 || e->idx > 0) return S_FALSE;
    memset(&rgelt[0], 0, sizeof(FORMATETC));
    rgelt[0].cfFormat = CF_HDROP;
    rgelt[0].dwAspect = DVASPECT_CONTENT;
    rgelt[0].lindex   = -1;
    rgelt[0].tymed    = TYMED_HGLOBAL;
    e->idx = 1;
    if (pceltFetched) *pceltFetched = 1;
    return (celt == 1) ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE oef_skip(IEnumFORMATETC *This, ULONG celt)
{
    OleEnumFmt *e = (OleEnumFmt *)This;
    e->idx += celt;
    return (e->idx <= 1) ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE oef_reset(IEnumFORMATETC *This)
{
    ((OleEnumFmt *)This)->idx = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE oef_clone(IEnumFORMATETC *This, IEnumFORMATETC **ppenum)
{
    OleEnumFmt *e = (OleEnumFmt *)This;
    OleEnumFmt *c;
    if (!ppenum) return E_POINTER;
    c = (OleEnumFmt *)calloc(1, sizeof(OleEnumFmt));
    if (!c) return E_OUTOFMEMORY;
    c->iface.lpVtbl = &g_oef_vtbl;
    c->ref = 1;
    c->idx = e->idx;
    *ppenum = &c->iface;
    return S_OK;
}

static IEnumFORMATETCVtbl g_oef_vtbl = {
    oef_qi, oef_addref, oef_release, oef_next, oef_skip, oef_reset, oef_clone
};

typedef struct OleDataObj {
    IDataObject iface;
    LONG        ref;
    void       *hdrop_buf;
    size_t      hdrop_bytes;
} OleDataObj;

static HRESULT STDMETHODCALLTYPE odo_qi(IDataObject *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDataObject)) {
        *ppv = This;
        This->lpVtbl->AddRef(This);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE odo_addref(IDataObject *This)
{
    OleDataObj *d = (OleDataObj *)This;
    return (ULONG)InterlockedIncrement(&d->ref);
}

static ULONG STDMETHODCALLTYPE odo_release(IDataObject *This)
{
    OleDataObj *d = (OleDataObj *)This;
    ULONG r = (ULONG)InterlockedDecrement(&d->ref);
    if (r == 0) {
        free(d->hdrop_buf);
        free(d);
    }
    return r;
}

static HRESULT STDMETHODCALLTYPE odo_getdata(IDataObject *This, FORMATETC *pfmt, STGMEDIUM *pmed)
{
    OleDataObj *d = (OleDataObj *)This;
    HGLOBAL hg;
    void *dst;
    if (!pfmt || !pmed) return E_POINTER;
    if (pfmt->cfFormat != CF_HDROP || !(pfmt->tymed & TYMED_HGLOBAL) || pfmt->dwAspect != DVASPECT_CONTENT)
        return DV_E_FORMATETC;
    hg = GlobalAlloc(GMEM_MOVEABLE, d->hdrop_bytes);
    if (!hg) return E_OUTOFMEMORY;
    dst = GlobalLock(hg);
    if (!dst) {
        GlobalFree(hg);
        return E_OUTOFMEMORY;
    }
    memcpy(dst, d->hdrop_buf, d->hdrop_bytes);
    GlobalUnlock(hg);
    memset(pmed, 0, sizeof(*pmed));
    pmed->tymed = TYMED_HGLOBAL;
    pmed->hGlobal = hg;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE odo_getdatahere(IDataObject *This, FORMATETC *pfmt, STGMEDIUM *pmed)
{
    (void)This; (void)pfmt; (void)pmed;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE odo_querygetdata(IDataObject *This, FORMATETC *pfmt)
{
    (void)This;
    if (!pfmt) return E_POINTER;
    if (pfmt->cfFormat == CF_HDROP && (pfmt->tymed & TYMED_HGLOBAL) && pfmt->dwAspect == DVASPECT_CONTENT)
        return S_OK;
    return DV_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE odo_getcanonical(IDataObject *This, FORMATETC *pin, FORMATETC *pout)
{
    (void)This; (void)pin;
    if (pout) pout->ptd = NULL;
    return DATA_S_SAMEFORMATETC;
}

static HRESULT STDMETHODCALLTYPE odo_setdata(IDataObject *This, FORMATETC *pfmt, STGMEDIUM *pmed, BOOL fRel)
{
    (void)This; (void)pfmt; (void)pmed; (void)fRel;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE odo_enumfmt(IDataObject *This, DWORD dwDir, IEnumFORMATETC **ppenum)
{
    OleEnumFmt *e;
    (void)This;
    if (!ppenum) return E_POINTER;
    if (dwDir != DATADIR_GET) {
        *ppenum = NULL;
        return E_NOTIMPL;
    }
    e = (OleEnumFmt *)calloc(1, sizeof(OleEnumFmt));
    if (!e) return E_OUTOFMEMORY;
    e->iface.lpVtbl = &g_oef_vtbl;
    e->ref = 1;
    e->idx = 0;
    *ppenum = &e->iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE odo_dadvise(IDataObject *This, FORMATETC *pfmt, DWORD advf, IAdviseSink *pSink, DWORD *pdwConn)
{
    (void)This; (void)pfmt; (void)advf; (void)pSink; (void)pdwConn;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT STDMETHODCALLTYPE odo_dunadvise(IDataObject *This, DWORD dwConn)
{
    (void)This; (void)dwConn;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT STDMETHODCALLTYPE odo_enumadvise(IDataObject *This, IEnumSTATDATA **ppenum)
{
    (void)This;
    if (ppenum) *ppenum = NULL;
    return OLE_E_ADVISENOTSUPPORTED;
}

static IDataObjectVtbl g_odo_vtbl = {
    odo_qi, odo_addref, odo_release, odo_getdata, odo_getdatahere,
    odo_querygetdata, odo_getcanonical, odo_setdata, odo_enumfmt,
    odo_dadvise, odo_dunadvise, odo_enumadvise
};

static void filer_start_ole_drag(HWND hwnd)
{
    FilerState *fs = &g_app.filer;
    int i, marked_cnt = 0;
    size_t total_chars = 1; /* final double-NUL */
    size_t bytes;
    DROPFILES *df;
    wchar_t *wp;
    OleDropSource *src;
    OleDataObj *obj;
    HRESULT hr_ole;
    DWORD effect = DROPEFFECT_NONE;

    (void)hwnd;
    if (!g_app.filer_inited || !fs->entries || fs->count <= 0)
        return;

    for (i = 0; i < fs->count; i++) {
        if (fs->entries[i].marked && !fs->entries[i].is_parent && fs->entries[i].path[0]) {
            marked_cnt++;
            total_chars += wcslen(fs->entries[i].path) + 1;
        }
    }
    if (marked_cnt == 0) {
        if (fs->cursor < 0 || fs->cursor >= fs->count || fs->entries[fs->cursor].is_parent || !fs->entries[fs->cursor].path[0])
            return;
        total_chars += wcslen(fs->entries[fs->cursor].path) + 1;
    }

    bytes = sizeof(DROPFILES) + total_chars * sizeof(wchar_t);
    df = (DROPFILES *)calloc(1, bytes);
    if (!df) return;
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    wp = (wchar_t *)((BYTE *)df + sizeof(DROPFILES));

    if (marked_cnt > 0) {
        for (i = 0; i < fs->count; i++) {
            if (fs->entries[i].marked && !fs->entries[i].is_parent && fs->entries[i].path[0]) {
                size_t len = wcslen(fs->entries[i].path) + 1;
                memcpy(wp, fs->entries[i].path, len * sizeof(wchar_t));
                wp += len;
            }
        }
    } else {
        size_t len = wcslen(fs->entries[fs->cursor].path) + 1;
        memcpy(wp, fs->entries[fs->cursor].path, len * sizeof(wchar_t));
        wp += len;
    }
    *wp = L'\0';

    src = (OleDropSource *)calloc(1, sizeof(OleDropSource));
    obj = (OleDataObj *)calloc(1, sizeof(OleDataObj));
    if (!src || !obj) {
        free(df);
        free(src);
        free(obj);
        return;
    }
    src->iface.lpVtbl = &g_ods_vtbl;
    src->ref = 1;
    obj->iface.lpVtbl = &g_odo_vtbl;
    obj->ref = 1;
    obj->hdrop_buf = df;
    obj->hdrop_bytes = bytes;

    hr_ole = OleInitialize(NULL);
    DoDragDrop(&obj->iface, &src->iface, DROPEFFECT_COPY | DROPEFFECT_LINK, &effect);
    if (SUCCEEDED(hr_ole))
        OleUninitialize();

    obj->iface.lpVtbl->Release(&obj->iface);
    src->iface.lpVtbl->Release(&src->iface);
}

static void filer_ensure_init(void)
{
    if (!g_app.filer_inited) {
        filer_init(&g_app.filer);
        g_app.filer_inited = 1;
    }
}

static void switch_app_mode(HWND hwnd, int mode)
{
    int cur = get_current_app_mode();
    if (cur == mode) return;

    if (mode == APP_MODE_EDIT && !g_app.has_image) {
        show_toast(L"\u7DE8\u96C6\u3059\u308B\u753B\u50CF\u3092\u5148\u306B\u958B\u3044\u3066\u304F\u3060\u3055\u3044");
        return;
    }

    /* Exit current specialized modes cleanly */
    if (g_app.edit_cmp_active && mode != APP_MODE_EDIT)
        edit_cmp_exit(1);
    if (g_app.edit_tool != EDIT_TOOL_NONE && mode != APP_MODE_EDIT) {
        g_app.edit_tool = EDIT_TOOL_NONE;
        g_app.edit_dragging = 0;
        g_app.crop_drag_mode = 0;
        g_app.straighten_mode = 0;
        g_app.straighten_dragging = 0;
    }
    if (g_app.tour_active) tour_exit_and_sync();
    if (g_app.multi_count > 0) multi_stop();
    g_app.slide_active = 0;

    if (mode == APP_MODE_VIEW) {
        int was_spread = g_app.spread_mode;
        g_app.gal_active = 0;
        g_app.filer_active = 0;
        g_app.book_mode = 0;
        g_app.spread_mode = 0;
        g_app.return_to_filer = 0;
        if (was_spread && g_app.has_image && g_app.cur_path[0])
            load_image_file(g_app.cur_path, 0);
        else if (g_app.has_image)
            schedule_prefetch();
    } else if (mode == APP_MODE_BOOK) {
        int was_spread = g_app.spread_mode;
        g_app.gal_active = 0;
        g_app.filer_active = 0;
        g_app.book_mode = 1;
        g_app.spread_mode = 1;
        g_app.page_flip_fx = 1;
        g_app.return_to_filer = 0;
        if (!was_spread && g_app.has_image && g_app.cur_path[0])
            load_image_file(g_app.cur_path, 0);
        else if (g_app.has_image)
            schedule_prefetch();
    } else if (mode == APP_MODE_GALLERY) {
        int from_filer = g_app.filer_active;
        g_app.filer_active = 0;
        g_app.book_mode = 0;
        g_app.return_to_filer = 0;
        if (from_filer && g_app.filer.cur_dir[0]) {
            for (int fi = 0; fi < g_app.filer.count; fi++) {
                if (g_app.filer.entries[fi].is_image) {
                    build_dir_list(g_app.filer.entries[fi].path);
                    break;
                }
            }
        }
        gal_open();
    } else if (mode == APP_MODE_SELECT) {
        int from_filer = g_app.filer_active;
        g_app.gal_active = 0;
        g_app.filer_active = 0;
        g_app.book_mode = 0;
        g_app.return_to_filer = 0;
        if (from_filer && g_app.filer.cur_dir[0]) {
            for (int fi = 0; fi < g_app.filer.count; fi++) {
                if (g_app.filer.entries[fi].is_image) {
                    build_dir_list(g_app.filer.entries[fi].path);
                    break;
                }
            }
        }
        tour_start();
    } else if (mode == APP_MODE_EDIT) {
        g_app.gal_active = 0;
        g_app.filer_active = 0;
        g_app.book_mode = 0;
        edit_cmp_enter();
    } else if (mode == APP_MODE_FILER) {
        wchar_t dir[MAX_PATH * 2];
        const wchar_t *sel_name = NULL;
        get_current_dir_for_ipc(dir, MAX_PATH * 2);
        if (!g_app.zip_arc && g_app.cur_path[0]) {
            const wchar_t *sl = wcsrchr(g_app.cur_path, L'\\');
            if (sl && sl[1]) sel_name = sl + 1;
        }
        g_app.gal_active = 0;
        g_app.book_mode = 0;
        filer_ensure_init();
        if (dir[0])
            filer_set_dir(&g_app.filer, dir, sel_name);
        else
            filer_refresh(&g_app.filer);
        filer_query_partner_dir(&g_app.filer, hwnd);
        g_app.filer_active = 1;
        g_app.return_to_filer = 0;
    }
    apply_tree_visibility_for_mode(hwnd, get_current_app_mode());
    sync_dim_window_zorder(hwnd);
    update_title();
    InvalidateRect(hwnd, NULL, FALSE);
}

static void draw_mode_tabs(HDC hdc, int cw)
{
    const wchar_t *labels_full[6] = {
        L_(L"\u8868\u793A(Ctrl+1)", L"View(Ctrl+1)"),
        L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB(Ctrl+2)", L"Thumbnails(Ctrl+2)"),
        L_(L"\u8AAD\u66F8(Ctrl+3)", L"Book(Ctrl+3)"),
        L_(L"\u7DE8\u96C6(Ctrl+4)", L"Edit(Ctrl+4)"),
        L_(L"\u9078\u5225(Ctrl+5)", L"Select(Ctrl+5)"),
        L_(L"\u30D5\u30A1\u30A4\u30E9(Ctrl+6)", L"File Manager(Ctrl+6)")
    };
    const wchar_t *labels_short[6] = {
        L_(L"\u8868\u793A(1)", L"View(1)"),
        L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB(2)", L"Thumbnails(2)"),
        L_(L"\u8AAD\u66F8(3)", L"Book(3)"),
        L_(L"\u7DE8\u96C6(4)", L"Edit(4)"),
        L_(L"\u9078\u5225(5)", L"Select(5)"),
        L_(L"\u30D5\u30A1\u30A4\u30E9(6)", L"Files(6)")
    };
    const wchar_t **labels = labels_full;
    int tws[6];
    int cur = get_current_app_mode();
    int i, x, tot = 0;
    int max_tabs_w = cw - (g_app.windowed_mode ? 72 : 90);
    RECT bar_r;

    if (is_fitwin_image_only() || (!mode_bar_is_pinned() && !g_app.mode_bar_visible_view)) {
        SetRectEmpty(&g_app.mode_tree_btn_rect);
        for (i = 0; i < 6; i++) SetRectEmpty(&g_app.mode_tab_rects[i]);
        return;
    }

    SetRect(&bar_r, 0, 0, cw, MODE_BAR_H);
    fill_alpha_rect(hdc, &bar_r, RGB(12, 15, 22), 248);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(38, 46, 64));
        HGDIOBJ op = SelectObject(hdc, pen);
        MoveToEx(hdc, 0, MODE_BAR_H - 1, NULL);
        LineTo(hdc, cw, MODE_BAR_H - 1);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_app.hfont_small);

    /* Far-left Folder Tree toggle button (available in all modes) */
    {
        const wchar_t *tlbl = L_(L"\u30C4\u30EA\u30FC(N)", L"Tree(N)");
        SIZE tsz = {0, 0};
        int tw_btn;
        GetTextExtentPoint32W(hdc, tlbl, (int)wcslen(tlbl), &tsz);
        tw_btn = tsz.cx + 16;
        SetRect(&g_app.mode_tree_btn_rect, 8, 3, 8 + tw_btn, MODE_BAR_H - 2);
        fill_alpha_rect(hdc, &g_app.mode_tree_btn_rect,
                        g_app.tree_visible ? RGB(42, 96, 170)
                                           : (g_app.mode_tree_btn_hover ? RGB(44, 52, 72) : RGB(26, 31, 44)),
                        240);
        {
            HPEN pen = CreatePen(PS_SOLID, 1, g_app.tree_visible ? RGB(105, 168, 245) : RGB(62, 74, 98));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, g_app.mode_tree_btn_rect.left, g_app.mode_tree_btn_rect.top,
                      g_app.mode_tree_btn_rect.right, g_app.mode_tree_btn_rect.bottom);
            SelectObject(hdc, op);
            SelectObject(hdc, ob);
            DeleteObject(pen);
        }
        SetTextColor(hdc, g_app.tree_visible ? RGB(255, 255, 255) : RGB(195, 208, 232));
        DrawTextW(hdc, tlbl, -1, &g_app.mode_tree_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x = g_app.mode_tree_btn_rect.right + 8;
        max_tabs_w -= (tw_btn + 10);
    }

    for (i = 0; i < 6; i++) {
        SIZE sz = {0, 0};
        GetTextExtentPoint32W(hdc, labels_full[i], (int)wcslen(labels_full[i]), &sz);
        tws[i] = sz.cx + 16;
        tot += tws[i] + 4;
    }
    if (tot > max_tabs_w) {
        labels = labels_short;
        for (i = 0; i < 6; i++) {
            SIZE sz = {0, 0};
            GetTextExtentPoint32W(hdc, labels_short[i], (int)wcslen(labels_short[i]), &sz);
            tws[i] = sz.cx + 12;
        }
    }

    for (i = 0; i < 6; i++) {
        RECT tr;
        int active = (i == cur);
        int hov = (i == g_app.mode_tab_hover);
        SetRect(&tr, x, 3, x + tws[i], MODE_BAR_H - 2);
        g_app.mode_tab_rects[i] = tr;
        if (active) {
            fill_alpha_rect(hdc, &tr, (i == APP_MODE_FILER) ? RGB(42, 92, 152) : RGB(45, 98, 175), 245);
            {
                RECT ul;
                SetRect(&ul, tr.left + 4, tr.bottom - 2, tr.right - 4, tr.bottom);
                HBRUSH br = CreateSolidBrush((i == APP_MODE_FILER) ? RGB(255, 210, 95) : RGB(125, 200, 255));
                FillRect(hdc, &ul, br);
                DeleteObject(br);
            }
        } else if (hov) {
            fill_alpha_rect(hdc, &tr, RGB(38, 46, 66), 230);
        }
        SetTextColor(hdc, active ? RGB(255, 255, 255) : RGB(182, 195, 220));
        DrawTextW(hdc, labels[i], -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += tws[i] + 4;
    }

    {
        RECT badge;
        int rx = cw - (g_app.windowed_mode ? 68 : 86);
        if (rx - (x + 12) > 90) {
            const wchar_t *btxt = (cur == APP_MODE_FILER)
                ? L_(L"[\u30D5\u30A1\u30A4\u30EB\u64CD\u4F5C\u53EF]", L"[File Ops]")
                : (cur == APP_MODE_EDIT)
                    ? L_(L"[\u753B\u50CF\u7DE8\u96C6\u30E2\u30FC\u30C9]", L"[Image Edit]")
                    : (cur == APP_MODE_SELECT)
                        ? L_(L"[\u52DD\u3061\u629C\u304D\u9078\u5225]", L"[Cull / Select]")
                        : L_(L"[\u95B2\u89A7\u5C02\u7528]", L"[View Only]");
            SetRect(&badge, x + 12, 0, rx, MODE_BAR_H);
            SetTextColor(hdc, (cur == APP_MODE_FILER) ? RGB(255, 215, 115) : RGB(130, 150, 180));
            DrawTextW(hdc, btxt, -1, &badge, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

static int hit_test_mode_tabs(int x, int y)
{
    POINT pt = { x, y };
    int i;
    for (i = 0; i < 6; i++) {
        if (!IsRectEmpty(&g_app.mode_tab_rects[i]) && PtInRect(&g_app.mode_tab_rects[i], pt))
            return i;
    }
    return -1;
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

    /* 1. Draw background (real translucent colorkey, checkerboard tile, desktop capture dim, or solid dark) */
    if (g_app.alpha_layer_active && !g_app.windowed_mode &&
        !g_app.filer_active && !g_app.gal_active && !g_app.tour_active && !g_app.edit_cmp_active) {
        HBRUSH br = CreateSolidBrush(BACKDROP_COLORKEY);
        FillRect(hMem, &rc, br);
        DeleteObject(br);
    } else if (g_app.backdrop_mode == BACKDROP_CHECKER || g_app.backdrop_mode == BACKDROP_CHECKER_PINK) {
        HBRUSH br = ensure_checker_brush(hdc, g_app.backdrop_mode);
        if (br) {
            SetBrushOrgEx(hMem, 0, 0, NULL);
            FillRect(hMem, &rc, br);
        } else {
            HBRUSH fallback = CreateSolidBrush(
                g_app.backdrop_mode == BACKDROP_CHECKER_PINK ? RGB(252, 224, 232) : RGB(216, 218, 224));
            FillRect(hMem, &rc, fallback);
            DeleteObject(fallback);
        }
    } else if (g_app.backdrop_mode == BACKDROP_CAPTURE && !g_app.windowed_mode && g_app.hbm_backdrop) {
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

    /* 1.35. MIEL/FD Filer mode */
    if (g_app.filer_active) {
        int left_x = g_app.tree_visible ? g_app.tree_width : 0;
        filer_paint(&g_app.filer, hMem, g_app.hfont_ui, g_app.hfont_small,
                    left_x, MODE_BAR_H, cw, ch, g_app.tree_visible);
        paint_folder_tree(hMem, ch);
        draw_mode_tabs(hMem, cw);
        draw_top_right_controls(hMem, cw);
        draw_help_overlay(hMem, cw, ch);
        if (g_app.filer_dragging_to_tree) {
            int cnt = filer_target_count(&g_app.filer);
            int is_copy = (GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0;
            wchar_t dmsg[96];
            RECT dr;
            int bx = g_app.filer_drag_cur.x + 14;
            int by = g_app.filer_drag_cur.y + 14;
            _snwprintf(dmsg, 95,
                       is_copy ? L_(L"%d \u4EF6\u3092\u30B3\u30D4\u30FC", L"Copy %d item(s)")
                               : L_(L"%d \u4EF6\u3092\u79FB\u52D5 (Ctrl:\u30B3\u30D4\u30FC)", L"Move %d item(s) (Ctrl:Copy)"),
                       cnt);
            dmsg[95] = L'\0';
            if (bx + 190 > cw) bx = cw - 196;
            if (by + 28 > ch) by = ch - 34;
            SetRect(&dr, bx, by, bx + 188, by + 24);
            fill_alpha_rect(hMem, &dr, is_copy ? RGB(36, 118, 74) : RGB(175, 110, 32), 235);
            SelectObject(hMem, g_app.hfont_small);
            SetBkMode(hMem, TRANSPARENT);
            SetTextColor(hMem, RGB(255, 255, 255));
            DrawTextW(hMem, dmsg, -1, &dr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
            SIZE sz = {0, 0};
            RECT tr;
            SelectObject(hMem, g_app.hfont_ui);
            GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
            SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 82, (cw + sz.cx) / 2 + 18, ch - 52);
            fill_alpha_rect(hMem, &tr, RGB(20, 24, 34), 228);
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

    /* 1.4. Justified Gallery thumbnail view */
    if (g_app.gal_active) {
        paint_gallery(hMem, cw, ch);
        paint_folder_tree(hMem, ch);
        paint_basket_bar(hMem, cw, ch);
        draw_mode_tabs(hMem, cw);
        draw_top_right_controls(hMem, cw);
        draw_help_overlay(hMem, cw, ch);
        paint_busy_progress(hMem, cw, ch);
        if (g_app.filer_dragging_to_tree) {
            int cnt = filer_target_count(&g_app.filer);
            int is_copy = (GetKeyState(VK_CONTROL) & 0x8000) ? 1 : 0;
            wchar_t dmsg[96];
            RECT dr;
            int bx = g_app.filer_drag_cur.x + 14;
            int by = g_app.filer_drag_cur.y + 14;
            _snwprintf(dmsg, 95,
                       is_copy ? L_(L"%d \u4EF6\u3092\u30B3\u30D4\u30FC", L"Copy %d item(s)")
                               : L_(L"%d \u4EF6\u3092\u79FB\u52D5 (Ctrl:\u30B3\u30D4\u30FC)", L"Move %d item(s) (Ctrl:Copy)"),
                       cnt);
            dmsg[95] = L'\0';
            if (bx + 190 > cw) bx = cw - 196;
            if (by + 28 > ch) by = ch - 34;
            SetRect(&dr, bx, by, bx + 188, by + 24);
            fill_alpha_rect(hMem, &dr, is_copy ? RGB(36, 118, 74) : RGB(175, 110, 32), 235);
            SelectObject(hMem, g_app.hfont_small);
            SetBkMode(hMem, TRANSPARENT);
            SetTextColor(hMem, RGB(255, 255, 255));
            DrawTextW(hMem, dmsg, -1, &dr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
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

    /* 1.42. Before/After Edit Comparison mode (tournament-style side-by-side UI) */
    if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE && g_app.has_image) {
        paint_edit_compare(hMem, cw, ch);
        draw_mode_tabs(hMem, cw);
        draw_top_right_controls(hMem, cw);
        draw_help_overlay(hMem, cw, ch);
        if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
            SIZE sz = {0, 0};
            RECT tr;
            SelectObject(hMem, g_app.hfont_ui);
            GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
            SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 72, (cw + sz.cx) / 2 + 18, ch - 42);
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

    /* 1.45. 2-4 image Multi-Compare mode (F8) */
    if (g_app.multi_count > 0) {
        paint_multi_compare(hMem, cw, ch);
        paint_folder_tree(hMem, ch);
        draw_help_overlay(hMem, cw, ch);
        if (g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) {
            SIZE sz = {0, 0};
            RECT tr;
            SelectObject(hMem, g_app.hfont_ui);
            GetTextExtentPoint32W(hMem, g_app.toast_text, (int)wcslen(g_app.toast_text), &sz);
            SetRect(&tr, (cw - sz.cx) / 2 - 18, ch - 72, (cw + sz.cx) / 2 + 18, ch - 42);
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

    /* 1.5. Tournament comparison mode renders side-by-side UI */
    if (g_app.tour_active) {
        paint_tournament(hMem, cw, ch);
        if (!(g_app.tour_loupe_active && g_app.tour_loupe_src == 1)) {
            draw_mode_tabs(hMem, cw);
            draw_top_right_controls(hMem, cw);
        }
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
            int tree_ox = g_app.tree_visible ? g_app.tree_width : 0;
            int top_oy = view_top_offset();
            int eff_w = (cw - tree_ox > 64) ? (cw - tree_ox) : cw;
            int eff_h = (ch - top_oy > 64) ? (ch - top_oy) : ch;
            z = g_app.fit_mode ? calc_fit_zoom(eff_w, eff_h, iw, ih) : g_app.zoom;
            dw = (int)((double)iw * z + 0.5);
            dh = (int)((double)ih * z + 0.5);
            if (dw < 1) dw = 1;
            if (dh < 1) dh = 1;
            dx = tree_ox + (int)((double)eff_w * 0.5 + g_app.pan_x - (double)dw * 0.5 + 0.5);
            dy = top_oy + (int)((double)eff_h * 0.5 + g_app.pan_y - (double)dh * 0.5 + 0.5);
        }

        SetRect(&g_app.last_img_rect, dx, dy, dx + dw, dy + dh);

        /* Optional Direct2D GPU fast path (default OFF; active when no GDI overlay is visible) */
        if (g_app.use_d2d && !g_app.alpha_layer_active &&
            !g_app.hud_visible && !g_app.top_bar_visible && !g_app.top_bar_always &&
            !mode_bar_is_pinned() && !g_app.mode_bar_visible_view &&
            !g_app.tree_visible && !g_app.info_overlay && !g_app.help_overlay &&
            !g_app.arc_prompt_active && !g_app.thunder_active && !g_app.flip_active &&
            !(g_app.dragging && g_app.drag_mode >= 2) && !g_app.straighten_mode &&
            g_app.edit_tool == EDIT_TOOL_NONE &&
            !(g_app.toast_text[0] && now_ms() < g_app.toast_until_ms) &&
            !g_app.short_fit_active && !g_app.basket_visible && !g_app.busy_prog_active) {
            int d2d_bg = D2D_BG_SOLID;
            const uint8_t *d2d_pix = pixels;
            int d2d_iw = iw, d2d_ih = ih, d2d_stride = g_app.loaded.stride;
            uint64_t d2d_ver = g_app.img_ver;
            if (!g_app.dragging && !g_app.short_fit_active && !g_app.rapid_nav_active &&
                !(g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE) &&
                g_app.anim.frame_count < 2 &&
                dw < iw && dh < ih && dw >= 64 && dh >= 64 && dw <= 4096 && dh <= 4096) {
                if (g_app.scaled_disp_ver != g_app.img_ver || g_app.scaled_disp_w != dw || g_app.scaled_disp_h != dh || !g_app.scaled_disp.bgr) {
                    if (build_area_downscale(pixels, iw, ih, g_app.loaded.stride, dw, dh, &g_app.scaled_disp)) {
                        g_app.scaled_disp_ver = g_app.img_ver;
                        g_app.scaled_disp_w = dw;
                        g_app.scaled_disp_h = dh;
                    }
                }
                if (g_app.scaled_disp.bgr && g_app.scaled_disp_ver == g_app.img_ver &&
                    g_app.scaled_disp_w == dw && g_app.scaled_disp_h == dh) {
                    d2d_pix = g_app.scaled_disp.bgr;
                    d2d_iw = dw;
                    d2d_ih = dh;
                    d2d_stride = g_app.scaled_disp.stride;
                    d2d_ver = g_app.img_ver ^ ((uint64_t)dw << 32) ^ (uint64_t)dh;
                }
            }
            if (g_app.backdrop_mode == BACKDROP_CHECKER)
                d2d_bg = D2D_BG_CHECKER_BLUE;
            else if (g_app.backdrop_mode == BACKDROP_CHECKER_PINK)
                d2d_bg = D2D_BG_CHECKER_PINK;
            else if (g_app.backdrop_mode == BACKDROP_CAPTURE && !g_app.windowed_mode && g_app.hbm_backdrop)
                d2d_bg = D2D_BG_CAPTURE;
            if (d2d_renderer_draw(hwnd, cw, ch, d2d_pix, d2d_iw, d2d_ih, d2d_stride,
                                  d2d_ver, dx, dy, dw, dh, RGB(18, 18, 22),
                                  d2d_bg, g_app.hbm_backdrop)) {
                /* Pre-upload next cached image to GPU for instant page flip */
                if (!g_app.spread_showing_two && !g_app.auto_trim_margins &&
                    g_app.dir_count > 1 && g_app.dir_index >= 0) {
                    int step = (g_app.last_nav_dir < 0) ? -1 : 1;
                    int nidx = g_app.dir_index + step;
                    if (nidx >= 0 && nidx < g_app.dir_count) {
                        LoadedImage nimg;
                        if (img_cache_get(g_app.dir_entries[nidx].path, &nimg)) {
                            d2d_renderer_preupload(g_app.dir_entries[nidx].path, nimg.bgr, nimg.w, nimg.h, nimg.stride);
                            img_loader_free(&nimg);
                        }
                    }
                }
                SelectObject(hMem, old_bb);
                DeleteDC(hMem);
                EndPaint(hwnd, &ps);
                return;
            }
        }

        /* Soft drop shadow */
        {
            RECT sr;
            SetRect(&sr, dx + 6, dy + 8, dx + dw + 10, dy + dh + 12);
            fill_alpha_rect(hMem, &sr, RGB(0, 0, 0), 120);
        }

        /* Use area-averaged anti-moire downscale cache when idle & shrinking */
        {
            const uint8_t *draw_pix = pixels;
            int draw_iw = iw, draw_ih = ih, draw_stride = g_app.loaded.stride;
            int fast_blit = (g_app.dragging || g_app.short_fit_active || g_app.rapid_nav_active ||
                             (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE)) ? 1 : 0;

            if (!fast_blit && g_app.anim.frame_count < 2 &&
                dw < iw && dh < ih && dw >= 64 && dh >= 64 && dw <= 4096 && dh <= 4096) {
                if (g_app.scaled_disp_ver != g_app.img_ver || g_app.scaled_disp_w != dw || g_app.scaled_disp_h != dh || !g_app.scaled_disp.bgr) {
                    if (build_area_downscale(pixels, iw, ih, g_app.loaded.stride, dw, dh, &g_app.scaled_disp)) {
                        g_app.scaled_disp_ver = g_app.img_ver;
                        g_app.scaled_disp_w = dw;
                        g_app.scaled_disp_h = dh;
                    }
                }
                if (g_app.scaled_disp.bgr && g_app.scaled_disp_ver == g_app.img_ver &&
                    g_app.scaled_disp_w == dw && g_app.scaled_disp_h == dh) {
                    draw_pix = g_app.scaled_disp.bgr;
                    draw_iw = dw;
                    draw_ih = dh;
                    draw_stride = g_app.scaled_disp.stride;
                }
            }

            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = draw_iw;
            bmi.bmiHeader.biHeight = -draw_ih;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 24;
            bmi.bmiHeader.biCompression = BI_RGB;

            if (fast_blit || (draw_iw == dw && draw_ih == dh)) {
                SetStretchBltMode(hMem, COLORONCOLOR);
            } else {
                SetStretchBltMode(hMem, HALFTONE);
                SetBrushOrgEx(hMem, 0, 0, NULL);
            }

            {
                int vx0 = (dx < 0) ? 0 : dx;
                int vy0 = (dy < 0) ? 0 : dy;
                int vx1 = (dx + dw > cw) ? cw : (dx + dw);
                int vy1 = (dy + dh > ch) ? ch : (dy + dh);
                if (vx1 > vx0 && vy1 > vy0) {
                    int sx0 = (int)(((double)(vx0 - dx) * (double)draw_iw) / (double)dw);
                    int sy0 = (int)(((double)(vy0 - dy) * (double)draw_ih) / (double)dh);
                    int sx1 = (int)(((double)(vx1 - dx) * (double)draw_iw) / (double)dw + 0.9999);
                    int sy1 = (int)(((double)(vy1 - dy) * (double)draw_ih) / (double)dh + 0.9999);
                    int sw, sh;
                    if (sx0 < 0) sx0 = 0;
                    if (sy0 < 0) sy0 = 0;
                    if (sx1 > draw_iw) sx1 = draw_iw;
                    if (sy1 > draw_ih) sy1 = draw_ih;
                    sw = sx1 - sx0;
                    sh = sy1 - sy0;
                    if (sw > 0 && sh > 0) {
                        const uint8_t *row_ptr = draw_pix + (size_t)sy0 * (size_t)draw_stride;
                        bmi.bmiHeader.biWidth = draw_iw;
                        bmi.bmiHeader.biHeight = -sh;
                        StretchDIBits(
                            hMem,
                            vx0, vy0, vx1 - vx0, vy1 - vy0,
                            sx0, 0, sw, sh,
                            row_ptr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                    }
                }
            }
        }

        /* Page-flip transition: realistic center-spine book turn in 2-page spread,
           or single-sheet turn in single-page mode */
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
                BITMAPINFO pbmi, nbmi;

                memset(&pbmi, 0, sizeof(pbmi));
                pbmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                pbmi.bmiHeader.biWidth = pw;
                pbmi.bmiHeader.biHeight = -ph;
                pbmi.bmiHeader.biPlanes = 1;
                pbmi.bmiHeader.biBitCount = 24;
                pbmi.bmiHeader.biCompression = BI_RGB;

                memset(&nbmi, 0, sizeof(nbmi));
                nbmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                nbmi.bmiHeader.biWidth = iw;
                nbmi.bmiHeader.biHeight = -ih;
                nbmi.bmiHeader.biPlanes = 1;
                nbmi.bmiHeader.biBitCount = 24;
                nbmi.bmiHeader.biCompression = BI_RGB;

                SetStretchBltMode(hMem, COLORONCOLOR);

                if (g_app.flip_cur_style == 1 || g_app.flip_cur_style == 4) {
                    /* Crossfade (1) or Zoom Fade (4) via offscreen AlphaBlend */
                    HDC hTmp = CreateCompatibleDC(hMem);
                    HBITMAP hTmpBm = CreateCompatibleBitmap(hMem, dw, dh);
                    if (hTmp && hTmpBm) {
                        HGDIOBJ ob = SelectObject(hTmp, hTmpBm);
                        BLENDFUNCTION bf;
                        int z_dw = dw, z_dh = dh, z_dx = dx, z_dy = dy;
                        SetStretchBltMode(hTmp, COLORONCOLOR);
                        StretchDIBits(hTmp, 0, 0, dw, dh, 0, 0, pw, ph,
                                      g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);
                        if (g_app.flip_cur_style == 4) {
                            double z = 1.0 + 0.14 * ease;
                            z_dw = (int)((double)dw * z + 0.5);
                            z_dh = (int)((double)dh * z + 0.5);
                            z_dx = dx - (z_dw - dw) / 2;
                            z_dy = dy - (z_dh - dh) / 2;
                        }
                        memset(&bf, 0, sizeof(bf));
                        bf.BlendOp = AC_SRC_OVER;
                        bf.SourceConstantAlpha = (BYTE)((1.0 - ease) * 255.0 + 0.5);
                        {
                            int csav = SaveDC(hMem);
                            IntersectClipRect(hMem, dx, dy, dx + dw, dy + dh);
                            AlphaBlend(hMem, z_dx, z_dy, z_dw, z_dh, hTmp, 0, 0, dw, dh, bf);
                            RestoreDC(hMem, csav);
                        }
                        SelectObject(hTmp, ob);
                    }
                    if (hTmpBm) DeleteObject(hTmpBm);
                    if (hTmp) DeleteDC(hTmp);
                } else if (g_app.flip_cur_style == 2) {
                    /* Horizontal Slide following reading direction */
                    int dir = g_app.manga_rtl ? (g_app.flip_dir >= 0 ? 1 : -1)
                                              : (g_app.flip_dir >= 0 ? -1 : 1);
                    int shift = (int)(ease * (double)dw + 0.5) * dir;
                    int csav = SaveDC(hMem);
                    IntersectClipRect(hMem, dx, dy, dx + dw, dy + dh);
                    StretchDIBits(hMem, dx + shift, dy, dw, dh, 0, 0, pw, ph,
                                  g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);
                    StretchDIBits(hMem, dx + shift - dir * dw, dy, dw, dh, 0, 0, iw, ih,
                                  pixels, &nbmi, DIB_RGB_COLORS, SRCCOPY);
                    RestoreDC(hMem, csav);
                } else if (g_app.flip_cur_style == 3) {
                    /* Venetian Blinds wipe (Hamana-style) */
                    const int bands = 12;
                    int b;
                    for (b = 0; b < bands; b++) {
                        int bx0 = (b * dw) / bands;
                        int bx1 = ((b + 1) * dw) / bands;
                        int bw_b = bx1 - bx0;
                        int rem = (int)((1.0 - ease) * (double)bw_b + 0.5);
                        if (rem > 0) {
                            int sx0 = (bx0 * pw) / dw;
                            int sw_b = (rem * pw) / dw;
                            if (sw_b < 1) sw_b = 1;
                            if (sx0 + sw_b > pw) sw_b = pw - sx0;
                            if (sw_b > 0) {
                                StretchDIBits(hMem, dx + bx0, dy, rem, dh,
                                              sx0, 0, sw_b, ph,
                                              g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);
                            }
                        }
                    }
                } else if (g_app.spread_showing_two && dw >= 8 && pw >= 8 && iw >= 8) {
                    /* True book page turn around center spine */
                    int half_dw = dw / 2;
                    int right_dw = dw - half_dw;
                    int spine_x = dx + half_dw;
                    int half_pw = pw / 2;
                    int half_iw = iw / 2;
                    /* RTL next (flip_dir > 0) turns left page over to right; LTR next turns right to left */
                    int turn_l2r = g_app.manga_rtl ? (g_app.flip_dir > 0) : (g_app.flip_dir < 0);
                    double ang = ease * 3.14159265358979323846;
                    double c = cos(ang);
                    double s = sin(ang);
                    RECT sh_r, hl_r, dim_r;

                    if (turn_l2r) {
                        /* Right half still shows OLD right page underneath throughout the turn */
                        StretchDIBits(hMem,
                            spine_x, dy, right_dw, dh,
                            half_pw, 0, pw - half_pw, ph,
                            g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                        if (c >= 0.0) {
                            /* First half (0..90 deg): OLD left page lifts toward center spine */
                            int page_w = (int)((double)half_dw * c + 0.5);
                            if (page_w > 1) {
                                int px = spine_x - page_w;
                                /* Cast shadow onto newly revealed NEW left page */
                                int sw = (int)(32.0 * s + 6.0);
                                SetRect(&sh_r, (px - sw > dx) ? (px - sw) : dx, dy, px, dy + dh);
                                if (sh_r.right > sh_r.left)
                                    fill_alpha_rect(hMem, &sh_r, RGB(0, 0, 0), (BYTE)(145.0 * s));

                                StretchDIBits(hMem,
                                    px, dy, page_w, dh,
                                    0, 0, half_pw, ph,
                                    g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                                /* Subtle shading as page tilts away from light + bright curl edge */
                                SetRect(&dim_r, px, dy, spine_x, dy + dh);
                                fill_alpha_rect(hMem, &dim_r, RGB(0, 0, 0), (BYTE)(75.0 * s));
                                SetRect(&hl_r, px, dy, (px + 10 < spine_x) ? (px + 10) : spine_x, dy + dh);
                                fill_alpha_rect(hMem, &hl_r, RGB(245, 248, 255), (BYTE)(85.0 * s));
                            }
                        } else {
                            /* Second half (90..180 deg): NEW right page lays down from spine to right */
                            int page_w = (int)((double)right_dw * (-c) + 0.5);
                            if (page_w > 1) {
                                int edge_x = spine_x + page_w;
                                int sw = (int)(32.0 * s + 6.0);
                                /* Cast shadow onto OLD right page ahead of landing edge */
                                SetRect(&sh_r, edge_x, dy, (edge_x + sw < dx + dw) ? (edge_x + sw) : (dx + dw), dy + dh);
                                if (sh_r.right > sh_r.left)
                                    fill_alpha_rect(hMem, &sh_r, RGB(0, 0, 0), (BYTE)(145.0 * s));

                                StretchDIBits(hMem,
                                    spine_x, dy, page_w, dh,
                                    half_iw, 0, iw - half_iw, ih,
                                    pixels, &nbmi, DIB_RGB_COLORS, SRCCOPY);

                                SetRect(&dim_r, spine_x, dy, edge_x, dy + dh);
                                fill_alpha_rect(hMem, &dim_r, RGB(0, 0, 0), (BYTE)(65.0 * s));
                                SetRect(&hl_r, (edge_x - 10 > spine_x) ? (edge_x - 10) : spine_x, dy, edge_x, dy + dh);
                                fill_alpha_rect(hMem, &hl_r, RGB(245, 248, 255), (BYTE)(85.0 * s));
                            }
                        }
                    } else {
                        /* Left half still shows OLD left page underneath throughout the turn */
                        StretchDIBits(hMem,
                            dx, dy, half_dw, dh,
                            0, 0, half_pw, ph,
                            g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                        if (c >= 0.0) {
                            /* First half (0..90 deg): OLD right page lifts toward center spine */
                            int page_w = (int)((double)right_dw * c + 0.5);
                            if (page_w > 1) {
                                int edge_x = spine_x + page_w;
                                int sw = (int)(32.0 * s + 6.0);
                                SetRect(&sh_r, edge_x, dy, (edge_x + sw < dx + dw) ? (edge_x + sw) : (dx + dw), dy + dh);
                                if (sh_r.right > sh_r.left)
                                    fill_alpha_rect(hMem, &sh_r, RGB(0, 0, 0), (BYTE)(145.0 * s));

                                StretchDIBits(hMem,
                                    spine_x, dy, page_w, dh,
                                    half_pw, 0, pw - half_pw, ph,
                                    g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                                SetRect(&dim_r, spine_x, dy, edge_x, dy + dh);
                                fill_alpha_rect(hMem, &dim_r, RGB(0, 0, 0), (BYTE)(75.0 * s));
                                SetRect(&hl_r, (edge_x - 10 > spine_x) ? (edge_x - 10) : spine_x, dy, edge_x, dy + dh);
                                fill_alpha_rect(hMem, &hl_r, RGB(245, 248, 255), (BYTE)(85.0 * s));
                            }
                        } else {
                            /* Second half (90..180 deg): NEW left page lays down from spine to left */
                            int page_w = (int)((double)half_dw * (-c) + 0.5);
                            if (page_w > 1) {
                                int px = spine_x - page_w;
                                int sw = (int)(32.0 * s + 6.0);
                                SetRect(&sh_r, (px - sw > dx) ? (px - sw) : dx, dy, px, dy + dh);
                                if (sh_r.right > sh_r.left)
                                    fill_alpha_rect(hMem, &sh_r, RGB(0, 0, 0), (BYTE)(145.0 * s));

                                StretchDIBits(hMem,
                                    px, dy, page_w, dh,
                                    0, 0, half_iw, ih,
                                    pixels, &nbmi, DIB_RGB_COLORS, SRCCOPY);

                                SetRect(&dim_r, px, dy, spine_x, dy + dh);
                                fill_alpha_rect(hMem, &dim_r, RGB(0, 0, 0), (BYTE)(65.0 * s));
                                SetRect(&hl_r, px, dy, (px + 10 < spine_x) ? (px + 10) : spine_x, dy + dh);
                                fill_alpha_rect(hMem, &hl_r, RGB(245, 248, 255), (BYTE)(85.0 * s));
                            }
                        }
                    }

                    /* Center spine crease shadow */
                    {
                        RECT sp_r;
                        SetRect(&sp_r, spine_x - 5, dy, spine_x + 5, dy + dh);
                        fill_alpha_rect(hMem, &sp_r, RGB(0, 0, 0), 95);
                    }
                } else {
                    /* Single-page mode: sheet turns toward binding edge */
                    int vis_w = (int)((double)dw * (1.0 - ease) + 0.5);
                    int peel_left = (g_app.manga_rtl ? (g_app.flip_dir < 0) : (g_app.flip_dir > 0));
                    if (vis_w > 2) {
                        int dst_x = peel_left ? dx : (dx + dw - vis_w);
                        int edge_x = peel_left ? (dx + vis_w) : (dx + dw - vis_w);
                        RECT fold_r, sh_r;
                        int fw = 12;
                        int sw = 24;
                        double s = sin(ease * 3.14159265358979323846);

                        StretchDIBits(
                            hMem,
                            dst_x, dy, vis_w, dh,
                            0, 0, pw, ph,
                            g_app.flip_prev.bgr, &pbmi, DIB_RGB_COLORS, SRCCOPY);

                        if (peel_left) {
                            SetRect(&fold_r, edge_x - fw, dy, edge_x, dy + dh);
                            SetRect(&sh_r,   edge_x,      dy, edge_x + sw, dy + dh);
                        } else {
                            SetRect(&fold_r, edge_x,      dy, edge_x + fw, dy + dh);
                            SetRect(&sh_r,   edge_x - sw, dy, edge_x,      dy + dh);
                        }
                        fill_alpha_rect(hMem, &fold_r, RGB(245, 248, 255), (BYTE)(95.0 * s));
                        fill_alpha_rect(hMem, &sh_r,   RGB(0, 0, 0),       (BYTE)(150.0 * s));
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

        /* Subtle rule-of-thirds grid + bright frame (supports rotated crop box) */
        if (fabs(g_app.crop_angle_deg) >= 0.05) {
            double rad = g_app.crop_angle_deg * (3.14159265358979323846 / 180.0);
            double ca = cos(rad), sa = sin(rad);
            double hw = (double)(r - l) * 0.5;
            double hh = (double)(b - t) * 0.5;
            double cx = (double)mx, cy = (double)my;
            POINT pts[5];
            double lx[4] = { -hw,  hw,  hw, -hw };
            double ly[4] = { -hh, -hh,  hh,  hh };
            int k;
            HPEN pbox = CreatePen(PS_SOLID, 2, RGB(80, 235, 255));
            HGDIOBJ old_p = SelectObject(hMem, pbox);
            for (k = 0; k < 4; k++) {
                pts[k].x = (LONG)(cx + lx[k] * ca - ly[k] * sa + 0.5);
                pts[k].y = (LONG)(cy + lx[k] * sa + ly[k] * ca + 0.5);
            }
            pts[4] = pts[0];
            Polyline(hMem, pts, 5);
            SelectObject(hMem, old_p);
            DeleteObject(pbox);
        } else {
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
        if (fabs(g_app.crop_angle_deg) >= 0.05) {
            _snwprintf(sbuf, 63, L"(%d,%d) %dx%d px  %+.1f\u00B0",
                g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1,
                g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1,
                cw_px, ch_px, g_app.crop_angle_deg);
        } else {
            _snwprintf(sbuf, 63, L"(%d,%d) %d x %d px",
                g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1,
                g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1,
                cw_px, ch_px);
        }
        sbuf[63] = L'\0';
        SelectObject(hMem, g_app.hfont_small);
        GetTextExtentPoint32W(hMem, sbuf, (int)wcslen(sbuf), &sz);
        SetRect(&badge, l, (t > 96 ? t - 26 : t + 6), l + sz.cx + 16, (t > 96 ? t - 4 : t + 28));
        fill_alpha_rect(hMem, &badge, RGB(14, 18, 28), 225);
        SetBkMode(hMem, TRANSPARENT);
        SetTextColor(hMem, RGB(255, 240, 140));
        DrawTextW(hMem, sbuf, -1, &badge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        /* DIBAS32-style Trimming Sub-Bar (below top Edit Toolbar) */
        {
            static const int sw[7] = { 62, 76, 62, 82, 92, 50, 46 };
            const wchar_t *slbl[7] = {
                L"4\u9685\u8868\u793A",
                L"\u7E26\u6A2A\u6BD4\u56FA\u5B9A",
                L"\u4E2D\u5FC3\u56FA\u5B9A",
                L"\u6BD4\u7387/\u30B5\u30A4\u30BA\u25BE",
                L"\u5EA7\u6A19/\u6570\u5024(S)",
                L"\u5B9F\u884C",
                L"\u53D6\u6D88"
            };
            int stot = 10, sx, si;
            RECT sbar;
            for (si = 0; si < 7; si++) stot += sw[si] + 4;
            SetRect(&sbar, (cw - stot) / 2, 40, (cw + stot) / 2, 66);
            fill_alpha_rect(hMem, &sbar, RGB(16, 20, 30), 230);
            sx = sbar.left + 5;
            SelectObject(hMem, g_app.hfont_small);
            for (si = 0; si < 7; si++) {
                RECT br;
                int on = (si == 0 && g_app.crop_show_corners) ||
                         (si == 1 && g_app.crop_lock_aspect) ||
                         (si == 2 && g_app.crop_lock_center);
                SetRect(&br, sx, 43, sx + sw[si], 63);
                g_app.crop_sub_rects[si] = br;
                if (on) fill_alpha_rect(hMem, &br, RGB(45, 115, 195), 235);
                else if (si == 5) fill_alpha_rect(hMem, &br, RGB(45, 125, 75), 235);
                else fill_alpha_rect(hMem, &br, RGB(42, 48, 62), 215);
                SetTextColor(hMem, RGB(242, 246, 255));
                DrawTextW(hMem, slbl[si], -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                sx += sw[si] + 4;
            }
        }

        /* 4-corner magnified loupes in the 4 window corners for 1-px precision */
        if (g_app.crop_show_corners) {
            int cx0 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x0 : g_app.crop_x1;
            int cy0 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y0 : g_app.crop_y1;
            int cx1 = g_app.crop_x0 < g_app.crop_x1 ? g_app.crop_x1 : g_app.crop_x0;
            int cy1 = g_app.crop_y0 < g_app.crop_y1 ? g_app.crop_y1 : g_app.crop_y0;
            int lsz = (cw >= 700 && ch >= 520) ? 116 : 84;
            int pad = 12;
            int top_y = 72;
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

    if ((g_app.edit_tool == EDIT_TOOL_LINE || g_app.edit_tool == EDIT_TOOL_ARROW ||
         g_app.edit_tool == EDIT_TOOL_FILL_RECT || g_app.edit_tool == EDIT_TOOL_MOSAIC) && g_app.edit_dragging) {
        if (g_app.edit_tool == EDIT_TOOL_LINE || g_app.edit_tool == EDIT_TOOL_ARROW) {
            int thk = (g_app.edit_thickness > 1 ? g_app.edit_thickness : 1);
            HPEN pen = CreatePen(PS_SOLID, thk, g_app.edit_color);
            HGDIOBJ old_p = SelectObject(hMem, pen);
            MoveToEx(hMem, g_app.edit_p0.x, g_app.edit_p0.y, NULL);
            LineTo(hMem, g_app.edit_p1.x, g_app.edit_p1.y);
            SelectObject(hMem, old_p);
            DeleteObject(pen);
            if (g_app.edit_tool == EDIT_TOOL_ARROW) {
                double dx = (double)(g_app.edit_p1.x - g_app.edit_p0.x);
                double dy = (double)(g_app.edit_p1.y - g_app.edit_p0.y);
                double len = sqrt(dx * dx + dy * dy);
                if (len >= 4.0) {
                    double ux = dx / len, uy = dy / len, px = -uy, py = ux;
                    double hlen = (double)thk * 4.5;
                    double hw;
                    POINT pts[3];
                    HBRUSH abr;
                    HPEN apen;
                    HGDIOBJ ob, op;
                    if (hlen < 14.0) hlen = 14.0;
                    if (hlen > len * 0.65) hlen = len * 0.65;
                    hw = hlen * 0.45;
                    pts[0].x = g_app.edit_p1.x;
                    pts[0].y = g_app.edit_p1.y;
                    pts[1].x = (int)((double)g_app.edit_p1.x - ux * hlen + px * hw + 0.5);
                    pts[1].y = (int)((double)g_app.edit_p1.y - uy * hlen + py * hw + 0.5);
                    pts[2].x = (int)((double)g_app.edit_p1.x - ux * hlen - px * hw + 0.5);
                    pts[2].y = (int)((double)g_app.edit_p1.y - uy * hlen - py * hw + 0.5);
                    abr = CreateSolidBrush(g_app.edit_color);
                    apen = CreatePen(PS_SOLID, 1, g_app.edit_color);
                    ob = SelectObject(hMem, abr);
                    op = SelectObject(hMem, apen);
                    Polygon(hMem, pts, 3);
                    SelectObject(hMem, ob);
                    SelectObject(hMem, op);
                    DeleteObject(abr);
                    DeleteObject(apen);
                }
            }
        } else if (g_app.edit_tool == EDIT_TOOL_MOSAIC) {
            RECT rr;
            int x0 = g_app.edit_p0.x, y0 = g_app.edit_p0.y;
            int x1 = g_app.edit_p1.x, y1 = g_app.edit_p1.y;
            HPEN pen = CreatePen(PS_DASH, 1, RGB(255, 220, 80));
            HGDIOBJ old_p, old_b;
            if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
            if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
            SetRect(&rr, x0, y0, x1, y1);
            fill_alpha_rect(hMem, &rr, RGB(255, 220, 80), 55);
            old_p = SelectObject(hMem, pen);
            old_b = SelectObject(hMem, GetStockObject(NULL_BRUSH));
            Rectangle(hMem, x0, y0, x1, y1);
            SelectObject(hMem, old_p);
            SelectObject(hMem, old_b);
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
        static const int widths[EBAR_COUNT] = { 56, 40, 40, 40, 40, 52, 54, 52, 44, 38, 46, 50, 40, 52, 42 };
        int total_w = 12, x, i;

        _snwprintf(sz_lbl, 23, L"\u592A\u3055:%d", g_app.edit_thickness);
        sz_lbl[23] = L'\0';
        labels[EBAR_CROP]   = L"\u5207\u308A\u629C\u304D";
        labels[EBAR_TILT]   = L"\u50BE\u304D";
        labels[EBAR_LINE]   = L"\u76F4\u7DDA";
        labels[EBAR_ARROW]  = L"\u77E2\u5370";
        labels[EBAR_PEN]    = L"\u30DA\u30F3";
        labels[EBAR_ERASER] = L"\u6D88\u3057\u30B4\u30E0";
        labels[EBAR_RECT]   = L"\u77E9\u5F62\u5857\u308A";
        labels[EBAR_MOSAIC] = L"\u30E2\u30B6\u30A4\u30AF";
        labels[EBAR_BUCKET] = L"\u30D0\u30B1\u30C4";
        labels[EBAR_TEXT]   = L"\u6587\u5B57";
        labels[EBAR_COLOR]  = L"\u8272";
        labels[EBAR_SIZE]   = sz_lbl;
        labels[EBAR_UNDO]   = L"\u623B\u3059";
        labels[EBAR_REDO]   = L"\u3084\u308A\u76F4\u3057";
        labels[EBAR_DONE]   = L"\u5B8C\u4E86";

        for (i = 0; i < EBAR_COUNT; i++) total_w += widths[i] + 3;
        SetRect(&g_app.ebar_bar_rect, (cw - total_w) / 2, MODE_BAR_H + 6, (cw + total_w) / 2, MODE_BAR_H + 34);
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
                (i == EBAR_ARROW  && g_app.edit_tool == EDIT_TOOL_ARROW) ||
                (i == EBAR_PEN    && g_app.edit_tool == EDIT_TOOL_PEN) ||
                (i == EBAR_ERASER && g_app.edit_tool == EDIT_TOOL_ERASER) ||
                (i == EBAR_RECT   && g_app.edit_tool == EDIT_TOOL_FILL_RECT) ||
                (i == EBAR_MOSAIC && g_app.edit_tool == EDIT_TOOL_MOSAIC) ||
                (i == EBAR_BUCKET && g_app.edit_tool == EDIT_TOOL_BUCKET) ||
                (i == EBAR_TEXT   && g_app.edit_tool == EDIT_TOOL_TEXT);
            SetRect(&br, x, MODE_BAR_H + 9, x + widths[i], MODE_BAR_H + 31);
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

    /* 3. Draw floating HUD & optional folder tree sidebar */
    draw_hud(hMem, cw, ch);
    paint_folder_tree(hMem, ch);
    draw_mode_tabs(hMem, cw);
    draw_top_right_controls(hMem, cw);
    draw_help_overlay(hMem, cw, ch);
    draw_arc_prompt_overlay(hMem, cw, ch);

    /* 4. Draw loading indicator if reading archive/large image or awaiting full-res swap */
    if (g_app.loading_msg[0] || g_app.loaded_is_preview) {
        const wchar_t *ltxt = g_app.loading_msg[0] ? g_app.loading_msg
                            : L_(L"\u8AAD\u307F\u8FBC\u307F\u4E2D...", L"Loading...");
        SIZE lsz = {0, 0};
        RECT lr;
        SelectObject(hMem, g_app.hfont_small);
        GetTextExtentPoint32W(hMem, ltxt, (int)wcslen(ltxt), &lsz);
        SetRect(&lr, cw - lsz.cx - 32, ch - 42, cw - 12, ch - 16);
        fill_alpha_rect(hMem, &lr, RGB(18, 22, 32), 215);
        {
            HPEN lpen = CreatePen(PS_SOLID, 1, RGB(88, 145, 225));
            HGDIOBJ op = SelectObject(hMem, lpen);
            HGDIOBJ ob = SelectObject(hMem, GetStockObject(NULL_BRUSH));
            Rectangle(hMem, lr.left, lr.top, lr.right, lr.bottom);
            SelectObject(hMem, op);
            SelectObject(hMem, ob);
            DeleteObject(lpen);
        }
        SetBkMode(hMem, TRANSPARENT);
        SetTextColor(hMem, RGB(215, 232, 255));
        DrawTextW(hMem, ltxt, -1, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* 3.9. Draw Image Basket tray bar if visible */
    paint_basket_bar(hMem, cw, ch);
    paint_busy_progress(hMem, cw, ch);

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
    int sm = cur_sort_mode();
    int sd = cur_sort_desc();
    HMENU hSort = CreatePopupMenu();
    AppendMenuW(hSort, MF_STRING | (sm == SORT_NAME   ? MF_CHECKED : 0), IDM_SORT_NAME, L_(L"\u540D\u524D\u9806 (\u81EA\u7136\u9806)", L"Name (Natural)"));
    AppendMenuW(hSort, MF_STRING | (sm == SORT_DATE   ? MF_CHECKED : 0), IDM_SORT_DATE, L_(L"\u66F4\u65B0\u65E5\u6642\u9806", L"Date Modified"));
    AppendMenuW(hSort, MF_STRING | (sm == SORT_SIZE   ? MF_CHECKED : 0), IDM_SORT_SIZE, L_(L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806", L"File Size"));
    AppendMenuW(hSort, MF_STRING | (sm == SORT_RANDOM ? MF_CHECKED : 0), IDM_SORT_RANDOM, L_(L"\u30E9\u30F3\u30C0\u30E0", L"Random"));
    AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hSort, MF_STRING | (sd ? MF_CHECKED : 0), IDM_SORT_DESC, L_(L"\u964D\u9806 (D)", L"Descending (D)"));
    AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hSort, MF_STRING | (g_app.include_subfolders ? MF_CHECKED : 0), IDM_SUBFOLDERS, L_(L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B (U)", L"Include Subfolders (U)"));
    TrackPopupMenu(hSort, TPM_RIGHTBUTTON, sx, sy, 0, hwnd, NULL);
    DestroyMenu(hSort);
}

static void set_sort(int mode, int toggle_desc_if_same)
{
    if (cur_sort_mode() == mode && toggle_desc_if_same)
        set_cur_sort_desc(!cur_sort_desc());
    else
        set_cur_sort_mode(mode);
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
    } else if (g_app.tour_active) {
        tour_restart_for_sort();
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

static void move_window_to_monitor_rect(HWND hwnd, const RECT *rc_mon, const RECT *rc_work)
{
    if (!hwnd || !IsWindow(hwnd) || !rc_mon || !rc_work)
        return;
    g_app.mon_rect = *rc_mon;
    g_app.mon_work_rect = *rc_work;
    if (!g_app.windowed_mode) {
        int mw = rc_mon->right - rc_mon->left;
        int mh = rc_mon->bottom - rc_mon->top;
        SetWindowPos(hwnd, g_app.always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                     rc_mon->left, rc_mon->top, mw, mh, SWP_NOACTIVATE);
        if (g_app.hwnd_dim && IsWindow(g_app.hwnd_dim)) {
            SetWindowPos(g_app.hwnd_dim, hwnd,
                         rc_mon->left, rc_mon->top, mw, mh, SWP_NOACTIVATE);
        }
        d2d_renderer_discard_target();
        apply_backdrop_window_state(hwnd);
    } else {
        RECT wr;
        int cur_w, cur_h, work_w, work_h, nx, ny;
        GetWindowRect(hwnd, &wr);
        cur_w = wr.right - wr.left;
        cur_h = wr.bottom - wr.top;
        work_w = rc_work->right - rc_work->left;
        work_h = rc_work->bottom - rc_work->top;
        if (cur_w > work_w) cur_w = work_w;
        if (cur_h > work_h) cur_h = work_h;
        nx = rc_work->left + (work_w - cur_w) / 2;
        ny = rc_work->top + (work_h - cur_h) / 2;
        SetWindowPos(hwnd, g_app.always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                     nx, ny, cur_w, cur_h, SWP_NOACTIVATE);
        d2d_renderer_discard_target();
        if (g_app.fit_window_to_image && g_app.has_image && !g_app.filer_active)
            fit_window_to_current_image(hwnd);
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void move_window_to_next_monitor(HWND hwnd)
{
    MonitorEntry mons[16];
    int mcnt = settings_enum_monitors(mons, 16);
    HMONITOR hCur;
    int cur_idx = 0, next_idx, i;
    wchar_t msg[96];

    if (mcnt <= 1) {
        show_toast(L_(L"\u30DE\u30EB\u30C1\u30E2\u30CB\u30BF\u30FC\u74B0\u5883\u3067\u306F\u3042\u308A\u307E\u305B\u3093", L"Single monitor detected"));
        return;
    }
    hCur = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    for (i = 0; i < mcnt; i++) {
        if (mons[i].hmon == hCur) {
            cur_idx = i;
            break;
        }
    }
    next_idx = (cur_idx + 1) % mcnt;
    move_window_to_monitor_rect(hwnd, &mons[next_idx].rc_mon, &mons[next_idx].rc_work);
    _snwprintf(msg, 95, L_(L"\u30E2\u30CB\u30BF\u30FC %d/%d (%dx%d)", L"Monitor %d/%d (%dx%d)"),
               next_idx + 1, mcnt,
               mons[next_idx].rc_mon.right - mons[next_idx].rc_mon.left,
               mons[next_idx].rc_mon.bottom - mons[next_idx].rc_mon.top);
    msg[95] = L'\0';
    show_toast(msg);
}

static void open_settings_dialog(HWND hwnd)
{
    PicaSettings ps;
    int old_win = g_app.windowed_mode;
    int old_mon = g_app.start_monitor;
    int old_icc = g_app.color_mgmt;
    int old_spread = g_app.spread_mode;
    int old_rtl = g_app.manga_rtl;
    int old_dec = g_app.decoder_order;
    wchar_t old_susie[MAX_PATH], old_extra[MAX_PATH];
    wchar_t old_pri[512], old_exc[512], old_ext[2048];

    memset(&ps, 0, sizeof(ps));
    ps.lang_mode         = g_app.lang_mode;
    ps.start_monitor     = g_app.start_monitor;
    ps.windowed_mode     = g_app.cli_fitwin ? g_app.saved_windowed_mode : g_app.windowed_mode;
    ps.fit_window_to_image = g_app.cli_fitwin ? g_app.saved_fit_window : g_app.fit_window_to_image;
    ps.backdrop_mode     = g_app.backdrop_mode;
    ps.backdrop_alpha    = g_app.backdrop_alpha;
    ps.filmstrip_enabled = g_app.filmstrip_enabled;
    ps.filmstrip_size    = g_app.filmstrip_size;
    ps.seekbar_in_view   = g_app.seekbar_in_view;
    ps.mode_bar_always   = g_app.mode_bar_always;
    ps.top_bar_always    = g_app.top_bar_always;
    ps.hud_pinned        = g_app.hud_pinned;
    ps.info_overlay      = g_app.info_overlay;
    ps.color_mgmt        = g_app.color_mgmt;
    ps.use_d2d           = g_app.use_d2d;
    ps.use_builtin_pdf   = g_app.use_builtin_pdf;
    ps.single_instance   = g_app.single_instance;
    ps.disk_thumb_cache  = g_app.disk_thumb_cache;
    ps.ram_cache_mb      = g_app.ram_cache_mb;
    ps.disk_cache_mb     = g_app.disk_cache_mb;
    ps.spread_mode         = (g_app.spread_auto_saved >= 0) ? g_app.spread_auto_saved : g_app.spread_mode;
    ps.auto_spread_archive = g_app.auto_spread_archive;
    ps.cover_single_page   = g_app.cover_single_page;
    ps.manga_rtl         = g_app.manga_rtl;
    ps.page_flip_fx          = g_app.page_flip_fx;
    ps.page_flip_spread_only = g_app.page_flip_spread_only;
    ps.page_flip_dur_ms      = g_app.page_flip_dur_ms;
    ps.page_flip_style       = g_app.page_flip_style;
    ps.thunder_enabled   = g_app.thunder_enabled;
    ps.num_colors        = g_app.num_colors;
    ps.speed_level       = g_app.speed_level;
    ps.pseudo4_enabled   = g_app.pseudo4_enabled;
    ps.decoder_order     = g_app.decoder_order;
    wcsncpy(ps.susie_priority,  g_app.susie_priority,  511);
    wcsncpy(ps.susie_exclude,   g_app.susie_exclude,   511);
    wcsncpy(ps.susie_ext_rules, g_app.susie_ext_rules, 2047);
    wcsncpy(ps.susie_preview_only, g_app.susie_preview_only, 511);
    wcsncpy(old_pri,            g_app.susie_priority,  511);  old_pri[511]  = L'\0';
    wcsncpy(old_exc,            g_app.susie_exclude,   511);  old_exc[511]  = L'\0';
    wcsncpy(old_ext,            g_app.susie_ext_rules, 2047); old_ext[2047] = L'\0';
    wcsncpy(ps.select_folder, g_app.select_folder, MAX_PATH - 1);
    wcsncpy(ps.susie_dir,     g_app.susie_dir,     MAX_PATH - 1);
    wcsncpy(ps.extra_dir,     g_app.extra_dir,     MAX_PATH - 1);
    wcsncpy(ps.curve_file,    g_app.curve_file,    MAX_PATH - 1);
    wcsncpy(old_susie,        g_app.susie_dir,     MAX_PATH - 1);
    old_susie[MAX_PATH - 1] = L'\0';
    wcsncpy(old_extra,        g_app.extra_dir,     MAX_PATH - 1);
    old_extra[MAX_PATH - 1] = L'\0';
    wcsncpy(ps.ext_app[0], g_app.ext_app[0], MAX_PATH - 1);
    wcsncpy(ps.ext_app[1], g_app.ext_app[1], MAX_PATH - 1);
    wcsncpy(ps.ext_app[2], g_app.ext_app[2], MAX_PATH - 1);
    wcsncpy(ps.ext_app_name[0], g_app.ext_app_name[0], 63);
    wcsncpy(ps.ext_app_name[1], g_app.ext_app_name[1], 63);
    wcsncpy(ps.ext_app_name[2], g_app.ext_app_name[2], 63);
    wcsncpy(ps.on_exit_cmd, g_app.on_exit_cmd, MAX_PATH * 4 - 1);
    ps.on_exit_condition = g_app.on_exit_condition;

    {
        int dlg_ok;
        modal_begin(hwnd);
        dlg_ok = settings_dlg_show(hwnd, &ps);
        modal_end(hwnd);
        if (!dlg_ok) {
            img_loader_set_susie_dir(g_app.susie_dir);
            img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
            img_loader_set_susie_preview_only(g_app.susie_preview_only);
            return;
        }
    }

    g_app.lang_mode         = ps.lang_mode;
    lang_set_mode(g_app.lang_mode);
    g_app.start_monitor     = ps.start_monitor;
    if (g_app.start_monitor != old_mon && g_app.start_monitor != 0) {
        RECT rmon, rwork;
        g_app.cli_monitor_set = 0;
        resolve_target_monitor(g_app.start_monitor, &rmon, &rwork);
        move_window_to_monitor_rect(hwnd, &rmon, &rwork);
    }
    if (!g_app.cli_fitwin ||
        ps.windowed_mode != g_app.saved_windowed_mode ||
        ps.fit_window_to_image != g_app.saved_fit_window) {
        g_app.windowed_mode     = ps.windowed_mode;
        g_app.fit_window_to_image = ps.fit_window_to_image;
        g_app.cli_fitwin        = 0;
        g_app.saved_windowed_mode = g_app.windowed_mode;
        g_app.saved_fit_window    = g_app.fit_window_to_image;
        if (g_app.fit_window_to_image) g_app.windowed_mode = 1;
    }
    g_app.backdrop_mode     = ps.backdrop_mode;
    g_app.backdrop_alpha    = ps.backdrop_alpha;
    g_app.filmstrip_enabled = ps.filmstrip_enabled;
    g_app.filmstrip_size    = ps.filmstrip_size;
    g_app.seekbar_in_view   = ps.seekbar_in_view;
    g_app.mode_bar_always   = ps.mode_bar_always;
    g_app.top_bar_always    = ps.top_bar_always;
    g_app.hud_pinned        = ps.hud_pinned;
    if (g_app.hud_pinned) g_app.hud_visible = 1;
    g_app.info_overlay      = ps.info_overlay;
    g_app.color_mgmt        = ps.color_mgmt;
    g_app.use_builtin_pdf = ps.use_builtin_pdf ? 1 : 0;
    img_loader_set_use_builtin_pdf(g_app.use_builtin_pdf);
    if (g_app.use_d2d != ps.use_d2d) {
        g_app.use_d2d = ps.use_d2d;
        d2d_renderer_discard_target();
        apply_backdrop_window_state(hwnd);
    }
    g_app.single_instance   = ps.single_instance;
    g_app.disk_thumb_cache  = ps.disk_thumb_cache;
    g_app.ram_cache_mb      = ps.ram_cache_mb;
    g_app.disk_cache_mb     = ps.disk_cache_mb;
    img_cache_set_disk_cache(g_app.disk_thumb_cache);
    img_cache_set_limits(g_app.ram_cache_mb, g_app.disk_cache_mb);
    g_app.auto_spread_archive = ps.auto_spread_archive;
    g_app.cover_single_page   = ps.cover_single_page;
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
    g_app.page_flip_style       = ps.page_flip_style;
    g_app.thunder_enabled   = ps.thunder_enabled;
    g_app.num_colors        = ps.num_colors;
    g_app.speed_level       = ps.speed_level;
    g_app.pseudo4_enabled   = ps.pseudo4_enabled;
    g_app.decoder_order     = ps.decoder_order;
    wcsncpy(g_app.susie_priority,  ps.susie_priority,  511);  g_app.susie_priority[511]  = L'\0';
    wcsncpy(g_app.susie_exclude,   ps.susie_exclude,   511);  g_app.susie_exclude[511]   = L'\0';
    wcsncpy(g_app.susie_ext_rules, ps.susie_ext_rules, 2047); g_app.susie_ext_rules[2047] = L'\0';
    wcsncpy(g_app.susie_preview_only, ps.susie_preview_only, 511); g_app.susie_preview_only[511] = L'\0';
    img_loader_set_susie_preview_only(g_app.susie_preview_only);
    wcsncpy(g_app.select_folder, ps.select_folder, MAX_PATH - 1);
    g_app.select_folder[MAX_PATH - 1] = L'\0';
    wcsncpy(g_app.susie_dir, ps.susie_dir, MAX_PATH - 1);
    g_app.susie_dir[MAX_PATH - 1] = L'\0';
    wcsncpy(g_app.extra_dir, ps.extra_dir, MAX_PATH - 1);
    g_app.extra_dir[MAX_PATH - 1] = L'\0';
    if (_wcsicmp(g_app.curve_file, ps.curve_file) != 0 || _wcsicmp(old_extra, g_app.extra_dir) != 0) {
        wcsncpy(g_app.curve_file, ps.curve_file, MAX_PATH - 1);
        g_app.curve_file[MAX_PATH - 1] = L'\0';
        init_curve_lut();
    }
    wcsncpy(g_app.ext_app[0], ps.ext_app[0], MAX_PATH - 1);
    wcsncpy(g_app.ext_app[1], ps.ext_app[1], MAX_PATH - 1);
    wcsncpy(g_app.ext_app[2], ps.ext_app[2], MAX_PATH - 1);
    wcsncpy(g_app.ext_app_name[0], ps.ext_app_name[0], 63); g_app.ext_app_name[0][63] = L'\0';
    wcsncpy(g_app.ext_app_name[1], ps.ext_app_name[1], 63); g_app.ext_app_name[1][63] = L'\0';
    wcsncpy(g_app.ext_app_name[2], ps.ext_app_name[2], 63); g_app.ext_app_name[2][63] = L'\0';
    wcsncpy(g_app.on_exit_cmd, ps.on_exit_cmd, MAX_PATH * 4 - 1);
    g_app.on_exit_cmd[MAX_PATH * 4 - 1] = L'\0';
    g_app.on_exit_condition = ps.on_exit_condition;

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
        if (_wcsicmp(old_extra, g_app.extra_dir) != 0) {
            img_loader_set_extra_dir(g_app.extra_dir);
            zip_reader_set_extra_dir(g_app.extra_dir);
            migemo_search_set_extra_dir(g_app.extra_dir);
        }
        if (dec_changed) {
            img_loader_set_decoder_config(g_app.decoder_order, g_app.susie_priority, g_app.susie_exclude, g_app.susie_ext_rules);
            img_loader_set_susie_preview_only(g_app.susie_preview_only);
            img_cache_clear();
        }
        if (old_icc != g_app.color_mgmt) {
            color_mgmt_set_enabled(g_app.color_mgmt);
            img_cache_clear();
        }
        if (old_win != g_app.windowed_mode)
            apply_window_mode(hwnd);
        else {
            apply_backdrop_window_state(hwnd);
            if (g_app.fit_window_to_image)
                fit_window_to_current_image(hwnd);
        }

        if (g_app.has_image &&
            (dec_changed || old_icc != g_app.color_mgmt || old_spread != g_app.spread_mode ||
             (g_app.spread_mode && old_rtl != g_app.manga_rtl))) {
            load_image_file(g_app.cur_path, 0);
        } else {
            rebuild_fx_buffer();
        }
    }
    show_toast(L_(L"\u8A2D\u5B9A\u3092\u4FDD\u5B58\u3057\u307E\u3057\u305F", L"Settings saved"));
    InvalidateRect(hwnd, NULL, FALSE);
}

static void show_windows_shell_menu(HWND hwnd, int sx, int sy, int cx, int cy)
{
    const wchar_t **paths = NULL;
    int cnt = 0, cap = 0;
    int invoked = 0;

    if (cx >= 0 && g_app.tree_visible && cx < g_app.tree_width) {
        int row = tree_hit_row(cx, cy);
        const FolderTreeRow *fr = (row >= 0) ? folder_tree_get_row(&g_app.ftree, row) : NULL;
        if (fr && fr->path && fr->path[0]) {
            paths = (const wchar_t **)malloc(sizeof(const wchar_t *));
            if (paths) { paths[0] = fr->path; cnt = 1; }
        }
    } else if (g_app.filer_active) {
        FilerState *fs = &g_app.filer;
        int i;
        if (fs->count > 0 && fs->entries) {
            cap = fs->count + 1;
            paths = (const wchar_t **)malloc((size_t)cap * sizeof(const wchar_t *));
            if (paths) {
                for (i = 0; i < fs->count; i++) {
                    if (fs->entries[i].marked && !fs->entries[i].is_parent && fs->entries[i].path[0])
                        paths[cnt++] = fs->entries[i].path;
                }
                if (cnt == 0 && fs->cursor >= 0 && fs->cursor < fs->count) {
                    if (!fs->entries[fs->cursor].is_parent && fs->entries[fs->cursor].path[0])
                        paths[cnt++] = fs->entries[fs->cursor].path;
                    else if (fs->cur_dir[0])
                        paths[cnt++] = fs->cur_dir;
                }
            }
        } else if (fs->cur_dir[0]) {
            paths = (const wchar_t **)malloc(sizeof(const wchar_t *));
            if (paths) { paths[0] = fs->cur_dir; cnt = 1; }
        }
    } else if (g_app.gal_active) {
        int i;
        int scnt = gal_selected_count();
        if (scnt > 0 && g_app.gal_sel) {
            cap = g_app.dir_count + 1;
            paths = (const wchar_t **)malloc((size_t)cap * sizeof(const wchar_t *));
            if (paths) {
                for (i = 0; i < g_app.dir_count && i < g_app.gal_sel_cnt; i++) {
                    if (g_app.gal_sel[i] && g_app.dir_entries[i].path &&
                        wcsncmp(g_app.dir_entries[i].path, L"zip://", 6) != 0)
                        paths[cnt++] = g_app.dir_entries[i].path;
                }
            }
        }
        if (cnt == 0 && g_app.gal_tiles && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.gal_tile_cnt) {
            int di = g_app.gal_tiles[g_app.gal_focus].dir_idx;
            if (di >= 0 && di < g_app.dir_count && g_app.dir_entries[di].path) {
                const wchar_t *p = g_app.dir_entries[di].path;
                if (wcsncmp(p, L"zip://", 6) == 0) p = get_real_current_path();
                if (p && p[0]) {
                    if (!paths) paths = (const wchar_t **)malloc(sizeof(const wchar_t *));
                    if (paths) { paths[0] = p; cnt = 1; }
                }
            }
        }
    } else if (g_app.tour_active) {
        int li = -1, ri = -1, idx = -1;
        tour_current_pair_indices(&li, &ri);
        if (g_app.tour_solo_side == 1 && ri >= 0 && ri < g_app.dir_count) idx = ri;
        else if (g_app.tour_solo_side == 0 && li >= 0 && li < g_app.dir_count) idx = li;
        else if (g_app.tour_hover_side == 1 && ri >= 0 && ri < g_app.dir_count) idx = ri;
        else if (li >= 0 && li < g_app.dir_count) idx = li;
        else if (ri >= 0 && ri < g_app.dir_count) idx = ri;
        if (idx >= 0 && g_app.dir_entries[idx].path) {
            const wchar_t *p = g_app.dir_entries[idx].path;
            if (wcsncmp(p, L"zip://", 6) == 0) p = get_real_current_path();
            if (p && p[0]) {
                paths = (const wchar_t **)malloc(sizeof(const wchar_t *));
                if (paths) { paths[0] = p; cnt = 1; }
            }
        }
    }

    if (cnt == 0) {
        const wchar_t *p = get_real_current_path();
        if (p && p[0]) {
            if (!paths) paths = (const wchar_t **)malloc(sizeof(const wchar_t *));
            if (paths) { paths[0] = p; cnt = 1; }
        }
    }

    if (cnt == 0 || !paths) {
        free(paths);
        show_toast(L_(L"\u5BFE\u8C61\u30D5\u30A1\u30A4\u30EB\u304C\u3042\u308A\u307E\u305B\u3093", L"No target file"));
        return;
    }

    if (g_app.flip_active) {
        g_app.flip_active = 0;
        img_loader_free(&g_app.flip_prev);
        InvalidateRect(hwnd, NULL, FALSE);
    }
    if (GetCapture() == hwnd)
        ReleaseCapture();
    g_app.dragging = 0;
    g_app.drag_mode = 0;
    g_app.drag_moved = 0;
    g_app.rbtn_wheel_used = 0;
    g_app.popup_menu_open = 1;
    invoked = shell_menu_show(hwnd, paths, cnt, sx, sy);
    g_app.popup_menu_open = 0;
    free(paths);

    if (invoked) {
        if (g_app.filer_active) {
            filer_refresh(&g_app.filer);
            InvalidateRect(hwnd, NULL, FALSE);
        } else {
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }
}

static void show_context_menu(HWND hwnd, int sx, int sy)
{
    int mode = get_current_app_mode();
    HMENU hm = CreatePopupMenu();
    HMENU hMode = CreatePopupMenu();
    g_app.ctx_sx = sx;
    g_app.ctx_sy = sy;

    /* Common Mode Switcher submenu */
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_VIEW ? MF_CHECKED : 0),
        IDM_VIEW_MODE,    L_(L"\u8868\u793A (Ctrl+1)", L"View (Ctrl+1)"));
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_GALLERY ? MF_CHECKED : 0),
        IDM_GALLERY,      L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB (Ctrl+2)", L"Thumbnails (Ctrl+2)"));
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_BOOK ? MF_CHECKED : 0),
        IDM_BOOK_MODE,    L_(L"\u8AAD\u66F8 (Ctrl+3)", L"Book (Ctrl+3)"));
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_EDIT ? MF_CHECKED : 0),
        IDM_EDIT_MODE,    L_(L"\u7DE8\u96C6 (Ctrl+4)", L"Edit (Ctrl+4)"));
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_SELECT ? MF_CHECKED : 0),
        IDM_SELECT_MODE,  L_(L"\u9078\u5225 [\u52DD\u3061\u629C\u304D] (Ctrl+5)", L"Select [Tournament] (Ctrl+5)"));
    AppendMenuW(hMode, MF_STRING | (mode == APP_MODE_FILER ? MF_CHECKED : 0),
        IDM_FILER_MODE,   L_(L"\u30D5\u30A1\u30A4\u30E9 (Ctrl+6)", L"File Manager (Ctrl+6)"));
    AppendMenuW(hm, MF_POPUP, (UINT_PTR)hMode, L_(L"\u30E2\u30FC\u30C9\u5207\u66FF", L"Switch Mode"));
    AppendMenuW(hm, MF_SEPARATOR, 0, NULL);

    if (mode == APP_MODE_FILER) {
        HMENU hOps = CreatePopupMenu();
        HMENU hWin = CreatePopupMenu();
        AppendMenuW(hOps, MF_STRING, IDM_FILER_COPY,   L_(L"\u30B3\u30D4\u30FC (C)...", L"Copy (C)..."));
        AppendMenuW(hOps, MF_STRING, IDM_FILER_MOVE,   L_(L"\u79FB\u52D5 (M)...", L"Move (M)..."));
        AppendMenuW(hOps, MF_STRING, IDM_FILER_DEL,    L_(L"\u524A\u9664 / \u3054\u307F\u7BB1 (D)...", L"Delete / Recycle (D)..."));
        AppendMenuW(hOps, MF_STRING, IDM_FILER_REN,    L_(L"\u540D\u524D\u5909\u66F4 (R)...", L"Rename (R)..."));
        AppendMenuW(hOps, MF_STRING, IDM_FILER_MKDIR,  L_(L"\u65B0\u898F\u30D5\u30A9\u30EB\u30C0\u4F5C\u6210 (K)...", L"New Folder (K)..."));
        AppendMenuW(hOps, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hOps, MF_STRING, IDM_FILER_ATTRIB, L_(L"\u5C5E\u6027\u5909\u66F4 (A)...", L"Attributes (A)..."));

        AppendMenuW(hWin, MF_STRING, IDM_FILER_SWAP,    L_(L"\u76F8\u624B\u7A93\u3078\u79FB\u52D5 (Tab)", L"Focus Partner Window (Tab)"));
        AppendMenuW(hWin, MF_STRING, IDM_FILER_PAIR,    L_(L"\u76F8\u624B\u7A93\u3092\u96A3\u306B\u8D77\u52D5 (Shift+N)", L"Open Partner Window (Shift+N)"));
        AppendMenuW(hWin, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hWin, MF_STRING | (g_app.tree_visible ? MF_CHECKED : 0),
            IDM_FOLDER_TREE, L_(L"\u30D5\u30A9\u30EB\u30C0\u30C4\u30EA\u30FC (N)", L"Folder Tree (N)"));
        AppendMenuW(hWin, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),
            IDM_WINDOWED, L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)", L"Windowed Mode (F)"));

        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hOps, L_(L"\u30D5\u30A1\u30A4\u30EB\u64CD\u4F5C", L"File Operations"));
        AppendMenuW(hm, MF_STRING, IDM_FILER_LOGDISK, L_(L"\u30C9\u30E9\u30A4\u30D6\u5207\u66FF (L)", L"Change Drive (L)"));
        AppendMenuW(hm, MF_STRING, IDM_FILER_FILTER,  L_(L"\u30D5\u30A3\u30EB\u30BF (F)...", L"Filter (F)..."));
        AppendMenuW(hm, MF_STRING, IDM_FILER_SORT,    L_(L"\u4E26\u3073\u66FF\u3048\u5207\u66FF (S)", L"Sort Order (S)"));
        AppendMenuW(hm, MF_STRING, IDM_FILER_REFRESH, L_(L"\u6700\u65B0\u306E\u72B6\u614B\u306B\u66F4\u65B0 (F5)", L"Refresh (F5)"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hWin, L_(L"2\u7A93\u30FB\u8868\u793A", L"Windows & View"));
    } else if (mode == APP_MODE_EDIT) {
        HMENU hXform = CreatePopupMenu();
        HMENU hTone  = CreatePopupMenu();
        AppendMenuW(hXform, MF_STRING, IDM_EDIT_RESIZE, L_(L"\u30EA\u30B5\u30A4\u30BA... (Ctrl+R)", L"Resize... (Ctrl+R)"));
        AppendMenuW(hXform, MF_STRING, IDM_EDIT_FLIP_H, L_(L"\u5DE6\u53F3\u53CD\u8EE2", L"Flip Horizontal"));
        AppendMenuW(hXform, MF_STRING, IDM_EDIT_FLIP_V, L_(L"\u4E0A\u4E0B\u53CD\u8EE2", L"Flip Vertical"));

        AppendMenuW(hTone, MF_STRING, IDM_EDIT_AUTO,   L_(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u88DC\u6B63 (Shift+U)", L"Auto Levels (Shift+U)"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_BRI_UP, L_(L"\u660E\u308B\u3055 +10", L"Brightness +10"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_BRI_DN, L_(L"\u660E\u308B\u3055 -10", L"Brightness -10"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_CON_UP, L_(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 +10", L"Contrast +10"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_CON_DN, L_(L"\u30B3\u30F3\u30C8\u30E9\u30B9\u30C8 -10", L"Contrast -10"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_SHARP,  L_(L"\u30B7\u30E3\u30FC\u30D7", L"Sharpen"));
        AppendMenuW(hTone, MF_STRING, IDM_EDIT_GRAY,   L_(L"\u30B0\u30EC\u30FC\u30B9\u30B1\u30FC\u30EB", L"Grayscale"));

        AppendMenuW(hm, MF_STRING | (g_app.edit_tool == EDIT_TOOL_CROP ? MF_CHECKED : 0),
            IDM_EDIT_CROP,   L_(L"\u5207\u308A\u629C\u304D (Ctrl+Y)", L"Crop (Ctrl+Y)"));
        AppendMenuW(hm, MF_STRING | (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN ? MF_CHECKED : 0),
            IDM_EDIT_TILT,   L_(L"\u50BE\u304D\u88DC\u6B63 (Ctrl+T)", L"Straighten (Ctrl+T)"));
        AppendMenuW(hm, MF_STRING | (g_app.edit_tool >= EDIT_TOOL_LINE ? MF_CHECKED : 0),
            IDM_EDIT_DRAW,   L_(L"\u63CF\u753B\u30C4\u30FC\u30EB (Ctrl+D)", L"Draw Tools (Ctrl+D)"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hXform, L_(L"\u5909\u5F62\u30FB\u30EA\u30B5\u30A4\u30BA", L"Transform & Resize"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hTone,  L_(L"\u8272\u8ABF\u30FB\u30EC\u30D9\u30EB\u88DC\u6B63", L"Tone & Levels"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_STRING | (g_app.undo_cnt > 0 ? 0 : MF_GRAYED),
            IDM_EDIT_UNDO,   L_(L"\u5143\u306B\u623B\u3059 (Ctrl+Z)", L"Undo (Ctrl+Z)"));
        AppendMenuW(hm, MF_STRING, IDM_EDIT_COPY,   L_(L"\u753B\u50CF\u3092\u30B3\u30D4\u30FC (Ctrl+Shift+C)", L"Copy Image (Ctrl+Shift+C)"));
        AppendMenuW(hm, MF_STRING, IDM_EDIT_SAVE,   L_(L"\u540D\u524D\u3092\u4ED8\u3051\u3066\u4FDD\u5B58... (Ctrl+S)", L"Save As... (Ctrl+S)"));
    } else if (mode == APP_MODE_SELECT) {
        AppendMenuW(hm, MF_STRING, IDM_VIEW_MODE,
            L_(L"\u9078\u5225\u3092\u7D42\u4E86\u3057\u3066\u8868\u793A\u3078\u623B\u308B (Esc)", L"Exit Select Mode (Esc)"));
        AppendMenuW(hm, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),
            IDM_WINDOWED, L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)", L"Windowed Mode (F)"));
    } else if (mode == APP_MODE_GALLERY) {
        HMENU hSort   = CreatePopupMenu();
        HMENU hSearch = CreatePopupMenu();
        HMENU hBatch  = CreatePopupMenu();
        HMENU hBasket = CreatePopupMenu();

        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_NAME ? MF_CHECKED : 0), IDM_SORT_NAME, L_(L"\u540D\u524D\u9806 (\u81EA\u7136\u9806)", L"Name (Natural)"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_DATE ? MF_CHECKED : 0), IDM_SORT_DATE, L_(L"\u66F4\u65B0\u65E5\u6642\u9806", L"Date Modified"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_SIZE ? MF_CHECKED : 0), IDM_SORT_SIZE, L_(L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806", L"File Size"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_RANDOM ? MF_CHECKED : 0), IDM_SORT_RANDOM, L_(L"\u30E9\u30F3\u30C0\u30E0", L"Random"));
        AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSort, MF_STRING | (cur_sort_desc() ? MF_CHECKED : 0), IDM_SORT_DESC, L_(L"\u964D\u9806 (D)", L"Descending (D)"));
        AppendMenuW(hSort, MF_STRING | (g_app.include_subfolders ? MF_CHECKED : 0), IDM_SUBFOLDERS, L_(L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B (U)", L"Include Subfolders (U)"));

        AppendMenuW(hSearch, MF_STRING, IDM_FIND_SIMILAR,    L_(L"\u985E\u4F3C\u753B\u50CF\u3092\u691C\u7D22...", L"Find Similar Images..."));
        AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_EXIF,     L_(L"Exif / WinComment \u6587\u5B57\u691C\u7D22 (Ctrl+Shift+F)...", L"Search Exif / WinComment (Ctrl+Shift+F)..."));
        AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_COLOR,    L_(L"\u8272\u3067\u753B\u50CF\u3092\u691C\u7D22...", L"Search Images by Color..."));
        AppendMenuW(hSearch, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSearch, MF_STRING, IDM_FOLDER_DFS_NEXT, L_(L"\u6B21\u306E\u30D5\u30A9\u30EB\u30C0\u3078 (Ctrl+\u2193)", L"Next Folder (Ctrl+Down)"));
        AppendMenuW(hSearch, MF_STRING, IDM_FOLDER_DFS_PREV, L_(L"\u524D\u306E\u30D5\u30A9\u30EB\u30C0\u3078 (Ctrl+\u2191)", L"Prev Folder (Ctrl+Up)"));

        AppendMenuW(hBatch, MF_STRING, IDM_BATCH_THUMBS,     L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u3092\u4E00\u62EC\u4F5C\u6210...", L"Batch-Build Folder Thumbnails..."));
        AppendMenuW(hBatch, MF_STRING, IDM_BATCH_AUTOLEVEL,  L_(L"\u81EA\u52D5\u30EC\u30D9\u30EB\u4E00\u62EC\u9069\u7528 (Ctrl+Shift+U)...", L"Batch Auto Levels (Ctrl+Shift+U)..."));

        AppendMenuW(hBasket, MF_STRING | (g_app.basket_visible ? MF_CHECKED : 0),
            IDM_BASKET_TOGGLE, L_(L"\u753B\u50CF\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u8868\u793A (Shift+B)", L"Show Image Basket (Shift+B)"));
        AppendMenuW(hBasket, MF_STRING, IDM_BASKET_ADD,    L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u8FFD\u52A0 / \u89E3\u9664 (Insert)", L"Toggle in Image Basket (Insert)"));
        AppendMenuW(hBasket, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hBasket, MF_STRING | (g_app.basket_count > 0 ? 0 : MF_GRAYED),
            IDM_BASKET_OPEN,  L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u4E00\u89A7\u3067\u958B\u304F", L"Open Basket as List"));
        AppendMenuW(hBasket, MF_STRING | (g_app.basket_count > 0 ? 0 : MF_GRAYED),
            IDM_BASKET_SAVE,  L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u30EA\u30B9\u30C8\u4FDD\u5B58...", L"Save Basket as List..."));
        AppendMenuW(hBasket, MF_STRING, IDM_SAVE_SEL_LIST, L_(L"\u9078\u629E\u753B\u50CF\u3092\u30EA\u30B9\u30C8\u4FDD\u5B58...", L"Save Selected as List..."));
        AppendMenuW(hBasket, MF_STRING, IDM_SAVE_LIST,     L_(L"\u73FE\u5728\u306E\u4E00\u89A7\u3092\u30EA\u30B9\u30C8\u4FDD\u5B58...", L"Save Current List..."));

        AppendMenuW(hm, MF_STRING, IDM_GAL_OPEN_FITWIN, L_(L"\u5225\u30A6\u30A3\u30F3\u30C9\u30A6\u3067\u958B\u304F (\u4E2D\u30AF\u30EA\u30C3\u30AF / Shift+Enter)", L"Open in Fit Window (Mid-Click / Shift+Enter)"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSort,   L_(L"\u4E26\u3073\u66FF\u3048 (S)", L"Sort (S)"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSearch, L_(L"\u691C\u7D22\u30FB\u30D5\u30A9\u30EB\u30C0", L"Search & Folders"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hBatch,  L_(L"\u4E00\u62EC\u51E6\u7406", L"Batch Tools"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hBasket, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u30FB\u30EA\u30B9\u30C8", L"Basket & Lists"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_STRING | (g_app.tree_visible ? MF_CHECKED : 0),
            IDM_FOLDER_TREE, L_(L"\u30D5\u30A9\u30EB\u30C0\u30C4\u30EA\u30FC\u3092\u8868\u793A (N)", L"Show Folder Tree (N)"));
        AppendMenuW(hm, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),
            IDM_WINDOWED, L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)", L"Windowed Mode (F)"));
        AppendMenuW(hm, MF_STRING, IDM_OPEN, L_(L"\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F (O)...", L"Open File (O)..."));
    } else if (mode == APP_MODE_BOOK) {
        HMENU hSort = CreatePopupMenu();
        HMENU hOpt  = CreatePopupMenu();
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_NAME ? MF_CHECKED : 0), IDM_SORT_NAME, L_(L"\u540D\u524D\u9806 (\u81EA\u7136\u9806)", L"Name (Natural)"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_DATE ? MF_CHECKED : 0), IDM_SORT_DATE, L_(L"\u66F4\u65B0\u65E5\u6642\u9806", L"Date Modified"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_SIZE ? MF_CHECKED : 0), IDM_SORT_SIZE, L_(L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806", L"File Size"));
        AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSort, MF_STRING | (cur_sort_desc() ? MF_CHECKED : 0), IDM_SORT_DESC, L_(L"\u964D\u9806 (D)", L"Descending (D)"));

        AppendMenuW(hOpt, MF_STRING | (g_app.cover_single_page ? MF_CHECKED : 0),
            IDM_COVER_SINGLE, L_(L"\u8868\u7D19(1\u679A\u76EE)\u3092\u5358\u72EC\u8868\u793A", L"Single-Page Cover"));
        AppendMenuW(hOpt, MF_STRING | (g_app.auto_trim_margins ? MF_CHECKED : 0),
            IDM_AUTO_TRIM, L_(L"\u4F59\u767D\u3092\u81EA\u52D5\u30AB\u30C3\u30C8 (Shift+W)", L"Auto-Trim White Margins (Shift+W)"));
        AppendMenuW(hOpt, MF_STRING | (g_app.page_flip_fx ? MF_CHECKED : 0),
            IDM_PAGE_FLIP, L_(L"\u30DA\u30FC\u30B8\u3081\u304F\u308A\u6F14\u51FA (A)", L"Page Flip FX (A)"));
        AppendMenuW(hOpt, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hOpt, MF_STRING | (g_app.pseudo4_enabled ? MF_CHECKED : 0), IDM_PSEUDO4,
            L_(L"\u7591\u4F3C4\u8272\u5857\u308A (G)", L"Pseudo 4-Color (G)"));
        AppendMenuW(hOpt, MF_STRING | (g_app.focus_peaking ? MF_CHECKED : 0), IDM_FOCUS_PEAK,
            L_(L"\u30D4\u30F3\u30C8\u7740\u8272 (H)", L"Focus Peaking (H)"));
        AppendMenuW(hOpt, MF_STRING | (g_app.filmstrip_enabled ? MF_CHECKED : 0),
            IDM_FILMSTRIP, L_(L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7 (B)", L"Filmstrip (B)"));
        AppendMenuW(hOpt, MF_STRING | (g_app.info_overlay ? MF_CHECKED : 0),
            IDM_INFO_OVL,  L_(L"\u753B\u50CF\u60C5\u5831 (I)", L"Image Info (I)"));
        AppendMenuW(hOpt, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),
            IDM_WINDOWED,  L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)", L"Windowed Mode (F)"));

        AppendMenuW(hm, MF_STRING | (g_app.spread_mode ? MF_CHECKED : 0),
            IDM_SPREAD,    L_(L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8\u8868\u793A (W)", L"2-Page Spread (W)"));
        AppendMenuW(hm, MF_STRING | (g_app.manga_rtl ? MF_CHECKED : 0),
            IDM_MANGA_RTL, L_(L"\u53F3\u7DB4\u3058 (M)", L"Right-to-Left (M)"));
        AppendMenuW(hm, MF_STRING,
            IDM_SPREAD_SHIFT, L_(L"\u898B\u958B\u304D\u30921\u30DA\u30FC\u30B8\u305A\u3089\u3059 (Shift+\u2190/\u2192)", L"Shift Spread by 1 Page (Shift+Left/Right)"));
        if (g_app.zip_arc) {
            HMENU hArc = CreatePopupMenu();
            AppendMenuW(hArc, MF_STRING, IDM_PREV_ARC, L_(L"\u524D\u306E\u66F8\u5EAB\u3078 (Ctrl+\u2190)", L"Previous Archive (Ctrl+Left)"));
            AppendMenuW(hArc, MF_STRING, IDM_NEXT_ARC, L_(L"\u6B21\u306E\u66F8\u5EAB\u3078 (Ctrl+\u2192)", L"Next Archive (Ctrl+Right)"));
            AppendMenuW(hArc, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hArc, MF_STRING, IDM_EXIT_ARC, L_(L"\u66F8\u5EAB\u3092\u51FA\u3066\u30D5\u30A9\u30EB\u30C0\u3078 (Shift+BS)", L"Exit Archive to Folder (Shift+BS)"));
            AppendMenuW(hm, MF_POPUP, (UINT_PTR)hArc, L_(L"\u66F8\u5EAB\u64CD\u4F5C", L"Archive"));
        }
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hOpt,  L_(L"\u8AAD\u66F8\u30FB\u8868\u793A\u30AA\u30D7\u30B7\u30E7\u30F3", L"Book & View Options"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSort, L_(L"\u4E26\u3073\u66FF\u3048 (S)", L"Sort (S)"));
        AppendMenuW(hm, MF_STRING, IDM_OPEN, L_(L"\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F (O)...", L"Open File (O)..."));
    } else {
        /* APP_MODE_VIEW: clean categorized viewer menu */
        HMENU hSort   = CreatePopupMenu();
        HMENU hFx     = CreatePopupMenu();
        HMENU hCol    = CreatePopupMenu();
        HMENU hCmp    = CreatePopupMenu();
        HMENU hSearch = CreatePopupMenu();
        HMENU hBasket = CreatePopupMenu();
        HMENU hDisp   = CreatePopupMenu();
        HMENU hFile   = CreatePopupMenu();

        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_NAME ? MF_CHECKED : 0), IDM_SORT_NAME, L_(L"\u540D\u524D\u9806 (\u81EA\u7136\u9806)", L"Name (Natural)"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_DATE ? MF_CHECKED : 0), IDM_SORT_DATE, L_(L"\u66F4\u65B0\u65E5\u6642\u9806", L"Date Modified"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_SIZE ? MF_CHECKED : 0), IDM_SORT_SIZE, L_(L"\u30D5\u30A1\u30A4\u30EB\u30B5\u30A4\u30BA\u9806", L"File Size"));
        AppendMenuW(hSort, MF_STRING | (cur_sort_mode() == SORT_RANDOM ? MF_CHECKED : 0), IDM_SORT_RANDOM, L_(L"\u30E9\u30F3\u30C0\u30E0", L"Random"));
        AppendMenuW(hSort, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSort, MF_STRING | (cur_sort_desc() ? MF_CHECKED : 0), IDM_SORT_DESC, L_(L"\u964D\u9806 (D)", L"Descending (D)"));
        AppendMenuW(hSort, MF_STRING | (g_app.include_subfolders ? MF_CHECKED : 0), IDM_SUBFOLDERS, L_(L"\u30B5\u30D6\u30D5\u30A9\u30EB\u30C0\u3092\u542B\u3081\u308B (U)", L"Include Subfolders (U)"));

        AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 16 ? MF_CHECKED : 0), IDM_COLORS_16,  L_(L"16\u8272 (1)", L"16 Colors (1)"));
        AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 32 ? MF_CHECKED : 0), IDM_COLORS_32,  L_(L"32\u8272 (2)", L"32 Colors (2)"));
        AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 64 ? MF_CHECKED : 0), IDM_COLORS_64,  L_(L"64\u8272 (3)", L"64 Colors (3)"));
        AppendMenuW(hCol, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 2  ? MF_CHECKED : 0), IDM_COLORS_BW2, L_(L"\u767D\u9ED22\u5024 (4)", L"B&W 2-tone (4)"));
        AppendMenuW(hCol, MF_STRING | (g_app.num_colors == 4  ? MF_CHECKED : 0), IDM_COLORS_GR4, L_(L"4\u968E\u8ABF\u30B0\u30EC\u30FC (5)", L"4-level Gray (5)"));

        AppendMenuW(hFx, MF_STRING | (g_app.thunder_enabled ? MF_CHECKED : 0), IDM_THUNDER_ON,  L_(L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u5E38\u6642ON (E)", L"Thunder FX Always ON (E)"));
        AppendMenuW(hFx, MF_STRING, IDM_THUNDER_ONE, L_(L"\u7A32\u59BB\u30921\u56DE\u518D\u751F (P)", L"Play Thunder Once (P)"));
        AppendMenuW(hFx, MF_POPUP, (UINT_PTR)hCol,   L_(L"\u7A32\u59BB\u306E\u6E1B\u8272\u6570", L"Thunder Colors"));
        AppendMenuW(hFx, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hFx, MF_STRING | (g_app.pseudo4_enabled ? MF_CHECKED : 0), IDM_PSEUDO4,     L_(L"\u7591\u4F3C4\u8272\u5857\u308A (G)", L"Pseudo 4-Color (G)"));
        AppendMenuW(hFx, MF_STRING | (g_app.focus_peaking ? MF_CHECKED : 0),   IDM_FOCUS_PEAK,  L_(L"\u30D4\u30F3\u30C8\u7740\u8272 (H)", L"Focus Peaking (H)"));
        AppendMenuW(hFx, MF_STRING | (img_loader_get_raw_develop() ? MF_CHECKED : 0), IDM_RAW_DEVELOP, L_(L"RAW\u672C\u73FE\u50CF [libraw.dll] (J)", L"RAW Full Develop [libraw.dll] (J)"));
        AppendMenuW(hFx, MF_STRING | (g_app.color_mgmt ? MF_CHECKED : 0),      IDM_COLOR_MGMT,  L_(L"\u30AB\u30E9\u30FC\u30DE\u30CD\u30B8\u30E1\u30F3\u30C8 [ICC]", L"Color Management [ICC]"));

        AppendMenuW(hCmp, MF_STRING | (g_app.slide_active ? MF_CHECKED : 0),    IDM_SLIDESHOW,   L_(L"\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC (F6)", L"Slideshow (F6)"));
        AppendMenuW(hCmp, MF_STRING | (g_app.multi_count > 0 ? MF_CHECKED : 0), IDM_MULTI_CMP,   L_(L"\u30DE\u30EB\u30C1\u6BD4\u8F03 2/3/4\u679A (F8)", L"Multi-Compare 2/3/4 (F8)"));

        AppendMenuW(hSearch, MF_STRING, IDM_FIND_SIMILAR, L_(L"\u985E\u4F3C\u753B\u50CF\u3092\u691C\u7D22...", L"Find Similar Images..."));
        AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_EXIF,  L_(L"Exif / WinComment \u6587\u5B57\u691C\u7D22 (Ctrl+Shift+F)...", L"Search Exif / WinComment (Ctrl+Shift+F)..."));
        AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_COLOR, L_(L"\u8272\u3067\u753B\u50CF\u3092\u691C\u7D22...", L"Search Images by Color..."));
        AppendMenuW(hSearch, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSearch, MF_STRING, IDM_FOLDER_DFS_NEXT, L_(L"\u6B21\u306E\u30D5\u30A9\u30EB\u30C0\u3078 (Ctrl+\u2193)", L"Next Folder (Ctrl+Down)"));
        AppendMenuW(hSearch, MF_STRING, IDM_FOLDER_DFS_PREV, L_(L"\u524D\u306E\u30D5\u30A9\u30EB\u30C0\u3078 (Ctrl+\u2191)", L"Prev Folder (Ctrl+Up)"));
        AppendMenuW(hSearch, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hSearch, MF_STRING, IDM_BATCH_THUMBS, L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u3092\u4E00\u62EC\u4F5C\u6210...", L"Batch-Build Folder Thumbnails..."));

        AppendMenuW(hBasket, MF_STRING | (g_app.basket_visible ? MF_CHECKED : 0),
            IDM_BASKET_TOGGLE, L_(L"\u753B\u50CF\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u8868\u793A (Shift+B)", L"Show Image Basket (Shift+B)"));
        AppendMenuW(hBasket, MF_STRING, IDM_BASKET_ADD,   L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u8FFD\u52A0 / \u89E3\u9664 (Insert)", L"Toggle in Image Basket (Insert)"));
        AppendMenuW(hBasket, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hBasket, MF_STRING | (g_app.basket_count > 0 ? 0 : MF_GRAYED),
            IDM_BASKET_OPEN,   L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u4E00\u89A7\u3067\u958B\u304F", L"Open Basket as List"));
        AppendMenuW(hBasket, MF_STRING | (g_app.basket_count > 0 ? 0 : MF_GRAYED),
            IDM_BASKET_SAVE,   L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u3092\u30EA\u30B9\u30C8\u4FDD\u5B58...", L"Save Basket as List..."));
        AppendMenuW(hBasket, MF_STRING, IDM_BASKET_LOAD,  L_(L"\u30EA\u30B9\u30C8\u3092\u30D0\u30B9\u30B1\u30C3\u30C8\u306B\u8AAD\u8FBC...", L"Load List into Basket..."));
        AppendMenuW(hBasket, MF_STRING, IDM_SAVE_LIST,    L_(L"\u73FE\u5728\u306E\u4E00\u89A7\u3092\u30EA\u30B9\u30C8\u4FDD\u5B58...", L"Save Current List..."));

        AppendMenuW(hDisp, MF_STRING | (g_app.info_overlay ? MF_CHECKED : 0),      IDM_INFO_OVL,       L_(L"\u753B\u50CF\u60C5\u5831 (I)", L"Image Info (I)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.hist_mode ? MF_CHECKED : 0),         IDM_HIST_MODE,      L_(L"RGB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0 3\u6BB5\u8868\u793A (Shift+I)", L"RGB Histogram 3-Row Parade (Shift+I)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.filmstrip_enabled ? MF_CHECKED : 0), IDM_FILMSTRIP,      L_(L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7 (B)", L"Filmstrip (B)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.filmstrip_dock_zoom ? MF_CHECKED : 0), IDM_STRIP_DOCK,   L_(L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7\u62E1\u5927 (Dock\u98A8)", L"Filmstrip Dock Zoom"));
        AppendMenuW(hDisp, MF_STRING | (g_app.seekbar_in_view ? MF_CHECKED : 0),   IDM_SEEKBAR_VIEW,   L_(L"\u8868\u793A\u30E2\u30FC\u30C9\u3067\u3082\u30B7\u30FC\u30AF\u30D0\u30FC\u3092\u8868\u793A", L"Show Seek Bar in View Mode"));
        AppendMenuW(hDisp, MF_STRING | (g_app.tree_visible ? MF_CHECKED : 0),      IDM_FOLDER_TREE,    L_(L"\u30D5\u30A9\u30EB\u30C0\u30C4\u30EA\u30FC (N)", L"Folder Tree (N)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.watch_enabled ? MF_CHECKED : 0),     IDM_WATCH_DIR,      L_(L"\u65B0\u898F\u753B\u50CF\u306E\u81EA\u52D5\u76E3\u8996", L"Auto-Watch New Images"));
        AppendMenuW(hDisp, MF_STRING | (g_app.always_on_top ? MF_CHECKED : 0),     IDM_TOPMOST,        L_(L"\u6700\u524D\u9762\u306B\u56FA\u5B9A", L"Always on Top"));
        AppendMenuW(hDisp, MF_STRING | (g_app.fitwin_topmost ? MF_CHECKED : 0),    IDM_FITWIN_TOPMOST, L_(L"-fitwin \u8D77\u52D5\u6642\u306F\u6700\u524D\u9762\u56FA\u5B9A", L"Always on Top in -fitwin"));
        AppendMenuW(hDisp, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hDisp, MF_STRING | (g_app.backdrop_mode != BACKDROP_OPAQUE ? MF_CHECKED : 0), IDM_BACKDROP,
            (g_app.backdrop_mode == BACKDROP_ALPHA)        ? L_(L"\u80CC\u666F: \u534A\u900F\u660E (Picasa\u98A8) (T)", L"Backdrop: Translucent (T)") :
            (g_app.backdrop_mode == BACKDROP_CAPTURE)      ? L_(L"\u80CC\u666F: \u900F\u904E\u98A8 (T)", L"Backdrop: Capture Dim (T)") :
            (g_app.backdrop_mode == BACKDROP_CHECKER)      ? L_(L"\u80CC\u666F: \u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D6\u30EB\u30FC) (T)", L"Backdrop: Checkerboard Blue (T)") :
            (g_app.backdrop_mode == BACKDROP_CHECKER_PINK) ? L_(L"\u80CC\u666F: \u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D4\u30F3\u30AF) (T)", L"Backdrop: Checkerboard Pink (T)") :
                                                             L_(L"\u80CC\u666F: \u4E0D\u900F\u660E (\u9ED2) (T)", L"Backdrop: Opaque Black (T)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.windowed_mode ? MF_CHECKED : 0),       IDM_WINDOWED,    L_(L"\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0\u3092\u8868\u793A (F)", L"Windowed Mode (F)"));
        AppendMenuW(hDisp, MF_STRING | (g_app.fit_window_to_image ? MF_CHECKED : 0), IDM_FIT_WIN_IMG, L_(L"\u753B\u50CF\u306B\u7A93\u30B5\u30A4\u30BA\u3092\u5408\u308F\u305B\u308B", L"Fit Window to Image"));
        AppendMenuW(hDisp, MF_STRING,                                                IDM_NEXT_MONITOR, L_(L"\u6B21\u306E\u30E2\u30CB\u30BF\u30FC\u3078\u79FB\u52D5 (Shift+M)", L"Move to Next Monitor (Shift+M)"));

        AppendMenuW(hFile, MF_STRING, IDM_OPEN,        L_(L"\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u304F (O)...", L"Open File (O)..."));
        AppendMenuW(hFile, MF_STRING, IDM_COPY_PATH,   L_(L"\u30D1\u30B9\u3092\u30B3\u30D4\u30FC (Ctrl+C)", L"Copy Path (Ctrl+C)"));
        AppendMenuW(hFile, MF_STRING, IDM_REVEAL_EXP,  L_(L"\u30A8\u30AF\u30B9\u30D7\u30ED\u30FC\u30E9\u3067\u8868\u793A (Ctrl+E)", L"Show in Explorer (Ctrl+E)"));
        AppendMenuW(hFile, MF_STRING, IDM_OPEN_SHELL,  L_(L"\u898F\u5B9A\u306E\u30A2\u30D7\u30EA\u3067\u958B\u304F", L"Open with Default App"));
        {
            wchar_t ext_lbl[128];
            if (g_app.ext_app[0][0]) { format_ext_app_menu_label(0, ext_lbl, 128); AppendMenuW(hFile, MF_STRING, IDM_EXT_APP1, ext_lbl); }
            if (g_app.ext_app[1][0]) { format_ext_app_menu_label(1, ext_lbl, 128); AppendMenuW(hFile, MF_STRING, IDM_EXT_APP2, ext_lbl); }
            if (g_app.ext_app[2][0]) { format_ext_app_menu_label(2, ext_lbl, 128); AppendMenuW(hFile, MF_STRING, IDM_EXT_APP3, ext_lbl); }
        }

        HMENU hRate = CreatePopupMenu();
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 0 ? MF_CHECKED : 0), IDM_RATE_0, L_(L"\u2606\u2606\u2606\u2606\u2606 \u89E3\u9664 (Shift+0 / Num0)", L"\u2606\u2606\u2606\u2606\u2606 Clear (Shift+0 / Num0)"));
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 1 ? MF_CHECKED : 0), IDM_RATE_1, L"\u2605\u2606\u2606\u2606\u2606  1 (Shift+1 / Num1)");
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 2 ? MF_CHECKED : 0), IDM_RATE_2, L"\u2605\u2605\u2606\u2606\u2606  2 (Shift+2 / Num2)");
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 3 ? MF_CHECKED : 0), IDM_RATE_3, L"\u2605\u2605\u2605\u2606\u2606  3 (Shift+3 / Num3)");
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 4 ? MF_CHECKED : 0), IDM_RATE_4, L"\u2605\u2605\u2605\u2605\u2606  4 (Shift+4 / Num4)");
        AppendMenuW(hRate, MF_STRING | (g_app.cur_rating == 5 ? MF_CHECKED : 0), IDM_RATE_5, L"\u2605\u2605\u2605\u2605\u2605  5 (Shift+5 / Num5)");

        AppendMenuW(hm, MF_STRING, IDM_FIT_ZOOM,  L_(L"\u753B\u9762\u30D5\u30A3\u30C3\u30C8 / \u7B49\u500D (C)", L"Fit / 100% Zoom (C)"));
        AppendMenuW(hm, MF_STRING, IDM_ROT_LEFT,  L_(L"\u5DE6\u306B90\u5EA6\u56DE\u8EE2 (L)", L"Rotate Left 90\u00B0 (L)"));
        AppendMenuW(hm, MF_STRING, IDM_ROT_RIGHT, L_(L"\u53F3\u306B90\u5EA6\u56DE\u8EE2 (R)", L"Rotate Right 90\u00B0 (R)"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hRate, L_(L"\u30EC\u30FC\u30C6\u30A3\u30F3\u30B0 (XMP)", L"Rating (XMP)"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hCmp,    L_(L"\u6BD4\u8F03\u30FB\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC", L"Compare & Slideshow"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSearch, L_(L"\u691C\u7D22\u30FB\u30C4\u30FC\u30EB", L"Search & Tools"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hBasket, L_(L"\u30D0\u30B9\u30B1\u30C3\u30C8\u30FB\u30EA\u30B9\u30C8", L"Basket & Lists"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hFx,     L_(L"\u30A8\u30D5\u30A7\u30AF\u30C8\u30FB\u753B\u8CEA", L"Effects & Color"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hDisp,   L_(L"\u8868\u793A\u30AA\u30D7\u30B7\u30E7\u30F3", L"View Options"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hSort,   L_(L"\u4E26\u3073\u66FF\u3048 (S)", L"Sort (S)"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hFile,   L_(L"\u30D5\u30A1\u30A4\u30EB\u30FB\u5916\u90E8\u9023\u643A", L"File & External Apps"));
    }

    {
        HMENU hHelp = CreatePopupMenu();
        AppendMenuW(hHelp, MF_STRING | (g_app.help_overlay ? MF_CHECKED : 0),
            IDM_HELP, L_(L"\u30AD\u30FC\u64CD\u4F5C\u30D8\u30EB\u30D7 (F1)", L"Keyboard Help (F1)"));
        AppendMenuW(hHelp, MF_STRING,
            IDM_HELP_HTML, L_(L"\u8A73\u7D30\u30D8\u30EB\u30D7\u3092\u958B\u304F", L"Open Full Help"));

        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_STRING, IDM_SHELL_CTXMENU,
            L_(L"Windows \u30B7\u30A7\u30EB\u30E1\u30CB\u30E5\u30FC (Shift+\u53F3\u30AF\u30EA\u30C3\u30AF)",
               L"Windows Shell Menu (Shift+Right-Click)"));
        AppendMenuW(hm, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hm, MF_STRING, IDM_SETTINGS, L_(L"\u8A2D\u5B9A... (Ctrl+,)", L"Settings... (Ctrl+,)"));
        AppendMenuW(hm, MF_POPUP, (UINT_PTR)hHelp, L_(L"\u30D8\u30EB\u30D7", L"Help"));
        AppendMenuW(hm, MF_STRING, IDM_EXIT, L_(L"\u7D42\u4E86 (Esc)", L"Exit (Esc)"));
    }

    if (g_app.flip_active) {
        g_app.flip_active = 0;
        img_loader_free(&g_app.flip_prev);
        InvalidateRect(hwnd, NULL, FALSE);
    }
    if (GetCapture() == hwnd)
        ReleaseCapture();
    g_app.dragging = 0;
    g_app.drag_mode = 0;
    g_app.drag_moved = 0;
    g_app.rbtn_wheel_used = 0;
    g_app.popup_menu_open = 1;
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hm, TPM_RIGHTBUTTON, sx, sy, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    g_app.popup_menu_open = 0;
    DestroyMenu(hm);
}

static int hit_test_win_btns(int x, int y)
{
    POINT pt = { x, y };
    if (is_fitwin_image_only()) return -1;
    if (!IsRectEmpty(&g_app.win_btn_rects[0]) && PtInRect(&g_app.win_btn_rects[0], pt)) return 0;
    if (!IsRectEmpty(&g_app.win_btn_rects[1]) && PtInRect(&g_app.win_btn_rects[1], pt)) return 1;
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
            set_cur_sort_desc(!cur_sort_desc());
            save_settings();
            resort_dir_list();
            wake_hud();
            InvalidateRect(hwnd, NULL, FALSE);
        } else {
            set_sort((cur_sort_mode() + 1) % 4, 0);
        }
        break;
    case HUD_BACKDROP:
        cycle_backdrop_mode(hwnd);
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

/* -------------------------------------------------------------------------
 * Dynamic Win32 Touch / Multi-Touch Gesture support (Windows 7+ / Wine safe)
 * ------------------------------------------------------------------------- */

#define PICA_WM_GESTURE  0x0119
#define PICA_GID_ZOOM    3
#define PICA_GID_PAN     4
#define PICA_GF_BEGIN    0x00000001
#define PICA_GF_END      0x00000004
#define PICA_GC_ALLGESTURES 0x00000001
#define PICA_GC_ZOOM        0x00000001
#define PICA_GC_PAN         0x00000001
#define PICA_GC_PAN_WITH_SINGLE_FINGER_VERTICALLY   0x00000002
#define PICA_GC_PAN_WITH_SINGLE_FINGER_HORIZONTALLY 0x00000004
#define PICA_GC_PAN_WITH_GUTTER                     0x00000008
#define PICA_GC_PAN_WITH_INERTIA                    0x00000010

typedef struct PicaGestureInfo {
    UINT      cbSize;
    DWORD     dwFlags;
    DWORD     dwID;
    HWND      hwndTarget;
    POINTS    ptsLocation;
    DWORD     dwInstanceID;
    DWORD     dwSequenceID;
    ULONGLONG ullArguments;
    UINT      cbExtraArgs;
} PicaGestureInfo;

typedef struct PicaGestureConfig {
    DWORD dwID;
    DWORD dwWant;
    DWORD dwBlock;
} PicaGestureConfig;

typedef BOOL (WINAPI *PFN_GetGestureInfo)(HANDLE, PicaGestureInfo *);
typedef BOOL (WINAPI *PFN_CloseGestureInfoHandle)(HANDLE);
typedef BOOL (WINAPI *PFN_SetGestureConfig)(HWND, DWORD, UINT, PicaGestureConfig *, UINT);

static PFN_GetGestureInfo         g_pfn_GetGestureInfo = NULL;
static PFN_CloseGestureInfoHandle g_pfn_CloseGestureInfoHandle = NULL;
static PFN_SetGestureConfig       g_pfn_SetGestureConfig = NULL;
static int                        g_gesture_api_loaded = 0;

static void init_touch_gestures_for_hwnd(HWND hwnd)
{
    if (!g_gesture_api_loaded) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        g_gesture_api_loaded = 1;
        if (u32) {
            g_pfn_GetGestureInfo = (PFN_GetGestureInfo)GetProcAddress(u32, "GetGestureInfo");
            g_pfn_CloseGestureInfoHandle = (PFN_CloseGestureInfoHandle)GetProcAddress(u32, "CloseGestureInfoHandle");
            g_pfn_SetGestureConfig = (PFN_SetGestureConfig)GetProcAddress(u32, "SetGestureConfig");
        }
    }
    if (g_pfn_SetGestureConfig && hwnd) {
        PicaGestureConfig gc[2];
        gc[0].dwID = PICA_GID_ZOOM;
        gc[0].dwWant = PICA_GC_ZOOM;
        gc[0].dwBlock = 0;
        gc[1].dwID = PICA_GID_PAN;
        gc[1].dwWant = PICA_GC_PAN | PICA_GC_PAN_WITH_SINGLE_FINGER_VERTICALLY |
                       PICA_GC_PAN_WITH_SINGLE_FINGER_HORIZONTALLY | PICA_GC_PAN_WITH_INERTIA;
        gc[1].dwBlock = PICA_GC_PAN_WITH_GUTTER;
        g_pfn_SetGestureConfig(hwnd, 0, 2, gc, sizeof(PicaGestureConfig));
    }
}

static int is_touch_mouse_event(void)
{
    LPARAM extra = GetMessageExtraInfo();
    return (((ULONG_PTR)extra & 0xFFFFFF00u) == 0xFF515700u) ? 1 : 0;
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        DragAcceptFiles(hwnd, TRUE);
        init_touch_gestures_for_hwnd(hwnd);
        SetTimer(hwnd, TIMER_ID_ANIM, 12, NULL);
        g_app.hud_hover_btn = -1;
        g_app.strip_hover_slot = -1;
        g_app.win_btn_hover = -1;
        g_app.hud_visible = g_app.hud_pinned ? 1 : 0;
        g_app.top_bar_visible = 0;
        return 0;

    case PICA_WM_GESTURE: {
        PicaGestureInfo gi;
        if (!g_pfn_GetGestureInfo || !g_pfn_CloseGestureInfoHandle)
            break;
        memset(&gi, 0, sizeof(gi));
        gi.cbSize = sizeof(gi);
        if (!g_pfn_GetGestureInfo((HANDLE)lParam, &gi))
            break;

        if (gi.dwID == PICA_GID_ZOOM) {
            POINT pt = { gi.ptsLocation.x, gi.ptsLocation.y };
            ScreenToClient(hwnd, &pt);
            if (gi.dwFlags & PICA_GF_BEGIN) {
                g_app.gest_zoom_active = 1;
                g_app.gest_zoom_last = gi.ullArguments;
            } else if (g_app.gest_zoom_active && gi.ullArguments > 0 && g_app.gest_zoom_last > 0) {
                double factor = (double)gi.ullArguments / (double)g_app.gest_zoom_last;
                if (factor > 0.2 && factor < 5.0 && fabs(factor - 1.0) > 0.002) {
        if (g_app.gal_active) {
                        RECT rc_g;
                        GetClientRect(hwnd, &rc_g);
                        g_app.gal_row_h = (int)((double)g_app.gal_row_h * factor + 0.5);
                        if (g_app.gal_row_h < GAL_ROW_H_MIN) g_app.gal_row_h = GAL_ROW_H_MIN;
                        if (g_app.gal_row_h > GAL_ROW_H_MAX) g_app.gal_row_h = GAL_ROW_H_MAX;
                        gal_rebuild_layout(rc_g.right - rc_g.left);
                        gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                        InvalidateRect(hwnd, NULL, FALSE);
                    } else if (!g_app.tour_active && g_app.has_image) {
                        zoom_at_point(pt.x, pt.y, factor);
                    }
                    g_app.gest_zoom_last = gi.ullArguments;
                }
            }
            if (gi.dwFlags & PICA_GF_END) {
                g_app.gest_zoom_active = 0;
                g_app.gest_zoom_last = 0;
            }
            g_pfn_CloseGestureInfoHandle((HANDLE)lParam);
            return 0;
        }

        if (gi.dwID == PICA_GID_PAN) {
            POINT pt = { gi.ptsLocation.x, gi.ptsLocation.y };
            RECT rc;
            ScreenToClient(hwnd, &pt);
            GetClientRect(hwnd, &rc);

            if (gi.dwFlags & PICA_GF_BEGIN) {
                g_app.gest_pan_active = 1;
                g_app.gest_pan_x0 = g_app.gest_pan_lx = pt.x;
                g_app.gest_pan_y0 = g_app.gest_pan_ly = pt.y;
                if (g_app.dragging) {
                    g_app.dragging = 0;
                    g_app.drag_mode = 0;
                    ReleaseCapture();
                }
            } else if (g_app.gest_pan_active) {
                int dx = pt.x - g_app.gest_pan_lx;
                int dy = pt.y - g_app.gest_pan_ly;
                g_app.gest_pan_lx = pt.x;
                g_app.gest_pan_ly = pt.y;

                if (g_app.tree_visible && g_app.gest_pan_x0 < g_app.tree_width) {
                    g_app.tree_scroll_y -= dy;
                    tree_clamp_scroll(rc.bottom - rc.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (g_app.gal_active) {
                    g_app.gal_scroll_y -= dy;
                    gal_clamp_scroll(rc.bottom - rc.top);
                    gal_schedule_prefetch(rc.bottom - rc.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else if (!g_app.tour_active && g_app.has_image && !g_app.fit_mode) {
                    g_app.pan_x += (double)dx;
                    g_app.pan_y += (double)dy;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }

            if (gi.dwFlags & PICA_GF_END) {
                if (g_app.gest_pan_active && !g_app.gal_active && !g_app.tour_active &&
                    g_app.has_image && g_app.fit_mode &&
                    !(g_app.tree_visible && g_app.gest_pan_x0 < g_app.tree_width)) {
                    int tdx = pt.x - g_app.gest_pan_x0;
                    int tdy = pt.y - g_app.gest_pan_y0;
                    if (abs(tdx) >= 60 && abs(tdx) > abs(tdy)) {
                        int step = (tdx > 0) ? (g_app.manga_rtl ? 1 : -1) : (g_app.manga_rtl ? -1 : 1);
                        navigate_dir(step);
                    }
                }
                g_app.gest_pan_active = 0;
            }
            g_pfn_CloseGestureInfoHandle((HANDLE)lParam);
            return 0;
        }

        g_pfn_CloseGestureInfoHandle((HANDLE)lParam);
        break;
    }

    case WM_APP_DIR_SCAN_READY:
        apply_async_dir_scan(0);
        return 0;

    case WM_APP_RATING_READY: {
        GalRateScanJob *job = (GalRateScanJob *)lParam;
        if (job) {
            if (job->gen == g_app.gal_rate_scan_gen && job->count == g_app.dir_count && g_app.dir_entries) {
                int i;
                for (i = 0; i < job->count; i++) {
                    if (g_app.dir_entries[i].rating_val == 0)
                        g_app.dir_entries[i].rating_val = job->ratings[i];
                }
                g_app.gal_rate_scanning = 0;
                if (g_app.gal_active) {
                    RECT rc_g;
                    GetClientRect(hwnd, &rc_g);
                    g_app.gal_layout_dirty = 1;
                    gal_rebuild_layout(rc_g.right - rc_g.left);
                    gal_clamp_scroll(rc_g.bottom - rc_g.top);
                    gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            gal_rate_scan_job_free(job);
        }
        return 0;
    }

    case WM_APP_THUMB_READY:
        if (g_app.loaded_is_preview && g_app.pending_full_path[0] &&
            _wcsicmp(g_app.cur_path, g_app.pending_full_path) == 0) {
            LoadedImage full_img;
            if (img_cache_get(g_app.pending_full_path, &full_img)) {
                img_loader_free(&g_app.loaded);
                g_app.loaded = full_img;
                g_app.img_ver++;
                g_app.loaded_is_preview = 0;
                g_app.pending_full_path[0] = L'\0';
                rebuild_fx_buffer();
                update_title();
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (img_cache_is_urgent_failed(g_app.pending_full_path)) {
                g_app.loaded_is_preview = 0;
                g_app.pending_full_path[0] = L'\0';
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        if (g_app.filer_active) {
            if (g_app.filer.right_pane_mode == 0 || filer_poll_preview(&g_app.filer)) {
                static double s_last_filer_paint = 0.0;
                double now = now_ms();
                if (now - s_last_filer_paint >= 40.0) {
                    s_last_filer_paint = now;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    g_app.gal_dirty = 1;
                }
            }
        } else if (g_app.gal_active) {
            g_app.gal_dirty = 1;
        } else if (g_app.hud_visible && g_app.filmstrip_enabled) {
            static double s_last_strip_paint = 0.0;
            double now = now_ms();
            if (now - s_last_strip_paint >= 40.0) {
                s_last_strip_paint = now;
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                g_app.gal_dirty = 1;
            }
        }
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_ID_ANIM) {
            int need_paint = 0;
            double now = now_ms();
            if (g_app.filer_active && filer_poll_preview(&g_app.filer)) {
                need_paint = 1;
            }
            if (g_app.gal_dirty && !g_app.gal_active) {
                g_app.gal_dirty = 0;
                need_paint = 1;
            }
            poll_gamepad_input(hwnd, now);
            if (g_app.gal_active && g_app.gal_scrolling && (now - g_app.gal_last_scroll_ms) >= 220.0) {
                RECT rc_g;
                g_app.gal_scrolling = 0;
                GetClientRect(hwnd, &rc_g);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                need_paint = 1;
            }
            if (g_app.gal_active && g_app.gal_dirty) {
                double gal_iv = (g_app.gal_row_h < 72) ? 320.0 : (g_app.gal_row_h < 120 ? 180.0 : 100.0);
                if ((now - g_app.gal_last_paint_ms) >= gal_iv) {
                    int tpending = 0;
                    g_app.gal_dirty = 0;
                    g_app.gal_last_paint_ms = now;
                    img_cache_get_thumb_progress(NULL, NULL, &tpending, NULL, 0);
                    if (tpending == 0) {
                        RECT rc_g;
                        GetClientRect(hwnd, &rc_g);
                        gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                    }
                    need_paint = 1;
                }
            }
            if (g_app.thunder_active && g_app.has_image) {
                double dt = now - g_app.thunder_last_ms;
                g_app.thunder_last_ms = now;
                if (pic_thunder_tick(&g_app.thunder, g_app.speed_level, dt))
                    need_paint = 1;
                if (g_app.thunder.phase == PIC_PHASE_DONE) {
                    g_app.thunder_active = 0;
                    pic_thunder_free(&g_app.thunder);
                    need_paint = 1;
                }
            }
            if (g_app.anim.frame_count >= 2 && !g_app.anim_paused && g_app.has_image &&
                g_app.loaded.bgr && !g_app.thunder_active && !g_app.flip_active &&
                !g_app.gal_active && !g_app.filer_active && !g_app.tour_active &&
                !g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE &&
                now >= g_app.anim_next_ms) {
                g_app.anim_frame = (g_app.anim_frame + 1) % g_app.anim.frame_count;
                if (g_app.loaded.w == g_app.anim.w && g_app.loaded.h == g_app.anim.h &&
                    g_app.loaded.stride == g_app.anim.stride && g_app.anim.frames[g_app.anim_frame].bgr) {
                    memcpy(g_app.loaded.bgr, g_app.anim.frames[g_app.anim_frame].bgr,
                           (size_t)g_app.loaded.stride * (size_t)g_app.loaded.h);
                    g_app.img_ver++;
                    if (g_app.pseudo4_enabled || g_app.focus_peaking)
                        rebuild_fx_buffer();
                    need_paint = 1;
                }
                g_app.anim_next_ms = now + (double)g_app.anim.frames[g_app.anim_frame].delay_ms;
            }
            if (g_app.short_fit_pending && !g_app.short_fit_active) {
                if (!(GetKeyState(VK_SHIFT) & 0x8000) || g_app.gal_active || g_app.filer_active ||
                    g_app.tour_active || g_app.edit_cmp_active || g_app.multi_count > 0) {
                    g_app.short_fit_pending = 0;
                } else if ((now - g_app.short_fit_down_ms) >= 220.0 && g_app.has_image && g_app.edit_tool == EDIT_TOOL_NONE) {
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
                    g_app.short_fit_pending = 0;
                    g_app.short_fit_active = 1;
                    need_paint = 1;
                }
            }
            if (g_app.multi_short_fit_pending && !g_app.multi_short_fit_active) {
                if (!(GetKeyState(VK_SHIFT) & 0x8000) || g_app.multi_count <= 0) {
                    g_app.multi_short_fit_pending = 0;
                } else if ((now - g_app.multi_short_fit_down_ms) >= 220.0) {
                    POINT pt;
                    double tx = 0.5, ty = 0.5;
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    multi_calc_short_fit_norm(pt.x, pt.y, &tx, &ty);
                    g_app.multi_short_fit_tx = tx;
                    g_app.multi_short_fit_ty = ty;
                    g_app.multi_short_fit_last_mx = pt.x;
                    g_app.multi_short_fit_last_my = pt.y;
                    g_app.multi_short_fit_kb_lock = 0;
                    g_app.multi_short_fit_pending = 0;
                    g_app.multi_short_fit_active = 1;
                    need_paint = 1;
                }
            }
            if (g_app.loaded_is_preview && g_app.pending_full_path[0] &&
                _wcsicmp(g_app.cur_path, g_app.pending_full_path) == 0) {
                LoadedImage full_img;
                if (img_cache_get(g_app.pending_full_path, &full_img)) {
                    img_loader_free(&g_app.loaded);
                    g_app.loaded = full_img;
                    g_app.img_ver++;
                    g_app.loaded_is_preview = 0;
                    g_app.pending_full_path[0] = L'\0';
                    rebuild_fx_buffer();
                    update_title();
                    need_paint = 1;
                } else if (img_cache_is_urgent_failed(g_app.pending_full_path)) {
                    g_app.loaded_is_preview = 0;
                    g_app.pending_full_path[0] = L'\0';
                    need_paint = 1;
                }
            }
            if (g_app.rapid_nav_active && (now - g_app.last_nav_ms) >= 180.0) {
                g_app.rapid_nav_active = 0;
                if (g_app.meta_pending) { g_app.meta_pending = 0; refresh_cur_metadata(); }
                need_paint = 1;
                if (g_app.thumb_prefetch_pending) {
                    g_app.thumb_prefetch_pending = 0;
                    schedule_prefetch();
                }
            }
            if (g_app.flip_active) {
                need_paint = 1;
            }
            if (g_app.slide_active && !g_app.gal_active && !g_app.tour_active && g_app.multi_count == 0) {
                if ((now - g_app.slide_last_ms) >= (double)g_app.slide_interval_ms) {
                    g_app.slide_last_ms = now;
                    if (g_app.dir_count > 0) {
                        int nxt = (g_app.dir_index + 1) % g_app.dir_count;
                        if (load_image_file(g_app.dir_entries[nxt].path, 0)) {
                            g_app.dir_index = nxt;
                            schedule_prefetch();
                            update_title();
                            need_paint = 1;
                        }
                    }
                }
            }
            watch_poll_timer(hwnd, now);
            if (g_app.toast_text[0] && now >= g_app.toast_until_ms) {
                g_app.toast_text[0] = L'\0';
                need_paint = 1;
            }
            if (g_app.hud_visible && g_app.filmstrip_enabled &&
                (now - g_app.strip_anim_start_ms) <= 2800.0) {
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

        if (!mode_bar_is_pinned()) {
            int want = (y < 44) ? 1 : 0;
            if (want != g_app.mode_bar_visible_view) {
                g_app.mode_bar_visible_view = want;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        if (g_app.filer_drag_pending) {
            if (!(wParam & MK_LBUTTON)) {
                g_app.filer_drag_pending = 0;
            } else if (abs(x - g_app.filer_drag_pt0.x) > 8 || abs(y - g_app.filer_drag_pt0.y) > 8) {
                g_app.filer_drag_pending = 0;
                g_app.filer_dragging_to_tree = 1;
                g_app.filer_drag_cur.x = x;
                g_app.filer_drag_cur.y = y;
                g_app.filer_drag_tree_row = tree_hit_row(x, y);
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        if (g_app.filer_dragging_to_tree) {
            if (x < 0 || y < 0 || x >= rc.right || y >= rc.bottom) {
                g_app.filer_dragging_to_tree = 0;
                g_app.filer_drag_tree_row = -1;
                ReleaseCapture();
                InvalidateRect(hwnd, NULL, FALSE);
                filer_start_ole_drag(hwnd);
                return 0;
            }
            g_app.filer_drag_cur.x = x;
            g_app.filer_drag_cur.y = y;
            g_app.filer_drag_tree_row = tree_hit_row(x, y);
            SetCursor(LoadCursorW(NULL, (g_app.filer_drag_tree_row >= 0) ? IDC_HAND : IDC_NO));
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        {
            POINT pt_tb = { x, y };
            int thov = (!IsRectEmpty(&g_app.mode_tree_btn_rect) && PtInRect(&g_app.mode_tree_btn_rect, pt_tb)) ? 1 : 0;
            int mt = hit_test_mode_tabs(x, y);
            if (mt != g_app.mode_tab_hover || thov != g_app.mode_tree_btn_hover) {
                g_app.mode_tab_hover = mt;
                g_app.mode_tree_btn_hover = thov;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        if (g_app.filer_active && (!g_app.tree_visible || x > g_app.tree_width + 4)) {
            int left_x = g_app.tree_visible ? g_app.tree_width : 0;
            if (filer_on_mousemove(&g_app.filer, hwnd, x, y, left_x, rc.right - rc.left))
                InvalidateRect(hwnd, NULL, FALSE);
            if (g_app.filer.dragging_split) return 0;
        }
        if (!g_app.filer_active && !g_app.tour_active && !g_app.edit_cmp_active && g_app.multi_count == 0) {
            if (basket_handle_mousemove(hwnd, x, y))
                return 0;
        }

        if (g_app.tree_visible) {
            if (g_app.tree_resizing) {
                int nw = x;
                int maxw = (rc.right - rc.left) / 2;
                if (maxw < 200) maxw = 200;
                if (maxw > 520) maxw = 520;
                if (nw < 160) nw = 160;
                if (nw > maxw) nw = maxw;
                if (nw != g_app.tree_width) {
                    g_app.tree_width = nw;
        if (g_app.gal_active) {
                        g_app.gal_layout_dirty = 1;
                        gal_rebuild_layout(rc.right - rc.left);
                        gal_schedule_prefetch(rc.bottom - rc.top);
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                return 0;
            }
            if (g_app.tree_sb_dragging) {
                int view_h = (rc.bottom - rc.top) - TREE_HEADER_H;
                int total_h = folder_tree_row_count(&g_app.ftree) * TREE_ROW_H + 8;
                int track_h = g_app.tree_sb_track.bottom - g_app.tree_sb_track.top;
                int thumb_h = g_app.tree_sb_thumb.bottom - g_app.tree_sb_thumb.top;
                int avail = track_h - thumb_h;
                if (avail > 0 && total_h > view_h) {
                    int dy = y - g_app.tree_sb_drag_y0;
                    g_app.tree_scroll_y = g_app.tree_sb_scroll0 +
                        (int)((double)dy * (double)(total_h - view_h) / (double)avail);
                    tree_clamp_scroll(rc.bottom - rc.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (abs(x - g_app.tree_width) <= 4) {
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                return 0;
            }
            if (x < g_app.tree_width) {
                int hr = tree_hit_row(x, y);
                if (hr != g_app.tree_hover_row) {
                    g_app.tree_hover_row = hr;
                    /* PhotoWing-style Shift+hover fast folder switch (+ Ctrl to auto-expand) */
                    if (hr >= 0 && (GetKeyState(VK_SHIFT) & 0x8000)) {
                        if (GetKeyState(VK_CONTROL) & 0x8000)
                            folder_tree_expand(&g_app.ftree, hr);
                        if (hr != g_app.tree_selected_row)
                            open_folder_from_tree(hwnd, hr);
                    } else {
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                SetCursor(LoadCursorW(NULL, IDC_ARROW));
                return 0;
            }
            if (g_app.tree_hover_row >= 0) {
                g_app.tree_hover_row = -1;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }

        if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE) {
            POINT ept = { x, y };
            int i, hov = -1;
            if (g_app.edit_cmp_loupe) {
                g_app.edit_cmp_loupe_x = x;
                g_app.edit_cmp_loupe_y = y;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            for (i = 0; i < 18; i++) {
                if (PtInRect(&g_app.edit_cmp_btns[i], ept)) { hov = i; break; }
            }
            if (hov != g_app.edit_cmp_hover_btn) {
                g_app.edit_cmp_hover_btn = hov;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        if (g_app.multi_count > 0) {
            if (g_app.multi_short_fit_active) {
                if (g_app.multi_short_fit_kb_lock) {
                    if (abs(x - g_app.multi_short_fit_last_mx) < 12 &&
                        abs(y - g_app.multi_short_fit_last_my) < 12)
                        return 0;
                    g_app.multi_short_fit_kb_lock = 0;
                }
                g_app.multi_short_fit_last_mx = x;
                g_app.multi_short_fit_last_my = y;
                if (multi_calc_short_fit_norm(x, y, &g_app.multi_short_fit_tx, &g_app.multi_short_fit_ty)) {
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (g_app.multi_dragging && g_app.multi_zoom_100) {
                g_app.multi_pan_x = g_app.multi_pan_x0 + (double)(x - g_app.multi_drag_start.x);
                g_app.multi_pan_y = g_app.multi_pan_y0 + (double)(y - g_app.multi_drag_start.y);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            {
                POINT mpt = { x, y };
                int i, hov = -1;
                for (i = 0; i < g_app.multi_count; i++) {
                    if (PtInRect(&g_app.multi_rects[i], mpt)) { hov = i; break; }
                }
                g_app.multi_hover = hov;
            }
            return 0;
        }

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
                        : (PtInRect(&g_app.tour_move_rects[1], pt) ? 3
                        : (PtInRect(&g_app.tour_sort_rect, pt) ? 4 : -1))));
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
            if (g_app.edit_tool == EDIT_TOOL_STRAIGHTEN && g_app.straighten_dragging) {
                g_app.straighten_p1.x = x;
                g_app.straighten_p1.y = y;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_CROP && g_app.crop_drag_mode) {
                int ix, iy, ix0, iy0, dx, dy;
                int lock_ar = g_app.crop_lock_aspect || ((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                double ar = (g_app.crop_aspect_ratio > 0.05) ? g_app.crop_aspect_ratio : 1.0;

                if (g_app.crop_drag_mode == 20) {
                    /* Ctrl+drag rotation around crop box center */
                    int cl, ct, cr, cb;
                    double scx, scy, ang;
                    img_to_screen_pt(g_app.crop_x0, g_app.crop_y0, &cl, &ct);
                    img_to_screen_pt(g_app.crop_x1, g_app.crop_y1, &cr, &cb);
                    scx = ((double)cl + (double)cr) * 0.5;
                    scy = ((double)ct + (double)cb) * 0.5;
                    ang = atan2((double)y - scy, (double)x - scx) * (180.0 / 3.14159265358979323846);
                    {
                        double d = ang - g_app.crop_rot_ang0;
                        while (d > 180.0) d -= 360.0;
                        while (d < -180.0) d += 360.0;
                        g_app.crop_angle_deg = g_app.crop_orig_angle + d;
                        if (g_app.crop_angle_deg > 45.0) g_app.crop_angle_deg = 45.0;
                        if (g_app.crop_angle_deg < -45.0) g_app.crop_angle_deg = -45.0;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }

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
                    int nx0 = g_app.crop_orig_x0, ny0 = g_app.crop_orig_y0;
                    int nx1 = ix, ny1 = iy;
                    if (lock_ar) {
                        int dw_i = abs(nx1 - nx0);
                        int dh_i = (int)((double)dw_i / ar + 0.5);
                        ny1 = (ny1 >= ny0) ? (ny0 + dh_i) : (ny0 - dh_i);
                    }
                    if (g_app.crop_lock_center) {
                        int hw = abs(nx1 - nx0), hh = abs(ny1 - ny0);
                        g_app.crop_x0 = nx0 - hw; g_app.crop_x1 = nx0 + hw;
                        g_app.crop_y0 = ny0 - hh; g_app.crop_y1 = ny0 + hh;
                    } else {
                        g_app.crop_x0 = nx0; g_app.crop_y0 = ny0;
                        g_app.crop_x1 = nx1; g_app.crop_y1 = ny1;
                    }
                } else {
                    int m = g_app.crop_drag_mode;
                    int nx0 = g_app.crop_orig_x0, ny0 = g_app.crop_orig_y0;
                    int nx1 = g_app.crop_orig_x1, ny1 = g_app.crop_orig_y1;
                    int ocx = (nx0 + nx1) / 2, ocy = (ny0 + ny1) / 2;
                    if (m == 10 || m == 16 || m == 17) nx0 = ix;
                    if (m == 12 || m == 13 || m == 14) nx1 = ix;
                    if (m == 10 || m == 11 || m == 12) ny0 = iy;
                    if (m == 14 || m == 15 || m == 16) ny1 = iy;

                    if (g_app.crop_lock_center) {
                        if (m == 10 || m == 16 || m == 17) nx1 = ocx * 2 - nx0;
                        else if (m == 12 || m == 13 || m == 14) nx0 = ocx * 2 - nx1;
                        if (m == 10 || m == 11 || m == 12) ny1 = ocy * 2 - ny0;
                        else if (m == 14 || m == 15 || m == 16) ny0 = ocy * 2 - ny1;
                    }
                    if (lock_ar) {
                        int nw = abs(nx1 - nx0);
                        int nh = abs(ny1 - ny0);
                        if (m == 11 || m == 15) {
                            nw = (int)((double)nh * ar + 0.5);
                            nx0 = ocx - nw / 2; nx1 = nx0 + nw;
                        } else {
                            nh = (int)((double)nw / ar + 0.5);
                            if (g_app.crop_lock_center) {
                                ny0 = ocy - nh / 2; ny1 = ny0 + nh;
                            } else if (m == 10 || m == 12) {
                                ny0 = ny1 - nh;
                            } else {
                                ny1 = ny0 + nh;
                            }
                        }
                    }
                    if (nx0 < 0) nx0 = 0;
                    if (ny0 < 0) ny0 = 0;
                    if (nx1 > g_app.loaded.w) nx1 = g_app.loaded.w;
                    if (ny1 > g_app.loaded.h) ny1 = g_app.loaded.h;
                    g_app.crop_x0 = nx0; g_app.crop_y0 = ny0;
                    g_app.crop_x1 = nx1; g_app.crop_y1 = ny1;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.edit_dragging) {
                g_app.edit_p1.x = x;
                g_app.edit_p1.y = y;
                if (g_app.edit_tool == EDIT_TOOL_PEN || g_app.edit_tool == EDIT_TOOL_ERASER) {
                    int ix, iy;
                    double rad = (g_app.edit_thickness > 1 ? (double)g_app.edit_thickness : 2.0) * 0.5;
                    screen_to_img_clamped(x, y, &ix, &iy);
                    if (g_app.edit_tool == EDIT_TOOL_ERASER) {
                        img_edit_erase_stroke(&g_app.loaded, &g_app.edit_orig_img,
                                              g_app.edit_last_img.x, g_app.edit_last_img.y,
                                              ix, iy, rad * 1.6, rad * 1.6);
                    } else {
                        img_edit_draw_brush_stroke(&g_app.loaded, g_app.edit_last_img.x, g_app.edit_last_img.y,
                                                   ix, iy, g_app.edit_color, rad, rad, 100);
                    }
                    g_app.edit_last_img.x = ix;
                    g_app.edit_last_img.y = iy;
                    g_app.img_ver++;
                    rebuild_fx_buffer();
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }

        if (g_app.multi_dragging) {
            g_app.multi_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.gal_active && (g_app.gal_sb_dragging || g_app.gal_sz_dragging)) {
            int was_sz = g_app.gal_sz_dragging;
            g_app.gal_sb_dragging = 0;
            g_app.gal_sz_dragging = 0;
            ReleaseCapture();
            if (was_sz) {
                RECT rcg;
                GetClientRect(hwnd, &rcg);
                gal_schedule_prefetch(rcg.bottom - rcg.top);
                save_settings();
            }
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
                ? (g_app.filmstrip_enabled ? ((g_app.filmstrip_dock_zoom && g_app.strip_mouse_in) ? 210 : 150) : 92)
                : 56;
            int new_top = is_fitwin_image_only()
                        ? ((y < 24) ? 1 : 0)
                        : ((y < MODE_BAR_H + 16) ? 1 : 0);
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
                int hb, sh, sk, new_in;
                POINT pt_s = { x, y };
                wake_hud();
                hb = hit_test_hud(x, y);
                sh = hit_test_strip(x, y);
                sk = (!IsRectEmpty(&g_app.seek_bar_rect) && PtInRect(&g_app.seek_bar_rect, pt_s)) ? 1 : 0;
                new_in = (sh >= 0) ? 1 : 0;
                if (!was_vis || hb != g_app.hud_hover_btn || sh != g_app.strip_hover_slot || sk != g_app.seek_hover ||
                    new_in != g_app.strip_mouse_in || (new_in && g_app.filmstrip_dock_zoom && abs(x - g_app.strip_mouse_x) >= 2)) {
                    g_app.hud_hover_btn = hb;
                    g_app.strip_hover_slot = sh;
                    g_app.seek_hover = sk;
                    g_app.strip_mouse_in = new_in;
                    if (new_in) g_app.strip_mouse_x = x;
                    need_redraw = 1;
                }
            } else if (g_app.hud_hover_btn >= 0 || g_app.strip_hover_slot >= 0 || g_app.seek_hover || g_app.strip_mouse_in) {
                g_app.hud_hover_btn = -1;
                g_app.strip_hover_slot = -1;
                g_app.seek_hover = 0;
                g_app.strip_mouse_in = 0;
                need_redraw = 1;
            }
            if (need_redraw)
                InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_POINTERDOWN: {
        UINT32 pid = (UINT32)LOWORD(wParam);
        DWORD ptype = 0;
        if (pica_query_pointer_type(pid, &ptype)) {
            if (ptype == PICA_PT_TOUCH && g_app.pen_active)
                return 0; /* Palm rejection while stylus stroke is active */
            if (ptype == PICA_PT_PEN && g_app.has_image && !g_app.gal_active && !g_app.filer_active && !g_app.tour_active) {
                PicaPointerPenInfo pi;
                if (pica_query_pen_info(pid, &pi)) {
                    POINT pt = pi.pointerInfo.ptPixelLocation;
                    ScreenToClient(hwnd, &pt);
                    /* Let toolbar/mode-bar clicks fall through to normal click handling */
                    if (pt.y > MODE_BAR_H + 36 &&
                        !(g_app.tree_visible && pt.x < g_app.tree_width) &&
                        hit_test_hud(pt.x, pt.y) < 0 &&
                        (g_app.edit_cmp_active || g_app.edit_tool == EDIT_TOOL_PEN || g_app.edit_tool == EDIT_TOOL_ERASER)) {
                        int is_er = ((pi.penFlags & (PICA_PEN_FLAG_ERASER | PICA_PEN_FLAG_INVERTED)) != 0 ||
                                     g_app.edit_tool == EDIT_TOOL_ERASER) ? 1 : 0;
                        int ix, iy;
                        double r;
                        if (g_app.edit_tool == EDIT_TOOL_NONE)
                            edit_set_tool(is_er ? EDIT_TOOL_ERASER : EDIT_TOOL_PEN);
                        if (!g_app.edit_orig_img.bgr)
                            img_edit_clone(&g_app.loaded, &g_app.edit_orig_img);
                        screen_to_img_clamped(pt.x, pt.y, &ix, &iy);
                        edit_push_undo();
                        r = pica_pen_radius_from_pressure(&pi, is_er);
                        g_app.pen_active = 1;
                        g_app.pen_pointer_id = pid;
                        g_app.pen_is_eraser = is_er;
                        g_app.pen_last_r = r;
                        g_app.edit_last_img.x = ix;
                        g_app.edit_last_img.y = iy;
                        if (is_er)
                            img_edit_erase_stroke(&g_app.loaded, &g_app.edit_orig_img, ix, iy, ix, iy, r, r);
                        else
                            img_edit_draw_brush_stroke(&g_app.loaded, ix, iy, ix, iy, g_app.edit_color, r, r, 100);
                        g_app.img_ver++;
                        rebuild_fx_buffer();
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
            }
        }
        break;
    }

    case WM_POINTERUPDATE: {
        UINT32 pid = (UINT32)LOWORD(wParam);
        if (g_app.pen_active && pid == g_app.pen_pointer_id) {
            PicaPointerPenInfo pi;
            if (pica_query_pen_info(pid, &pi)) {
                POINT pt = pi.pointerInfo.ptPixelLocation;
                int ix, iy;
                double r;
                ScreenToClient(hwnd, &pt);
                screen_to_img_clamped(pt.x, pt.y, &ix, &iy);
                r = pica_pen_radius_from_pressure(&pi, g_app.pen_is_eraser);
                if (g_app.pen_is_eraser) {
                    img_edit_erase_stroke(&g_app.loaded, &g_app.edit_orig_img,
                                          g_app.edit_last_img.x, g_app.edit_last_img.y,
                                          ix, iy, g_app.pen_last_r, r);
                } else {
                    img_edit_draw_brush_stroke(&g_app.loaded, g_app.edit_last_img.x, g_app.edit_last_img.y,
                                               ix, iy, g_app.edit_color, g_app.pen_last_r, r, 100);
                }
                g_app.edit_last_img.x = ix;
                g_app.edit_last_img.y = iy;
                g_app.pen_last_r = r;
                g_app.img_ver++;
                rebuild_fx_buffer();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        break;
    }

    case WM_POINTERUP:
    case WM_POINTERCAPTURECHANGED: {
        UINT32 pid = (UINT32)LOWORD(wParam);
        if (g_app.pen_active && pid == g_app.pen_pointer_id) {
            g_app.pen_active = 0;
            g_app.pen_pointer_id = 0;
            edit_finish(NULL, 0);
            return 0;
        }
        break;
    }

    case WM_LBUTTONDOWN: {
        g_app.lbtn_wheel_used = 0;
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
        {
            POINT pt_tb = { x, y };
            int mt;
            if (!IsRectEmpty(&g_app.mode_tree_btn_rect) && PtInRect(&g_app.mode_tree_btn_rect, pt_tb)) {
                toggle_folder_tree(hwnd);
                return 0;
            }
            mt = hit_test_mode_tabs(x, y);
            if (mt >= 0) {
                switch_app_mode(hwnd, mt);
                return 0;
            }
        }
        if (g_app.arc_prompt_active) {
            POINT apt = { x, y };
            int dir = g_app.arc_prompt_dir;
            int oe  = g_app.arc_prompt_open_end;
            g_app.arc_prompt_active = 0;
            if (PtInRect(&g_app.arc_prompt_yes_rc, apt)) {
                open_adjacent_archive(dir, oe, 0);
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.help_overlay) {
            g_app.help_overlay = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (!g_app.filer_active && !g_app.tour_active && !g_app.edit_cmp_active && g_app.multi_count == 0) {
            if (basket_handle_lbuttondown(hwnd, x, y))
                return 0;
        }
        if (g_app.tree_visible) {
            POINT tpt = { x, y };
            if (abs(x - g_app.tree_width) <= 4) {
                g_app.tree_resizing = 1;
                SetCapture(hwnd);
                SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (x < g_app.tree_width) {
                if (PtInRect(&g_app.tree_btn_close, tpt)) {
                    toggle_folder_tree(hwnd);
                    return 0;
                }
                if (PtInRect(&g_app.tree_btn_sync, tpt)) {
                    tree_sync_to_current(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (!IsRectEmpty(&g_app.tree_sb_thumb) && PtInRect(&g_app.tree_sb_thumb, tpt)) {
                    g_app.tree_sb_dragging = 1;
                    g_app.tree_sb_drag_y0 = y;
                    g_app.tree_sb_scroll0 = g_app.tree_scroll_y;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (!IsRectEmpty(&g_app.tree_sb_track) && PtInRect(&g_app.tree_sb_track, tpt)) {
                    RECT rc_t;
                    int view_h, total_h;
                    GetClientRect(hwnd, &rc_t);
                    view_h = (rc_t.bottom - rc_t.top) - TREE_HEADER_H;
                    total_h = folder_tree_row_count(&g_app.ftree) * TREE_ROW_H + 8;
                    if (total_h > view_h && g_app.tree_sb_track.bottom > g_app.tree_sb_track.top) {
                        double frac = (double)(y - g_app.tree_sb_track.top) /
                                      (double)(g_app.tree_sb_track.bottom - g_app.tree_sb_track.top);
                        g_app.tree_scroll_y = (int)(frac * (double)(total_h - view_h));
                        tree_clamp_scroll(rc_t.bottom - rc_t.top);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    return 0;
                }
                {
                    int row = tree_hit_row(x, y);
                    if (row >= 0) {
                        const FolderTreeRow *r = folder_tree_get_row(&g_app.ftree, row);
                        if (r) {
                            int arrow_x0 = 6 + r->depth * 14;
                            if (r->has_children && x >= arrow_x0 - 4 && x <= arrow_x0 + 18) {
                                folder_tree_toggle(&g_app.ftree, row);
                                InvalidateRect(hwnd, NULL, FALSE);
                            } else {
                                open_folder_from_tree(hwnd, row);
                            }
                        }
                    }
                }
                return 0;
            }
        }
        if (g_app.filer_active) {
            RECT rc_f;
            wchar_t open_p[MAX_PATH * 2] = L"";
            int left_x = g_app.tree_visible ? g_app.tree_width : 0;
            int act;
            GetClientRect(hwnd, &rc_f);
            act = filer_on_lbuttondown(&g_app.filer, hwnd, x, y, left_x, MODE_BAR_H,
                                       rc_f.right - rc_f.left, rc_f.bottom - rc_f.top,
                                       open_p, MAX_PATH * 2);
            if (g_app.tree_visible && filer_is_item_at(&g_app.filer, x, y)) {
                g_app.filer_drag_pending = 1;
                g_app.filer_drag_pt0.x = x;
                g_app.filer_drag_pt0.y = y;
            }
            if (g_app.filer.status_msg[0])
                show_toast(g_app.filer.status_msg);
            if (act == FILER_ACT_TOGGLE_TREE) {
                toggle_folder_tree(hwnd);
            } else if (act == FILER_ACT_OPEN_VIEW && open_p[0]) {
                g_app.filer_active = 0;
                g_app.return_to_filer = 1;
                open_path_or_list(open_p);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (act == FILER_ACT_REDRAW) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE) {
            POINT ept = { x, y };
            int i;
            for (i = 0; i < 18; i++) {
                if (PtInRect(&g_app.edit_cmp_btns[i], ept)) {
                    edit_cmp_handle_btn(hwnd, i);
                    return 0;
                }
            }
            return 0;
        }
        if (g_app.multi_count > 0) {
            POINT mpt = { x, y };
            int i;
            g_app.multi_short_fit_pending = 0;
            if (g_app.multi_short_fit_active) {
                g_app.multi_short_fit_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            for (i = 0; i < g_app.multi_count; i++) {
                if (PtInRect(&g_app.multi_lock_rects[i], mpt)) {
                    g_app.multi_lock[i] = !g_app.multi_lock[i];
                    g_app.multi_focus = i;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (PtInRect(&g_app.multi_rects[i], mpt)) {
                    g_app.multi_focus = i;
                    if (GetKeyState(VK_SHIFT) & 0x8000) {
                        g_app.multi_zoom_100 = !g_app.multi_zoom_100;
                        g_app.multi_zoom = 1.0;
                        g_app.multi_pan_x = 0.0;
                        g_app.multi_pan_y = 0.0;
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    if (g_app.multi_zoom_100) {
                        g_app.multi_dragging = 1;
                        g_app.multi_drag_start.x = x;
                        g_app.multi_drag_start.y = y;
                        g_app.multi_pan_x0 = g_app.multi_pan_x;
                        g_app.multi_pan_y0 = g_app.multi_pan_y;
                        SetCapture(hwnd);
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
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
                POINT cpt = { x, y };
                int si, m;
                /* Check DIBAS32 Trimming Sub-Bar buttons first */
                for (si = 0; si < 7; si++) {
                    if (PtInRect(&g_app.crop_sub_rects[si], cpt)) {
                        if (si == 0) g_app.crop_show_corners = !g_app.crop_show_corners;
                        else if (si == 1) {
                            g_app.crop_lock_aspect = !g_app.crop_lock_aspect;
                            if (g_app.crop_lock_aspect && abs(g_app.crop_y1 - g_app.crop_y0) > 0)
                                g_app.crop_aspect_ratio = (double)abs(g_app.crop_x1 - g_app.crop_x0) / (double)abs(g_app.crop_y1 - g_app.crop_y0);
                        } else if (si == 2) {
                            g_app.crop_lock_center = !g_app.crop_lock_center;
                        } else if (si == 3) {
                            POINT mp = { g_app.crop_sub_rects[si].left, g_app.crop_sub_rects[si].bottom };
                            ClientToScreen(hwnd, &mp);
                            crop_show_preset_menu(hwnd, mp.x, mp.y);
                            return 0;
                        } else if (si == 4) {
                            crop_open_rect_dialog(hwnd);
                            return 0;
                        } else if (si == 5) {
                            edit_commit_crop();
                            return 0;
                        } else if (si == 6) {
                            g_app.edit_tool = EDIT_TOOL_NONE;
                            g_app.crop_drag_mode = 0;
                            g_app.crop_angle_deg = 0.0;
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }

                m = hit_test_crop_handle(x, y);
                if (g_app.crop_x0 > g_app.crop_x1) { int t = g_app.crop_x0; g_app.crop_x0 = g_app.crop_x1; g_app.crop_x1 = t; }
                if (g_app.crop_y0 > g_app.crop_y1) { int t = g_app.crop_y0; g_app.crop_y0 = g_app.crop_y1; g_app.crop_y1 = t; }
                if ((GetKeyState(VK_CONTROL) & 0x8000) && m != 2) {
                    int cl, ct, cr, cb;
                    double scx, scy;
                    img_to_screen_pt(g_app.crop_x0, g_app.crop_y0, &cl, &ct);
                    img_to_screen_pt(g_app.crop_x1, g_app.crop_y1, &cr, &cb);
                    scx = ((double)cl + (double)cr) * 0.5;
                    scy = ((double)ct + (double)cb) * 0.5;
                    g_app.crop_drag_mode = 20;
                    g_app.crop_orig_angle = g_app.crop_angle_deg;
                    g_app.crop_rot_ang0 = atan2((double)y - scy, (double)x - scx) * (180.0 / 3.14159265358979323846);
                } else {
                    g_app.crop_drag_mode = m;
                    g_app.edit_p0.x = x; g_app.edit_p0.y = y;
                    g_app.crop_orig_x0 = g_app.crop_x0; g_app.crop_orig_y0 = g_app.crop_y0;
                    g_app.crop_orig_x1 = g_app.crop_x1; g_app.crop_orig_y1 = g_app.crop_y1;
                    if (m == 2) {
                        int ix, iy;
                        screen_to_img_clamped(x, y, &ix, &iy);
                        g_app.crop_orig_x0 = ix; g_app.crop_orig_y0 = iy;
                        g_app.crop_x0 = ix; g_app.crop_y0 = iy;
                        g_app.crop_x1 = ix; g_app.crop_y1 = iy;
                    }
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
                int ix, iy, ok;
                wchar_t txt[256];
                screen_to_img_clamped(x, y, &ix, &iy);
                modal_begin(hwnd);
                ok = img_edit_text_dialog(hwnd, txt, 256, &g_app.edit_font_px);
                modal_end(hwnd);
                if (ok) {
                    edit_push_undo();
                    img_edit_draw_text(&g_app.loaded, ix, iy, txt, g_app.edit_color, g_app.edit_font_px);
                    edit_finish(L"\u6587\u5B57\u3092\u8FFD\u52A0\u3057\u307E\u3057\u305F (Ctrl+Z\u3067\u623B\u3059)", 0);
                }
                return 0;
            }
            if (g_app.edit_tool == EDIT_TOOL_LINE || g_app.edit_tool == EDIT_TOOL_ARROW ||
                g_app.edit_tool == EDIT_TOOL_PEN || g_app.edit_tool == EDIT_TOOL_ERASER ||
                g_app.edit_tool == EDIT_TOOL_FILL_RECT || g_app.edit_tool == EDIT_TOOL_MOSAIC) {
                g_app.edit_dragging = 1;
                g_app.edit_p0.x = x; g_app.edit_p0.y = y;
                g_app.edit_p1.x = x; g_app.edit_p1.y = y;
                if (g_app.edit_tool == EDIT_TOOL_PEN || g_app.edit_tool == EDIT_TOOL_ERASER) {
                    int ix, iy;
                    double rad = (g_app.edit_thickness > 1 ? (double)g_app.edit_thickness : 2.0) * 0.5;
                    screen_to_img_clamped(x, y, &ix, &iy);
                    edit_push_undo();
                    g_app.edit_last_img.x = ix;
                    g_app.edit_last_img.y = iy;
                    if (g_app.edit_tool == EDIT_TOOL_ERASER)
                        img_edit_erase_stroke(&g_app.loaded, &g_app.edit_orig_img, ix, iy, ix, iy, rad * 1.6, rad * 1.6);
                    else
                        img_edit_draw_brush_stroke(&g_app.loaded, ix, iy, ix, iy, g_app.edit_color, rad, rad, 100);
                    g_app.img_ver++;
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
            if (!IsRectEmpty(&g_app.gal_tree_btn_rect) && PtInRect(&g_app.gal_tree_btn_rect, pt_g)) {
                toggle_folder_tree(hwnd);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_mode_btn_rect) && PtInRect(&g_app.gal_mode_btn_rect, pt_g)) {
                g_app.gal_tile_mode = !g_app.gal_tile_mode;
                save_settings();
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (!IsRectEmpty(&g_app.gal_rate_btn_rect) && PtInRect(&g_app.gal_rate_btn_rect, pt_g)) {
                g_app.gal_min_rating = (g_app.gal_min_rating + 1) % 6;
                if (g_app.gal_min_rating > 0 && !gal_ratings_all_loaded()) {
                    gal_start_rating_scan(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    g_app.gal_layout_dirty = 1;
                    g_app.gal_scroll_y = 0;
                    gal_rebuild_layout(rc_g.right - rc_g.left);
                    gal_clamp_scroll(rc_g.bottom - rc_g.top);
                    gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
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
            if (!IsRectEmpty(&g_app.tour_sort_rect) && PtInRect(&g_app.tour_sort_rect, pt)) {
                POINT sp = { g_app.tour_sort_rect.left, g_app.tour_sort_rect.bottom };
                ClientToScreen(hwnd, &sp);
                show_sort_popup_menu(hwnd, sp.x, sp.y);
                return 0;
            }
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
        g_app.drag_is_touch = is_touch_mouse_event();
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
        if (g_app.lbtn_wheel_used) {
            g_app.lbtn_wheel_used = 0;
            g_app.dragging = 0;
            g_app.drag_mode = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.tree_resizing || g_app.tree_sb_dragging) {
            g_app.tree_resizing = 0;
            g_app.tree_sb_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.multi_dragging) {
            g_app.multi_dragging = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        g_app.filer_drag_pending = 0;
        if (g_app.filer_dragging_to_tree) {
            int row = g_app.filer_drag_tree_row;
            int is_move = !(GetKeyState(VK_CONTROL) & 0x8000);
            g_app.filer_dragging_to_tree = 0;
            g_app.filer_drag_tree_row = -1;
            ReleaseCapture();
            if (row >= 0) {
                const FolderTreeRow *tr = folder_tree_get_row(&g_app.ftree, row);
                if (tr && tr->path && tr->path[0]) {
                    filer_copy_or_move_to_dir(&g_app.filer, hwnd, tr->path, is_move);
                    if (g_app.filer.status_msg[0])
                        show_toast(g_app.filer.status_msg);
                }
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.filer_active && g_app.filer.dragging_split) {
            filer_on_lbuttonup(&g_app.filer);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.gal_active && (g_app.gal_sb_dragging || g_app.gal_sz_dragging)) {
            int was_sz = g_app.gal_sz_dragging;
            g_app.gal_sb_dragging = 0;
            g_app.gal_sz_dragging = 0;
            ReleaseCapture();
            if (was_sz) {
                RECT rcg;
                GetClientRect(hwnd, &rcg);
                gal_schedule_prefetch(rcg.bottom - rcg.top);
                save_settings();
            }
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
            } else if (g_app.edit_tool == EDIT_TOOL_ARROW) {
                edit_push_undo();
                img_edit_draw_arrow(&g_app.loaded, ix0, iy0, ix1, iy1, g_app.edit_color, g_app.edit_thickness);
                edit_finish(NULL, 0);
            } else if (g_app.edit_tool == EDIT_TOOL_FILL_RECT) {
                edit_push_undo();
                img_edit_fill_rect(&g_app.loaded, ix0, iy0, ix1, iy1, g_app.edit_color);
                edit_finish(NULL, 0);
            } else if (g_app.edit_tool == EDIT_TOOL_MOSAIC) {
                int blk = g_app.edit_thickness + 8;
                if (g_app.edit_thickness >= 14) blk = g_app.edit_thickness + 12;
                edit_push_undo();
                img_edit_mosaic_rect(&g_app.loaded, ix0, iy0, ix1, iy1, blk);
                edit_finish(NULL, 0);
            } else if (g_app.edit_tool == EDIT_TOOL_PEN || g_app.edit_tool == EDIT_TOOL_ERASER) {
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
            int was_touch = g_app.drag_is_touch;
            g_app.dragging = 0;
            g_app.drag_mode = 0;
            g_app.drag_is_touch = 0;
            ReleaseCapture();

            if (mode == 2 && moved) {
                if (was_touch) {
                    int tdx = x - g_app.drag_start.x;
                    int tdy = y - g_app.drag_start.y;
                    if (abs(tdx) >= 50 && abs(tdx) > abs(tdy)) {
                        int step = (tdx > 0) ? (g_app.manga_rtl ? 1 : -1) : (g_app.manga_rtl ? -1 : 1);
                        navigate_dir(step);
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                zoom_to_screen_rect(g_app.drag_start.x, g_app.drag_start.y, x, y);
                return 0;
            }
            InvalidateRect(hwnd, NULL, FALSE);

            /* Touch zone-tap navigation (left 25% / right 25% page turn, center 50% toggle HUD) */
            if (!moved && was_touch && g_app.has_image) {
                RECT rc_t;
                int cw_t, ox_t, rx_t;
                GetClientRect(hwnd, &rc_t);
                ox_t = g_app.tree_visible ? g_app.tree_width : 0;
                cw_t = (rc_t.right - rc_t.left) - ox_t;
                rx_t = x - ox_t;
                if (cw_t > 0 && rx_t >= 0) {
                    if (rx_t < cw_t / 4) {
                        navigate_dir(g_app.manga_rtl ? 1 : -1);
                    } else if (rx_t > (cw_t * 3) / 4) {
                        navigate_dir(g_app.manga_rtl ? -1 : 1);
                    } else {
                        g_app.hud_visible = !g_app.hud_visible;
                        if (g_app.hud_visible) wake_hud();
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }

            /* Clicking empty dark backdrop closes viewer (mouse only) */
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
        if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE) {
            g_app.edit_cmp_loupe = 1;
            g_app.edit_cmp_loupe_src = 2;
            g_app.edit_cmp_loupe_x = x;
            g_app.edit_cmp_loupe_y = y;
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.tour_active) {
            SetCapture(hwnd);
            tour_loupe_begin(2, x, y);
            return 0;
        }
        if (!g_app.filer_active && !g_app.edit_cmp_active && g_app.multi_count == 0) {
            if (basket_handle_rbuttondown(hwnd, x, y))
                return 0;
        }
        g_app.rbtn_wheel_used = 0;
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
        if (g_app.tree_visible && x < g_app.tree_width) {
            int row = tree_hit_row(x, y);
            if (row >= 0) {
                folder_tree_toggle(&g_app.ftree, row);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.filer_active) {
            RECT rc_f;
            wchar_t open_p[MAX_PATH * 2] = L"";
            int left_x = g_app.tree_visible ? g_app.tree_width : 0;
            int act;
            GetClientRect(hwnd, &rc_f);
            act = filer_on_lbuttondblclk(&g_app.filer, hwnd, x, y, left_x, MODE_BAR_H,
                                         rc_f.right - rc_f.left, rc_f.bottom - rc_f.top,
                                         open_p, MAX_PATH * 2);
            if (act == FILER_ACT_OPEN_VIEW && open_p[0]) {
                g_app.filer_active = 0;
                g_app.return_to_filer = 1;
                open_path_or_list(open_p);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (act == FILER_ACT_REDRAW) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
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

    case WM_MBUTTONDOWN: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (g_app.gal_active) {
            int pos = gal_hit_test(x, y);
            if (pos >= 0 && pos < g_app.gal_tile_cnt) {
                g_app.gal_focus = pos;
                gal_open_pos_fitwin(pos);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.tour_active) {
            tour_reset_view();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        toggle_fit_100();
        return 0;
    }

    case WM_RBUTTONUP: {
        int x = (short)LOWORD(lParam);
        int y = (short)HIWORD(lParam);
        if (g_app.edit_cmp_active && g_app.edit_cmp_loupe && g_app.edit_cmp_loupe_src == 2) {
            g_app.edit_cmp_loupe = 0;
            g_app.edit_cmp_loupe_src = 0;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.tour_active && g_app.tour_loupe_active && g_app.tour_loupe_src == 2) {
            ReleaseCapture();
            tour_loupe_end(2);
            return 0;
        }
        if (!g_app.filer_active && !g_app.edit_cmp_active && g_app.multi_count == 0 && g_app.basket_visible) {
            POINT bpt = { x, y };
            if (PtInRect(&g_app.basket_bar_rect, bpt))
                return 0;
        }
        if (g_app.rbtn_wheel_used) {
            g_app.rbtn_wheel_used = 0;
            if (g_app.dragging && g_app.drag_mode == 3) {
                g_app.dragging = 0;
                g_app.drag_mode = 0;
                ReleaseCapture();
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.dragging && g_app.drag_mode == 3) {
            int moved = g_app.drag_moved;
            int dx_z = abs(x - g_app.drag_start.x);
            int dy_z = abs(y - g_app.drag_start.y);
            g_app.dragging = 0;
            g_app.drag_mode = 0;
            g_app.drag_moved = 0;
            ReleaseCapture();
            if (moved && dx_z >= 8 && dy_z >= 8) {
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
            if (g_app.filer_active && !(g_app.tree_visible && x < g_app.tree_width)) {
                if (filer_select_at(&g_app.filer, x, y))
                    InvalidateRect(hwnd, NULL, FALSE);
            }
            if (g_app.gal_active) {
                int pos = gal_hit_test(x, y);
                if (pos >= 0 && pos < g_app.gal_tile_cnt) {
                    g_app.gal_focus = pos;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            {
                POINT pt = { x, y };
                ClientToScreen(hwnd, &pt);
                g_app.ctx_cx = x;
                g_app.ctx_cy = y;
                if (GetKeyState(VK_SHIFT) & 0x8000) {
                    show_windows_shell_menu(hwnd, pt.x, pt.y, x, y);
                } else {
                    show_context_menu(hwnd, pt.x, pt.y);
                }
            }
        }
        return 0;
    }

    case WM_MOUSEWHEEL: {
        POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        ScreenToClient(hwnd, &pt);
        if (g_app.tree_visible && pt.x >= 0 && pt.x < g_app.tree_width) {
            RECT rc_t;
            GetClientRect(hwnd, &rc_t);
            g_app.tree_scroll_y += (delta > 0) ? -(TREE_ROW_H * 3) : (TREE_ROW_H * 3);
            tree_clamp_scroll(rc_t.bottom - rc_t.top);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (!g_app.filer_active && !g_app.tour_active && !g_app.edit_cmp_active && g_app.multi_count == 0) {
            if (basket_handle_wheel(hwnd, pt.x, pt.y, delta))
                return 0;
        }
        if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE && g_app.edit_cmp_loupe) {
            g_app.tour_loupe_pct += (delta > 0) ? 25 : -25;
            if (g_app.tour_loupe_pct < 50) g_app.tour_loupe_pct = 50;
            if (g_app.tour_loupe_pct > 400) g_app.tour_loupe_pct = 400;
            save_settings();
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.multi_count > 0) {
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                g_app.multi_zoom_100 = 1;
                g_app.multi_zoom *= (delta > 0) ? 1.25 : (1.0 / 1.25);
                if (g_app.multi_zoom < 0.25) g_app.multi_zoom = 0.25;
                if (g_app.multi_zoom > 8.0) g_app.multi_zoom = 8.0;
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                multi_step(delta > 0 ? -1 : 1);
            }
            return 0;
        }
        if (g_app.filer_active) {
            RECT rc_f;
            GetClientRect(hwnd, &rc_f);
            if (filer_on_mousewheel(&g_app.filer, pt.x, pt.y, delta, MODE_BAR_H, rc_f.bottom - rc_f.top))
                InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.gal_active) {
            RECT rc_g;
            GetClientRect(hwnd, &rc_g);
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                g_app.gal_row_h += (delta > 0) ? 24 : -24;
                if (g_app.gal_row_h < GAL_ROW_H_MIN) g_app.gal_row_h = GAL_ROW_H_MIN;
                if (g_app.gal_row_h > GAL_ROW_H_MAX) g_app.gal_row_h = GAL_ROW_H_MAX;
                save_settings();
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
            } else {
                int step = (g_app.gal_row_h * 2) / 3;
                if (step < 72) step = 72;
                g_app.gal_scroll_y += (delta > 0) ? -step : step;
                g_app.gal_scrolling = 1;
                g_app.gal_last_scroll_ms = now_ms();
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
        if (g_app.arc_prompt_active) {
            int wheel_dir = (delta < 0) ? 1 : -1;
            if (GetTickCount64() - g_app.arc_prompt_tick < 180)
                return 0;
            if (wheel_dir == g_app.arc_prompt_dir) {
                int dir = g_app.arc_prompt_dir;
                int oe  = g_app.arc_prompt_open_end;
                g_app.arc_prompt_active = 0;
                open_adjacent_archive(dir, oe, 0);
            } else {
                g_app.arc_prompt_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        /* Wheel controls:
         * - Ctrl + wheel or Left-button + wheel anywhere -> prev / next image
         * - Plain wheel over filmstrip / HUD bar -> prev / next image
         * - Plain wheel over image / backdrop -> zoom at cursor */
        {
            int lbtn = (LOWORD(wParam) & MK_LBUTTON) ? 1 : 0;
            int ctrl = ((LOWORD(wParam) & MK_CONTROL) || (GetKeyState(VK_CONTROL) & 0x8000)) ? 1 : 0;
            if (lbtn || ctrl) {
                if (lbtn) {
                    g_app.lbtn_wheel_used = 1;
                    if (g_app.dragging) {
                        g_app.dragging = 0;
                        g_app.drag_mode = 0;
                        ReleaseCapture();
                    }
                }
                if (delta > 0) navigate_dir(-1);
                else if (delta < 0) navigate_dir(1);
            } else if (g_app.hud_visible && g_app.filmstrip_enabled &&
                       (PtInRect(&g_app.strip_area_rect, pt) || PtInRect(&g_app.hud_bar_rect, pt))) {
                if (delta > 0) navigate_dir(-1);
                else if (delta < 0) navigate_dir(1);
                wake_hud();
            } else {
                if (delta > 0) zoom_at_point(pt.x, pt.y, 1.18);
                else if (delta < 0) zoom_at_point(pt.x, pt.y, 1.0 / 1.18);
            }
        }
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_SORT_NAME:   set_sort(SORT_NAME, 1); break;
        case IDM_SORT_DATE:   set_sort(SORT_DATE, 1); break;
        case IDM_SORT_SIZE:   set_sort(SORT_SIZE, 1); break;
        case IDM_SORT_RANDOM: set_sort(SORT_RANDOM, 0); break;
        case IDM_SORT_DESC:   set_sort(cur_sort_mode(), 1); break;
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
        case IDM_COVER_SINGLE:
            g_app.cover_single_page = !g_app.cover_single_page;
            save_settings();
            if (g_app.has_image && g_app.cur_path[0])
                load_image_file(g_app.cur_path, 0);
            show_toast(g_app.cover_single_page ? L_(L"\u8868\u7D19(1\u679A\u76EE)\u3092\u5358\u72EC\u8868\u793A ON", L"Single-Page Cover ON")
                                               : L_(L"\u8868\u7D19(1\u679A\u76EE)\u3092\u5358\u72EC\u8868\u793A OFF", L"Single-Page Cover OFF"));
            break;
        case IDM_SPREAD_SHIFT:
            navigate_dir_ex(1, 1);
            break;
        case IDM_MANGA_RTL:
            g_app.manga_rtl = !g_app.manga_rtl;
            save_settings();
            if (g_app.has_image && g_app.spread_mode) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.manga_rtl ? L"\u53F3\u7DB4\u3058 (\u65E5\u672C\u6F2B\u753B\u9806)" : L"\u5DE6\u7DB4\u3058");
            break;
        case IDM_AUTO_TRIM:
            g_app.auto_trim_margins = !g_app.auto_trim_margins;
            save_settings();
            if (g_app.has_image) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.auto_trim_margins
                ? L"\u4F59\u767D\u3092\u81EA\u52D5\u30AB\u30C3\u30C8 (\u8868\u793A\u306E\u307F) ON"
                : L"\u4F59\u767D\u3092\u81EA\u52D5\u30AB\u30C3\u30C8 OFF");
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
            if (g_app.tour_active) { tour_exit_and_sync(); InvalidateRect(hwnd, NULL, FALSE); }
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
        case IDM_RATE_0:
        case IDM_RATE_1:
        case IDM_RATE_2:
        case IDM_RATE_3:
        case IDM_RATE_4:
        case IDM_RATE_5: {
            int r = LOWORD(wParam) - IDM_RATE_0;
            const wchar_t *p = get_real_current_path();
            if (!p || !p[0] || g_app.zip_arc) {
                show_toast(L_(L"\u66F8\u5EAB\u5185\u306E\u753B\u50CF\u306B\u306F XMP \u30EC\u30FC\u30C6\u30A3\u30F3\u30B0\u3092\u66F8\u304D\u8FBC\u3081\u307E\u305B\u3093",
                              L"Cannot write XMP rating inside archive"));
            } else if (xmp_write_rating(p, r)) {
                wchar_t stars[8], msg[96];
                g_app.cur_rating = r;
                if (g_app.dir_entries && g_app.dir_index >= 0 && g_app.dir_index < g_app.dir_count)
                    g_app.dir_entries[g_app.dir_index].rating_val = (uint8_t)(r + 1);
                update_title();
                xmp_format_stars(r, stars, 8);
                _snwprintf(msg, 95, L"XMP %ls: %ls (%d/5)",
                           L_(L"\u30EC\u30FC\u30C6\u30A3\u30F3\u30B0", L"Rating"), stars, r);
                msg[95] = L'\0';
                show_toast(msg);
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                show_toast(L_(L"XMP \u30EC\u30FC\u30C6\u30A3\u30F3\u30B0\u306E\u66F8\u304D\u8FBC\u307F\u306B\u5931\u6557\u3057\u307E\u3057\u305F",
                              L"Failed to write XMP rating"));
            }
            break;
        }
        case IDM_REVEAL_EXP: reveal_in_explorer(); break;
        case IDM_OPEN_SHELL: open_with_shell(); break;
        case IDM_SHELL_CTXMENU:
            show_windows_shell_menu(hwnd, g_app.ctx_sx, g_app.ctx_sy, g_app.ctx_cx, g_app.ctx_cy);
            break;
        case IDM_EXT_APP1:   launch_external_app(0); break;
        case IDM_EXT_APP2:   launch_external_app(1); break;
        case IDM_EXT_APP3:   launch_external_app(2); break;
        case IDM_FOLDER_TREE:
            toggle_folder_tree(hwnd);
            break;
        case IDM_MULTI_CMP:
            multi_cycle_layout();
            break;
        case IDM_SLIDESHOW:
            toggle_slideshow(hwnd);
            break;
        case IDM_WATCH_DIR:
            g_app.watch_enabled = !g_app.watch_enabled;
            save_settings();
            watch_update_for_current();
            show_toast(g_app.watch_enabled ? L"\u65B0\u898F\u753B\u50CF\u306E\u81EA\u52D5\u76E3\u8996 ON"
                                           : L"\u65B0\u898F\u753B\u50CF\u306E\u81EA\u52D5\u76E3\u8996 OFF");
            break;
        case IDM_CROP_AR_1_1:       crop_apply_aspect_preset(1.0); break;
        case IDM_CROP_AR_3_2:       crop_apply_aspect_preset(3.0 / 2.0); break;
        case IDM_CROP_AR_4_3:       crop_apply_aspect_preset(4.0 / 3.0); break;
        case IDM_CROP_AR_16_9:      crop_apply_aspect_preset(16.0 / 9.0); break;
        case IDM_CROP_AR_2_3:       crop_apply_aspect_preset(2.0 / 3.0); break;
        case IDM_CROP_AR_9_16:      crop_apply_aspect_preset(9.0 / 16.0); break;
        case IDM_CROP_SZ_640x400:   crop_apply_size_preset(640, 400); break;
        case IDM_CROP_SZ_640x480:   crop_apply_size_preset(640, 480); break;
        case IDM_CROP_SZ_800x600:   crop_apply_size_preset(800, 600); break;
        case IDM_CROP_SZ_1280x720:  crop_apply_size_preset(1280, 720); break;
        case IDM_CROP_SZ_1920x1080: crop_apply_size_preset(1920, 1080); break;
        case IDM_BATCH_AUTOLEVEL:   batch_apply_auto_levels(hwnd); break;
        case IDM_FIND_SIMILAR:      find_similar_images(hwnd); break;
        case IDM_SEARCH_EXIF:       search_exif_text_dialog(hwnd); break;
        case IDM_SEARCH_COLOR:      search_by_color_dialog(hwnd); break;
        case IDM_BATCH_THUMBS:      batch_generate_thumbs(hwnd); break;
        case IDM_FOLDER_DFS_NEXT:   step_folder_dfs(hwnd, +1); break;
        case IDM_FOLDER_DFS_PREV:   step_folder_dfs(hwnd, -1); break;
        case IDM_HIST_MODE:
            g_app.hist_mode = !g_app.hist_mode;
            g_app.info_overlay = 1;
            show_toast(g_app.hist_mode
                ? L_(L"RGB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0: 3\u6BB5\u30D1\u30EC\u30FC\u30C9\u8868\u793A", L"RGB Histogram: 3-Row Parade")
                : L_(L"RGB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0: \u91CD\u306D\u63CF\u304D\u8868\u793A", L"RGB Histogram: Blended Overlay"));
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_BASKET_TOGGLE:
            g_app.basket_visible = !g_app.basket_visible;
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_BASKET_ADD:        basket_add_selected_or_current(hwnd); break;
        case IDM_BASKET_OPEN:       basket_open_as_list(hwnd); break;
        case IDM_BASKET_SAVE:       basket_save_list_dialog(hwnd); break;
        case IDM_BASKET_LOAD:       basket_load_list_dialog(hwnd); break;
        case IDM_BASKET_CLEAR:      basket_clear(hwnd); break;
        case IDM_SAVE_LIST:         save_current_list_dialog(hwnd); break;
        case IDM_SAVE_SEL_LIST:     save_selected_list_dialog(hwnd); break;
        case IDM_VIEW_MODE:         switch_app_mode(hwnd, APP_MODE_VIEW); break;
        case IDM_BOOK_MODE:         switch_app_mode(hwnd, APP_MODE_BOOK); break;
        case IDM_SELECT_MODE:       switch_app_mode(hwnd, APP_MODE_SELECT); break;
        case IDM_EDIT_MODE:         switch_app_mode(hwnd, APP_MODE_EDIT); break;
        case IDM_FILER_MODE:        switch_app_mode(hwnd, APP_MODE_FILER); break;
        case IDM_FILER_COPY:
        case IDM_FILER_MOVE:
        case IDM_FILER_DEL:
        case IDM_FILER_REN:
        case IDM_FILER_MKDIR:
        case IDM_FILER_LOGDISK:
        case IDM_FILER_ATTRIB:
        case IDM_FILER_FILTER:
        case IDM_FILER_SORT:
        case IDM_FILER_REFRESH:
        case IDM_FILER_PAIR:
        case IDM_FILER_SWAP:
            if (g_app.filer_active) {
                WPARAM fvk = 0;
                switch (LOWORD(wParam)) {
                case IDM_FILER_COPY:    fvk = 'C'; break;
                case IDM_FILER_MOVE:    fvk = 'M'; break;
                case IDM_FILER_DEL:     fvk = 'D'; break;
                case IDM_FILER_REN:     fvk = 'R'; break;
                case IDM_FILER_MKDIR:   fvk = 'K'; break;
                case IDM_FILER_LOGDISK: fvk = 'L'; break;
                case IDM_FILER_ATTRIB:  fvk = 'A'; break;
                case IDM_FILER_FILTER:  fvk = 'F'; break;
                case IDM_FILER_SORT:    fvk = 'S'; break;
                case IDM_FILER_REFRESH: fvk = VK_F5; break;
                case IDM_FILER_SWAP:    fvk = VK_TAB; break;
                case IDM_FILER_PAIR:
                    SendMessageW(hwnd, WM_LBUTTONDOWN, 0,
                                 MAKELPARAM((g_app.filer.rc_pair_btn.left + g_app.filer.rc_pair_btn.right) / 2,
                                            (g_app.filer.rc_pair_btn.top + g_app.filer.rc_pair_btn.bottom) / 2));
                    break;
                }
                if (fvk) {
                    wchar_t op[MAX_PATH * 2] = L"";
                    int act = filer_on_keydown(&g_app.filer, hwnd, fvk, op, MAX_PATH * 2);
                    if (g_app.filer.status_msg[0]) show_toast(g_app.filer.status_msg);
                    if (act == FILER_ACT_REDRAW) InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            break;
        case IDM_GAL_OPEN_FITWIN:
            if (g_app.gal_active)
                gal_open_pos_fitwin(g_app.gal_focus);
            break;
        case IDM_TOPMOST:
            g_app.always_on_top = !g_app.always_on_top;
            SetWindowPos(hwnd, g_app.always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                         0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            show_toast(g_app.always_on_top ? L"\u6700\u524D\u9762\u56FA\u5B9A ON" : L"\u6700\u524D\u9762\u56FA\u5B9A OFF");
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_FITWIN_TOPMOST:
            g_app.fitwin_topmost = !g_app.fitwin_topmost;
            save_settings();
            if (g_app.fit_window_to_image) {
                g_app.always_on_top = g_app.fitwin_topmost;
                SetWindowPos(hwnd, g_app.always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                             0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            show_toast(g_app.fitwin_topmost
                ? L"-fitwin \u6700\u524D\u9762\u56FA\u5B9A ON"
                : L"-fitwin \u6700\u524D\u9762\u56FA\u5B9A OFF");
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_SEEKBAR_VIEW:
            g_app.seekbar_in_view = !g_app.seekbar_in_view;
            save_settings();
            wake_hud();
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
        case IDM_STRIP_DOCK:
            g_app.filmstrip_dock_zoom = !g_app.filmstrip_dock_zoom;
            save_settings();
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_BACKDROP:
            cycle_backdrop_mode(hwnd);
            break;
        case IDM_WINDOWED:
            g_app.windowed_mode = !g_app.windowed_mode;
            save_settings();
            apply_window_mode(hwnd);
            break;
        case IDM_FIT_WIN_IMG:
            g_app.fit_window_to_image = !g_app.fit_window_to_image;
            if (g_app.fit_window_to_image) g_app.windowed_mode = 1;
            save_settings();
            apply_window_mode(hwnd);
            show_toast(g_app.fit_window_to_image ? L"\u753B\u50CF\u306B\u7A93\u30B5\u30A4\u30BA\u3092\u5408\u308F\u305B\u308B ON"
                                                 : L"\u753B\u50CF\u306B\u7A93\u30B5\u30A4\u30BA\u3092\u5408\u308F\u305B\u308B OFF");
            break;
        case IDM_NEXT_MONITOR:
            move_window_to_next_monitor(hwnd);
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
        case IDM_HELP_HTML:
            g_app.help_overlay = 0;
            open_html_help(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_EXIT:      PostMessageW(hwnd, WM_CLOSE, 0, 0); break;
        }
        return 0;

    case WM_CHAR:
        if (g_app.filer_active && g_app.filer.isearch_active) {
            if (filer_on_char(&g_app.filer, hwnd, (wchar_t)wParam) == FILER_ACT_REDRAW)
                InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        break;

    case WM_KEYDOWN:
        /* Drop stale/buffered nav key repeats (Right/Left/Space/Back/PgUp/PgDn) without synthetic timer */
        if (is_nav_repeat_key(wParam) && !InSendMessage()) {
            DWORD msg_tick = (DWORD)GetMessageTime();
            /* 1. Drop any stale keydown timestamped at or before the last WM_KEYUP */
            if (g_app.nav_keyup_valid && (LONG)(msg_tick - g_app.nav_keyup_tick) <= 0) {
                flush_nav_keydown_queue(hwnd, wParam);
                return 0;
            }
            /* 2. Drop OS auto-repeat if key is no longer physically pressed,
                  or if its WM_KEYUP is already waiting in the queue */
            if ((lParam & 0x40000000) &&
                (!(GetAsyncKeyState((int)wParam) & 0x8000) || nav_keyup_pending(hwnd, wParam))) {
                flush_nav_keydown_queue(hwnd, wParam);
                return 0;
            }
        }
        if ((GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) {
            if (wParam == '1') { switch_app_mode(hwnd, APP_MODE_VIEW); return 0; }
            if (wParam == '2') { switch_app_mode(hwnd, APP_MODE_GALLERY); return 0; }
            if (wParam == '3') { switch_app_mode(hwnd, APP_MODE_BOOK); return 0; }
            if (wParam == '4') { switch_app_mode(hwnd, APP_MODE_EDIT); return 0; }
            if (wParam == '5') { switch_app_mode(hwnd, APP_MODE_SELECT); return 0; }
            if (wParam == '6') { switch_app_mode(hwnd, APP_MODE_FILER); return 0; }
            if (wParam == VK_DOWN) { step_folder_dfs(hwnd, +1); return 0; }
            if (wParam == VK_UP)   { step_folder_dfs(hwnd, -1); return 0; }
            if (wParam == 'F' && (GetKeyState(VK_SHIFT) & 0x8000)) {
                search_exif_text_dialog(hwnd);
                return 0;
            }
        }
        if (wParam == VK_APPS || (wParam == VK_F10 && (GetKeyState(VK_SHIFT) & 0x8000))) {
            POINT pt;
            RECT rc_w;
            GetCursorPos(&pt);
            GetWindowRect(hwnd, &rc_w);
            if (!PtInRect(&rc_w, pt)) {
                pt.x = (rc_w.left + rc_w.right) / 2;
                pt.y = (rc_w.top + rc_w.bottom) / 2;
            }
            show_windows_shell_menu(hwnd, pt.x, pt.y, -1, -1);
            return 0;
        }
        if (wParam == VK_F1 || (wParam == VK_OEM_2 && (GetKeyState(VK_SHIFT) & 0x8000))) {
            g_app.help_overlay = !g_app.help_overlay;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (g_app.arc_prompt_active) {
            if (wParam == VK_RETURN || wParam == 'Y' || wParam == VK_SPACE) {
                int dir = g_app.arc_prompt_dir;
                int oe  = g_app.arc_prompt_open_end;
                g_app.arc_prompt_active = 0;
                open_adjacent_archive(dir, oe, 0);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (wParam == VK_ESCAPE || wParam == 'N') {
                g_app.arc_prompt_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.help_overlay) {
            if (wParam == 'H') {
                g_app.help_overlay = 0;
                open_html_help(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (wParam == VK_ESCAPE || wParam == VK_SPACE || wParam == VK_RETURN) {
                g_app.help_overlay = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        if (g_app.filer_active) {
            wchar_t open_p[MAX_PATH * 2] = L"";
            int act;
            if (wParam == VK_ESCAPE && g_app.filer.overlay == FILER_OVL_NONE && !g_app.filer.isearch_active) {
                if (g_app.has_image) {
                    switch_app_mode(hwnd, APP_MODE_VIEW);
                } else {
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return 0;
            }
            act = filer_on_keydown(&g_app.filer, hwnd, wParam, open_p, MAX_PATH * 2);
            if (g_app.filer.status_msg[0])
                show_toast(g_app.filer.status_msg);
            if (act == FILER_ACT_TOGGLE_TREE) {
                toggle_folder_tree(hwnd);
            } else if (act == FILER_ACT_OPEN_VIEW && open_p[0]) {
                g_app.filer_active = 0;
                g_app.return_to_filer = 1;
                open_path_or_list(open_p);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (act == FILER_ACT_REDRAW) {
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
            if (g_app.edit_tool == EDIT_TOOL_CROP) {
                int step = (GetKeyState(VK_SHIFT) & 0x8000) ? 10 : 1;
                int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                if (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_UP || wParam == VK_DOWN) {
                    int dx = (wParam == VK_RIGHT) ? step : (wParam == VK_LEFT ? -step : 0);
                    int dy = (wParam == VK_DOWN)  ? step : (wParam == VK_UP   ? -step : 0);
                    if (g_app.crop_x0 > g_app.crop_x1) { int t = g_app.crop_x0; g_app.crop_x0 = g_app.crop_x1; g_app.crop_x1 = t; }
                    if (g_app.crop_y0 > g_app.crop_y1) { int t = g_app.crop_y0; g_app.crop_y0 = g_app.crop_y1; g_app.crop_y1 = t; }
                    if (!ctrl) {
                        /* Arrow keys: nudge crop rectangle position by 1px (or 10px with Shift) */
                        int w = g_app.crop_x1 - g_app.crop_x0;
                        int h = g_app.crop_y1 - g_app.crop_y0;
                        int nx0 = g_app.crop_x0 + dx, ny0 = g_app.crop_y0 + dy;
                        if (nx0 < 0) nx0 = 0;
                        if (ny0 < 0) ny0 = 0;
                        if (nx0 + w > g_app.loaded.w) nx0 = g_app.loaded.w - w;
                        if (ny0 + h > g_app.loaded.h) ny0 = g_app.loaded.h - h;
                        g_app.crop_x0 = nx0; g_app.crop_y0 = ny0;
                        g_app.crop_x1 = nx0 + w; g_app.crop_y1 = ny0 + h;
                    } else {
                        /* Ctrl + Arrow keys: resize crop rectangle by 1px (respecting center & aspect locks) */
                        int nx0 = g_app.crop_x0, ny0 = g_app.crop_y0;
                        int nx1 = g_app.crop_x1, ny1 = g_app.crop_y1;
                        if (g_app.crop_lock_center) {
                            nx0 -= dx; nx1 += dx;
                            ny0 -= dy; ny1 += dy;
                        } else {
                            nx1 += dx;
                            ny1 += dy;
                        }
                        if (g_app.crop_lock_aspect && g_app.crop_aspect_ratio > 0.05) {
                            if (dx != 0) {
                                int nh = (int)((double)(nx1 - nx0) / g_app.crop_aspect_ratio + 0.5);
                                if (g_app.crop_lock_center) {
                                    int cy = (ny0 + ny1) / 2;
                                    ny0 = cy - nh / 2; ny1 = ny0 + nh;
                                } else ny1 = ny0 + nh;
                            } else if (dy != 0) {
                                int nw = (int)((double)(ny1 - ny0) * g_app.crop_aspect_ratio + 0.5);
                                if (g_app.crop_lock_center) {
                                    int cx = (nx0 + nx1) / 2;
                                    nx0 = cx - nw / 2; nx1 = nx0 + nw;
                                } else nx1 = nx0 + nw;
                            }
                        }
                        if (nx0 < 0) nx0 = 0;
                        if (ny0 < 0) ny0 = 0;
                        if (nx1 > g_app.loaded.w) nx1 = g_app.loaded.w;
                        if (ny1 > g_app.loaded.h) ny1 = g_app.loaded.h;
                        if (nx1 - nx0 >= 2 && ny1 - ny0 >= 2) {
                            g_app.crop_x0 = nx0; g_app.crop_y0 = ny0;
                            g_app.crop_x1 = nx1; g_app.crop_y1 = ny1;
                        }
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == 'Q' || wParam == 'E') {
                    double da = (GetKeyState(VK_SHIFT) & 0x8000) ? 0.1 : 0.5;
                    g_app.crop_angle_deg += (wParam == 'E') ? da : -da;
                    if (g_app.crop_angle_deg > 45.0) g_app.crop_angle_deg = 45.0;
                    if (g_app.crop_angle_deg < -45.0) g_app.crop_angle_deg = -45.0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == 'S') {
                    crop_open_rect_dialog(hwnd);
                    return 0;
                }
                if (wParam == '0') {
                    g_app.crop_angle_deg = 0.0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
        }
        if (g_app.edit_cmp_active && g_app.edit_tool == EDIT_TOOL_NONE) {
            if (wParam == VK_SHIFT) {
                if (!g_app.edit_cmp_loupe) {
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    g_app.edit_cmp_loupe = 1;
                    g_app.edit_cmp_loupe_src = 1;
                    g_app.edit_cmp_loupe_x = pt.x;
                    g_app.edit_cmp_loupe_y = pt.y;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (wParam == VK_ESCAPE) { edit_cmp_exit(0); return 0; }
            if (wParam == VK_RETURN) { edit_cmp_exit(1); return 0; }
            if (wParam == 'Z' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                if (GetKeyState(VK_SHIFT) & 0x8000) edit_redo();
                else edit_undo();
                return 0;
            }
            if (wParam == 'S' && (GetKeyState(VK_CONTROL) & 0x8000)) { edit_save_as_dialog(); return 0; }
            if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) { copy_current_path_to_clipboard(); return 0; }
            if (wParam == 'U' && (GetKeyState(VK_SHIFT) & 0x8000)) { edit_cmp_handle_btn(hwnd, 0); return 0; }
            if (wParam == 'Y' && (GetKeyState(VK_CONTROL) & 0x8000)) { edit_redo(); return 0; }
            if (wParam == 'T' && (GetKeyState(VK_CONTROL) & 0x8000)) { edit_start_straighten(); return 0; }
            if (wParam == 'R' && (GetKeyState(VK_CONTROL) & 0x8000)) { edit_resize_prompt(); return 0; }
            if (wParam == 'D' && (GetKeyState(VK_CONTROL) & 0x8000)) { edit_set_tool(EDIT_TOOL_LINE); return 0; }
            return 0;
        }

        if (g_app.multi_count > 0) {
            if (wParam == VK_SHIFT) {
                if (!(lParam & 0x40000000) && !g_app.multi_short_fit_active) {
                    g_app.multi_short_fit_pending = 1;
                    g_app.multi_short_fit_down_ms = now_ms();
                }
                return 0;
            }
            g_app.multi_short_fit_pending = 0;
            if ((wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT) &&
                g_app.multi_short_fit_active &&
                (GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_CONTROL) & 0x8000)) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                g_app.multi_short_fit_last_mx = pt.x;
                g_app.multi_short_fit_last_my = pt.y;
                g_app.multi_short_fit_kb_lock = 1;
                if (wParam == VK_UP || wParam == VK_DOWN) {
                    g_app.multi_short_fit_ty += (wParam == VK_DOWN) ? 0.15 : -0.15;
                    if (g_app.multi_short_fit_ty < 0.0) g_app.multi_short_fit_ty = 0.0;
                    if (g_app.multi_short_fit_ty > 1.0) g_app.multi_short_fit_ty = 1.0;
                } else {
                    g_app.multi_short_fit_tx += (wParam == VK_RIGHT) ? 0.15 : -0.15;
                    if (g_app.multi_short_fit_tx < 0.0) g_app.multi_short_fit_tx = 0.0;
                    if (g_app.multi_short_fit_tx > 1.0) g_app.multi_short_fit_tx = 1.0;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.multi_short_fit_active) {
                g_app.multi_short_fit_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            switch (wParam) {
            case VK_ESCAPE:
            case VK_RETURN: {
                int focus_idx = (g_app.multi_focus >= 0 && g_app.multi_focus < g_app.multi_count)
                    ? g_app.multi_idx[g_app.multi_focus] : -1;
                multi_stop();
                if (focus_idx >= 0 && focus_idx < g_app.dir_count)
                    load_image_file(g_app.dir_entries[focus_idx].path, 0);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            case VK_F8:  multi_cycle_layout(); return 0;
            case '1': {
                int focus_idx = (g_app.multi_focus >= 0 && g_app.multi_focus < g_app.multi_count)
                    ? g_app.multi_idx[g_app.multi_focus] : -1;
                multi_stop();
                if (focus_idx >= 0 && focus_idx < g_app.dir_count)
                    load_image_file(g_app.dir_entries[focus_idx].path, 0);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            case '2':    multi_start(2); return 0;
            case '3':    multi_start(3); return 0;
            case '4':    multi_start(4); return 0;
            case VK_RIGHT:
            case VK_NEXT:
            case VK_SPACE:
                multi_step(1); return 0;
            case VK_LEFT:
            case VK_PRIOR:
            case VK_BACK:
                multi_step(-1); return 0;
            case 'Q': if (g_app.multi_count >= 1) { g_app.multi_lock[0] = !g_app.multi_lock[0]; InvalidateRect(hwnd, NULL, FALSE); } return 0;
            case 'W': if (g_app.multi_count >= 2) { g_app.multi_lock[1] = !g_app.multi_lock[1]; InvalidateRect(hwnd, NULL, FALSE); } return 0;
            case 'E': if (g_app.multi_count >= 3) { g_app.multi_lock[2] = !g_app.multi_lock[2]; InvalidateRect(hwnd, NULL, FALSE); } return 0;
            case 'R': if (g_app.multi_count >= 4) { g_app.multi_lock[3] = !g_app.multi_lock[3]; InvalidateRect(hwnd, NULL, FALSE); } return 0;
            case 'C':
            case '0':
                g_app.multi_zoom_100 = !g_app.multi_zoom_100;
                g_app.multi_zoom = 1.0;
                g_app.multi_pan_x = 0.0;
                g_app.multi_pan_y = 0.0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case 'K':
            case VK_F10:
                multi_select_slot(g_app.multi_hover >= 0 ? g_app.multi_hover : g_app.multi_focus);
                return 0;
            case VK_INSERT:
                basket_add_selected_or_current(hwnd);
                return 0;
            case 'N':
                toggle_folder_tree(hwnd);
                return 0;
            }
            return 0;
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
                if (GetKeyState(VK_SHIFT) & 0x8000)
                    gal_open_pos_fitwin(g_app.gal_focus);
                else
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
            case 'C':
                if (GetKeyState(VK_CONTROL) & 0x8000)
                    copy_current_path_to_clipboard();
                return 0;
            case 'N':
                toggle_folder_tree(hwnd);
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
            case VK_F6:
            toggle_slideshow(hwnd);
            return 0;
        case VK_F8:
            multi_cycle_layout();
            return 0;
        case 'V':
                gal_start_tournament_from_selection();
                return 0;
            case 'K':
            case VK_F10:
                gal_move_selected_to_select();
                return 0;
            case VK_INSERT:
                basket_add_selected_or_current(hwnd);
                return 0;
            case 'B':
                if (GetKeyState(VK_SHIFT) & 0x8000) {
                    g_app.basket_visible = !g_app.basket_visible;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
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
                if (g_app.gal_row_h > GAL_ROW_H_MAX) g_app.gal_row_h = GAL_ROW_H_MAX;
                save_settings();
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            case VK_OEM_MINUS:
            case VK_SUBTRACT:
            case 'X':
                g_app.gal_row_h -= 24;
                if (g_app.gal_row_h < GAL_ROW_H_MIN) g_app.gal_row_h = GAL_ROW_H_MIN;
                save_settings();
                gal_rebuild_layout(rc_g.right - rc_g.left);
                gal_ensure_visible(g_app.gal_focus, rc_g.bottom - rc_g.top);
                gal_schedule_prefetch(rc_g.bottom - rc_g.top);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            return 0;
        }
        if (g_app.tour_active) {
            if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                copy_current_path_to_clipboard();
                return 0;
            }
            switch (wParam) {
            case VK_SHIFT:
                if (!g_app.tour_loupe_active) {
                    POINT pt;
                    RECT cr;
                    int cw, ch, fgap = 2, fcard_w;
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    GetClientRect(hwnd, &cr);
                    cw = cr.right - cr.left;
                    ch = cr.bottom - cr.top;
                    fcard_w = (cw - fgap) / 2;
                    if (g_app.tour_solo_side == 0) {
                        SetRect(&g_app.tour_img_boxes[0], 0, 0, cw, ch);
                    } else if (g_app.tour_solo_side == 1) {
                        SetRect(&g_app.tour_img_boxes[1], 0, 0, cw, ch);
                    } else {
                        SetRect(&g_app.tour_img_boxes[0], 0, 0, fcard_w, ch);
                        SetRect(&g_app.tour_img_boxes[1], fcard_w + fgap, 0, cw, ch);
                    }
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
                tour_exit_and_sync();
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
            case 'S':
                set_sort((cur_sort_mode() + 1) % 4, 0);
                return 0;
            case 'D':
                set_sort(cur_sort_mode(), 1);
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
            if (!(lParam & 0x40000000) && !g_app.short_fit_active && g_app.has_image && g_app.edit_tool == EDIT_TOOL_NONE) {
                g_app.short_fit_pending = 1;
                g_app.short_fit_down_ms = now_ms();
            }
            return 0;
        }
        /* Any non-Shift key cancels pending Shift-hold short-fit so Shift+<key> shortcuts work cleanly */
        g_app.short_fit_pending = 0;
        if ((wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT) &&
            g_app.short_fit_active &&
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
        case VK_DELETE:
            show_toast(L"\u30D5\u30A1\u30A4\u30EB\u524A\u9664\u306F\u30D5\u30A1\u30A4\u30E9\u30E2\u30FC\u30C9 (Ctrl+6) \u3067\u884C\u3048\u307E\u3059");
            return 0;
        case VK_ESCAPE:
            if (g_app.slide_active) {
                g_app.slide_active = 0;
                show_toast(L"\u30B9\u30E9\u30A4\u30C9\u30B7\u30E7\u30FC\u3092\u505C\u6B62\u3057\u307E\u3057\u305F");
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.return_to_filer) {
                switch_app_mode(hwnd, APP_MODE_FILER);
                return 0;
            }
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
                if (GetKeyState(VK_SHIFT) & 0x8000) edit_redo();
                else edit_undo();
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
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                SendMessageW(hwnd, WM_COMMAND, IDM_RATE_0, 0);
                return 0;
            }
            /* fall through */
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
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                g_app.auto_trim_margins = !g_app.auto_trim_margins;
                save_settings();
                if (g_app.has_image) load_image_file(g_app.cur_path, 0);
                show_toast(g_app.auto_trim_margins
                    ? L"\u4F59\u767D\u3092\u81EA\u52D5\u30AB\u30C3\u30C8 (\u8868\u793A\u306E\u307F) ON"
                    : L"\u4F59\u767D\u3092\u81EA\u52D5\u30AB\u30C3\u30C8 OFF");
                return 0;
            }
            g_app.spread_mode = !g_app.spread_mode;
            save_settings();
            if (g_app.has_image) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.spread_mode ? L"\u898B\u958B\u304D\u8868\u793A ON" : L"\u5358\u30DA\u30FC\u30B8\u8868\u793A");
            return 0;
        case 'M':
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                move_window_to_next_monitor(hwnd);
                return 0;
            }
            g_app.manga_rtl = !g_app.manga_rtl;
            save_settings();
            if (g_app.has_image && g_app.spread_mode) load_image_file(g_app.cur_path, 0);
            show_toast(g_app.manga_rtl ? L"\u53F3\u7DB4\u3058 (\u65E5\u672C\u6F2B\u753B\u9806)" : L"\u5DE6\u7DB4\u3058");
            return 0;
        case 'N':
            toggle_folder_tree(hwnd);
            return 0;
        case 'A':
            g_app.page_flip_fx = !g_app.page_flip_fx;
            save_settings();
            show_toast(g_app.page_flip_fx ? L"\u30DA\u30FC\u30B8\u3081\u304F\u308A ON" : L"\u30DA\u30FC\u30B8\u3081\u304F\u308A OFF");
            return 0;
        case VK_F6:
            toggle_slideshow(hwnd);
            return 0;
        case VK_F8:
            multi_cycle_layout();
            return 0;
        case 'V':
            tour_start();
            return 0;
        case 'K':
            move_current_to_select_folder();
            return 0;
        case 'U':
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)) {
                batch_apply_auto_levels(hwnd);
                return 0;
            }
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
                if (g_app.redo_cnt > 0 || g_app.edit_tool != EDIT_TOOL_NONE)
                    edit_redo();
                else
                    edit_crop_to_view();
                return 0;
            }
            return 0;
        case 'S':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_save_as_dialog();
                return 0;
            }
            set_sort((cur_sort_mode() + 1) % 4, 0);
            return 0;
        case 'D':
            if (GetKeyState(VK_CONTROL) & 0x8000) {
                edit_set_tool(g_app.edit_tool >= EDIT_TOOL_LINE ? EDIT_TOOL_NONE : EDIT_TOOL_LINE);
                return 0;
            }
            set_cur_sort_desc(!cur_sort_desc());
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
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                g_app.hist_mode = !g_app.hist_mode;
                g_app.info_overlay = 1;
                show_toast(g_app.hist_mode
                    ? L_(L"RGB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0: 3\u6BB5\u30D1\u30EC\u30FC\u30C9\u8868\u793A", L"RGB Histogram: 3-Row Parade")
                    : L_(L"RGB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0: \u91CD\u306D\u63CF\u304D\u8868\u793A", L"RGB Histogram: Blended Overlay"));
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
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
        case VK_INSERT:
            basket_add_selected_or_current(hwnd);
            return 0;
        case 'B':
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                g_app.basket_visible = !g_app.basket_visible;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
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
            cycle_backdrop_mode(hwnd);
            return 0;
        case 'F':
            g_app.windowed_mode = !g_app.windowed_mode;
            save_settings();
            apply_window_mode(hwnd);
            return 0;
        case VK_SPACE:
            if (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE) {
                g_app.thunder.paused = !g_app.thunder.paused;
                g_app.thunder_last_ms = now_ms();
                show_toast(g_app.thunder.paused ? L"\u7A32\u59BB: \u4E00\u6642\u505C\u6B62 (Space\u3067\u518D\u958B / Enter\u3067\u5B8C\u4E86)"
                                                : L"\u7A32\u59BB: \u518D\u958B");
                InvalidateRect(hwnd, NULL, FALSE);
            } else {
                navigate_dir(1);
            }
            return 0;
        case VK_RETURN:
            if (g_app.thunder_active && g_app.thunder.phase != PIC_PHASE_DONE) {
                pic_thunder_finish_now(&g_app.thunder);
                g_app.thunder_active = 0;
                pic_thunder_free(&g_app.thunder);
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
        case VK_NUMPAD0:
        case VK_NUMPAD1:
        case VK_NUMPAD2:
        case VK_NUMPAD3:
        case VK_NUMPAD4:
        case VK_NUMPAD5:
            SendMessageW(hwnd, WM_COMMAND, (WPARAM)(IDM_RATE_0 + (int)(wParam - VK_NUMPAD0)), 0);
            return 0;
        case '1':
        case '2':
        case '3':
        case '4':
        case '5':
            if (GetKeyState(VK_SHIFT) & 0x8000) {
                SendMessageW(hwnd, WM_COMMAND, (WPARAM)(IDM_RATE_0 + (int)(wParam - '0')), 0);
                return 0;
            }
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
        /* Record keyup message timestamp unconditionally and flush any queued nav repeats */
        if (is_nav_repeat_key(wParam)) {
            g_app.nav_keyup_tick = (DWORD)GetMessageTime();
            g_app.nav_keyup_valid = 1;
            flush_nav_keydown_queue(hwnd, wParam);
            g_app.rapid_nav_active = 0;
            if (g_app.meta_pending) { g_app.meta_pending = 0; refresh_cur_metadata(); InvalidateRect(hwnd, NULL, FALSE); }
        }
        if (wParam == VK_SHIFT) {
            if (g_app.edit_cmp_active && g_app.edit_cmp_loupe && g_app.edit_cmp_loupe_src == 1) {
                g_app.edit_cmp_loupe = 0;
                g_app.edit_cmp_loupe_src = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.tour_active && g_app.tour_loupe_active && g_app.tour_loupe_src == 1) {
                tour_loupe_end(1);
                return 0;
            }
            g_app.multi_short_fit_pending = 0;
            if (g_app.multi_short_fit_active) {
                g_app.multi_short_fit_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            g_app.short_fit_pending = 0;
            if (g_app.short_fit_active) {
                g_app.short_fit_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
        }
        break;

    case WM_CAPTURECHANGED:
        g_app.dragging = 0;
        g_app.drag_mode = 0;
        g_app.drag_moved = 0;
        g_app.drag_is_touch = 0;
        g_app.seek_dragging = 0;
        g_app.rbtn_wheel_used = 0;
        g_app.tree_resizing = 0;
        g_app.tree_sb_dragging = 0;
        g_app.gal_sz_dragging = 0;
        g_app.gal_sb_dragging = 0;
        g_app.multi_dragging = 0;
        g_app.straighten_dragging = 0;
        g_app.edit_dragging = 0;
        g_app.crop_drag_mode = 0;
        break;

    case WM_KILLFOCUS:
        g_app.multi_short_fit_pending = 0;
        if (g_app.multi_short_fit_active) {
            g_app.multi_short_fit_active = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        g_app.short_fit_pending = 0;
        if (g_app.short_fit_active) {
            g_app.short_fit_active = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (g_app.tour_active && g_app.tour_loupe_active) {
            tour_loupe_end(0);
        }
        break;

    case WM_SYSKEYDOWN:
        if (wParam == VK_F10 && (GetKeyState(VK_SHIFT) & 0x8000)) {
            POINT pt;
            RECT rc_w;
            GetCursorPos(&pt);
            GetWindowRect(hwnd, &rc_w);
            if (!PtInRect(&rc_w, pt)) {
                pt.x = (rc_w.left + rc_w.right) / 2;
                pt.y = (rc_w.top + rc_w.bottom) / 2;
            }
            show_windows_shell_menu(hwnd, pt.x, pt.y, -1, -1);
            return 0;
        }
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

    case WM_ENABLE:
        if (!wParam) {
            modal_begin(hwnd);
        } else {
            modal_end(hwnd);
        }
        break;

    case WM_ACTIVATE:
        g_app.win_inactive = (LOWORD(wParam) == WA_INACTIVE) ? 1 : 0;
        sync_dim_window_zorder(hwnd);
        if (!g_app.win_inactive && g_app.filer_active) {
            filer_query_partner_dir(&g_app.filer, hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        break;

    case WM_PIC_QUERY_DIR: {
        HWND hReq = (HWND)wParam;
        if (!g_app.filer_active)
            return FALSE;
        if (hReq && IsWindow(hReq)) {
            wchar_t dir[MAX_PATH * 2];
            COPYDATASTRUCT rcds;
            get_current_dir_for_ipc(dir, MAX_PATH * 2);
            memset(&rcds, 0, sizeof(rcds));
            rcds.dwData = PIC_COPYDATA_DIR_RESP;
            rcds.lpData = dir;
            rcds.cbData = (DWORD)((wcslen(dir) + 1) * sizeof(wchar_t));
            SendMessageTimeoutW(hReq, WM_COPYDATA, (WPARAM)hwnd, (LPARAM)&rcds,
                                SMTO_ABORTIFHUNG | SMTO_NORMAL, 200, NULL);
        }
        return TRUE;
    }

    case WM_COPYDATA: {
        const COPYDATASTRUCT *cds = (const COPYDATASTRUCT *)lParam;
        if (cds && cds->dwData == PIC_COPYDATA_DIR_RESP && cds->lpData && cds->cbData >= sizeof(wchar_t)) {
            filer_handle_dir_reply(&g_app.filer, (const wchar_t *)cds->lpData);
            return TRUE;
        }
        if (cds && cds->dwData == PIC_COPYDATA_REFRESH) {
            if (g_app.filer_active) {
                filer_refresh(&g_app.filer);
                filer_query_partner_dir(&g_app.filer, hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return TRUE;
        }
        if (cds && cds->dwData == 0x50494341u) {
            if (IsIconic(hwnd))
                ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
            sync_dim_window_zorder(hwnd);
            if (cds->lpData && cds->cbData >= sizeof(wchar_t)) {
                size_t wlen = cds->cbData / sizeof(wchar_t);
                wchar_t *buf = (wchar_t *)malloc((wlen + 1) * sizeof(wchar_t));
                if (buf) {
                    const wchar_t **paths = NULL;
                    int pcnt = 0, cap = 16;
                    wchar_t *p;
                    memcpy(buf, cds->lpData, wlen * sizeof(wchar_t));
                    buf[wlen] = L'\0';
                    paths = (const wchar_t **)malloc((size_t)cap * sizeof(wchar_t *));
                    if (paths) {
                        p = buf;
                        while (*p) {
                            wchar_t *nl = wcschr(p, L'\n');
                            if (nl) *nl = L'\0';
                            if (*p) {
                                if (pcnt >= cap) {
                                    cap *= 2;
                                    const wchar_t **np = (const wchar_t **)realloc(paths, (size_t)cap * sizeof(wchar_t *));
                                    if (!np) break;
                                    paths = np;
                                }
                                paths[pcnt++] = p;
                            }
                            if (!nl) break;
                            p = nl + 1;
                        }
                        if (pcnt > 0) {
                            int open_gal = 0, force_list = 0;
                            const wchar_t **fpaths = (const wchar_t **)malloc((size_t)pcnt * sizeof(wchar_t *));
                            int fcnt = 0, fi;
                            for (fi = 0; fi < pcnt; fi++) {
                                if (_wcsicmp(paths[fi], L"--gallery") == 0 || _wcsicmp(paths[fi], L"-gallery") == 0 || _wcsicmp(paths[fi], L"/gallery") == 0) {
                                    open_gal = 1;
                                    continue;
                                }
                                if (_wcsicmp(paths[fi], L"--list") == 0 || _wcsicmp(paths[fi], L"-list") == 0 || _wcsicmp(paths[fi], L"/list") == 0) {
                                    force_list = 1;
                                    continue;
                                }
                                if (_wcsnicmp(paths[fi], L"--list=", 7) == 0 && paths[fi][7]) {
                                    force_list = 1;
                                    if (fpaths) fpaths[fcnt++] = paths[fi] + 7;
                                    continue;
                                }
                                if (fpaths) fpaths[fcnt++] = paths[fi];
                            }
                            if (fcnt > 0) {
                                g_app.gal_active = 0;
                                g_app.slide_active = 0;
                                tour_stop();
                                multi_stop();
                                if (force_list) {
                                    load_response_file(fpaths[0]);
                                } else if (fcnt == 1) {
                                    open_path_or_list(fpaths[0]);
                                } else if (fpaths[0][0] == L'@') {
                                    open_path_or_list(fpaths[0]);
                                } else {
                                    load_custom_path_list(fpaths, fcnt);
                                }
                                if (open_gal && g_app.dir_count > 0) {
                                    RECT rc_c;
                                    g_app.gal_group_mode = GAL_GRP_NONE;
                                    gal_free_buffers();
                                    g_app.gal_active = 1;
                                    g_app.gal_scroll_y = 0;
                                    g_app.gal_focus = 0;
                                    g_app.gal_anchor = -1;
                                    GetClientRect(hwnd, &rc_c);
                                    gal_rebuild_layout(rc_c.right - rc_c.left);
                                    gal_schedule_prefetch(rc_c.bottom - rc_c.top);
                                }
                                InvalidateRect(hwnd, NULL, FALSE);
                            }
                            free(fpaths);
                        }
                        free(paths);
                    }
                    free(buf);
                }
            }
            return TRUE;
        }
        break;
    }

    case WM_WINDOWPOSCHANGED:
        sync_dim_window_zorder(hwnd);
        break;

    case WM_SHOWWINDOW:
        if (!g_in_sync_dim) {
            if (!wParam)
                hide_dim_window(hwnd);
            else
                sync_dim_window_zorder(hwnd);
        }
        break;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ID_ANIM);
        hide_dim_window(hwnd);
        if (g_app.hwnd_dim && IsWindow(g_app.hwnd_dim)) {
            DestroyWindow(g_app.hwnd_dim);
            g_app.hwnd_dim = NULL;
        }
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static int parse_resize_spec(const wchar_t *spec, int src_w, int src_h, int *out_w, int *out_h)
{
    int len;
    if (!spec || !spec[0] || src_w <= 0 || src_h <= 0) return 0;
    len = (int)wcslen(spec);
    if (len > 1 && spec[len - 1] == L'%') {
        int pct = _wtoi(spec);
        if (pct < 1) pct = 1;
        if (pct > 1000) pct = 1000;
        *out_w = (int)((int64_t)src_w * pct / 100);
        *out_h = (int)((int64_t)src_h * pct / 100);
    } else {
        const wchar_t *xp = wcschr(spec, L'x');
        if (!xp) xp = wcschr(spec, L'X');
        if (xp) {
            int tw = _wtoi(spec);
            int th = _wtoi(xp + 1);
            int exact = (spec[len - 1] == L'!');
            if (tw <= 0 || th <= 0) return 0;
            if (exact) {
                *out_w = tw;
                *out_h = th;
            } else {
                double sx = (double)tw / (double)src_w;
                double sy = (double)th / (double)src_h;
                double sc = (sx < sy) ? sx : sy;
                if (sc >= 1.0) { *out_w = src_w; *out_h = src_h; return 1; }
                *out_w = (int)((double)src_w * sc + 0.5);
                *out_h = (int)((double)src_h * sc + 0.5);
            }
        } else {
            int max_side = _wtoi(spec);
            int cur_max = (src_w > src_h) ? src_w : src_h;
            if (max_side <= 0) return 0;
            if (cur_max <= max_side) { *out_w = src_w; *out_h = src_h; return 1; }
            {
                double sc = (double)max_side / (double)cur_max;
                *out_w = (int)((double)src_w * sc + 0.5);
                *out_h = (int)((double)src_h * sc + 0.5);
            }
        }
    }
    if (*out_w < 1) *out_w = 1;
    if (*out_h < 1) *out_h = 1;
    return 1;
}

static void batch_push_path(wchar_t ***list, int *cnt, int *cap, const wchar_t *path)
{
    if (!path || !path[0]) return;
    if (*cnt >= *cap) {
        int ncap = (*cap) ? (*cap) * 2 : 64;
        wchar_t **nl = (wchar_t **)realloc(*list, (size_t)ncap * sizeof(wchar_t *));
        if (!nl) return;
        *list = nl;
        *cap = ncap;
    }
    (*list)[*cnt] = _wcsdup(path);
    if ((*list)[*cnt]) (*cnt)++;
}

static void batch_collect_input(const wchar_t *arg, wchar_t ***list, int *cnt, int *cap)
{
    DWORD attr;
    if (!arg || !arg[0]) return;
    if (arg[0] == L'@' && arg[1]) {
        /* Read response file (UTF-16LE / UTF-8 / ACP) */
        HANDLE hf = CreateFileW(arg + 1, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        LARGE_INTEGER fsz;
        uint8_t *raw;
        DWORD rd = 0;
        wchar_t *wtext = NULL;
        if (hf == INVALID_HANDLE_VALUE) return;
        if (!GetFileSizeEx(hf, &fsz) || fsz.QuadPart <= 0 || fsz.QuadPart > 16 * 1024 * 1024) {
            CloseHandle(hf);
            return;
        }
        raw = (uint8_t *)malloc((size_t)fsz.QuadPart + 4);
        if (!raw) { CloseHandle(hf); return; }
        if (!ReadFile(hf, raw, (DWORD)fsz.QuadPart, &rd, NULL)) {
            free(raw); CloseHandle(hf); return;
        }
        CloseHandle(hf);
        raw[rd] = 0; raw[rd + 1] = 0;
        if (rd >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
            size_t wl = (rd - 2) / 2;
            wtext = (wchar_t *)malloc((wl + 1) * sizeof(wchar_t));
            if (wtext) { memcpy(wtext, raw + 2, wl * sizeof(wchar_t)); wtext[wl] = L'\0'; }
        } else {
            const char *s = (const char *)raw;
            UINT cp = CP_UTF8;
            int wlen;
            if (rd >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) s += 3;
            wlen = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
            if (wlen <= 0) { cp = CP_ACP; wlen = MultiByteToWideChar(cp, 0, s, -1, NULL, 0); }
            if (wlen > 0) {
                wtext = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
                if (wtext) MultiByteToWideChar(cp, 0, s, -1, wtext, wlen);
            }
        }
        free(raw);
        if (wtext) {
            wchar_t *p = wtext;
            while (*p) {
                wchar_t *nl = p;
                wchar_t *end;
                while (*nl && *nl != L'\r' && *nl != L'\n') nl++;
                end = nl;
                while (end > p && (end[-1] == L' ' || end[-1] == L'\t')) end--;
                while (p < end && (*p == L' ' || *p == L'\t')) p++;
                if (end - p >= 2 && *p == L'"' && end[-1] == L'"') { p++; end--; }
                if (end > p) {
                    wchar_t saved = *end;
                    *end = L'\0';
                    batch_collect_input(p, list, cnt, cap);
                    *end = saved;
                }
                p = (*nl) ? (nl + 1) : nl;
            }
            free(wtext);
        }
        return;
    }

    attr = GetFileAttributesW(arg);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        wchar_t pat[MAX_PATH * 2];
        WIN32_FIND_DATAW fd;
        HANDLE hf;
        size_t al = wcslen(arg);
        if (al >= MAX_PATH * 2 - 4) return;
        if (arg[al - 1] == L'\\' || arg[al - 1] == L'/')
            _snwprintf(pat, MAX_PATH * 2 - 1, L"%ls*", arg);
        else
            _snwprintf(pat, MAX_PATH * 2 - 1, L"%ls\\*", arg);
        pat[MAX_PATH * 2 - 1] = L'\0';
        hf = FindFirstFileW(pat, &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                if (!is_candidate_file(fd.cFileName) || is_zip_ext_w(fd.cFileName)) continue;
                {
                    wchar_t full[MAX_PATH * 2];
                    if (arg[al - 1] == L'\\' || arg[al - 1] == L'/')
                        _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", arg, fd.cFileName);
                    else
                        _snwprintf(full, MAX_PATH * 2 - 1, L"%ls\\%ls", arg, fd.cFileName);
                    full[MAX_PATH * 2 - 1] = L'\0';
                    batch_push_path(list, cnt, cap, full);
                }
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    } else if (!is_zip_ext_w(arg)) {
        batch_push_path(list, cnt, cap, arg);
    }
}

static int run_cli_batch_mode(int argc, LPWSTR *argv)
{
    wchar_t fmt[16] = L"";
    wchar_t resize_spec[64] = L"";
    wchar_t outdir[MAX_PATH * 2] = L"";
    int quality = 92;
    int do_autolevel = 0;
    int is_batch = 0;
    wchar_t **files = NULL;
    int fcnt = 0, fcap = 0, i, ok_cnt = 0;

    for (i = 1; i < argc; i++) {
        const wchar_t *a = argv[i];
        if (_wcsicmp(a, L"--batch") == 0 || _wcsicmp(a, L"--convert") == 0) {
            is_batch = 1;
        } else if (_wcsnicmp(a, L"--format=", 9) == 0) {
            wcsncpy(fmt, a + 9, 15); fmt[15] = L'\0';
            is_batch = 1;
        } else if (_wcsnicmp(a, L"--resize=", 9) == 0) {
            wcsncpy(resize_spec, a + 9, 63); resize_spec[63] = L'\0';
            is_batch = 1;
        } else if (_wcsnicmp(a, L"--quality=", 10) == 0) {
            quality = _wtoi(a + 10);
            if (quality < 1) quality = 1;
            if (quality > 100) quality = 100;
        } else if (_wcsnicmp(a, L"--outdir=", 9) == 0) {
            wcsncpy(outdir, a + 9, MAX_PATH * 2 - 1); outdir[MAX_PATH * 2 - 1] = L'\0';
            is_batch = 1;
        } else if (_wcsicmp(a, L"--autolevel") == 0) {
            do_autolevel = 1;
            is_batch = 1;
        }
    }

    if (!is_batch)
        return -1; /* Not batch mode */

    img_loader_init();

    for (i = 1; i < argc; i++) {
        const wchar_t *a = argv[i];
        if (a[0] == L'-' && a[1] == L'-')
            continue;
        if (_wcsicmp(a, L"/opaque") == 0)
            continue;
        batch_collect_input(a, &files, &fcnt, &fcap);
    }

    for (i = 0; i < fcnt; i++) {
        const wchar_t *src = files[i];
        const wchar_t *base = basename_w(src);
        const wchar_t *dot = wcsrchr(base, L'.');
        wchar_t stem[MAX_PATH], dst_dir[MAX_PATH * 2], dst_path[MAX_PATH * 2];
        const wchar_t *ext = L"jpg";
        size_t slen = dot ? (size_t)(dot - base) : wcslen(base);
        LoadedImage im;

        if (slen >= MAX_PATH) slen = MAX_PATH - 1;
        memcpy(stem, base, slen * sizeof(wchar_t));
        stem[slen] = L'\0';

        if (fmt[0]) {
            if (_wcsicmp(fmt, L"png") == 0) ext = L"png";
            else if (_wcsicmp(fmt, L"bmp") == 0) ext = L"bmp";
            else ext = L"jpg";
        } else if (dot && dot[1]) {
            if (_wcsicmp(dot + 1, L"png") == 0) ext = L"png";
            else if (_wcsicmp(dot + 1, L"bmp") == 0) ext = L"bmp";
            else ext = L"jpg";
        }

        if (outdir[0] && ((outdir[0] && outdir[1] == L':') || (outdir[0] == L'\\' && outdir[1] == L'\\'))) {
            wcsncpy(dst_dir, outdir, MAX_PATH * 2 - 1);
            dst_dir[MAX_PATH * 2 - 1] = L'\0';
        } else {
            size_t dlen = (size_t)(base - src);
            const wchar_t *sub = outdir[0] ? outdir : L"_converted";
            if (dlen + wcslen(sub) + 4 >= MAX_PATH * 2) continue;
            memcpy(dst_dir, src, dlen * sizeof(wchar_t));
            dst_dir[dlen] = L'\0';
            wcscat(dst_dir, sub);
        }
        CreateDirectoryW(dst_dir, NULL);

        if (img_loader_load(src, 0, &im)) {
            if (resize_spec[0]) {
                int nw = im.w, nh = im.h;
                if (parse_resize_spec(resize_spec, im.w, im.h, &nw, &nh) && (nw != im.w || nh != im.h))
                    img_edit_resize(&im, nw, nh);
            }
            if (do_autolevel)
                img_edit_auto_levels(&im);

            _snwprintf(dst_path, MAX_PATH * 2 - 1, L"%ls\\%ls.%ls", dst_dir, stem, ext);
            dst_path[MAX_PATH * 2 - 1] = L'\0';
            if (img_edit_save_file(&im, dst_path, quality))
                ok_cnt++;
            img_loader_free(&im);
        }
    }

    for (i = 0; i < fcnt; i++) free(files[i]);
    free(files);
    img_loader_shutdown();
    return (ok_cnt > 0 || fcnt == 0) ? 0 : 1;
}

static void harden_dll_search_order(void)
{
    typedef BOOL (WINAPI *PFN_SetDefaultDllDirectories)(DWORD);
    HMODULE hK32 = GetModuleHandleW(L"kernel32.dll");
    /* Remove current working directory from DLL search path (prevents CWD DLL hijacking) */
    SetDllDirectoryW(L"");
    if (hK32) {
        PFN_SetDefaultDllDirectories pSetDef =
            (PFN_SetDefaultDllDirectories)(void *)GetProcAddress(hK32, "SetDefaultDllDirectories");
        if (pSetDef) {
            /* LOAD_LIBRARY_SEARCH_APPLICATION_DIR (0x200) | USER_DIRS (0x400) | SYSTEM32 (0x800) */
            pSetDef(0x00000200u | 0x00000400u | 0x00000800u);
        }
    }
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

    harden_dll_search_order();
    memset(&g_app, 0, sizeof(g_app));
    QueryPerformanceFrequency(&g_app.qpc_freq);
    load_settings();

    /* Headless CLI batch convert/resize/autolevel mode (e.g. from PPx) and --register/--unregister */
    {
        LPWSTR *bargv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (bargv) {
            if (argc >= 2 && (_wcsicmp(bargv[1], L"--register") == 0 || _wcsicmp(bargv[1], L"/register") == 0)) {
                int ok = settings_register_default_app(1);
                LocalFree(bargv);
                return ok ? 0 : 1;
            }
            if (argc >= 2 && (_wcsicmp(bargv[1], L"--unregister") == 0 || _wcsicmp(bargv[1], L"/unregister") == 0)) {
                settings_register_default_app(0);
                LocalFree(bargv);
                return 0;
            }
            int brc = run_cli_batch_mode(argc, bargv);
            LocalFree(bargv);
            if (brc >= 0)
                return brc;
        }
    }

    /* Single-instance check: forward CLI paths to existing window and exit (unless --new-window) */
    {
        int force_new_win = 0;
        LPWSTR *nargv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (nargv) {
            int ai;
            for (ai = 1; ai < argc; ai++) {
                if (_wcsicmp(nargv[ai], L"--new-window") == 0 || _wcsicmp(nargv[ai], L"/new-window") == 0)
                    force_new_win = 1;
            }
            LocalFree(nargv);
        }
        if (g_app.single_instance && !force_new_win) {
        HWND hPrev = FindWindowW(L"PicathunderWndClass", NULL);
        if (hPrev && IsWindow(hPrev)) {
            LPWSTR *sargv = CommandLineToArgvW(GetCommandLineW(), &argc);
            size_t total_chars = 1;
            int ai;
            wchar_t *payload = NULL;
            COPYDATASTRUCT cds;

            if (sargv) {
                for (ai = 1; ai < argc; ai++) {
                    if (_wcsicmp(sargv[ai], L"--opaque") == 0 || _wcsicmp(sargv[ai], L"/opaque") == 0 ||
                        _wcsicmp(sargv[ai], L"--d2d") == 0 || _wcsicmp(sargv[ai], L"-d2d") == 0 || _wcsicmp(sargv[ai], L"/d2d") == 0)
                        continue;
                    if (_wcsicmp(sargv[ai], L"--on-exit") == 0 || _wcsicmp(sargv[ai], L"-on-exit") == 0 || _wcsicmp(sargv[ai], L"/on-exit") == 0 ||
                        _wcsicmp(sargv[ai], L"--monitor") == 0 || _wcsicmp(sargv[ai], L"-monitor") == 0 || _wcsicmp(sargv[ai], L"/monitor") == 0) {
                        if (ai + 1 < argc) ai++;
                        continue;
                    }
                    if (_wcsnicmp(sargv[ai], L"--on-exit=", 10) == 0 || _wcsnicmp(sargv[ai], L"-on-exit=", 9) == 0 || _wcsnicmp(sargv[ai], L"/on-exit=", 9) == 0 ||
                        _wcsnicmp(sargv[ai], L"--monitor=", 10) == 0 || _wcsnicmp(sargv[ai], L"-monitor=", 9) == 0 || _wcsnicmp(sargv[ai], L"/monitor=", 9) == 0)
                        continue;
                    if (sargv[ai][0])
                        total_chars += wcslen(sargv[ai]) + 1;
                }
                payload = (wchar_t *)calloc(total_chars + 1, sizeof(wchar_t));
                if (payload) {
                    for (ai = 1; ai < argc; ai++) {
                        if (_wcsicmp(sargv[ai], L"--opaque") == 0 || _wcsicmp(sargv[ai], L"/opaque") == 0 ||
                            _wcsicmp(sargv[ai], L"--d2d") == 0 || _wcsicmp(sargv[ai], L"-d2d") == 0 || _wcsicmp(sargv[ai], L"/d2d") == 0)
                            continue;
                        if (_wcsicmp(sargv[ai], L"--on-exit") == 0 || _wcsicmp(sargv[ai], L"-on-exit") == 0 || _wcsicmp(sargv[ai], L"/on-exit") == 0 ||
                            _wcsicmp(sargv[ai], L"--monitor") == 0 || _wcsicmp(sargv[ai], L"-monitor") == 0 || _wcsicmp(sargv[ai], L"/monitor") == 0) {
                            if (ai + 1 < argc) ai++;
                            continue;
                        }
                        if (_wcsnicmp(sargv[ai], L"--on-exit=", 10) == 0 || _wcsnicmp(sargv[ai], L"-on-exit=", 9) == 0 || _wcsnicmp(sargv[ai], L"/on-exit=", 9) == 0 ||
                            _wcsnicmp(sargv[ai], L"--monitor=", 10) == 0 || _wcsnicmp(sargv[ai], L"-monitor=", 9) == 0 || _wcsnicmp(sargv[ai], L"/monitor=", 9) == 0)
                            continue;
                        if (sargv[ai][0]) {
                            if (payload[0]) wcscat(payload, L"\n");
                            wcscat(payload, sargv[ai]);
                        }
                    }
                }
                LocalFree(sargv);
            }
            memset(&cds, 0, sizeof(cds));
            cds.dwData = 0x50494341u;
            cds.lpData = payload ? payload : L"";
            cds.cbData = (DWORD)((wcslen((const wchar_t *)cds.lpData) + 1) * sizeof(wchar_t));
            SendMessageW(hPrev, WM_COPYDATA, 0, (LPARAM)&cds);
            free(payload);
            if (IsIconic(hPrev))
                ShowWindow(hPrev, SW_RESTORE);
            SetForegroundWindow(hPrev);
            return 0;
        }
    }
    }

    img_loader_init();

    int start_filer = 0, tile_right = 0, start_gallery = 0, force_list_cli = 0;
    const wchar_t **cli_paths = NULL;
    int cli_pcnt = 0;
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 2) {
        int ai;
        cli_paths = (const wchar_t **)malloc((size_t)argc * sizeof(const wchar_t *));
        for (ai = 1; ai < argc; ai++) {
            if (_wcsicmp(argv[ai], L"--gallery") == 0 || _wcsicmp(argv[ai], L"-gallery") == 0 || _wcsicmp(argv[ai], L"/gallery") == 0) {
                start_gallery = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--list") == 0 || _wcsicmp(argv[ai], L"-list") == 0 || _wcsicmp(argv[ai], L"/list") == 0) {
                force_list_cli = 1;
                if (ai + 1 < argc && argv[ai + 1][0] && cli_paths)
                    cli_paths[cli_pcnt++] = argv[++ai];
                continue;
            }
            if (_wcsnicmp(argv[ai], L"--list=", 7) == 0 && argv[ai][7]) {
                force_list_cli = 1;
                if (cli_paths) cli_paths[cli_pcnt++] = argv[ai] + 7;
                continue;
            }
            if (_wcsnicmp(argv[ai], L"-list=", 6) == 0 && argv[ai][6]) {
                force_list_cli = 1;
                if (cli_paths) cli_paths[cli_pcnt++] = argv[ai] + 6;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--opaque") == 0 || _wcsicmp(argv[ai], L"-opaque") == 0 || _wcsicmp(argv[ai], L"/opaque") == 0) {
                g_app.backdrop_mode = BACKDROP_OPAQUE;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--d2d") == 0 || _wcsicmp(argv[ai], L"-d2d") == 0 || _wcsicmp(argv[ai], L"/d2d") == 0) {
                g_app.use_d2d = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--fitwin") == 0 || _wcsicmp(argv[ai], L"-fitwin") == 0 || _wcsicmp(argv[ai], L"/fitwin") == 0) {
                g_app.fit_window_to_image = 1;
                g_app.windowed_mode = 1;
                g_app.cli_fitwin = 1;
                if (g_app.fitwin_topmost) g_app.always_on_top = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--topmost") == 0 || _wcsicmp(argv[ai], L"-topmost") == 0 || _wcsicmp(argv[ai], L"/topmost") == 0) {
                g_app.always_on_top = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--new-window") == 0 || _wcsicmp(argv[ai], L"-new-window") == 0 || _wcsicmp(argv[ai], L"/new-window") == 0) {
                continue;
            }
            if (_wcsicmp(argv[ai], L"--filer") == 0 || _wcsicmp(argv[ai], L"-filer") == 0 || _wcsicmp(argv[ai], L"/filer") == 0) {
                start_filer = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--tile-right") == 0 || _wcsicmp(argv[ai], L"-tile-right") == 0 || _wcsicmp(argv[ai], L"/tile-right") == 0) {
                tile_right = 1;
                g_app.windowed_mode = 1;
                g_app.cli_fitwin = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--no-on-exit") == 0 || _wcsicmp(argv[ai], L"-no-on-exit") == 0 || _wcsicmp(argv[ai], L"/no-on-exit") == 0) {
                g_app.cli_no_on_exit = 1;
                continue;
            }
            if (_wcsicmp(argv[ai], L"--on-exit") == 0 || _wcsicmp(argv[ai], L"-on-exit") == 0 || _wcsicmp(argv[ai], L"/on-exit") == 0) {
                if (ai + 1 < argc && argv[ai + 1][0]) {
                    wcsncpy(g_app.cli_on_exit_cmd, argv[++ai], MAX_PATH * 4 - 1);
                    g_app.cli_on_exit_cmd[MAX_PATH * 4 - 1] = L'\0';
                }
                continue;
            }
            if (_wcsnicmp(argv[ai], L"--on-exit=", 10) == 0) {
                wcsncpy(g_app.cli_on_exit_cmd, argv[ai] + 10, MAX_PATH * 4 - 1);
                g_app.cli_on_exit_cmd[MAX_PATH * 4 - 1] = L'\0';
                continue;
            }
            if (_wcsnicmp(argv[ai], L"-on-exit=", 9) == 0 || _wcsnicmp(argv[ai], L"/on-exit=", 9) == 0) {
                wcsncpy(g_app.cli_on_exit_cmd, argv[ai] + 9, MAX_PATH * 4 - 1);
                g_app.cli_on_exit_cmd[MAX_PATH * 4 - 1] = L'\0';
                continue;
            }
            if (_wcsicmp(argv[ai], L"--monitor") == 0 || _wcsicmp(argv[ai], L"-monitor") == 0 || _wcsicmp(argv[ai], L"/monitor") == 0) {
                if (ai + 1 < argc && parse_monitor_arg(argv[ai + 1], &g_app.cli_monitor)) {
                    g_app.cli_monitor_set = 1;
                    ai++;
                }
                continue;
            }
            if (_wcsnicmp(argv[ai], L"--monitor=", 10) == 0) {
                if (parse_monitor_arg(argv[ai] + 10, &g_app.cli_monitor))
                    g_app.cli_monitor_set = 1;
                continue;
            }
            if (_wcsnicmp(argv[ai], L"-monitor=", 9) == 0 || _wcsnicmp(argv[ai], L"/monitor=", 9) == 0) {
                if (parse_monitor_arg(argv[ai] + 9, &g_app.cli_monitor))
                    g_app.cli_monitor_set = 1;
                continue;
            }
            if (cli_paths && argv[ai][0])
                cli_paths[cli_pcnt++] = argv[ai];
        }
    }

    /* Begin decoding the initial image in parallel with window/font/cache setup */
    if (!start_filer && !force_list_cli && cli_pcnt == 1 && cli_paths &&
        cli_paths[0][0] != L'@' && !is_list_file_ext_w(cli_paths[0]) && !is_zip_ext_w(cli_paths[0])) {
        startup_preload_begin(cli_paths[0]);
    }

    init_curve_lut();

    /* Capture desktop BEFORE creating our overlay window (skipped unless Capture Dim is active) */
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
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"PicathunderWndClass";
    if (!RegisterClassExW(&wc)) {
        startup_preload_cleanup();
        free(cli_paths);
        if (argv) LocalFree(argv);
        img_loader_shutdown();
        return 1;
    }

    {
        WNDCLASSEXW wcd;
        memset(&wcd, 0, sizeof(wcd));
        wcd.cbSize = sizeof(wcd);
        wcd.lpfnWndProc = dim_wnd_proc;
        wcd.hInstance = hInst;
        wcd.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wcd.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wcd.lpszClassName = L"PicathunderDimClass";
        RegisterClassExW(&wcd);
    }

    if (g_app.windowed_mode) {
        int wx = g_app.mon_work_rect.left + 80;
        int wy = g_app.mon_work_rect.top + 60;
        int ww = 1024, wh = 720;
        if (tile_right) {
            RECT wr = g_app.mon_work_rect;
            ww = (wr.right - wr.left) / 2;
            wh = wr.bottom - wr.top;
            wx = wr.left + ww;
            wy = wr.top;
        }
        g_app.hwnd = CreateWindowExW(
            g_app.always_on_top ? WS_EX_TOPMOST : 0, wc.lpszClassName, L"PICathunder",
            WS_OVERLAPPEDWINDOW,
            wx, wy, ww, wh,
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
        startup_preload_cleanup();
        free(cli_paths);
        if (argv) LocalFree(argv);
        img_loader_shutdown();
        return 1;
    }

    img_cache_init(MAX_IMAGE_DIM, g_app.hwnd);
    gamepad_init();

    if (start_filer) {
        filer_ensure_init();
        if (cli_pcnt >= 1 && cli_paths)
            filer_set_dir(&g_app.filer, cli_paths[0], NULL);
        else
            filer_refresh(&g_app.filer);
        filer_query_partner_dir(&g_app.filer, g_app.hwnd);
        g_app.filer_active = 1;
        apply_tree_visibility_for_mode(g_app.hwnd, APP_MODE_FILER);
        tree_sync_to_current(g_app.hwnd);
    } else if (force_list_cli && cli_pcnt >= 1 && cli_paths) {
        load_response_file(cli_paths[0]);
    } else if (cli_pcnt == 1 && cli_paths) {
        {
            /* PDF / archive opened directly at startup: begin in Book mode (2-page spread) */
            if (is_zip_ext_w(cli_paths[0])) {
                g_app.book_mode = 1;
                g_app.spread_mode = 1;
                g_app.page_flip_fx = 1;
            }
        }
        g_app.startup_defer_dir = 1;
        open_path_or_list(cli_paths[0]);
        g_app.startup_defer_dir = 0;
    } else if (cli_pcnt >= 2 && cli_paths) {
        if (cli_paths[0][0] == L'@')
            open_path_or_list(cli_paths[0]);
        else
            load_custom_path_list(cli_paths, cli_pcnt);
    }
    if (start_gallery && !start_filer && g_app.dir_count > 0) {
        RECT rc_init;
        g_app.gal_group_mode = GAL_GRP_NONE;
        gal_free_buffers();
        g_app.gal_active = 1;
        g_app.gal_scroll_y = 0;
        g_app.gal_focus = 0;
        g_app.gal_anchor = -1;
        GetClientRect(g_app.hwnd, &rc_init);
        gal_rebuild_layout(rc_init.right - rc_init.left);
        gal_schedule_prefetch(rc_init.bottom - rc_init.top);
    }
    startup_preload_cleanup();
    free(cli_paths);
    if (argv) LocalFree(argv);

    apply_backdrop_window_state(g_app.hwnd);
    ShowWindow(g_app.hwnd, SW_SHOW);
    if (g_app.windowed_mode && g_app.fit_window_to_image && g_app.has_image && !g_app.filer_active) {
        fit_window_to_current_image(g_app.hwnd);
    }
    sync_dim_window_zorder(g_app.hwnd);
    UpdateWindow(g_app.hwnd);

    if (!g_app.has_image && !g_app.filer_active) {
        open_file_dialog(g_app.hwnd);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    /* Optional exit callback command for filer integration (--on-exit / OnExitCommand) */
    {
        const wchar_t *tmpl = g_app.cli_on_exit_cmd[0] ? g_app.cli_on_exit_cmd : g_app.on_exit_cmd;
        int cond = g_app.cli_on_exit_cmd[0] ? 0 : g_app.on_exit_condition;
        int allow_run = 1;
        if (g_app.cli_no_on_exit) tmpl = NULL;
        if (tmpl && tmpl[0] && (cond == 1 || cond == 2)) {
            /* Extract target executable basename from start of command line */
            const wchar_t *p = tmpl;
            wchar_t tok[MAX_PATH];
            size_t ti = 0;
            const wchar_t *base;
            wchar_t exe_name[MAX_PATH];
            int running = 0;
            while (*p == L' ' || *p == L'\t') p++;
            if (*p == L'"') {
                p++;
                while (*p && *p != L'"' && ti < MAX_PATH - 1) tok[ti++] = *p++;
            } else {
                while (*p && *p != L' ' && *p != L'\t' && ti < MAX_PATH - 1) tok[ti++] = *p++;
            }
            tok[ti] = L'\0';
            base = tok;
            {
                const wchar_t *s1 = wcsrchr(tok, L'\\');
                const wchar_t *s2 = wcsrchr(tok, L'/');
                if (s1 && s1 + 1 > base) base = s1 + 1;
                if (s2 && s2 + 1 > base) base = s2 + 1;
            }
            wcsncpy(exe_name, base, MAX_PATH - 5);
            exe_name[MAX_PATH - 5] = L'\0';
            if (exe_name[0]) {
                size_t el = wcslen(exe_name);
                if (el < 4 || _wcsicmp(exe_name + el - 4, L".exe") != 0)
                    wcscat(exe_name, L".exe");
                {
                    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
                    if (hSnap != INVALID_HANDLE_VALUE) {
                        PROCESSENTRY32W pe;
                        pe.dwSize = sizeof(pe);
                        if (Process32FirstW(hSnap, &pe)) {
                            do {
                                if (_wcsicmp(pe.szExeFile, exe_name) == 0) {
                                    running = 1;
                                    break;
                                }
                            } while (Process32NextW(hSnap, &pe));
                        }
                        CloseHandle(hSnap);
                    }
                }
                if (cond == 1 && !running) allow_run = 0;
                if (cond == 2 && running)  allow_run = 0;
            }
        }
        if (tmpl && tmpl[0] && allow_run) {
            const wchar_t *last_path = NULL;
            if (g_app.tour_active) {
                int li = -1, ri = -1, idx = -1;
                tour_current_pair_indices(&li, &ri);
                if (g_app.tour_solo_side == 1 && ri >= 0 && ri < g_app.dir_count) idx = ri;
                else if (li >= 0 && li < g_app.dir_count) idx = li;
                else if (ri >= 0 && ri < g_app.dir_count) idx = ri;
                if (idx >= 0) last_path = g_app.dir_entries[idx].path;
            }
            if (!last_path && g_app.zip_arc && g_app.zip_path[0]) {
                last_path = g_app.zip_path;
            }
            if (!last_path && g_app.gal_active && g_app.gal_focus >= 0 && g_app.gal_focus < g_app.dir_count) {
                last_path = g_app.dir_entries[g_app.gal_focus].path;
            }
            if (!last_path && g_app.cur_path[0] && wcsncmp(g_app.cur_path, L"zip://", 6) != 0) {
                last_path = g_app.cur_path;
            }
            if (last_path && last_path[0] && wcsncmp(last_path, L"zip://", 6) != 0) {
                int path_safe = 1;
                {
                    const wchar_t *q;
                    for (q = last_path; *q; q++) {
                        if (*q < 0x20 || *q == L'"') {
                            path_safe = 0;
                            break;
                        }
                    }
                }
                if (path_safe) {
                wchar_t cmd[MAX_PATH * 8];
                size_t out = 0, cap = MAX_PATH * 8 - 1;
                size_t plen = wcslen(last_path);
                const wchar_t *p = tmpl;
                int replaced = 0;
                while (*p && out < cap) {
                    if (p[0] == L'%' && (p[1] == L's' || p[1] == L'1')) {
                        if (out + plen < cap) {
                            memcpy(cmd + out, last_path, plen * sizeof(wchar_t));
                            out += plen;
                        }
                        p += 2;
                        replaced = 1;
                    } else {
                        cmd[out++] = *p++;
                    }
                }
                if (!replaced && out + plen + 4 < cap) {
                    cmd[out++] = L' ';
                    cmd[out++] = L'"';
                    memcpy(cmd + out, last_path, plen * sizeof(wchar_t));
                    out += plen;
                    cmd[out++] = L'"';
                }
                cmd[out] = L'\0';
                if (cmd[0]) {
                    STARTUPINFOW si;
                    PROCESS_INFORMATION pi;
                    memset(&si, 0, sizeof(si));
                    memset(&pi, 0, sizeof(pi));
                    si.cb = sizeof(si);
                    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                    }
                }
                }
            }
        }
    }

    if (g_app.hbm_backdrop) DeleteObject(g_app.hbm_backdrop);
    if (g_app.hbr_checker) DeleteObject(g_app.hbr_checker);
    if (g_app.hbr_checker_pink) DeleteObject(g_app.hbr_checker_pink);
    if (g_app.hbm_backbuf) DeleteObject(g_app.hbm_backbuf);
    if (g_app.hfont_ui) DeleteObject(g_app.hfont_ui);
    if (g_app.hfont_small) DeleteObject(g_app.hfont_small);
    tour_stop();
    multi_stop();
    basket_free_all();
    watch_close();
    if (g_app.ftree_inited) folder_tree_free(&g_app.ftree);
    if (g_app.filer_inited) filer_free(&g_app.filer);
    migemo_search_shutdown();
    free_dir_list();
    close_active_zip();
    img_loader_free(&g_app.flip_prev);
    img_loader_free(&g_app.scaled_disp);
    edit_clear_undo();
    free(g_app.fx_bgr);
    pic_thunder_free(&g_app.thunder);
    img_loader_free_anim(&g_app.anim);
    img_loader_free(&g_app.loaded);
    edit_cmp_clear();
    g_app.straighten_mode = 0;
    g_app.straighten_dragging = 0;
    g_app.edit_tool = EDIT_TOOL_NONE;
    g_app.edit_dragging = 0;
    g_app.crop_drag_mode = 0;
    gamepad_shutdown();
    d2d_renderer_shutdown();
    img_cache_shutdown();
    img_loader_shutdown();
    return (int)msg.wParam;
}
