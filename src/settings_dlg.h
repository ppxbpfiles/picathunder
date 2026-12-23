#ifndef PICATHUNDER_SETTINGS_DLG_H
#define PICATHUNDER_SETTINGS_DLG_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef struct PicaSettings {
    int     windowed_mode;
    int     backdrop_mode;
    int     filmstrip_enabled;
    int     hud_pinned;
    int     info_overlay;
    int     color_mgmt;
    int     disk_thumb_cache;
    int     spread_mode;
    int     auto_spread_archive;
    int     manga_rtl;
    int     page_flip_fx;
    int     page_flip_spread_only;
    int     page_flip_dur_ms;
    int     thunder_enabled;
    int     num_colors;
    int     speed_level;
    int     pseudo4_enabled;
    int     decoder_order;
    wchar_t susie_priority[512];
    wchar_t susie_exclude[512];
    wchar_t susie_ext_rules[2048];
    wchar_t select_folder[MAX_PATH];
    wchar_t susie_dir[MAX_PATH];
    wchar_t ext_app[3][MAX_PATH];
} PicaSettings;

/* Shows modal Settings dialog. Returns 1 if OK was clicked and *s was updated. */
int settings_dlg_show(HWND parent, PicaSettings *s);

#endif /* PICATHUNDER_SETTINGS_DLG_H */
