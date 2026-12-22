#ifndef PICTHUNDER_IMG_LOADER_H
#define PICTHUNDER_IMG_LOADER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

typedef struct LoadedImage {
    int       w;
    int       h;
    int       stride;   /* 4-byte aligned, top-down BGR24 */
    uint8_t  *bgr;      /* malloc'd, size = stride * h */
    wchar_t   source_info[128];
} LoadedImage;

void img_loader_init(void);
void img_loader_shutdown(void);

/* Loads an image file via WIC or Susie 00IN (*.sph) plugins into top-down BGR24.
 * If max_dim > 0 and image exceeds max_dim on either side, scales down preserving aspect ratio. */
int img_loader_load(const wchar_t *path, int max_dim, LoadedImage *out);

void img_loader_free(LoadedImage *img);

#endif /* PICTHUNDER_IMG_LOADER_H */
