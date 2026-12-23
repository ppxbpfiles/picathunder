#include "fx_info.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>
#include <math.h>

/* -------------------------------------------------------------------------
 * Lightweight JPEG EXIF reader (Camera model, DateTime, F, Shutter, ISO, Focal)
 * ------------------------------------------------------------------------- */

static uint16_t rd16(const uint8_t *p, int le)
{
    return le ? (uint16_t)(p[0] | ((uint16_t)p[1] << 8))
              : (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t rd32(const uint8_t *p, int le)
{
    return le ? ((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24))
              : (((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3]);
}

static int read_exif_ascii(const uint8_t *tiff, size_t tlen, uint32_t count, uint32_t val_off, wchar_t *dst, size_t cap)
{
    char tmp[128];
    size_t n;
    if (count == 0 || cap < 2) return 0;
    if (count <= 4) {
        /* Inline in val_off bytes handled by caller if needed; skip tiny inline strings here */
        return 0;
    }
    if (val_off >= tlen) return 0;
    n = count;
    if (val_off + n > tlen) n = tlen - val_off;
    if (n >= sizeof(tmp)) n = sizeof(tmp) - 1;
    memcpy(tmp, tiff + val_off, n);
    tmp[n] = '\0';
    while (n > 0 && (tmp[n - 1] == '\0' || tmp[n - 1] == ' ' || tmp[n - 1] == '\r' || tmp[n - 1] == '\n'))
        tmp[--n] = '\0';
    if (n == 0) return 0;
    MultiByteToWideChar(CP_UTF8, 0, tmp, -1, dst, (int)cap);
    dst[cap - 1] = L'\0';
    return 1;
}

static int read_exif_rational(const uint8_t *tiff, size_t tlen, int le, uint32_t off, uint32_t *num, uint32_t *den)
{
    if ((size_t)off + 8 > tlen) return 0;
    *num = rd32(tiff + off, le);
    *den = rd32(tiff + off + 4, le);
    return (*den != 0);
}

static void parse_exif_ifd(
    const uint8_t *tiff,
    size_t tlen,
    int le,
    uint32_t ifd_off,
    ExifSummary *out,
    uint32_t *out_sub_ifd,
    double *fnum,
    uint32_t *exp_n,
    uint32_t *exp_d,
    uint32_t *iso,
    double *focal)
{
    uint16_t cnt, i;
    size_t pos;

    if ((size_t)ifd_off + 2 > tlen) return;
    cnt = rd16(tiff + ifd_off, le);
    pos = (size_t)ifd_off + 2;

    for (i = 0; i < cnt && pos + 12 <= tlen; i++, pos += 12) {
        uint16_t tag = rd16(tiff + pos, le);
        uint16_t type = rd16(tiff + pos + 2, le);
        uint32_t count = rd32(tiff + pos + 4, le);
        uint32_t val = rd32(tiff + pos + 8, le);

        if (tag == 0x0110u && type == 2) { /* Model */
            if (read_exif_ascii(tiff, tlen, count, val, out->model, 96))
                out->valid = 1;
        } else if ((tag == 0x9003u || tag == 0x0132u) && type == 2) { /* DateTimeOriginal / DateTime */
            if (!out->datetime[0] || tag == 0x9003u) {
                if (read_exif_ascii(tiff, tlen, count, val, out->datetime, 48))
                    out->valid = 1;
            }
        } else if (tag == 0x8769u && type == 4 && out_sub_ifd) { /* ExifIFDPointer */
            *out_sub_ifd = val;
        } else if (tag == 0x829Du && type == 5 && fnum) { /* FNumber */
            uint32_t n = 0, d = 0;
            if (read_exif_rational(tiff, tlen, le, val, &n, &d))
                *fnum = (double)n / (double)d;
        } else if (tag == 0x829Au && type == 5 && exp_n && exp_d) { /* ExposureTime */
            read_exif_rational(tiff, tlen, le, val, exp_n, exp_d);
        } else if (tag == 0x8827u && type == 3 && iso) { /* ISOSpeedRatings */
            *iso = rd16(tiff + pos + 8, le);
        } else if (tag == 0x920Au && type == 5 && focal) { /* FocalLength */
            uint32_t n = 0, d = 0;
            if (read_exif_rational(tiff, tlen, le, val, &n, &d))
                *focal = (double)n / (double)d;
        }
    }
}

int fx_read_jpeg_exif(const wchar_t *path, ExifSummary *out)
{
    HANDLE hf;
    uint8_t *buf;
    DWORD got = 0;
    size_t pos = 2;

    memset(out, 0, sizeof(*out));
    if (!path || !path[0]) return 0;

    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
        return 0;

    buf = (uint8_t *)malloc(65536);
    if (!buf) {
        CloseHandle(hf);
        return 0;
    }
    ReadFile(hf, buf, 65536, &got, NULL);
    CloseHandle(hf);

    if (got < 16 || buf[0] != 0xFF || buf[1] != 0xD8) {
        free(buf);
        return 0;
    }

    while (pos + 4 <= (size_t)got) {
        uint8_t marker;
        uint16_t seg_len;
        if (buf[pos] != 0xFF) break;
        while (pos < (size_t)got && buf[pos] == 0xFF) pos++;
        if (pos >= (size_t)got) break;
        marker = buf[pos++];
        if (marker == 0xD9 || marker == 0xDA) break;
        if (pos + 2 > (size_t)got) break;
        seg_len = (uint16_t)(((uint16_t)buf[pos] << 8) | buf[pos + 1]);
        if (seg_len < 2 || pos + seg_len > (size_t)got) break;

        if (marker == 0xE1 && seg_len > 14 && memcmp(buf + pos + 2, "Exif\0\0", 6) == 0) {
            const uint8_t *tiff = buf + pos + 8;
            size_t tlen = (size_t)seg_len - 8;
            int le;
            uint32_t ifd0, sub_ifd = 0;
            double fnum = 0.0, focal = 0.0;
            uint32_t exp_n = 0, exp_d = 0, iso = 0;

            if (tlen >= 8 && ((tiff[0] == 'I' && tiff[1] == 'I') || (tiff[0] == 'M' && tiff[1] == 'M'))) {
                le = (tiff[0] == 'I');
                if (rd16(tiff + 2, le) == 42u) {
                    ifd0 = rd32(tiff + 4, le);
                    parse_exif_ifd(tiff, tlen, le, ifd0, out, &sub_ifd, NULL, NULL, NULL, NULL, NULL);
                    if (sub_ifd > 0) {
                        parse_exif_ifd(tiff, tlen, le, sub_ifd, out, NULL,
                                       &fnum, &exp_n, &exp_d, &iso, &focal);
                    }
                    /* Format exposure summary */
                    {
                        wchar_t *p = out->exposure;
                        size_t rem = 95;
                        int n;
                        p[0] = L'\0';
                        if (focal > 0.1 && rem > 12) {
                            n = _snwprintf(p, rem, L"%.0fmm ", focal);
                            if (n > 0) { p += n; rem -= (size_t)n; out->valid = 1; }
                        }
                        if (fnum > 0.1 && rem > 12) {
                            n = _snwprintf(p, rem, L"f/%.1f ", fnum);
                            if (n > 0) { p += n; rem -= (size_t)n; out->valid = 1; }
                        }
                        if (exp_n > 0 && exp_d > 0 && rem > 16) {
                            if (exp_n < exp_d)
                                n = _snwprintf(p, rem, L"1/%us ", (unsigned)((exp_d + exp_n / 2) / exp_n));
                            else
                                n = _snwprintf(p, rem, L"%.1fs ", (double)exp_n / (double)exp_d);
                            if (n > 0) { p += n; rem -= (size_t)n; out->valid = 1; }
                        }
                        if (iso > 0 && rem > 12) {
                            n = _snwprintf(p, rem, L"ISO%u", (unsigned)iso);
                            if (n > 0) { p += n; rem -= (size_t)n; out->valid = 1; }
                        }
                    }
                }
            }
            break;
        }
        pos += seg_len;
    }

    free(buf);
    return out->valid;
}

/* -------------------------------------------------------------------------
 * Pseudo 4-Color Tone Curve Filter (+ .cur / .amp)
 * ------------------------------------------------------------------------- */

typedef struct ColorStop {
    int pos;
    uint8_t r, g, b;
} ColorStop;

void fx_curve_init_builtin_4color(CurveLut *lut)
{
    /* Classic manga 4-color print curve:
     * deep ink black -> indigo/blue shadow -> warm coral/skin midtone -> soft cream paper white */
    static const ColorStop stops[] = {
        {   0,  18,  16,  24 },
        {  48,  34,  48,  96 },
        {  96,  64, 112, 164 },
        { 148, 212, 128, 108 },
        { 204, 246, 206, 174 },
        { 238, 252, 242, 226 },
        { 255, 255, 252, 246 }
    };
    const int nstops = (int)(sizeof(stops) / sizeof(stops[0]));
    int i, s;

    memset(lut, 0, sizeof(*lut));
    lut->is_luma_map = 1;
    wcsncpy(lut->name, L"\u7591\u4F3C4\u8272(\u5185\u8535)", 63); /* 疑似4色(内蔵) */

    for (i = 0; i < 256; i++) {
        for (s = 0; s < nstops - 1; s++) {
            if (i >= stops[s].pos && i <= stops[s + 1].pos) {
                double span = (double)(stops[s + 1].pos - stops[s].pos);
                double t = (span > 0.0) ? ((double)(i - stops[s].pos) / span) : 0.0;
                lut->r[i] = (uint8_t)(stops[s].r + (stops[s + 1].r - stops[s].r) * t + 0.5);
                lut->g[i] = (uint8_t)(stops[s].g + (stops[s + 1].g - stops[s].g) * t + 0.5);
                lut->b[i] = (uint8_t)(stops[s].b + (stops[s + 1].b - stops[s].b) * t + 0.5);
                break;
            }
        }
    }
}

/* Evaluates a piecewise linear curve from (x,y) control points (sorted by x) */
static void eval_control_points(const int *px, const int *py, int n, uint8_t out[256])
{
    int i, k;
    if (n <= 0) {
        for (i = 0; i < 256; i++) out[i] = (uint8_t)i;
        return;
    }
    for (i = 0; i < 256; i++) {
        if (i <= px[0]) {
            out[i] = (uint8_t)(py[0] < 0 ? 0 : (py[0] > 255 ? 255 : py[0]));
        } else if (i >= px[n - 1]) {
            out[i] = (uint8_t)(py[n - 1] < 0 ? 0 : (py[n - 1] > 255 ? 255 : py[n - 1]));
        } else {
            for (k = 0; k < n - 1; k++) {
                if (i >= px[k] && i <= px[k + 1]) {
                    double span = (double)(px[k + 1] - px[k]);
                    double t = (span > 0.0) ? ((double)(i - px[k]) / span) : 0.0;
                    int v = (int)((double)py[k] + (double)(py[k + 1] - py[k]) * t + 0.5);
                    if (v < 0) v = 0;
                    if (v > 255) v = 255;
                    out[i] = (uint8_t)v;
                    break;
                }
            }
        }
    }
}

int fx_curve_load_file(const wchar_t *path, CurveLut *lut)
{
    HANDLE hf;
    LARGE_INTEGER fsize;
    uint8_t *buf;
    DWORD got = 0;

    if (!path || !path[0]) return 0;

    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
        return 0;
    if (!GetFileSizeEx(hf, &fsize) || fsize.QuadPart <= 0 || fsize.QuadPart > 256 * 1024) {
        CloseHandle(hf);
        return 0;
    }

    buf = (uint8_t *)malloc((size_t)fsize.QuadPart + 1);
    if (!buf) {
        CloseHandle(hf);
        return 0;
    }
    ReadFile(hf, buf, (DWORD)fsize.QuadPart, &got, NULL);
    CloseHandle(hf);
    buf[got] = '\0';

    /* Case 1: .amp binary curve format (768, 1024, or 1280 bytes) */
    if (got == 768 || got == 1024 || got == 1280) {
        uint8_t v_lut[256];
        int i;
        if (got == 768) {
            memcpy(lut->r, buf, 256);
            memcpy(lut->g, buf + 256, 256);
            memcpy(lut->b, buf + 512, 256);
        } else {
            memcpy(v_lut, buf, 256);
            for (i = 0; i < 256; i++) {
                lut->r[i] = buf[256 + v_lut[i]];
                lut->g[i] = buf[512 + v_lut[i]];
                lut->b[i] = buf[768 + v_lut[i]];
            }
        }
        lut->is_luma_map = 0;
        wcsncpy(lut->name, L"\u7591\u4F3C4\u8272(AMP)", 63);
        free(buf);
        return 1;
    }

    /* Case 2: Text .cur curve format */
    {
        char *text = (char *)buf;
        uint8_t ch_lut[5][256];
        int ch = 0;
        char *line = text;
        int parsed_channels = 0;

        for (ch = 0; ch < 5; ch++) {
            int i;
            for (i = 0; i < 256; i++) ch_lut[ch][i] = (uint8_t)i;
        }
        ch = 0;

        while (*line && ch < 5) {
            char *eol = line;
            while (*eol && *eol != '\r' && *eol != '\n') eol++;
            if (*eol) *eol++ = '\0';
            while (*eol == '\r' || *eol == '\n') eol++;

            while (*line == ' ' || *line == '\t') line++;
            if (*line && *line != '#') {
                int px[32], py[32];
                int np = 0;
                char *p = line;
                while (*p && np < 32) {
                    char *end1 = NULL, *end2 = NULL;
                    long vx = strtol(p, &end1, 10);
                    if (end1 == p) break;
                    long vy = strtol(end1, &end2, 10);
                    if (end2 == end1) break;
                    if (vx >= 0 && vy >= 0) {
                        px[np] = (int)vx;
                        py[np] = (int)vy;
                        np++;
                    }
                    p = end2;
                }
                if (np >= 2) {
                    eval_control_points(px, py, np, ch_lut[ch]);
                    parsed_channels++;
                }
                ch++;
            }
            line = eol;
        }

        if (parsed_channels >= 4) {
            int i;
            /* ch 0 = Value, ch 1 = Red, ch 2 = Green, ch 3 = Blue */
            for (i = 0; i < 256; i++) {
                uint8_t v = ch_lut[0][i];
                lut->r[i] = ch_lut[1][v];
                lut->g[i] = ch_lut[2][v];
                lut->b[i] = ch_lut[3][v];
            }
            lut->is_luma_map = 0;
            wcsncpy(lut->name, L"\u7591\u4F3C4\u8272(CUR)", 63);
            free(buf);
            return 1;
        }
    }

    free(buf);
    return 0;
}

void fx_curve_apply_bgr24(
    const CurveLut *lut,
    const uint8_t *src,
    uint8_t *dst,
    int w,
    int h,
    int stride)
{
    int y, x;
    if (!lut || !src || !dst || w <= 0 || h <= 0)
        return;

    if (lut->is_luma_map) {
        for (y = 0; y < h; y++) {
            const uint8_t *srow = src + (size_t)y * (size_t)stride;
            uint8_t *drow = dst + (size_t)y * (size_t)stride;
            for (x = 0; x < w; x++) {
                uint32_t lum = (srow[x * 3 + 2] * 77u + srow[x * 3 + 1] * 150u + srow[x * 3 + 0] * 29u) >> 8;
                drow[x * 3 + 0] = lut->b[lum];
                drow[x * 3 + 1] = lut->g[lum];
                drow[x * 3 + 2] = lut->r[lum];
            }
        }
    } else {
        for (y = 0; y < h; y++) {
            const uint8_t *srow = src + (size_t)y * (size_t)stride;
            uint8_t *drow = dst + (size_t)y * (size_t)stride;
            for (x = 0; x < w; x++) {
                drow[x * 3 + 0] = lut->b[srow[x * 3 + 0]];
                drow[x * 3 + 1] = lut->g[srow[x * 3 + 1]];
                drow[x * 3 + 2] = lut->r[srow[x * 3 + 2]];
            }
        }
    }
}

void fx_apply_focus_peaking_bgr24(
    const uint8_t *src,
    uint8_t *dst,
    int w,
    int h,
    int stride)
{
    uint8_t *lum;
    int y, x;
    int step;
    const int thresh = 38;

    if (!src || !dst || w <= 4 || h <= 4)
        return;

    if (src != dst)
        memcpy(dst, src, (size_t)stride * (size_t)h);

    lum = (uint8_t *)malloc((size_t)w * (size_t)h);
    if (!lum)
        return;

    /* Fast luminance plane: (R + 2*G + B) >> 2 */
    for (y = 0; y < h; y++) {
        const uint8_t *srow = src + (size_t)y * (size_t)stride;
        uint8_t *lrow = lum + (size_t)y * (size_t)w;
        for (x = 0; x < w; x++) {
            lrow[x] = (uint8_t)((srow[x * 3 + 0] + ((int)srow[x * 3 + 1] << 1) + srow[x * 3 + 2]) >> 2);
        }
    }

    /* For high-res photos, use 2-px radius as well so focus lines stay visible when fit to card */
    step = (w >= 2200 || h >= 2200) ? 2 : 1;

    for (y = step; y < h - step; y++) {
        const uint8_t *lu = lum + (size_t)(y - 1) * (size_t)w;
        const uint8_t *lc = lum + (size_t)y * (size_t)w;
        const uint8_t *ld = lum + (size_t)(y + 1) * (size_t)w;
        const uint8_t *lu2 = (step == 2) ? (lum + (size_t)(y - 2) * (size_t)w) : NULL;
        const uint8_t *ld2 = (step == 2) ? (lum + (size_t)(y + 2) * (size_t)w) : NULL;
        uint8_t *drow = dst + (size_t)y * (size_t)stride;

        for (x = step; x < w - step; x++) {
            int c = lc[x];
            int lap = 4 * c - lc[x - 1] - lc[x + 1] - lu[x] - ld[x];
            if (lap < 0) lap = -lap;

            if (step == 2) {
                int lap2 = 4 * c - lc[x - 2] - lc[x + 2] - lu2[x] - ld2[x];
                if (lap2 < 0) lap2 = -lap2;
                /* Slight weight on 1-px sharpness so true fine focus wins over coarse edges */
                lap2 = (lap2 * 3) >> 2;
                if (lap2 > lap) lap = lap2;
            }

            if (lap >= thresh) {
                int a = 128 + (lap - thresh) * 4;
                int ia;
                uint8_t *px = drow + (size_t)x * 3;
                if (a > 240) a = 240;
                ia = 256 - a;
                /* Vivid red highlight: B=30, G=35, R=255 */
                px[0] = (uint8_t)((px[0] * ia + 30  * a) >> 8);
                px[1] = (uint8_t)((px[1] * ia + 35  * a) >> 8);
                px[2] = (uint8_t)((px[2] * ia + 255 * a) >> 8);
            }
        }
    }

    free(lum);
}
