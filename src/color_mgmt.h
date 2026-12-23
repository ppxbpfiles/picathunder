#ifndef PICATHUNDER_COLOR_MGMT_H
#define PICATHUNDER_COLOR_MGMT_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdint.h>
#include <stddef.h>

void color_mgmt_init(void);
void color_mgmt_shutdown(void);

void color_mgmt_set_enabled(int enable);
int  color_mgmt_get_enabled(void);

/* Extracts embedded ICC_PROFILE (APP2) from a JPEG buffer. Caller frees *out_icc. */
int  color_mgmt_extract_jpeg_icc(
    const uint8_t *jpg,
    size_t size,
    uint8_t **out_icc,
    size_t *out_sz);

/*
 * Applies ICC color transform in-place on top-down BGR24 buffer (`BM_RGBTRIPLETS`).
 * - If `src_icc` is provided, transforms `src_icc -> monitor ICC (or sRGB)`.
 * - If `src_icc` is NULL, transforms `sRGB -> monitor ICC` only when a custom monitor ICC is active.
 * Returns 1 if a transform was actually applied, 0 if skipped.
 */
int  color_mgmt_apply_bgr24(
    uint8_t *bgr,
    int w,
    int h,
    int stride,
    const uint8_t *src_icc,
    size_t src_icc_sz);

#endif /* PICATHUNDER_COLOR_MGMT_H */
