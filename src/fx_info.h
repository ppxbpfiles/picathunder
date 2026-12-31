#ifndef PICATHUNDER_FX_INFO_H
#define PICATHUNDER_FX_INFO_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>

typedef struct ExifSummary {
    int     valid;
    wchar_t model[96];
    wchar_t datetime[48];
    wchar_t exposure[96]; /* F-number, shutter, ISO, focal length */
    wchar_t comment[512]; /* WinComment (XPComment 0x9C9C) / UserComment (0x9286) */
} ExifSummary;

typedef struct CurveLut {
    uint8_t r[256];
    uint8_t g[256];
    uint8_t b[256];
    int     is_luma_map; /* 1: map luma -> RGB (built-in 4-color), 0: per-channel RGB curve */
    wchar_t name[64];
} CurveLut;

/* Reads lightweight EXIF info from JPEG APP1 (returns 1 if any EXIF field was found). */
int fx_read_jpeg_exif(const wchar_t *path, ExifSummary *out);

/* Extracts searchable metadata text (Exif WinComment/XPComment/UserComment/Model/XMP,
 * JPEG COM, PNG tEXt/iTXt, WebP EXIF/XMP) into `out`. Returns 1 if any text was found. */
int fx_extract_metadata_text(const wchar_t *path, wchar_t *out, size_t cap);

/* Initializes built-in pseudo 4-color LUT. */
void fx_curve_init_builtin_4color(CurveLut *lut);

/* Loads a .cur or .amp tone curve file. Returns 1 on success. */
int fx_curve_load_file(const wchar_t *path, CurveLut *lut);

/* Applies CurveLut to top-down BGR24 buffer (`src` -> `dst`, same dimensions & stride). */
void fx_curve_apply_bgr24(
    const CurveLut *lut,
    const uint8_t *src,
    uint8_t *dst,
    int w,
    int h,
    int stride);

/* Highlights sharp in-focus edges (Focus Peaking) in vivid red (`src` and `dst` may alias). */
void fx_apply_focus_peaking_bgr24(
    const uint8_t *src,
    uint8_t *dst,
    int w,
    int h,
    int stride);

#endif /* PICATHUNDER_FX_INFO_H */
