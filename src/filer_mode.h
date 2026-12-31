#ifndef PICATHUNDER_FILER_MODE_H
#define PICATHUNDER_FILER_MODE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include "img_loader.h"

/* Cross-instance IPC constants */
#define PIC_COPYDATA_OPEN     0x50494341u /* "PICA": open file(s) */
#define PIC_COPYDATA_DIR_RESP 0x50494344u /* "PICD": partner replies with cur_dir */
#define PIC_COPYDATA_REFRESH  0x50494352u /* "PICR": tell partner to refresh */
#define WM_PIC_QUERY_DIR      (WM_APP + 0x51) /* wParam = requester HWND */

/* Actions returned to main.c */
enum {
    FILER_ACT_NONE      = 0,
    FILER_ACT_REDRAW    = 1,
    FILER_ACT_OPEN_VIEW = 2, /* open out_path in View mode */
    FILER_ACT_TOGGLE_TREE = 3
};

/* Sub-overlays inside Filer mode */
enum {
    FILER_OVL_NONE    = 0,
    FILER_OVL_LOGDISK = 1,
    FILER_OVL_ATTRIB  = 2,
    FILER_OVL_DEST    = 3  /* HF-style Copy/Move destination picker */
};

typedef struct FilerEntry {
    wchar_t  name[MAX_PATH];
    wchar_t  path[MAX_PATH * 2];
    uint64_t size;
    FILETIME mtime;
    DWORD    attrs;
    int      is_parent;
    int      is_dir;
    int      is_image;
    int      is_archive;
    int      marked;
    int      rating; /* XMP xmp:Rating 0..5 */
} FilerEntry;

typedef struct FilerDriveInfo {
    wchar_t  letter;
    wchar_t  root[4];
    wchar_t  label[64];
    wchar_t  type_str[32];
    uint64_t free_bytes;
    uint64_t total_bytes;
} FilerDriveInfo;

typedef struct FilerThumbRect {
    int entry_idx;
    int x;
    int y;
    int w;
    int h;
} FilerThumbRect;

typedef struct FilerState {
    wchar_t     cur_dir[MAX_PATH * 2];
    FilerEntry *entries;
    int         count;
    int         cap;
    int         cursor;
    int         scroll;
    int         scroll_follow_cursor;
    int         sort_mode; /* 0=Name, 1=Ext, 2=Size, 3=Date */
    int         sort_desc;
    int         min_rating; /* 0=All, 1..5=★N+ filter */
    wchar_t     filter[128];

    /* Layout */
    double      split_ratio; /* 0.25..0.75 */
    int         dragging_split;
    int         right_pane_mode; /* 0=Thumbnail Pane (linked), 1=Single MIEL Preview */
    int         thumb_layout_mode; /* 0=Square Cover Tiles, 1=Justified Gallery */
    int         thumb_scroll_y;
    int         thumb_follow_cursor;
    int         thumb_tile_w;
    int         thumb_cols;
    FilerThumbRect *thumb_rects;
    int         thumb_rect_cnt;
    int         thumb_rect_cap;
    int         thumb_total_h;
    float      *entry_aspects;
    int         entry_aspects_cap;
    RECT        rc_tree_btn;
    RECT        rc_rate_filter_btn;
    RECT        rc_thumb_style_btn;
    RECT        rc_right_mode_btn;
    RECT        rc_pair_btn;
    RECT        rc_list;
    RECT        rc_preview;
    RECT        rc_cmd_btns[12];
    int         cmd_btn_cnt;

    /* Migemo Incremental Search */
    int         isearch_active;
    wchar_t     isearch_query[128];
    int         isearch_match_cnt;
    int         isearch_match_idx;
    unsigned char *isearch_match_flags;
    int         isearch_flags_cap;

    /* Live MIEL preview (non-blocking + cached scaled HBITMAP) */
    LoadedImage preview_img;
    wchar_t     preview_path[MAX_PATH * 2];      /* currently displayed path */
    wchar_t     preview_want_path[MAX_PATH * 2]; /* requested path */
    int         preview_is_thumb;                /* 1=showing quick thumb while full decodes */
    int         preview_pending;                 /* 1=waiting for async/debounced decode */
    ULONGLONG   preview_req_tick;
    int         preview_is_text;
    wchar_t     preview_text[2048];
    int         preview_err;
    HBITMAP     preview_hbm;
    int         preview_hbm_w;
    int         preview_hbm_h;
    int         preview_hbm_dirty;

    /* Partner window cache */
    HWND        partner_hwnd;
    wchar_t     partner_dir[MAX_PATH * 2];
    int         partner_valid;

    /* FD overlays (Logdisk / Attrib) */
    int            overlay;
    FilerDriveInfo drives[26];
    int            drive_cnt;
    int            drive_sel;
    RECT           drive_rects[26];

    DWORD          attrib_mask; /* R/H/S/A bits being edited */
    int            attrib_target_cnt;
    RECT           attrib_rects[6]; /* 0..3=R,H,S,A, 4=OK, 5=Cancel */

    /* HF-style Copy/Move destination subwindow */
    int            dest_is_move;
    int            dest_src_cnt;
    wchar_t        dest_dir[MAX_PATH * 2];
    wchar_t        dest_names[256][MAX_PATH];
    wchar_t        dest_paths[256][MAX_PATH * 2];
    int            dest_kinds[256]; /* 0=exec here, 1=parent, 2=partner, 3=subfolder */
    int            dest_cnt;
    int            dest_sel;
    int            dest_scroll;
    int            dest_cols;
    int            dest_vis_rows;
    RECT           dest_list_rc;
    RECT           dest_btns[4]; /* 0=Exec, 1=Open, 2=Mkdir, 3=Cancel */

    /* Last toast/status message produced by filer */
    wchar_t        status_msg[256];
} FilerState;

void filer_init(FilerState *fs);
void filer_free(FilerState *fs);

/* Set/reload current directory; optionally select a specific item name */
int  filer_set_dir(FilerState *fs, const wchar_t *dir_path, const wchar_t *select_name);
void filer_refresh(FilerState *fs);

/* Partner window discovery & IPC */
HWND filer_find_partner_window(HWND my_hwnd);
int  filer_query_partner_dir(FilerState *fs, HWND my_hwnd);
void filer_notify_partner_refresh(HWND partner_hwnd);
void filer_handle_dir_reply(FilerState *fs, const wchar_t *dir);

/* Direct copy/move of marked/cursor items to dst_dir (used by HF picker & tree drag-drop) */
int  filer_copy_or_move_to_dir(FilerState *fs, HWND hwnd, const wchar_t *dst_dir, int is_move);
int  filer_is_item_at(const FilerState *fs, int x, int y);
int  filer_select_at(FilerState *fs, int x, int y);
int  filer_target_count(const FilerState *fs);

/* Non-blocking preview poll (call from animation timer / WM_APP_THUMB_READY). Returns 1 if redraw needed. */
int  filer_poll_preview(FilerState *fs);

/* Paint entire Filer mode inside [left_x..cw, top_y..ch] */
void filer_paint(FilerState *fs, HDC hdc, HFONT hfont_ui, HFONT hfont_small,
                 int left_x, int top_y, int cw, int ch, int tree_visible);

/* Input handlers; return FILER_ACT_* */
int  filer_on_keydown(FilerState *fs, HWND hwnd, WPARAM vk, wchar_t *out_path, size_t out_cap);
int  filer_on_char(FilerState *fs, HWND hwnd, wchar_t ch);
int  filer_on_lbuttondown(FilerState *fs, HWND hwnd, int x, int y, int left_x, int top_y, int cw, int ch,
                          wchar_t *out_path, size_t out_cap);
int  filer_on_lbuttondblclk(FilerState *fs, HWND hwnd, int x, int y, int left_x, int top_y, int cw, int ch,
                            wchar_t *out_path, size_t out_cap);
int  filer_on_mousemove(FilerState *fs, HWND hwnd, int x, int y, int left_x, int cw);
void filer_on_lbuttonup(FilerState *fs);
int  filer_on_mousewheel(FilerState *fs, int x, int y, int delta, int top_y, int ch);

#endif /* PICATHUNDER_FILER_MODE_H */
