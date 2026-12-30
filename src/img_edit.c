#include "img_edit.h"
#include <turbojpeg.h>
#include <wincodec.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static inline uint8_t clamp_u8(int v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

int img_edit_clone(const LoadedImage *src, LoadedImage *dst)
{
    size_t bytes;
    memset(dst, 0, sizeof(*dst));
    if (!src || !src->bgr || src->w <= 0 || src->h <= 0 || src->stride <= 0)
        return 0;
    bytes = (size_t)src->stride * (size_t)src->h;
    dst->bgr = (uint8_t *)malloc(bytes);
    if (!dst->bgr)
        return 0;
    memcpy(dst->bgr, src->bgr, bytes);
    dst->w = src->w;
    dst->h = src->h;
    dst->stride = src->stride;
    wcsncpy(dst->source_info, src->source_info, 127);
    dst->source_info[127] = L'\0';
    return 1;
}

void img_edit_flip(LoadedImage *img, int horiz)
{
    int y, x;
    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return;

    if (horiz) {
        for (y = 0; y < img->h; y++) {
            uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
            for (x = 0; x < img->w / 2; x++) {
                int rx = img->w - 1 - x;
                uint8_t t0 = row[x * 3 + 0];
                uint8_t t1 = row[x * 3 + 1];
                uint8_t t2 = row[x * 3 + 2];
                row[x * 3 + 0] = row[rx * 3 + 0];
                row[x * 3 + 1] = row[rx * 3 + 1];
                row[x * 3 + 2] = row[rx * 3 + 2];
                row[rx * 3 + 0] = t0;
                row[rx * 3 + 1] = t1;
                row[rx * 3 + 2] = t2;
            }
        }
    } else {
        uint8_t *tmp = (uint8_t *)malloc((size_t)img->stride);
        if (!tmp) return;
        for (y = 0; y < img->h / 2; y++) {
            uint8_t *r1 = img->bgr + (size_t)y * (size_t)img->stride;
            uint8_t *r2 = img->bgr + (size_t)(img->h - 1 - y) * (size_t)img->stride;
            memcpy(tmp, r1, (size_t)img->stride);
            memcpy(r1, r2, (size_t)img->stride);
            memcpy(r2, tmp, (size_t)img->stride);
        }
        free(tmp);
    }
}

int img_edit_crop(LoadedImage *img, int x0, int y0, int x1, int y1)
{
    int nw, nh, nstride, y;
    uint8_t *dst;

    if (!img || !img->bgr) return 0;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > img->w) x1 = img->w;
    if (y1 > img->h) y1 = img->h;
    nw = x1 - x0;
    nh = y1 - y0;
    if (nw < 2 || nh < 2) return 0;
    if (nw == img->w && nh == img->h) return 0;

    nstride = (nw * 3 + 3) & ~3;
    dst = (uint8_t *)malloc((size_t)nstride * (size_t)nh);
    if (!dst) return 0;

    for (y = 0; y < nh; y++) {
        const uint8_t *srow = img->bgr + (size_t)(y0 + y) * (size_t)img->stride + (size_t)x0 * 3;
        uint8_t *drow = dst + (size_t)y * (size_t)nstride;
        memcpy(drow, srow, (size_t)nw * 3);
        if (nw * 3 < nstride)
            memset(drow + nw * 3, 0, (size_t)(nstride - nw * 3));
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = nw;
    img->h = nh;
    img->stride = nstride;
    return 1;
}

int img_edit_resize(LoadedImage *img, int new_w, int new_h)
{
    int sw, sh, dstride, y, x;
    uint8_t *dst;

    if (!img || !img->bgr || new_w < 1 || new_h < 1 || new_w > 16384 || new_h > 16384)
        return 0;
    sw = img->w;
    sh = img->h;
    if (new_w == sw && new_h == sh)
        return 1;

    dstride = (new_w * 3 + 3) & ~3;
    dst = (uint8_t *)malloc((size_t)dstride * (size_t)new_h);
    if (!dst) return 0;

    /* Box-area average when downscaling by >= 2x; bilinear otherwise */
    if (new_w * 2 <= sw && new_h * 2 <= sh) {
        for (y = 0; y < new_h; y++) {
            int sy0 = (int)((int64_t)y * sh / new_h);
            int sy1 = (int)((int64_t)(y + 1) * sh / new_h);
            uint8_t *drow = dst + (size_t)y * (size_t)dstride;
            if (sy1 <= sy0) sy1 = sy0 + 1;
            if (sy1 > sh) sy1 = sh;
            for (x = 0; x < new_w; x++) {
                int sx0 = (int)((int64_t)x * sw / new_w);
                int sx1 = (int)((int64_t)(x + 1) * sw / new_w);
                uint32_t sb = 0, sg = 0, sr = 0, cnt = 0;
                int py, px;
                if (sx1 <= sx0) sx1 = sx0 + 1;
                if (sx1 > sw) sx1 = sw;
                for (py = sy0; py < sy1; py++) {
                    const uint8_t *srow = img->bgr + (size_t)py * (size_t)img->stride;
                    for (px = sx0; px < sx1; px++) {
                        sb += srow[px * 3 + 0];
                        sg += srow[px * 3 + 1];
                        sr += srow[px * 3 + 2];
                        cnt++;
                    }
                }
                if (cnt == 0) cnt = 1;
                drow[x * 3 + 0] = (uint8_t)((sb + cnt / 2) / cnt);
                drow[x * 3 + 1] = (uint8_t)((sg + cnt / 2) / cnt);
                drow[x * 3 + 2] = (uint8_t)((sr + cnt / 2) / cnt);
            }
            if (new_w * 3 < dstride)
                memset(drow + new_w * 3, 0, (size_t)(dstride - new_w * 3));
        }
    } else {
        for (y = 0; y < new_h; y++) {
            double fy = ((double)y + 0.5) * (double)sh / (double)new_h - 0.5;
            int y0 = (int)floor(fy);
            int y1 = y0 + 1;
            double wy = fy - (double)y0;
            const uint8_t *r0, *r1;
            uint8_t *drow = dst + (size_t)y * (size_t)dstride;
            if (y0 < 0) { y0 = 0; wy = 0.0; }
            if (y1 >= sh) y1 = sh - 1;
            r0 = img->bgr + (size_t)y0 * (size_t)img->stride;
            r1 = img->bgr + (size_t)y1 * (size_t)img->stride;
            for (x = 0; x < new_w; x++) {
                double fx = ((double)x + 0.5) * (double)sw / (double)new_w - 0.5;
                int x0 = (int)floor(fx);
                int x1 = x0 + 1;
                double wx = fx - (double)x0;
                int c;
                if (x0 < 0) { x0 = 0; wx = 0.0; }
                if (x1 >= sw) x1 = sw - 1;
                for (c = 0; c < 3; c++) {
                    double v0 = r0[x0 * 3 + c] * (1.0 - wx) + r0[x1 * 3 + c] * wx;
                    double v1 = r1[x0 * 3 + c] * (1.0 - wx) + r1[x1 * 3 + c] * wx;
                    drow[x * 3 + c] = clamp_u8((int)(v0 * (1.0 - wy) + v1 * wy + 0.5));
                }
            }
            if (new_w * 3 < dstride)
                memset(drow + new_w * 3, 0, (size_t)(dstride - new_w * 3));
        }
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = new_w;
    img->h = new_h;
    img->stride = dstride;
    return 1;
}

int img_edit_rotate_arbitrary(LoadedImage *img, double angle_deg, int auto_crop)
{
    int sw, sh, dw, dh, dstride, y, x;
    double rad, ca, sa, abs_deg;
    double cx_s, cy_s, cx_d, cy_d;
    uint8_t *dst;

    if (!img || !img->bgr || img->w < 4 || img->h < 4)
        return 0;
    if (fabs(angle_deg) < 0.01)
        return 0;

    sw = img->w;
    sh = img->h;
    abs_deg = fabs(angle_deg);
    rad = angle_deg * M_PI / 180.0;
    ca = cos(rad);
    sa = sin(rad);

    if (auto_crop && abs_deg <= 20.0) {
        /* Largest inscribed rectangle preserving aspect ratio */
        double ac = fabs(ca), as = fabs(sa);
        double aspect = (sw >= sh) ? ((double)sw / (double)sh) : ((double)sh / (double)sw);
        double scale = 1.0 / (ac + as * aspect);
        dw = (int)floor((double)sw * scale);
        dh = (int)floor((double)sh * scale);
        if (dw < 4) dw = 4;
        if (dh < 4) dh = 4;
    } else {
        dw = sw;
        dh = sh;
    }

    dstride = (dw * 3 + 3) & ~3;
    dst = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!dst) return 0;

    cx_s = 0.5 * (double)(sw - 1);
    cy_s = 0.5 * (double)(sh - 1);
    cx_d = 0.5 * (double)(dw - 1);
    cy_d = 0.5 * (double)(dh - 1);

    /* Inverse map: dst (clockwise by +rad) <- src rotated by -rad */
    for (y = 0; y < dh; y++) {
        double dy = (double)y - cy_d;
        uint8_t *drow = dst + (size_t)y * (size_t)dstride;
        for (x = 0; x < dw; x++) {
            double dx = (double)x - cx_d;
            double sx =  dx * ca + dy * sa + cx_s;
            double sy = -dx * sa + dy * ca + cy_s;
            int x0 = (int)floor(sx);
            int y0 = (int)floor(sy);
            if (x0 >= 0 && x0 + 1 < sw && y0 >= 0 && y0 + 1 < sh) {
                double wx = sx - (double)x0;
                double wy = sy - (double)y0;
                const uint8_t *r0 = img->bgr + (size_t)y0 * (size_t)img->stride;
                const uint8_t *r1 = r0 + img->stride;
                int c;
                for (c = 0; c < 3; c++) {
                    double v0 = r0[x0 * 3 + c] * (1.0 - wx) + r0[(x0 + 1) * 3 + c] * wx;
                    double v1 = r1[x0 * 3 + c] * (1.0 - wx) + r1[(x0 + 1) * 3 + c] * wx;
                    drow[x * 3 + c] = clamp_u8((int)(v0 * (1.0 - wy) + v1 * wy + 0.5));
                }
            } else {
                drow[x * 3 + 0] = 16;
                drow[x * 3 + 1] = 16;
                drow[x * 3 + 2] = 18;
            }
        }
        if (dw * 3 < dstride)
            memset(drow + dw * 3, 0, (size_t)(dstride - dw * 3));
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = dw;
    img->h = dh;
    img->stride = dstride;
    return 1;
}

/* Center-weighted auto-levels pass (balances contrast & white balance without clipping edges) */
static void auto_levels_center_weighted_pass(LoadedImage *img, double clip_ratio, double wb_blend)
{
    uint64_t hist[3][256];
    uint64_t hist_all[256];
    uint8_t lut[3][256];
    uint64_t total_w = 0, cut;
    int y, x, c, i;
    int cx0 = img->w / 5, cx1 = (img->w * 4) / 5;
    int cy0 = img->h / 5, cy1 = (img->h * 4) / 5;
    int lo_all = 0, hi_all = 255;

    memset(hist, 0, sizeof(hist));
    memset(hist_all, 0, sizeof(hist_all));

    for (y = 0; y < img->h; y++) {
        const uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        int in_cy = (y >= cy0 && y < cy1);
        for (x = 0; x < img->w; x++) {
            uint64_t wt = (in_cy && x >= cx0 && x < cx1) ? 3ULL : 1ULL;
            uint8_t b = row[x * 3 + 0];
            uint8_t g = row[x * 3 + 1];
            uint8_t r = row[x * 3 + 2];
            uint8_t lum = (uint8_t)((r * 77u + g * 150u + b * 29u) >> 8);
            hist[0][b] += wt;
            hist[1][g] += wt;
            hist[2][r] += wt;
            hist_all[lum] += wt;
            total_w += wt;
        }
    }

    if (total_w == 0) return;
    cut = (uint64_t)((double)total_w * clip_ratio);

    /* Global luminance bounds (prevents unnatural color cast on sunset / monochrome scenes) */
    {
        uint64_t acc = 0;
        for (i = 0; i < 256; i++) { acc += hist_all[i]; if (acc > cut) { lo_all = i; break; } }
        acc = 0;
        for (i = 255; i >= 0; i--) { acc += hist_all[i]; if (acc > cut) { hi_all = i; break; } }
    }

    for (c = 0; c < 3; c++) {
        int lo = 0, hi = 255;
        uint64_t acc = 0;
        for (i = 0; i < 256; i++) { acc += hist[c][i]; if (acc > cut) { lo = i; break; } }
        acc = 0;
        for (i = 255; i >= 0; i--) { acc += hist[c][i]; if (acc > cut) { hi = i; break; } }

        /* Blend per-channel bounds with luminance bounds for natural white balance */
        lo = (int)((double)lo * wb_blend + (double)lo_all * (1.0 - wb_blend) + 0.5);
        hi = (int)((double)hi * wb_blend + (double)hi_all * (1.0 - wb_blend) + 0.5);

        if (hi <= lo + 4) {
            for (i = 0; i < 256; i++) lut[c][i] = (uint8_t)i;
        } else {
            for (i = 0; i < 256; i++) {
                int v = (i - lo) * 255 / (hi - lo);
                lut[c][i] = clamp_u8(v);
            }
        }
    }

    for (y = 0; y < img->h; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = 0; x < img->w; x++) {
            row[x * 3 + 0] = lut[0][row[x * 3 + 0]];
            row[x * 3 + 1] = lut[1][row[x * 3 + 1]];
            row[x * 3 + 2] = lut[2][row[x * 3 + 2]];
        }
    }
}

/* Local shadow lift (lifts dark regions using a low-frequency illumination map
   while keeping highlights and bright boundaries intact) */
static void auto_levels_shadow_lift(LoadedImage *img, double strength)
{
    int gw, gh, y, x, pass;
    float *map = NULL, *tmp = NULL;
    uint32_t *cnt = NULL;

    if (!img || !img->bgr || img->w < 4 || img->h < 4 || strength <= 0.01)
        return;

    if (img->w >= img->h) {
        gw = 64;
        gh = (img->h * 64 + img->w / 2) / img->w;
    } else {
        gh = 64;
        gw = (img->w * 64 + img->h / 2) / img->h;
    }
    if (gw < 4) gw = 4;
    if (gh < 4) gh = 4;

    map = (float *)calloc((size_t)gw * (size_t)gh, sizeof(float));
    tmp = (float *)calloc((size_t)gw * (size_t)gh, sizeof(float));
    cnt = (uint32_t *)calloc((size_t)gw * (size_t)gh, sizeof(uint32_t));
    if (!map || !tmp || !cnt) {
        free(map); free(tmp); free(cnt);
        return;
    }

    /* 1. Build low-res average luminance map */
    for (y = 0; y < img->h; y++) {
        const uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        int gy = (int)(((int64_t)y * gh) / img->h);
        if (gy >= gh) gy = gh - 1;
        for (x = 0; x < img->w; x++) {
            int gx = (int)(((int64_t)x * gw) / img->w);
            size_t gi;
            float lum;
            if (gx >= gw) gx = gw - 1;
            gi = (size_t)gy * (size_t)gw + (size_t)gx;
            lum = (float)(row[x * 3 + 2] * 77u + row[x * 3 + 1] * 150u + row[x * 3 + 0] * 29u) / 256.0f;
            map[gi] += lum;
            cnt[gi]++;
        }
    }
    for (y = 0; y < gw * gh; y++) {
        if (cnt[y] > 0) map[y] /= (float)cnt[y];
    }

    /* 2. Smooth illumination map (2 passes of 3x3 Gaussian blur) */
    for (pass = 0; pass < 2; pass++) {
        for (y = 0; y < gh; y++) {
            int y0 = (y > 0) ? y - 1 : 0;
            int y2 = (y + 1 < gh) ? y + 1 : gh - 1;
            for (x = 0; x < gw; x++) {
                int x0 = (x > 0) ? x - 1 : 0;
                int x2 = (x + 1 < gw) ? x + 1 : gw - 1;
                float s =
                    map[y0 * gw + x0] + 2.0f * map[y0 * gw + x] + map[y0 * gw + x2] +
                    2.0f * map[y * gw + x0] + 4.0f * map[y * gw + x] + 2.0f * map[y * gw + x2] +
                    map[y2 * gw + x0] + 2.0f * map[y2 * gw + x] + map[y2 * gw + x2];
                tmp[y * gw + x] = s * (1.0f / 16.0f);
            }
        }
        memcpy(map, tmp, (size_t)gw * (size_t)gh * sizeof(float));
    }

    /* 3. Apply smooth shadow-only lift with bilinear map sampling & highlight protection */
    for (y = 0; y < img->h; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        double fy = ((double)y + 0.5) * (double)gh / (double)img->h - 0.5;
        int gy0 = (int)floor(fy);
        int gy1 = gy0 + 1;
        double wy = fy - (double)gy0;
        if (gy0 < 0) { gy0 = 0; wy = 0.0; }
        if (gy1 >= gh) gy1 = gh - 1;

        for (x = 0; x < img->w; x++) {
            double fx = ((double)x + 0.5) * (double)gw / (double)img->w - 0.5;
            int gx0 = (int)floor(fx);
            int gx1 = gx0 + 1;
            double wx = fx - (double)gx0;
            double loc_l, darkness, b, g, r, lum, px_protect, gain;

            if (gx0 < 0) { gx0 = 0; wx = 0.0; }
            if (gx1 >= gw) gx1 = gw - 1;

            loc_l = (map[gy0 * gw + gx0] * (1.0 - wx) + map[gy0 * gw + gx1] * wx) * (1.0 - wy) +
                    (map[gy1 * gw + gx0] * (1.0 - wx) + map[gy1 * gw + gx1] * wx) * wy;

            if (loc_l >= 145.0)
                continue;

            darkness = (145.0 - loc_l) / 145.0; /* 0..1 */
            b = (double)row[x * 3 + 0];
            g = (double)row[x * 3 + 1];
            r = (double)row[x * 3 + 2];
            lum = (r * 0.299 + g * 0.587 + b * 0.114);
            if (lum < 1.0) continue;

            /* Protect bright pixels adjacent to dark regions (prevents edge halos) */
            px_protect = (lum < 190.0) ? ((190.0 - lum) / 190.0) : 0.0;
            if (px_protect <= 0.0) continue;

            /* Gentle shadow gamma boost preserving RGB chroma ratios */
            {
                double gamma = 1.0 - strength * darkness * px_protect * 0.48;
                double new_lum = 255.0 * pow(lum / 255.0, gamma);
                gain = new_lum / lum;
                if (gain > 2.2) gain = 2.2;
                row[x * 3 + 0] = clamp_u8((int)(b * gain + 0.5));
                row[x * 3 + 1] = clamp_u8((int)(g * gain + 0.5));
                row[x * 3 + 2] = clamp_u8((int)(r * gain + 0.5));
            }
        }
    }

    free(map);
    free(tmp);
    free(cnt);
}

void img_edit_auto_levels(LoadedImage *img)
{
    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return;

    /* 3-stage auto-levels pipeline:
       1. Center-weighted contrast & white-balance recovery
       2. Local shadow lift (brightens dark areas without blowing out highlights)
       3. Final crisp contrast finish */
    auto_levels_center_weighted_pass(img, 0.004, 0.72);
    auto_levels_shadow_lift(img, 0.75);
    auto_levels_center_weighted_pass(img, 0.002, 0.25);
}

uint64_t img_edit_compute_dhash64(const LoadedImage *img)
{
    uint32_t g[8][9];
    uint64_t hash = 0;
    int y, x;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return 0;

    for (y = 0; y < 8; y++) {
        int y0 = (y * img->h) / 8;
        int y1 = ((y + 1) * img->h) / 8;
        if (y1 <= y0) y1 = y0 + 1;
        if (y1 > img->h) y1 = img->h;
        for (x = 0; x < 9; x++) {
            int x0 = (x * img->w) / 9;
            int x1 = ((x + 1) * img->w) / 9;
            uint64_t sum = 0, cnt = 0;
            int py, px;
            if (x1 <= x0) x1 = x0 + 1;
            if (x1 > img->w) x1 = img->w;
            for (py = y0; py < y1; py++) {
                const uint8_t *row = img->bgr + (size_t)py * (size_t)img->stride;
                for (px = x0; px < x1; px++) {
                    uint32_t b = row[px * 3 + 0];
                    uint32_t gr = row[px * 3 + 1];
                    uint32_t r = row[px * 3 + 2];
                    sum += (r * 77u + gr * 150u + b * 29u) >> 8;
                    cnt++;
                }
            }
            g[y][x] = cnt ? (uint32_t)(sum / cnt) : 0;
        }
    }

    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            if (g[y][x] > g[y][x + 1])
                hash |= (1ULL << (y * 8 + x));
        }
    }
    return hash;
}

void img_edit_brightness_contrast(LoadedImage *img, int bright_delta, int contrast_delta)
{
    uint8_t lut[256];
    double factor;
    int i, y, x;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return;

    factor = (259.0 * ((double)contrast_delta + 255.0)) / (255.0 * (259.0 - (double)contrast_delta));
    for (i = 0; i < 256; i++) {
        double v = factor * ((double)i - 128.0) + 128.0 + (double)bright_delta;
        lut[i] = clamp_u8((int)(v + 0.5));
    }

    for (y = 0; y < img->h; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = 0; x < img->w; x++) {
            row[x * 3 + 0] = lut[row[x * 3 + 0]];
            row[x * 3 + 1] = lut[row[x * 3 + 1]];
            row[x * 3 + 2] = lut[row[x * 3 + 2]];
        }
    }
}

void img_edit_sharpen(LoadedImage *img)
{
    size_t bytes;
    uint8_t *src;
    int y, x, c;

    if (!img || !img->bgr || img->w < 3 || img->h < 3)
        return;

    bytes = (size_t)img->stride * (size_t)img->h;
    src = (uint8_t *)malloc(bytes);
    if (!src) return;
    memcpy(src, img->bgr, bytes);

    /* Moderate unsharp kernel: center * 5 - (up + down + left + right) blended 50% */
    for (y = 1; y < img->h - 1; y++) {
        const uint8_t *ru = src + (size_t)(y - 1) * (size_t)img->stride;
        const uint8_t *rc = src + (size_t)y * (size_t)img->stride;
        const uint8_t *rd = src + (size_t)(y + 1) * (size_t)img->stride;
        uint8_t *drow = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = 1; x < img->w - 1; x++) {
            for (c = 0; c < 3; c++) {
                int idx = x * 3 + c;
                int sharp = 5 * rc[idx] - ru[idx] - rd[idx] - rc[idx - 3] - rc[idx + 3];
                int v = (rc[idx] + sharp) >> 1;
                drow[idx] = clamp_u8(v);
            }
        }
    }
    free(src);
}

void img_edit_grayscale(LoadedImage *img)
{
    int y, x;
    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return;
    for (y = 0; y < img->h; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = 0; x < img->w; x++) {
            uint8_t lum = (uint8_t)((row[x * 3 + 2] * 77u + row[x * 3 + 1] * 150u + row[x * 3 + 0] * 29u) >> 8);
            row[x * 3 + 0] = lum;
            row[x * 3 + 1] = lum;
            row[x * 3 + 2] = lum;
        }
    }
}

static int save_bmp_file(const LoadedImage *img, const wchar_t *path)
{
    HANDLE h;
    BITMAPFILEHEADER bfh;
    BITMAPINFOHEADER bih;
    DWORD wr = 0;
    int y;

    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;

    memset(&bfh, 0, sizeof(bfh));
    memset(&bih, 0, sizeof(bih));
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(bfh) + sizeof(bih);
    bfh.bfSize = bfh.bfOffBits + (DWORD)img->stride * (DWORD)img->h;

    bih.biSize = sizeof(bih);
    bih.biWidth = img->w;
    bih.biHeight = img->h; /* bottom-up standard BMP */
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = (DWORD)img->stride * (DWORD)img->h;

    if (!WriteFile(h, &bfh, sizeof(bfh), &wr, NULL) ||
        !WriteFile(h, &bih, sizeof(bih), &wr, NULL)) {
        CloseHandle(h);
        return 0;
    }
    for (y = img->h - 1; y >= 0; y--) {
        const uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        if (!WriteFile(h, row, (DWORD)img->stride, &wr, NULL)) {
            CloseHandle(h);
            return 0;
        }
    }
    CloseHandle(h);
    return 1;
}

static int save_jpeg_file(const LoadedImage *img, const wchar_t *path, int quality)
{
    tjhandle tj = tjInitCompress();
    unsigned char *jbuf = NULL;
    unsigned long jsz = 0;
    HANDLE h;
    DWORD wr = 0;
    int ok = 0;

    if (!tj) return 0;
    if (quality < 10) quality = 10;
    if (quality > 100) quality = 100;

    if (tjCompress2(tj, img->bgr, img->w, img->stride, img->h,
                    TJPF_BGR, &jbuf, &jsz, TJSAMP_444, quality, TJFLAG_FASTDCT) == 0 && jbuf) {
        h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            if (WriteFile(h, jbuf, (DWORD)jsz, &wr, NULL) && wr == (DWORD)jsz)
                ok = 1;
            CloseHandle(h);
        }
    }
    if (jbuf) tjFree(jbuf);
    tjDestroy(tj);
    return ok;
}

static int save_png_wic_file(const LoadedImage *img, const wchar_t *path)
{
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapEncoder *enc = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
    HRESULT hr;
    int ok = 0;

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void **)&factory);
    if (FAILED(hr) || !factory) return 0;

    if (FAILED(factory->lpVtbl->CreateStream(factory, &stream)) || !stream) goto done;
    if (FAILED(stream->lpVtbl->InitializeFromFilename(stream, path, GENERIC_WRITE))) goto done;
    if (FAILED(factory->lpVtbl->CreateEncoder(factory, &GUID_ContainerFormatPng, NULL, &enc)) || !enc) goto done;
    if (FAILED(enc->lpVtbl->Initialize(enc, (IStream *)stream, WICBitmapEncoderNoCache))) goto done;
    if (FAILED(enc->lpVtbl->CreateNewFrame(enc, &frame, NULL)) || !frame) goto done;
    if (FAILED(frame->lpVtbl->Initialize(frame, NULL))) goto done;
    if (FAILED(frame->lpVtbl->SetSize(frame, (UINT)img->w, (UINT)img->h))) goto done;
    if (FAILED(frame->lpVtbl->SetPixelFormat(frame, &pf))) goto done;
    if (FAILED(frame->lpVtbl->WritePixels(frame, (UINT)img->h, (UINT)img->stride,
                                          (UINT)((size_t)img->stride * (size_t)img->h), img->bgr))) goto done;
    if (FAILED(frame->lpVtbl->Commit(frame))) goto done;
    if (FAILED(enc->lpVtbl->Commit(enc))) goto done;
    ok = 1;

done:
    if (frame) frame->lpVtbl->Release(frame);
    if (enc) enc->lpVtbl->Release(enc);
    if (stream) stream->lpVtbl->Release(stream);
    if (factory) factory->lpVtbl->Release(factory);
    return ok;
}

int img_edit_save_file(const LoadedImage *img, const wchar_t *path, int jpeg_quality)
{
    const wchar_t *dot;
    if (!img || !img->bgr || !path || !path[0])
        return 0;
    dot = wcsrchr(path, L'.');
    if (dot && _wcsicmp(dot, L".bmp") == 0)
        return save_bmp_file(img, path);
    if (dot && _wcsicmp(dot, L".png") == 0)
        return save_png_wic_file(img, path);
    return save_jpeg_file(img, path, jpeg_quality > 0 ? jpeg_quality : 92);
}

int img_edit_copy_to_clipboard(HWND hwnd, const LoadedImage *img)
{
    size_t img_bytes, total;
    HGLOBAL hMem;
    uint8_t *dst;
    BITMAPINFOHEADER *bih;
    int y;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return 0;

    img_bytes = (size_t)img->stride * (size_t)img->h;
    total = sizeof(BITMAPINFOHEADER) + img_bytes;
    hMem = GlobalAlloc(GMEM_MOVEABLE, total);
    if (!hMem) return 0;

    dst = (uint8_t *)GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        return 0;
    }
    bih = (BITMAPINFOHEADER *)dst;
    memset(bih, 0, sizeof(*bih));
    bih->biSize = sizeof(*bih);
    bih->biWidth = img->w;
    bih->biHeight = img->h; /* bottom-up DIB for maximum compatibility */
    bih->biPlanes = 1;
    bih->biBitCount = 24;
    bih->biCompression = BI_RGB;
    bih->biSizeImage = (DWORD)img_bytes;

    for (y = 0; y < img->h; y++) {
        memcpy(dst + sizeof(*bih) + (size_t)(img->h - 1 - y) * (size_t)img->stride,
               img->bgr + (size_t)y * (size_t)img->stride,
               (size_t)img->stride);
    }
    GlobalUnlock(hMem);

    if (OpenClipboard(hwnd)) {
        EmptyClipboard();
        SetClipboardData(CF_DIB, hMem);
        CloseClipboard();
        return 1;
    }
    GlobalFree(hMem);
    return 0;
}

/* -------------------------------------------------------------------------
 * Lightweight programmatic Win32 Resize dialog (no .rc resource needed)
 * ------------------------------------------------------------------------- */

enum {
    IDC_RSZ_W   = 301,
    IDC_RSZ_H   = 302,
    IDC_RSZ_PCT = 303,
    IDC_RSZ_ASP = 304
};

typedef struct ResizeDlgState {
    int cur_w, cur_h;
    int out_w, out_h;
    int keep_aspect;
    int updating;
    int accepted;
    HWND hw_w, hw_h, hw_pct, hw_asp;
} ResizeDlgState;

static LRESULT CALLBACK resize_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    ResizeDlgState *st = (ResizeDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        HFONT hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        wchar_t buf[32];
        st = (ResizeDlgState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        CreateWindowW(L"STATIC", L"\u5E45 (px):", WS_CHILD | WS_VISIBLE,
                      16, 18, 70, 20, hwnd, NULL, cs->hInstance, NULL);
        _snwprintf(buf, 31, L"%d", st->cur_w);
        st->hw_w = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf,
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      92, 15, 95, 23, hwnd, (HMENU)(INT_PTR)IDC_RSZ_W, cs->hInstance, NULL);

        CreateWindowW(L"STATIC", L"\u9AD8\u3055 (px):", WS_CHILD | WS_VISIBLE,
                      16, 48, 70, 20, hwnd, NULL, cs->hInstance, NULL);
        _snwprintf(buf, 31, L"%d", st->cur_h);
        st->hw_h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf,
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      92, 45, 95, 23, hwnd, (HMENU)(INT_PTR)IDC_RSZ_H, cs->hInstance, NULL);

        CreateWindowW(L"STATIC", L"\u500D\u7387 (%):", WS_CHILD | WS_VISIBLE,
                      16, 78, 70, 20, hwnd, NULL, cs->hInstance, NULL);
        st->hw_pct = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"100",
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      92, 75, 95, 23, hwnd, (HMENU)(INT_PTR)IDC_RSZ_PCT, cs->hInstance, NULL);

        st->hw_asp = CreateWindowW(L"BUTTON", L"\u7E26\u6A2A\u6BD4\u3092\u7DAD\u6301",
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                      16, 108, 170, 20, hwnd, (HMENU)(INT_PTR)IDC_RSZ_ASP, cs->hInstance, NULL);
        SendMessageW(st->hw_asp, BM_SETCHECK, BST_CHECKED, 0);

        CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                      24, 142, 76, 26, hwnd, (HMENU)(INT_PTR)IDOK, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"\u30AD\u30E3\u30F3\u30BB\u30EB", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                      110, 142, 76, 26, hwnd, (HMENU)(INT_PTR)IDCANCEL, cs->hInstance, NULL);

        {
            HWND child = GetWindow(hwnd, GW_CHILD);
            while (child) {
                SendMessageW(child, WM_SETFONT, (WPARAM)hf, FALSE);
                child = GetWindow(child, GW_HWNDNEXT);
            }
        }
        SetFocus(st->hw_w);
        SendMessageW(st->hw_w, EM_SETSEL, 0, -1);
        return 0;
    }

    case WM_COMMAND:
        if (!st) break;
        if (HIWORD(wParam) == EN_CHANGE && !st->updating) {
            int id = LOWORD(wParam);
            wchar_t buf[32];
            st->updating = 1;
            if (id == IDC_RSZ_W && st->keep_aspect) {
                int w = GetDlgItemInt(hwnd, IDC_RSZ_W, NULL, FALSE);
                if (w > 0 && st->cur_w > 0) {
                    int h = (int)((int64_t)w * st->cur_h / st->cur_w);
                    int p = (int)((int64_t)w * 100 / st->cur_w);
                    if (h < 1) h = 1;
                    _snwprintf(buf, 31, L"%d", h); SetWindowTextW(st->hw_h, buf);
                    _snwprintf(buf, 31, L"%d", p); SetWindowTextW(st->hw_pct, buf);
                }
            } else if (id == IDC_RSZ_H && st->keep_aspect) {
                int h = GetDlgItemInt(hwnd, IDC_RSZ_H, NULL, FALSE);
                if (h > 0 && st->cur_h > 0) {
                    int w = (int)((int64_t)h * st->cur_w / st->cur_h);
                    int p = (int)((int64_t)h * 100 / st->cur_h);
                    if (w < 1) w = 1;
                    _snwprintf(buf, 31, L"%d", w); SetWindowTextW(st->hw_w, buf);
                    _snwprintf(buf, 31, L"%d", p); SetWindowTextW(st->hw_pct, buf);
                }
            } else if (id == IDC_RSZ_PCT) {
                int p = GetDlgItemInt(hwnd, IDC_RSZ_PCT, NULL, FALSE);
                if (p > 0 && p <= 1000) {
                    int w = (int)((int64_t)st->cur_w * p / 100);
                    int h = (int)((int64_t)st->cur_h * p / 100);
                    if (w < 1) w = 1;
                    if (h < 1) h = 1;
                    _snwprintf(buf, 31, L"%d", w); SetWindowTextW(st->hw_w, buf);
                    _snwprintf(buf, 31, L"%d", h); SetWindowTextW(st->hw_h, buf);
                }
            }
            st->updating = 0;
        } else if (LOWORD(wParam) == IDC_RSZ_ASP) {
            st->keep_aspect = (SendMessageW(st->hw_asp, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
        } else if (LOWORD(wParam) == IDOK) {
            int w = (int)GetDlgItemInt(hwnd, IDC_RSZ_W, NULL, FALSE);
            int h = (int)GetDlgItemInt(hwnd, IDC_RSZ_H, NULL, FALSE);
            if (w >= 1 && h >= 1 && w <= 16384 && h <= 16384) {
                st->out_w = w;
                st->out_h = h;
                st->accepted = 1;
                DestroyWindow(hwnd);
            }
            return 0;
        } else if (LOWORD(wParam) == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int img_edit_resize_dialog(HWND parent, int cur_w, int cur_h, int *out_w, int *out_h)
{
    static int cls_reg = 0;
    WNDCLASSW wc;
    ResizeDlgState st;
    RECT pr;
    int dw = 224, dh = 212, x, y;
    HWND dlg;
    MSG msg;

    if (!cls_reg) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = resize_dlg_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicathunderResizeDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    memset(&st, 0, sizeof(st));
    st.cur_w = cur_w;
    st.cur_h = cur_h;
    st.keep_aspect = 1;

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - dw) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - dh) / 2;

    EnableWindow(parent, FALSE);
    dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"PicathunderResizeDlg",
        L"\u30EA\u30B5\u30A4\u30BA (\u89E3\u50CF\u5EA6\u5909\u66F4)",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh,
        parent, NULL, GetModuleHandleW(NULL), &st);

    if (dlg) {
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                DestroyWindow(dlg);
                break;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (st.accepted) {
        *out_w = st.out_w;
        *out_h = st.out_h;
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Drawing & annotation tools (line, fill rect, flood fill, text)
 * ------------------------------------------------------------------------- */

static void draw_disc(LoadedImage *img, int cx, int cy, int r, uint8_t b, uint8_t g, uint8_t red)
{
    int dy, dx;
    int r2 = r * r;
    int y0 = cy - r, y1 = cy + r;
    int x0 = cx - r, x1 = cx + r;
    if (y0 < 0) y0 = 0;
    if (y1 >= img->h) y1 = img->h - 1;
    if (x0 < 0) x0 = 0;
    if (x1 >= img->w) x1 = img->w - 1;
    for (dy = y0; dy <= y1; dy++) {
        uint8_t *row = img->bgr + (size_t)dy * (size_t)img->stride;
        int ddy = dy - cy;
        for (dx = x0; dx <= x1; dx++) {
            int ddx = dx - cx;
            if (ddx * ddx + ddy * ddy <= r2) {
                row[dx * 3 + 0] = b;
                row[dx * 3 + 1] = g;
                row[dx * 3 + 2] = red;
            }
        }
    }
}

void img_edit_draw_line(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color, int thickness)
{
    uint8_t red = GetRValue(color), g = GetGValue(color), b = GetBValue(color);
    int r = (thickness > 1) ? (thickness / 2) : 0;
    int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0)
        return;

    for (;;) {
        if (r == 0) {
            if (x0 >= 0 && x0 < img->w && y0 >= 0 && y0 < img->h) {
                uint8_t *px = img->bgr + (size_t)y0 * (size_t)img->stride + (size_t)x0 * 3;
                px[0] = b; px[1] = g; px[2] = red;
            }
        } else {
            draw_disc(img, x0, y0, r, b, g, red);
        }
        if (x0 == x1 && y0 == y1) break;
        {
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }
}

void img_edit_draw_arrow(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color, int thickness)
{
    double dx, dy, len, ux, uy, px, py, hlen, hw;
    double tx, ty, lx, ly, rx, ry;
    int bx, by, minx, maxx, miny, maxy, y, x;
    uint8_t red = GetRValue(color), g = GetGValue(color), b = GetBValue(color);

    if (!img || !img->bgr) return;
    if (thickness < 1) thickness = 1;
    dx = (double)(x1 - x0);
    dy = (double)(y1 - y0);
    len = sqrt(dx * dx + dy * dy);
    if (len < 2.0) {
        img_edit_draw_line(img, x0, y0, x1, y1, color, thickness);
        return;
    }

    ux = dx / len;
    uy = dy / len;
    px = -uy;
    py =  ux;

    hlen = (double)thickness * 4.5;
    if (hlen < 14.0) hlen = 14.0;
    if (hlen > len * 0.65) hlen = len * 0.65;
    hw = hlen * 0.45;

    bx = (int)((double)x1 - ux * hlen * 0.72 + 0.5);
    by = (int)((double)y1 - uy * hlen * 0.72 + 0.5);
    img_edit_draw_line(img, x0, y0, bx, by, color, thickness);

    tx = (double)x1;
    ty = (double)y1;
    lx = tx - ux * hlen + px * hw;
    ly = ty - uy * hlen + py * hw;
    rx = tx - ux * hlen - px * hw;
    ry = ty - uy * hlen - py * hw;

    minx = (int)floor(tx < lx ? (tx < rx ? tx : rx) : (lx < rx ? lx : rx));
    maxx = (int)ceil (tx > lx ? (tx > rx ? tx : rx) : (lx > rx ? lx : rx));
    miny = (int)floor(ty < ly ? (ty < ry ? ty : ry) : (ly < ry ? ly : ry));
    maxy = (int)ceil (ty > ly ? (ty > ry ? ty : ry) : (ly > ry ? ly : ry));
    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= img->w) maxx = img->w - 1;
    if (maxy >= img->h) maxy = img->h - 1;

    for (y = miny; y <= maxy; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        double pyc = (double)y + 0.5;
        for (x = minx; x <= maxx; x++) {
            double pxc = (double)x + 0.5;
            double e0 = (lx - tx) * (pyc - ty) - (ly - ty) * (pxc - tx);
            double e1 = (rx - lx) * (pyc - ly) - (ry - ly) * (pxc - lx);
            double e2 = (tx - rx) * (pyc - ry) - (ty - ry) * (pxc - rx);
            if ((e0 >= 0.0 && e1 >= 0.0 && e2 >= 0.0) ||
                (e0 <= 0.0 && e1 <= 0.0 && e2 <= 0.0)) {
                row[x * 3 + 0] = b;
                row[x * 3 + 1] = g;
                row[x * 3 + 2] = red;
            }
        }
    }
}

void img_edit_fill_rect(LoadedImage *img, int x0, int y0, int x1, int y1, COLORREF color)
{
    uint8_t red = GetRValue(color), g = GetGValue(color), b = GetBValue(color);
    int y, x;
    if (!img || !img->bgr) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= img->w) x1 = img->w - 1;
    if (y1 >= img->h) y1 = img->h - 1;
    for (y = y0; y <= y1; y++) {
        uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
        for (x = x0; x <= x1; x++) {
            row[x * 3 + 0] = b;
            row[x * 3 + 1] = g;
            row[x * 3 + 2] = red;
        }
    }
}

void img_edit_mosaic_rect(LoadedImage *img, int x0, int y0, int x1, int y1, int block_sz)
{
    int by, bx, y, x;
    if (!img || !img->bgr) return;
    if (block_sz < 4) block_sz = 4;
    if (block_sz > 128) block_sz = 128;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= img->w) x1 = img->w - 1;
    if (y1 >= img->h) y1 = img->h - 1;
    if (x0 > x1 || y0 > y1) return;

    for (by = y0; by <= y1; by += block_sz) {
        int by_end = by + block_sz - 1;
        if (by_end > y1) by_end = y1;
        for (bx = x0; bx <= x1; bx += block_sz) {
            int bx_end = bx + block_sz - 1;
            uint64_t sb = 0, sg = 0, sr = 0, cnt = 0;
            uint8_t ab, ag, ar;
            if (bx_end > x1) bx_end = x1;
            for (y = by; y <= by_end; y++) {
                const uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
                for (x = bx; x <= bx_end; x++) {
                    sb += row[x * 3 + 0];
                    sg += row[x * 3 + 1];
                    sr += row[x * 3 + 2];
                    cnt++;
                }
            }
            if (cnt == 0) continue;
            ab = (uint8_t)(sb / cnt);
            ag = (uint8_t)(sg / cnt);
            ar = (uint8_t)(sr / cnt);
            for (y = by; y <= by_end; y++) {
                uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
                for (x = bx; x <= bx_end; x++) {
                    row[x * 3 + 0] = ab;
                    row[x * 3 + 1] = ag;
                    row[x * 3 + 2] = ar;
                }
            }
        }
    }
}

void img_edit_flood_fill(LoadedImage *img, int sx, int sy, COLORREF color, int tolerance)
{
    uint8_t fr = GetRValue(color), fg = GetGValue(color), fb = GetBValue(color);
    uint8_t tb, tg, tr;
    uint8_t *vis;
    int *qx, *qy;
    size_t head = 0, tail = 0, cap;
    int w, h;

    if (!img || !img->bgr) return;
    w = img->w; h = img->h;
    if (sx < 0 || sx >= w || sy < 0 || sy >= h) return;

    {
        const uint8_t *sp = img->bgr + (size_t)sy * (size_t)img->stride + (size_t)sx * 3;
        tb = sp[0]; tg = sp[1]; tr = sp[2];
    }
    if (abs((int)tb - (int)fb) <= 2 && abs((int)tg - (int)fg) <= 2 && abs((int)tr - (int)fr) <= 2)
        return;

    cap = (size_t)w * (size_t)h;
    vis = (uint8_t *)calloc(cap, 1);
    qx  = (int *)malloc(cap * sizeof(int));
    qy  = (int *)malloc(cap * sizeof(int));
    if (!vis || !qx || !qy) {
        free(vis); free(qx); free(qy);
        return;
    }

    vis[(size_t)sy * (size_t)w + (size_t)sx] = 1;
    qx[tail] = sx; qy[tail] = sy; tail++;

    while (head < tail) {
        int x = qx[head];
        int y = qy[head];
        uint8_t *px = img->bgr + (size_t)y * (size_t)img->stride + (size_t)x * 3;
        int d;
        static const int dx4[4] = { 1, -1, 0, 0 };
        static const int dy4[4] = { 0, 0, 1, -1 };
        head++;

        px[0] = fb; px[1] = fg; px[2] = fr;

        for (d = 0; d < 4; d++) {
            int nx = x + dx4[d], ny = y + dy4[d];
            size_t ni;
            const uint8_t *np;
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
            ni = (size_t)ny * (size_t)w + (size_t)nx;
            if (vis[ni]) continue;
            np = img->bgr + (size_t)ny * (size_t)img->stride + (size_t)nx * 3;
            if (abs((int)np[0] - (int)tb) <= tolerance &&
                abs((int)np[1] - (int)tg) <= tolerance &&
                abs((int)np[2] - (int)tr) <= tolerance) {
                vis[ni] = 1;
                qx[tail] = nx; qy[tail] = ny; tail++;
            }
        }
    }

    free(vis);
    free(qx);
    free(qy);
}

int img_edit_draw_text(LoadedImage *img, int x, int y, const wchar_t *text, COLORREF color, int font_px)
{
    BITMAPINFO bmi;
    void *bits = NULL;
    HDC hdc;
    HBITMAP hbm;
    HGDIOBJ old_bm, old_f;
    HFONT hf;
    RECT rc;
    size_t bytes;

    if (!img || !img->bgr || !text || !text[0])
        return 0;
    if (font_px < 8) font_px = 8;
    if (font_px > 400) font_px = 400;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = img->w;
    bmi.bmiHeader.biHeight = -img->h; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    hdc = CreateCompatibleDC(NULL);
    if (!hdc) return 0;
    hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hbm || !bits) {
        if (hbm) DeleteObject(hbm);
        DeleteDC(hdc);
        return 0;
    }

    bytes = (size_t)img->stride * (size_t)img->h;
    memcpy(bits, img->bgr, bytes);

    old_bm = SelectObject(hdc, hbm);
    hf = CreateFontW(-font_px, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Meiryo UI");
    old_f = SelectObject(hdc, hf);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    SetRect(&rc, x, y, img->w, img->h);
    DrawTextW(hdc, text, -1, &rc, DT_LEFT | DT_TOP | DT_NOPREFIX);
    GdiFlush();

    memcpy(img->bgr, bits, bytes);

    SelectObject(hdc, old_f);
    SelectObject(hdc, old_bm);
    DeleteObject(hf);
    DeleteObject(hbm);
    DeleteDC(hdc);
    return 1;
}

enum {
    IDC_TXT_STR  = 321,
    IDC_TXT_SIZE = 322
};

typedef struct TextDlgState {
    wchar_t *out_text;
    size_t   out_cap;
    int      font_px;
    int      accepted;
    HWND     hw_str;
    HWND     hw_size;
} TextDlgState;

static LRESULT CALLBACK text_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    TextDlgState *st = (TextDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        HFONT hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        wchar_t sbuf[16];
        st = (TextDlgState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        CreateWindowW(L"STATIC", L"\u6587\u5B57\u5217:", WS_CHILD | WS_VISIBLE,
                      14, 14, 60, 20, hwnd, NULL, cs->hInstance, NULL);
        st->hw_str = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                      14, 36, 260, 24, hwnd, (HMENU)(INT_PTR)IDC_TXT_STR, cs->hInstance, NULL);

        CreateWindowW(L"STATIC", L"\u6587\u5B57\u30B5\u30A4\u30BA (px):", WS_CHILD | WS_VISIBLE,
                      14, 70, 110, 20, hwnd, NULL, cs->hInstance, NULL);
        _snwprintf(sbuf, 15, L"%d", st->font_px);
        st->hw_size = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", sbuf,
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      130, 67, 68, 23, hwnd, (HMENU)(INT_PTR)IDC_TXT_SIZE, cs->hInstance, NULL);

        CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                      110, 106, 78, 26, hwnd, (HMENU)(INT_PTR)IDOK, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"\u30AD\u30E3\u30F3\u30BB\u30EB", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                      196, 106, 78, 26, hwnd, (HMENU)(INT_PTR)IDCANCEL, cs->hInstance, NULL);

        {
            HWND child = GetWindow(hwnd, GW_CHILD);
            while (child) {
                SendMessageW(child, WM_SETFONT, (WPARAM)hf, FALSE);
                child = GetWindow(child, GW_HWNDNEXT);
            }
        }
        SetFocus(st->hw_str);
        return 0;
    }

    case WM_COMMAND:
        if (!st) break;
        if (LOWORD(wParam) == IDOK) {
            int sz = (int)GetDlgItemInt(hwnd, IDC_TXT_SIZE, NULL, FALSE);
            GetWindowTextW(st->hw_str, st->out_text, (int)st->out_cap);
            if (sz >= 8 && sz <= 400) st->font_px = sz;
            if (st->out_text[0]) st->accepted = 1;
            DestroyWindow(hwnd);
            return 0;
        } else if (LOWORD(wParam) == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int img_edit_text_dialog(HWND parent, wchar_t *out_text, size_t out_cap, int *io_font_px)
{
    static int cls_reg = 0;
    WNDCLASSW wc;
    TextDlgState st;
    RECT pr;
    int dw = 296, dh = 176, x, y;
    HWND dlg;
    MSG msg;

    if (!out_text || out_cap < 2) return 0;
    out_text[0] = L'\0';

    if (!cls_reg) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = text_dlg_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicathunderTextDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    memset(&st, 0, sizeof(st));
    st.out_text = out_text;
    st.out_cap = out_cap;
    st.font_px = (io_font_px && *io_font_px >= 8) ? *io_font_px : 36;

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - dw) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - dh) / 2;

    EnableWindow(parent, FALSE);
    dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"PicathunderTextDlg",
        L"\u6587\u5B57\u3092\u5165\u308C\u308B",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh,
        parent, NULL, GetModuleHandleW(NULL), &st);

    if (dlg) {
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                DestroyWindow(dlg);
                break;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (st.accepted) {
        if (io_font_px) *io_font_px = st.font_px;
        return 1;
    }
    return 0;
}

int img_edit_crop_rotated(LoadedImage *img, double cx, double cy, int crop_w, int crop_h, double angle_deg)
{
    int sw, sh, sstride, dstride, y, x;
    uint8_t *dst;
    double rad, ca, sa;

    if (!img || !img->bgr || crop_w < 2 || crop_h < 2)
        return 0;

    sw = img->w;
    sh = img->h;
    sstride = img->stride;
    dstride = (crop_w * 3 + 3) & ~3;
    dst = (uint8_t *)calloc((size_t)dstride * (size_t)crop_h, 1);
    if (!dst) return 0;

    rad = angle_deg * (3.14159265358979323846 / 180.0);
    ca = cos(rad);
    sa = sin(rad);

    for (y = 0; y < crop_h; y++) {
        double dy = (double)y - (double)crop_h * 0.5 + 0.5;
        uint8_t *drow = dst + (size_t)y * (size_t)dstride;
        for (x = 0; x < crop_w; x++) {
            double dx = (double)x - (double)crop_w * 0.5 + 0.5;
            double sx = cx + dx * ca - dy * sa;
            double sy = cy + dx * sa + dy * ca;
            int ix = (int)floor(sx);
            int iy = (int)floor(sy);
            double fx = sx - (double)ix;
            double fy = sy - (double)iy;

            if (ix >= 0 && ix < sw - 1 && iy >= 0 && iy < sh - 1) {
                const uint8_t *p00 = img->bgr + (size_t)iy * (size_t)sstride + (size_t)ix * 3;
                const uint8_t *p10 = p00 + 3;
                const uint8_t *p01 = p00 + sstride;
                const uint8_t *p11 = p01 + 3;
                double w00 = (1.0 - fx) * (1.0 - fy);
                double w10 = fx * (1.0 - fy);
                double w01 = (1.0 - fx) * fy;
                double w11 = fx * fy;
                int c;
                for (c = 0; c < 3; c++) {
                    double v = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11 + 0.5;
                    if (v < 0.0) v = 0.0;
                    if (v > 255.0) v = 255.0;
                    drow[x * 3 + c] = (uint8_t)v;
                }
            } else if (ix >= 0 && ix < sw && iy >= 0 && iy < sh) {
                const uint8_t *p = img->bgr + (size_t)iy * (size_t)sstride + (size_t)ix * 3;
                drow[x * 3 + 0] = p[0];
                drow[x * 3 + 1] = p[1];
                drow[x * 3 + 2] = p[2];
            }
        }
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = crop_w;
    img->h = crop_h;
    img->stride = dstride;
    return 1;
}

typedef struct CropRectDlgState {
    int img_w, img_h;
    int x, y, w, h;
    int accepted;
    HWND ed_x, ed_y, ed_w, ed_h;
    HFONT hfont;
} CropRectDlgState;

static LRESULT CALLBACK crop_rect_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CropRectDlgState *st = (CropRectDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        wchar_t buf[32];
        HFONT hf;
        HWND ctrl;
        st = (CropRectDlgState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        hf = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Meiryo UI");
        st->hfont = hf;

        ctrl = CreateWindowW(L"STATIC", L"\u5DE6\u4E0A X:", WS_CHILD | WS_VISIBLE, 14, 16, 62, 20, hwnd, NULL, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        _snwprintf(buf, 31, L"%d", st->x); buf[31] = L'\0';
        st->ed_x = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER, 78, 13, 66, 22, hwnd, (HMENU)301, NULL, NULL);
        SendMessageW(st->ed_x, WM_SETFONT, (WPARAM)hf, FALSE);

        ctrl = CreateWindowW(L"STATIC", L"\u5DE6\u4E0A Y:", WS_CHILD | WS_VISIBLE, 156, 16, 62, 20, hwnd, NULL, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        _snwprintf(buf, 31, L"%d", st->y); buf[31] = L'\0';
        st->ed_y = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER, 220, 13, 66, 22, hwnd, (HMENU)302, NULL, NULL);
        SendMessageW(st->ed_y, WM_SETFONT, (WPARAM)hf, FALSE);

        ctrl = CreateWindowW(L"STATIC", L"\u5E45 (W):", WS_CHILD | WS_VISIBLE, 14, 46, 62, 20, hwnd, NULL, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        _snwprintf(buf, 31, L"%d", st->w); buf[31] = L'\0';
        st->ed_w = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER, 78, 43, 66, 22, hwnd, (HMENU)303, NULL, NULL);
        SendMessageW(st->ed_w, WM_SETFONT, (WPARAM)hf, FALSE);

        ctrl = CreateWindowW(L"STATIC", L"\u9AD8\u3055 (H):", WS_CHILD | WS_VISIBLE, 156, 46, 62, 20, hwnd, NULL, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        _snwprintf(buf, 31, L"%d", st->h); buf[31] = L'\0';
        st->ed_h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER, 220, 43, 66, 22, hwnd, (HMENU)304, NULL, NULL);
        SendMessageW(st->ed_h, WM_SETFONT, (WPARAM)hf, FALSE);

        ctrl = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 124, 78, 76, 26, hwnd, (HMENU)IDOK, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        ctrl = CreateWindowW(L"BUTTON", L"\u30AD\u30E3\u30F3\u30BB\u30EB", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 208, 78, 78, 26, hwnd, (HMENU)IDCANCEL, NULL, NULL);
        SendMessageW(ctrl, WM_SETFONT, (WPARAM)hf, FALSE);
        SetFocus(st->ed_w);
        SendMessageW(st->ed_w, EM_SETSEL, 0, -1);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK && st) {
            wchar_t b[32];
            int nx, ny, nw, nh;
            GetWindowTextW(st->ed_x, b, 31); nx = _wtoi(b);
            GetWindowTextW(st->ed_y, b, 31); ny = _wtoi(b);
            GetWindowTextW(st->ed_w, b, 31); nw = _wtoi(b);
            GetWindowTextW(st->ed_h, b, 31); nh = _wtoi(b);
            if (nx < 0) nx = 0;
            if (ny < 0) ny = 0;
            if (nw < 2) nw = 2;
            if (nh < 2) nh = 2;
            if (nx + nw > st->img_w) {
                if (nw > st->img_w) { nx = 0; nw = st->img_w; }
                else nx = st->img_w - nw;
            }
            if (ny + nh > st->img_h) {
                if (nh > st->img_h) { ny = 0; nh = st->img_h; }
                else ny = st->img_h - nh;
            }
            st->x = nx; st->y = ny; st->w = nw; st->h = nh;
            st->accepted = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_DESTROY:
        if (st && st->hfont) {
            DeleteObject(st->hfont);
            st->hfont = NULL;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int img_edit_crop_rect_dialog(HWND parent, int img_w, int img_h, int *io_x, int *io_y, int *io_w, int *io_h)
{
    static int cls_reg = 0;
    WNDCLASSW wc;
    CropRectDlgState st;
    RECT pr;
    int dw = 308, dh = 148, x, y;
    HWND dlg;
    MSG msg;

    if (!io_x || !io_y || !io_w || !io_h || img_w < 2 || img_h < 2)
        return 0;

    if (!cls_reg) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = crop_rect_dlg_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicathunderCropRectDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    memset(&st, 0, sizeof(st));
    st.img_w = img_w;
    st.img_h = img_h;
    st.x = *io_x; st.y = *io_y; st.w = *io_w; st.h = *io_h;

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - dw) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - dh) / 2;

    EnableWindow(parent, FALSE);
    dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"PicathunderCropRectDlg",
        L"\u30C8\u30EA\u30DF\u30F3\u30B0\u5EA7\u6A19\u30FB\u30B5\u30A4\u30BA\u6307\u5B9A",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh,
        parent, NULL, GetModuleHandleW(NULL), &st);

    if (dlg) {
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                DestroyWindow(dlg);
                break;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (st.accepted) {
        *io_x = st.x; *io_y = st.y; *io_w = st.w; *io_h = st.h;
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Border / padding + modal Border dialog + modal JPEG quality dialog
 * ------------------------------------------------------------------------- */

int img_edit_add_border(LoadedImage *img, int px, COLORREF color)
{
    int sw, sh, nw, nh, nstride, y, x;
    uint8_t *buf;
    uint8_t b = GetBValue(color), g = GetGValue(color), r = GetRValue(color);

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0 || px < 1 || px > 500)
        return 0;
    sw = img->w;
    sh = img->h;
    nw = sw + px * 2;
    nh = sh + px * 2;
    if (nw > 16384 || nh > 16384)
        return 0;

    nstride = (nw * 3 + 3) & ~3;
    buf = (uint8_t *)malloc((size_t)nstride * (size_t)nh);
    if (!buf)
        return 0;

    for (y = 0; y < nh; y++) {
        uint8_t *row = buf + (size_t)y * (size_t)nstride;
        for (x = 0; x < nw; x++) {
            row[x * 3 + 0] = b;
            row[x * 3 + 1] = g;
            row[x * 3 + 2] = r;
        }
    }
    for (y = 0; y < sh; y++) {
        const uint8_t *srow = img->bgr + (size_t)y * (size_t)img->stride;
        uint8_t *drow = buf + (size_t)(y + px) * (size_t)nstride + (size_t)px * 3u;
        memcpy(drow, srow, (size_t)sw * 3u);
    }

    free(img->bgr);
    img->bgr = buf;
    img->w = nw;
    img->h = nh;
    img->stride = nstride;
    return 1;
}

typedef struct BorderDlgState {
    int      px;
    COLORREF color;
    int      accepted;
    HWND     hw_px;
    HWND     hw_col;
} BorderDlgState;

enum {
    IDC_BRD_PX  = 601,
    IDC_BRD_COL = 602,
    IDC_BRD_P1  = 603,
    IDC_BRD_P2  = 604,
    IDC_BRD_P3  = 605,
    IDC_BRD_P4  = 606
};

static LRESULT CALLBACK border_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    static const COLORREF kCols[4] = {
        RGB(0, 0, 0),
        RGB(255, 255, 255),
        RGB(140, 140, 140),
        RGB(248, 244, 234)
    };
    BorderDlgState *st = (BorderDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        HFONT hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        wchar_t buf[32];
        int sel = 0, i;
        st = (BorderDlgState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        CreateWindowW(L"STATIC", L"\u592A\u3055/\u4F59\u767D (px):", WS_CHILD | WS_VISIBLE,
                      14, 16, 94, 20, hwnd, NULL, cs->hInstance, NULL);
        _snwprintf(buf, 31, L"%d", st->px);
        st->hw_px = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf,
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      112, 13, 92, 23, hwnd, (HMENU)(INT_PTR)IDC_BRD_PX, cs->hInstance, NULL);

        CreateWindowW(L"BUTTON", L"1px",  WS_CHILD | WS_VISIBLE | WS_TABSTOP, 14,  42, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_BRD_P1, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"2px",  WS_CHILD | WS_VISIBLE | WS_TABSTOP, 62,  42, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_BRD_P2, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"12px", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 110, 42, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_BRD_P3, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"32px", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 158, 42, 46, 22, hwnd, (HMENU)(INT_PTR)IDC_BRD_P4, cs->hInstance, NULL);

        CreateWindowW(L"STATIC", L"\u8272:", WS_CHILD | WS_VISIBLE,
                      14, 76, 40, 20, hwnd, NULL, cs->hInstance, NULL);
        st->hw_col = CreateWindowW(L"COMBOBOX", L"",
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                      62, 73, 142, 120, hwnd, (HMENU)(INT_PTR)IDC_BRD_COL, cs->hInstance, NULL);
        SendMessageW(st->hw_col, CB_ADDSTRING, 0, (LPARAM)L"\u9ED2 (Black)");
        SendMessageW(st->hw_col, CB_ADDSTRING, 0, (LPARAM)L"\u767D (White)");
        SendMessageW(st->hw_col, CB_ADDSTRING, 0, (LPARAM)L"\u30B0\u30EC\u30FC (Gray)");
        SendMessageW(st->hw_col, CB_ADDSTRING, 0, (LPARAM)L"\u30AF\u30EA\u30FC\u30E0");
        for (i = 0; i < 4; i++) {
            if (kCols[i] == st->color) { sel = i; break; }
        }
        SendMessageW(st->hw_col, CB_SETCURSEL, (WPARAM)sel, 0);

        CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                      44, 112, 76, 26, hwnd, (HMENU)(INT_PTR)IDOK, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"\u30AD\u30E3\u30F3\u30BB\u30EB", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                      128, 112, 76, 26, hwnd, (HMENU)(INT_PTR)IDCANCEL, cs->hInstance, NULL);

        {
            HWND child = GetWindow(hwnd, GW_CHILD);
            while (child) {
                SendMessageW(child, WM_SETFONT, (WPARAM)hf, FALSE);
                child = GetWindow(child, GW_HWNDNEXT);
            }
        }
        SetFocus(st->hw_px);
        SendMessageW(st->hw_px, EM_SETSEL, 0, -1);
        return 0;
    }

    case WM_COMMAND:
        if (!st) break;
        switch (LOWORD(wParam)) {
        case IDC_BRD_P1: SetWindowTextW(st->hw_px, L"1");  return 0;
        case IDC_BRD_P2: SetWindowTextW(st->hw_px, L"2");  return 0;
        case IDC_BRD_P3: SetWindowTextW(st->hw_px, L"12"); return 0;
        case IDC_BRD_P4: SetWindowTextW(st->hw_px, L"32"); return 0;
        case IDOK: {
            int px = (int)GetDlgItemInt(hwnd, IDC_BRD_PX, NULL, FALSE);
            int sel = (int)SendMessageW(st->hw_col, CB_GETCURSEL, 0, 0);
            if (px >= 1 && px <= 500) {
                st->px = px;
                st->color = (sel >= 0 && sel < 4) ? kCols[sel] : RGB(0, 0, 0);
                st->accepted = 1;
                DestroyWindow(hwnd);
            } else {
                MessageBeep(MB_ICONWARNING);
            }
            return 0;
        }
        case IDCANCEL:
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int img_edit_border_dialog(HWND parent, int *io_px, COLORREF *io_color)
{
    static int cls_reg = 0;
    WNDCLASSW wc;
    BorderDlgState st;
    RECT pr;
    int dw = 230, dh = 184, x, y;
    HWND dlg;
    MSG msg;

    if (!io_px || !io_color) return 0;
    if (!cls_reg) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = border_dlg_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicathunderBorderDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    memset(&st, 0, sizeof(st));
    st.px = (*io_px >= 1 && *io_px <= 500) ? *io_px : 2;
    st.color = *io_color;

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - dw) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - dh) / 2;

    EnableWindow(parent, FALSE);
    dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"PicathunderBorderDlg",
        L"\u67A0\u7DDA\u30FB\u4F59\u767D\u8FFD\u52A0",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh,
        parent, NULL, GetModuleHandleW(NULL), &st);

    if (dlg) {
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                DestroyWindow(dlg);
                break;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (st.accepted) {
        *io_px = st.px;
        *io_color = st.color;
        return 1;
    }
    return 0;
}

typedef struct JpgQDlgState {
    int  q;
    int  accepted;
    HWND hw_q;
} JpgQDlgState;

enum {
    IDC_JQ_VAL = 621,
    IDC_JQ_P75 = 622,
    IDC_JQ_P85 = 623,
    IDC_JQ_P92 = 624,
    IDC_JQ_P98 = 625
};

static LRESULT CALLBACK jpgq_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    JpgQDlgState *st = (JpgQDlgState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        HFONT hf = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        wchar_t buf[16];
        st = (JpgQDlgState *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        CreateWindowW(L"STATIC", L"JPEG \u54C1\u8CEA (1-100):", WS_CHILD | WS_VISIBLE,
                      14, 16, 112, 20, hwnd, NULL, cs->hInstance, NULL);
        _snwprintf(buf, 15, L"%d", st->q);
        st->hw_q = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", buf,
                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER,
                      130, 13, 74, 23, hwnd, (HMENU)(INT_PTR)IDC_JQ_VAL, cs->hInstance, NULL);

        CreateWindowW(L"BUTTON", L"75", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 14,  44, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_JQ_P75, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"85", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 62,  44, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_JQ_P85, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"92", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 110, 44, 44, 22, hwnd, (HMENU)(INT_PTR)IDC_JQ_P92, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"98", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 158, 44, 46, 22, hwnd, (HMENU)(INT_PTR)IDC_JQ_P98, cs->hInstance, NULL);

        CreateWindowW(L"BUTTON", L"\u4FDD\u5B58", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                      44, 80, 76, 26, hwnd, (HMENU)(INT_PTR)IDOK, cs->hInstance, NULL);
        CreateWindowW(L"BUTTON", L"\u30AD\u30E3\u30F3\u30BB\u30EB", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                      128, 80, 76, 26, hwnd, (HMENU)(INT_PTR)IDCANCEL, cs->hInstance, NULL);

        {
            HWND child = GetWindow(hwnd, GW_CHILD);
            while (child) {
                SendMessageW(child, WM_SETFONT, (WPARAM)hf, FALSE);
                child = GetWindow(child, GW_HWNDNEXT);
            }
        }
        SetFocus(st->hw_q);
        SendMessageW(st->hw_q, EM_SETSEL, 0, -1);
        return 0;
    }

    case WM_COMMAND:
        if (!st) break;
        switch (LOWORD(wParam)) {
        case IDC_JQ_P75: SetWindowTextW(st->hw_q, L"75"); return 0;
        case IDC_JQ_P85: SetWindowTextW(st->hw_q, L"85"); return 0;
        case IDC_JQ_P92: SetWindowTextW(st->hw_q, L"92"); return 0;
        case IDC_JQ_P98: SetWindowTextW(st->hw_q, L"98"); return 0;
        case IDOK: {
            int q = (int)GetDlgItemInt(hwnd, IDC_JQ_VAL, NULL, FALSE);
            if (q >= 1 && q <= 100) {
                st->q = q;
                st->accepted = 1;
                DestroyWindow(hwnd);
            } else {
                MessageBeep(MB_ICONWARNING);
            }
            return 0;
        }
        case IDCANCEL:
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int img_edit_jpeg_quality_dialog(HWND parent, int *io_quality)
{
    static int cls_reg = 0;
    WNDCLASSW wc;
    JpgQDlgState st;
    RECT pr;
    int dw = 230, dh = 152, x, y;
    HWND dlg;
    MSG msg;

    if (!io_quality) return 0;
    if (!cls_reg) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = jpgq_dlg_proc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"PicathunderJpgQDlg";
        RegisterClassW(&wc);
        cls_reg = 1;
    }

    memset(&st, 0, sizeof(st));
    st.q = (*io_quality >= 1 && *io_quality <= 100) ? *io_quality : 92;

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - dw) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - dh) / 2;

    EnableWindow(parent, FALSE);
    dlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"PicathunderJpgQDlg",
        L"JPEG \u4FDD\u5B58\u54C1\u8CEA",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dw, dh,
        parent, NULL, GetModuleHandleW(NULL), &st);

    if (dlg) {
        while (IsWindow(dlg) && GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                DestroyWindow(dlg);
                break;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(dlg, WM_COMMAND, IDOK, 0);
                continue;
            }
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);

    if (st.accepted) {
        *io_quality = st.q;
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Smooth Antialiased Pressure-Sensitive Brush & Original-Restore Eraser
 * ------------------------------------------------------------------------- */

void img_edit_draw_brush_stroke(LoadedImage *img, double x0, double y0, double x1, double y1,
                                COLORREF color, double r0, double r1, int alpha_pct)
{
    double dx, dy, dist, step, t;
    int steps, s;
    int cr, cg, cb;
    double a_base;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0) return;
    if (r0 < 0.6) r0 = 0.6;
    if (r1 < 0.6) r1 = 0.6;
    if (alpha_pct <= 0) return;
    if (alpha_pct > 100) alpha_pct = 100;
    a_base = (double)alpha_pct / 100.0;

    cr = GetRValue(color);
    cg = GetGValue(color);
    cb = GetBValue(color);

    dx = x1 - x0;
    dy = y1 - y0;
    dist = sqrt(dx * dx + dy * dy);
    step = (r0 < r1 ? r0 : r1) * 0.35;
    if (step < 0.5) step = 0.5;
    if (step > 4.0) step = 4.0;
    steps = (dist > 0.0) ? (int)ceil(dist / step) : 1;
    if (steps < 1) steps = 1;
    if (steps > 4096) steps = 4096;

    for (s = 0; s <= steps; s++) {
        double cx, cy, rad, r_out;
        int xmin, xmax, ymin, ymax, y, x;
        t = (steps > 0) ? ((double)s / (double)steps) : 1.0;
        cx = x0 + dx * t;
        cy = y0 + dy * t;
        rad = r0 + (r1 - r0) * t;
        r_out = rad + 0.85;

        xmin = (int)floor(cx - r_out); if (xmin < 0) xmin = 0;
        xmax = (int)ceil(cx + r_out);  if (xmax >= img->w) xmax = img->w - 1;
        ymin = (int)floor(cy - r_out); if (ymin < 0) ymin = 0;
        ymax = (int)ceil(cy + r_out);  if (ymax >= img->h) ymax = img->h - 1;

        for (y = ymin; y <= ymax; y++) {
            uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
            double dy_p = (double)y - cy;
            double dy2 = dy_p * dy_p;
            for (x = xmin; x <= xmax; x++) {
                double dx_p = (double)x - cx;
                double d = sqrt(dx_p * dx_p + dy2);
                double cov;
                if (d >= r_out) continue;
                if (d <= rad - 0.5) {
                    cov = 1.0;
                } else {
                    cov = (r_out - d) / (r_out - (rad - 0.5));
                    if (cov < 0.0) cov = 0.0;
                    if (cov > 1.0) cov = 1.0;
                }
                {
                    double a = cov * a_base;
                    uint8_t *px = row + (size_t)x * 3;
                    if (a >= 0.995) {
                        px[0] = (uint8_t)cb;
                        px[1] = (uint8_t)cg;
                        px[2] = (uint8_t)cr;
                    } else {
                        px[0] = (uint8_t)(px[0] + (cb - px[0]) * a + 0.5);
                        px[1] = (uint8_t)(px[1] + (cg - px[1]) * a + 0.5);
                        px[2] = (uint8_t)(px[2] + (cr - px[2]) * a + 0.5);
                    }
                }
            }
        }
    }
}

void img_edit_erase_stroke(LoadedImage *img, const LoadedImage *orig,
                           double x0, double y0, double x1, double y1, double r0, double r1)
{
    double dx, dy, dist, step, t;
    int steps, s;
    int has_orig;

    if (!img || !img->bgr || img->w <= 0 || img->h <= 0) return;
    if (r0 < 1.0) r0 = 1.0;
    if (r1 < 1.0) r1 = 1.0;
    has_orig = (orig && orig->bgr && orig->w == img->w && orig->h == img->h) ? 1 : 0;

    dx = x1 - x0;
    dy = y1 - y0;
    dist = sqrt(dx * dx + dy * dy);
    step = (r0 < r1 ? r0 : r1) * 0.35;
    if (step < 0.5) step = 0.5;
    if (step > 4.0) step = 4.0;
    steps = (dist > 0.0) ? (int)ceil(dist / step) : 1;
    if (steps < 1) steps = 1;
    if (steps > 4096) steps = 4096;

    for (s = 0; s <= steps; s++) {
        double cx, cy, rad, r_out;
        int xmin, xmax, ymin, ymax, y, x;
        t = (steps > 0) ? ((double)s / (double)steps) : 1.0;
        cx = x0 + dx * t;
        cy = y0 + dy * t;
        rad = r0 + (r1 - r0) * t;
        r_out = rad + 0.85;

        xmin = (int)floor(cx - r_out); if (xmin < 0) xmin = 0;
        xmax = (int)ceil(cx + r_out);  if (xmax >= img->w) xmax = img->w - 1;
        ymin = (int)floor(cy - r_out); if (ymin < 0) ymin = 0;
        ymax = (int)ceil(cy + r_out);  if (ymax >= img->h) ymax = img->h - 1;

        for (y = ymin; y <= ymax; y++) {
            uint8_t *row = img->bgr + (size_t)y * (size_t)img->stride;
            const uint8_t *orow = has_orig ? (orig->bgr + (size_t)y * (size_t)orig->stride) : NULL;
            double dy_p = (double)y - cy;
            double dy2 = dy_p * dy_p;
            for (x = xmin; x <= xmax; x++) {
                double dx_p = (double)x - cx;
                double d = sqrt(dx_p * dx_p + dy2);
                double cov;
                uint8_t tb, tg, tr;
                uint8_t *px;
                if (d >= r_out) continue;
                if (d <= rad - 0.5) {
                    cov = 1.0;
                } else {
                    cov = (r_out - d) / (r_out - (rad - 0.5));
                    if (cov < 0.0) cov = 0.0;
                    if (cov > 1.0) cov = 1.0;
                }
                if (orow) {
                    const uint8_t *opx = orow + (size_t)x * 3;
                    tb = opx[0]; tg = opx[1]; tr = opx[2];
                } else {
                    tb = 255; tg = 255; tr = 255;
                }
                px = row + (size_t)x * 3;
                if (cov >= 0.995) {
                    px[0] = tb; px[1] = tg; px[2] = tr;
                } else {
                    px[0] = (uint8_t)(px[0] + (tb - px[0]) * cov + 0.5);
                    px[1] = (uint8_t)(px[1] + (tg - px[1]) * cov + 0.5);
                    px[2] = (uint8_t)(px[2] + (tr - px[2]) * cov + 0.5);
                }
            }
        }
    }
}
