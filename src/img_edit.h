#ifndef PICATHUNDER_IMG_EDIT_H
#define PICATHUNDER_IMG_EDIT_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "img_loader.h"

/* Deep-copies a LoadedImage (returns 1 on success). */
int img_edit_clone(const LoadedImage *src, LoadedImage *dst);

/* Flips image in-place: horizontal (horiz=1) or vertical (horiz=0). */
void img_edit_flip(LoadedImage *img, int horiz);

/* Crops image to [x0, y0, x1, y1) in image pixel coordinates. */
int img_edit_crop(LoadedImage *img, int x0, int y0, int x1, int y1);

/* Crops a rotated rectangle centered at (cx, cy) with size (crop_w, crop_h) and angle_deg. */
int img_edit_crop_rotated(LoadedImage *img, double cx, double cy, int crop_w, int crop_h, double angle_deg);

/* Shows modal X/Y/W/H numeric input dialog for DIBAS32-style precision crop. */
int img_edit_crop_rect_dialog(HWND parent, int img_w, int img_h, int *io_x, int *io_y, int *io_w, int *io_h);

/* High-quality area/bilinear resize to (new_w, new_h). */
int img_edit_resize(LoadedImage *img, int new_w, int new_h);

/*
 * Rotates image by `angle_deg` (positive = clockwise, negative = counter-clockwise)
 * using bilinear interpolation. When `auto_crop` is non-zero and |angle_deg| <= 20,
 * automatically crops to the largest inscribed rectangle to avoid dark corner wedges.
 */
int img_edit_rotate_arbitrary(LoadedImage *img, double angle_deg, int auto_crop);

/* Quick tone adjustments (in-place). */
void img_edit_auto_levels(LoadedImage *img);
uint64_t img_edit_compute_dhash64(const LoadedImage *img);
void img_edit_brightness_contrast(LoadedImage *img, int bright_delta, int contrast_delta);
void img_edit_sharpen(LoadedImage *img);
void img_edit_grayscale(LoadedImage *img);

/* Saves LoadedImage to JPEG (libjpeg-turbo, quality 1..100), PNG (WIC), or BMP. */
int img_edit_save_file(const LoadedImage *img, const wchar_t *path, int jpeg_quality);

/* Copies LoadedImage as CF_DIB to Windows clipboard. */
int img_edit_copy_to_clipboard(HWND hwnd, const LoadedImage *img);

/* Shows a lightweight modal Resize dialog; returns 1 if user clicked OK. */
int img_edit_resize_dialog(HWND parent, int cur_w, int cur_h, int *out_w, int *out_h);

/* Drawing & annotation tools (all coordinates in image pixel space). */
void img_edit_draw_line(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color, int thickness);
void img_edit_draw_brush_stroke(LoadedImage *img, double x0, double y0, double x1, double y1,
                                COLORREF color, double r0, double r1, int alpha_pct);
void img_edit_erase_stroke(LoadedImage *img, const LoadedImage *orig,
                           double x0, double y0, double x1, double y1, double r0, double r1);
void img_edit_draw_arrow(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color, int thickness);
void img_edit_fill_rect(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color);
void img_edit_mosaic_rect(LoadedImage *img, int x0, int y0, int x1, int y1, int block_sz);
void img_edit_flood_fill(LoadedImage *img, int sx, int sy, COLORREF color, int tolerance);
int  img_edit_draw_text(LoadedImage *img, int x, int y, const wchar_t *text, COLORREF color, int font_px);
int  img_edit_text_dialog(HWND parent, wchar_t *out_text, size_t out_cap, int *io_font_px);

/* Adds a solid border/padding of px pixels on all four sides. */
int  img_edit_add_border(LoadedImage *img, int px, COLORREF color);
int  img_edit_border_dialog(HWND parent, int *io_px, COLORREF *io_color);
int  img_edit_jpeg_quality_dialog(HWND parent, int *io_quality);

#endif /* PICATHUNDER_IMG_EDIT_H */
