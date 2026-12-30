#ifndef PICATHUNDER_SETTINGS_DLG_H
#define PICATHUNDER_SETTINGS_DLG_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef struct PicaSettings {
    int     lang_mode;      /* 0=auto, 1=ja, 2=en */
    int     start_monitor;  /* 0=cursor monitor, -1=primary, 1..N=fixed monitor index */
    int     windowed_mode;
    int     fit_window_to_image;
    int     backdrop_mode;  /* 0=opaque black, 1=capture dim, 2=real translucent (Picasa-style), 3=checker blue, 4=checker pink */
    int     backdrop_alpha; /* 26..245 (default 192 = ~75% opacity) */
    int     filmstrip_enabled;
    int     filmstrip_size; /* 0=Small (42px), 1=Medium (64px), 2=Large (96px) */
    int     seekbar_in_view;
    int     mode_bar_always;
    int     top_bar_always;
    int     hud_pinned;
    int     info_overlay;
    int     color_mgmt;
    int     use_d2d;
    int     use_builtin_pdf;
    int     single_instance;
    int     disk_thumb_cache;
    int     ram_cache_mb;
    int     disk_cache_mb;
    int     spread_mode;
    int     auto_spread_archive;
    int     cover_single_page;
    int     manga_rtl;
    int     page_flip_fx;
    int     page_flip_spread_only;
    int     page_flip_dur_ms;
    int     page_flip_style; /* 0=book, 1=fade, 2=slide, 3=blinds, 4=zoom, 5=random */
    int     thunder_enabled;
    int     num_colors;
    int     speed_level;
    int     pseudo4_enabled;
    int     decoder_order;
    wchar_t susie_priority[512];
    wchar_t susie_exclude[512];
    wchar_t susie_ext_rules[2048];
    wchar_t susie_preview_only[512];
    wchar_t select_folder[MAX_PATH];
    wchar_t susie_dir[MAX_PATH];
    wchar_t extra_dir[MAX_PATH];
    wchar_t curve_file[MAX_PATH];
    wchar_t ext_app[3][MAX_PATH];
    wchar_t ext_app_name[3][64];
    wchar_t on_exit_cmd[MAX_PATH * 4];
    int     on_exit_condition;  /* 0=always, 1=only when target process running, 2=only when target process NOT running */
} PicaSettings;

/* Shows modal Settings dialog. Returns 1 if OK was clicked and *s was updated. */
int settings_dlg_show(HWND parent, PicaSettings *s);

/* Registers (do_register=1) or unregisters (do_register=0) PICathunder in
   HKCU so it appears in Windows "Default apps" and "Open with" without admin rights.
   Returns 1 on success, 0 on failure. */
int settings_register_default_app(int do_register);

typedef struct MonitorEntry {
    HMONITOR hmon;
    RECT     rc_mon;
    RECT     rc_work;
    int      is_primary;
} MonitorEntry;

/* Enumerates active monitors sorted left-to-right, then top-to-bottom. Returns count. */
int settings_enum_monitors(MonitorEntry *out, int max_count);

#endif /* PICATHUNDER_SETTINGS_DLG_H */
