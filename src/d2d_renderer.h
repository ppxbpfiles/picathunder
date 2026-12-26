#ifndef PICATHUNDER_D2D_RENDERER_H
#define PICATHUNDER_D2D_RENDERER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

/* Dynamically loads d2d1.dll and initializes ID2D1Factory.
   Returns 1 if Direct2D is available, 0 otherwise (caller falls back to GDI). */
int d2d_renderer_init(void);

/* Releases all Direct2D resources and unloads d2d1.dll. */
void d2d_renderer_shutdown(void);

enum {
    D2D_BG_SOLID        = 0, /* Solid bg_rgb */
    D2D_BG_CAPTURE      = 1, /* Captured desktop HBITMAP (uploaded once to GPU) */
    D2D_BG_CHECKER_BLUE = 2, /* 20px pastel blue gingham check (tiled GPU brush) */
    D2D_BG_CHECKER_PINK = 3  /* 20px pastel pink gingham check (tiled GPU brush) */
};

/* Discards cached GPU bitmap (call when image buffer changes). */
void d2d_renderer_invalidate_image(void);

/* Discards cached GPU backdrop bitmap (call when desktop capture changes). */
void d2d_renderer_invalidate_backdrop(void);

/* Discards HWND render target (call on window mode switch or disabling D2D). */
void d2d_renderer_discard_target(void);

/* Pre-uploads next page's BGR24 image into a secondary GPU bitmap slot. */
void d2d_renderer_preupload(const wchar_t *path, const uint8_t *bgr24, int iw, int ih, int stride);

/* Promotes pre-uploaded GPU bitmap to active slot if path matches. Returns 1 on hit. */
int  d2d_renderer_promote_preuploaded(const wchar_t *path, uint64_t img_ver);

/* Renders BGR24 image onto hwnd via Direct2D GPU hardware acceleration.
   Returns 1 on success, 0 if unavailable/lost (caller should fall back to GDI). */
int d2d_renderer_draw(
    HWND hwnd,
    int cw, int ch,
    const uint8_t *bgr24,
    int iw, int ih, int stride,
    uint64_t img_ver,
    int dx, int dy, int dw, int dh,
    COLORREF bg_rgb,
    int bg_mode,
    HBITMAP hbm_bg);

#endif /* PICATHUNDER_D2D_RENDERER_H */
