#ifndef PICTHUNDER_IMG_LOADER_H
#define PICTHUNDER_IMG_LOADER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include <stddef.h>

typedef struct ZipArchive ZipArchive;

typedef struct LoadedImage {
    int       w;
    int       h;
    int       stride;   /* 4-byte aligned, top-down BGR24 */
    uint8_t  *bgr;      /* malloc'd, size = stride * h */
    wchar_t   source_info[128];
} LoadedImage;

typedef struct AnimFrame {
    uint8_t  *bgr;      /* malloc'd top-down BGR24, size = stride * h */
    int       delay_ms; /* frame duration in ms (>= 20) */
} AnimFrame;

typedef struct AnimImage {
    int        w;
    int        h;
    int        stride;
    int        frame_count;
    AnimFrame *frames;
} AnimImage;

/* Decoder priority order */
enum {
    DECODER_ORDER_DEFAULT     = 0, /* Built-in JPEG -> WIC -> Susie */
    DECODER_ORDER_WIC_SUSIE   = 1, /* WIC -> Susie (no built-in JPEG) */
    DECODER_ORDER_SUSIE_FIRST = 2, /* Susie -> Built-in JPEG -> WIC */
    DECODER_ORDER_SUSIE_WIC   = 3, /* Susie -> WIC (no built-in JPEG) */
    DECODER_ORDER_WIC_ONLY       = 4, /* WIC only */
    DECODER_ORDER_SUSIE_ONLY     = 5, /* Susie only */
    DECODER_ORDER_JPEG_SUSIE_WIC = 6, /* Built-in JPEG -> Susie -> WIC */
    DECODER_ORDER_MAX            = 6
};

typedef struct SusiePluginDesc {
    wchar_t name[128];
    wchar_t info[160];
    wchar_t default_exts[160];
    wchar_t custom_exts[160];
    int     enabled;
    int     preview_only;
} SusiePluginDesc;

void img_loader_init(void);
void img_loader_shutdown(void);
void img_loader_set_susie_dir(const wchar_t *dir);
void img_loader_set_extra_dir(const wchar_t *dir);
void img_loader_set_decoder_config(int order, const wchar_t *susie_priority,
                                   const wchar_t *susie_exclude, const wchar_t *susie_ext_rules);
void img_loader_set_susie_preview_only(const wchar_t *susie_preview_only);
void img_loader_set_use_builtin_pdf(int enable);
int  img_loader_get_use_builtin_pdf(void);
int  img_loader_is_preview_only_ext(const wchar_t *path);
int  img_loader_is_susie_previewable(const wchar_t *path);
int  img_loader_list_susie_plugins(SusiePluginDesc *out, int max_count);

/* Binds/unbinds an active ZipArchive for virtual paths like "zip://<gen>/<index>".
   Returns the active archive generation id (0 when unbound). */
unsigned int img_loader_set_zip(ZipArchive *z);

/* RAW full-develop mode (0 = fast embedded preview, 1 = full demosaic via libraw.dll) */
void img_loader_set_raw_develop(int enable);
int  img_loader_get_raw_develop(void);
int  img_loader_has_libraw(void);

/* Loads from memory buffer (JPEG via libjpeg-turbo, others via WIC) */
int  img_loader_load_mem(const uint8_t *data, size_t size, int max_dim, const wchar_t *src_tag, LoadedImage *out);

/* Loads an image file (or "zip://<index>" virtual path) into top-down BGR24. */
int  img_loader_load(const wchar_t *path, int max_dim, LoadedImage *out);

/* Loads animated GIF/WebP frames (from file path or zip:// virtual path).
   Returns 1 if the image has >= 2 frames, 0 otherwise. */
int  img_loader_load_anim(const wchar_t *path, int max_dim, AnimImage *out);
void img_loader_free_anim(AnimImage *anim);

void img_loader_free(LoadedImage *img);

#endif /* PICTHUNDER_IMG_LOADER_H */
