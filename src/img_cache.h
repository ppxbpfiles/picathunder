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

/* Lightweight thumbnail cache for Picasa filmstrip (max 96px) */
int  img_cache_get_thumb(const wchar_t *path, LoadedImage *out);
void img_cache_set_thumb_prefetch(const wchar_t *const *paths, int count);

#endif /* PICTHUNDER_IMG_CACHE_H */
