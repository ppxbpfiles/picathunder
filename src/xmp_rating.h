#ifndef PICATHUNDER_XMP_RATING_H
#define PICATHUNDER_XMP_RATING_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>

/* Read XMP xmp:Rating (0..5) from sidecar (.xmp) or embedded JPEG XMP APP1.
 * Returns 0 if unrated or unreadable. */
int xmp_read_rating(const wchar_t *img_path);

/* Write XMP xmp:Rating (0..5) to JPEG embedded XMP (preserving file mtime & EXIF)
 * or .xmp sidecar for RAW / PNG / WebP / AVIF / TIFF / other formats.
 * Returns 1 on success, 0 on failure. */
int xmp_write_rating(const wchar_t *img_path, int rating);

/* Format rating (0..5) as star string e.g. "★★★☆☆" */
void xmp_format_stars(int rating, wchar_t *out, size_t cap);

#endif /* PICATHUNDER_XMP_RATING_H */
