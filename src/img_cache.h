#ifndef PICTHUNDER_IMG_CACHE_H
#define PICTHUNDER_IMG_CACHE_H

#include "img_loader.h"

#define WM_APP_THUMB_READY (WM_APP + 10)

/* Thread-safe LRU decoded-image cache + thumbnail cache with parallel prefetch workers */

void img_cache_init(int max_dim, HWND notify_hwnd);
void img_cache_shutdown(void);

/* Full-image cache */
int  img_cache_get(const wchar_t *path, LoadedImage *out);
int  img_cache_load(const wchar_t *path, LoadedImage *out);
void img_cache_set_prefetch(const wchar_t *const *paths, int count);
void img_cache_clear(void);
int  img_cache_count(void);

/* Dedicated normal-priority single-image loader for instant preview->full swap */
void img_cache_request_urgent(const wchar_t *path);
void img_cache_cancel_urgent(void);
int  img_cache_is_urgent_failed(const wchar_t *path);

/* Lightweight thumbnail cache for filmstrip & gallery */
int  img_cache_get_thumb(const wchar_t *path, LoadedImage *out);
int  img_cache_get_thumb_fitted(const wchar_t *path, int dst_w, int dst_h,
                                LoadedImage *out, int *out_orig_w, int *out_orig_h);
void img_cache_set_thumb_prefetch(const wchar_t *const *paths, int count);
void img_cache_get_thumb_progress(int *out_done, int *out_total, int *out_pending,
                                  wchar_t *out_cur_name, int cur_name_cap);

/* Optional persistent disk thumbnail cache (thumbcache.db next to executable)
 * mode: 0=OFF, 1=Auto (save >=25ms or >=2MB or WebP/PDF/ZIP/RAW), 2=All */
void img_cache_set_disk_cache(int mode);
int  img_cache_get_disk_cache(void);
int  img_cache_clear_disk_cache(void);
void img_cache_clear_thumb_prefetch(void);
int  img_cache_generate_thumb_sync(const wchar_t *path, int force_disk);

/* Configure runtime cache size limits in MB (RAM: 32..2048, Disk DB: 32..4096) */
void img_cache_set_limits(int ram_mb, int disk_mb);
void img_cache_set_thumb_dim(int max_dim);
void img_cache_set_worker_threads(int count); /* 0=auto (1..12), 1..16=fixed */

#endif /* PICTHUNDER_IMG_CACHE_H */
