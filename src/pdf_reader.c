#include "pdf_reader.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Dynamic-buffer RFC 1951 raw DEFLATE & zlib decompressor
 * ========================================================================= */

#define PINF_MAX_BITS 15
#define PINF_MAX_LIT  288
#define PINF_MAX_DIST 32

typedef struct PInfHuff {
    uint16_t count[PINF_MAX_BITS + 1];
    uint16_t symbol[PINF_MAX_LIT];
} PInfHuff;

typedef struct PInfState {
    const uint8_t *src;
    size_t         src_len;
    size_t         src_pos;
    uint32_t       bit_buf;
    int            bit_cnt;

    uint8_t       *dst;
    size_t         dst_cap;
    size_t         dst_pos;
    size_t         max_out;
} PInfState;

static int pinf_grow(PInfState *s, size_t need)
{
    size_t ncap;
    uint8_t *nb;
    if (s->dst_pos + need <= s->dst_cap)
        return 1;
    if (s->dst_pos + need > s->max_out)
        return 0;
    ncap = s->dst_cap ? s->dst_cap * 2 : 16384;
    while (ncap < s->dst_pos + need) {
        if (ncap > s->max_out / 2) {
            ncap = s->max_out;
            break;
        }
        ncap *= 2;
    }
    if (ncap > s->max_out)
        ncap = s->max_out;
    if (ncap < s->dst_pos + need)
        return 0;
    nb = (uint8_t *)realloc(s->dst, ncap);
    if (!nb)
        return 0;
    s->dst = nb;
    s->dst_cap = ncap;
    return 1;
}

static int pinf_need_bits(PInfState *s, int n)
{
    while (s->bit_cnt < n) {
        if (s->src_pos >= s->src_len)
            return 0;
        s->bit_buf |= (uint32_t)s->src[s->src_pos++] << s->bit_cnt;
        s->bit_cnt += 8;
    }
    return 1;
}

static int pinf_read_bits(PInfState *s, int n, uint32_t *out)
{
    if (n == 0) {
        *out = 0;
        return 1;
    }
    if (!pinf_need_bits(s, n))
        return 0;
    *out = s->bit_buf & ((1u << n) - 1u);
    s->bit_buf >>= n;
    s->bit_cnt -= n;
    return 1;
}

static int pinf_build_huff(PInfHuff *h, const uint8_t *lengths, int num_syms)
{
    uint16_t offs[PINF_MAX_BITS + 1];
    int i, left;

    memset(h->count, 0, sizeof(h->count));
    for (i = 0; i < num_syms; i++) {
        if (lengths[i] > PINF_MAX_BITS)
            return 0;
        h->count[lengths[i]]++;
    }
    if (h->count[0] == num_syms)
        return 1;

    left = 1;
    for (i = 1; i <= PINF_MAX_BITS; i++) {
        left <<= 1;
        left -= h->count[i];
        if (left < 0)
            return 0;
    }

    offs[1] = 0;
    for (i = 1; i < PINF_MAX_BITS; i++)
        offs[i + 1] = (uint16_t)(offs[i] + h->count[i]);

    for (i = 0; i < num_syms; i++) {
        if (lengths[i] != 0)
            h->symbol[offs[lengths[i]]++] = (uint16_t)i;
    }
    return 1;
}

static int pinf_decode_sym(PInfState *s, const PInfHuff *h, int *out_sym)
{
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= PINF_MAX_BITS; len++) {
        uint32_t bit = 0;
        int cnt;
        if (!pinf_read_bits(s, 1, &bit))
            return 0;
        code |= (int)bit;
        cnt = h->count[len];
        if (code - cnt < first) {
            *out_sym = h->symbol[index + (code - first)];
            return 1;
        }
        index += cnt;
        first += cnt;
        first <<= 1;
        code <<= 1;
    }
    return 0;
}

static int pinf_decode_block(PInfState *s, const PInfHuff *lit_h, const PInfHuff *dist_h)
{
    static const uint16_t len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
        257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
        8193, 12289, 16385, 24577
    };
    static const uint8_t dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };

    for (;;) {
        int sym = 0;
        if (!pinf_decode_sym(s, lit_h, &sym))
            return 0;
        if (sym < 256) {
            if (!pinf_grow(s, 1))
                return 0;
            s->dst[s->dst_pos++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 1;
        } else {
            uint32_t extra = 0;
            size_t length, dist, k;
            int dsym = 0;

            sym -= 257;
            if (sym >= 29) return 0;
            if (!pinf_read_bits(s, len_extra[sym], &extra)) return 0;
            length = (size_t)len_base[sym] + (size_t)extra;

            if (!pinf_decode_sym(s, dist_h, &dsym)) return 0;
            if (dsym >= 30) return 0;
            if (!pinf_read_bits(s, dist_extra[dsym], &extra)) return 0;
            dist = (size_t)dist_base[dsym] + (size_t)extra;

            if (dist == 0 || dist > s->dst_pos)
                return 0;
            if (!pinf_grow(s, length))
                return 0;

            if (dist >= length) {
                memcpy(s->dst + s->dst_pos, s->dst + s->dst_pos - dist, length);
                s->dst_pos += length;
            } else {
                for (k = 0; k < length; k++) {
                    s->dst[s->dst_pos] = s->dst[s->dst_pos - dist];
                    s->dst_pos++;
                }
            }
        }
    }
}

static int pdf_raw_inflate_alloc(
    const uint8_t *src, size_t src_len,
    size_t max_out, size_t hint_out,
    uint8_t **out_buf, size_t *out_len)
{
    PInfState st;
    int bfinal = 0;

    *out_buf = NULL;
    *out_len = 0;
    if (!src || src_len == 0 || max_out == 0)
        return 0;

    memset(&st, 0, sizeof(st));
    st.src = src;
    st.src_len = src_len;
    st.max_out = max_out;
    if (hint_out > max_out) hint_out = max_out;
    if (hint_out < 4096) hint_out = 4096;
    if (hint_out > max_out) hint_out = max_out;
    st.dst = (uint8_t *)malloc(hint_out);
    if (!st.dst)
        return 0;
    st.dst_cap = hint_out;

    while (!bfinal) {
        uint32_t hdr_bfinal = 0, btype = 0;
        if (!pinf_read_bits(&st, 1, &hdr_bfinal) || !pinf_read_bits(&st, 2, &btype))
            goto fail;
        bfinal = (int)hdr_bfinal;

        if (btype == 0) {
            uint16_t len, nlen;
            st.bit_buf = 0;
            st.bit_cnt = 0;
            if (st.src_pos + 4 > st.src_len) goto fail;
            len = (uint16_t)st.src[st.src_pos] | ((uint16_t)st.src[st.src_pos + 1] << 8);
            nlen = (uint16_t)st.src[st.src_pos + 2] | ((uint16_t)st.src[st.src_pos + 3] << 8);
            st.src_pos += 4;
            if ((uint16_t)(len ^ 0xFFFFu) != nlen) goto fail;
            if (st.src_pos + len > st.src_len || !pinf_grow(&st, len)) goto fail;
            memcpy(st.dst + st.dst_pos, st.src + st.src_pos, len);
            st.src_pos += len;
            st.dst_pos += len;
        } else if (btype == 1) {
            uint8_t lengths[PINF_MAX_LIT];
            PInfHuff lit_h, dist_h;
            int i;
            for (i = 0; i <= 143; i++) lengths[i] = 8;
            for (; i <= 255; i++) lengths[i] = 9;
            for (; i <= 279; i++) lengths[i] = 7;
            for (; i <= 287; i++) lengths[i] = 8;
            if (!pinf_build_huff(&lit_h, lengths, 288)) goto fail;
            for (i = 0; i < 32; i++) lengths[i] = 5;
            if (!pinf_build_huff(&dist_h, lengths, 32)) goto fail;
            if (!pinf_decode_block(&st, &lit_h, &dist_h)) goto fail;
        } else if (btype == 2) {
            static const uint8_t cl_order[19] = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            uint8_t cl_lens[19];
            uint8_t all_lens[PINF_MAX_LIT + PINF_MAX_DIST];
            PInfHuff cl_h, lit_h, dist_h;
            int nlit, ndist, ncl, total, idx, i;

            if (!pinf_read_bits(&st, 5, &hlit) ||
                !pinf_read_bits(&st, 5, &hdist) ||
                !pinf_read_bits(&st, 4, &hclen))
                goto fail;
            nlit = (int)hlit + 257;
            ndist = (int)hdist + 1;
            ncl = (int)hclen + 4;
            if (nlit > 286 || ndist > 30) goto fail;

            memset(cl_lens, 0, sizeof(cl_lens));
            for (i = 0; i < ncl; i++) {
                uint32_t v = 0;
                if (!pinf_read_bits(&st, 3, &v)) goto fail;
                cl_lens[cl_order[i]] = (uint8_t)v;
            }
            if (!pinf_build_huff(&cl_h, cl_lens, 19)) goto fail;

            total = nlit + ndist;
            idx = 0;
            while (idx < total) {
                int sym = 0;
                if (!pinf_decode_sym(&st, &cl_h, &sym)) goto fail;
                if (sym < 16) {
                    all_lens[idx++] = (uint8_t)sym;
                } else {
                    uint8_t val = 0;
                    uint32_t rep = 0;
                    int cnt = 0;
                    if (sym == 16) {
                        if (idx == 0 || !pinf_read_bits(&st, 2, &rep)) goto fail;
                        val = all_lens[idx - 1];
                        cnt = (int)rep + 3;
                    } else if (sym == 17) {
                        if (!pinf_read_bits(&st, 3, &rep)) goto fail;
                        val = 0;
                        cnt = (int)rep + 3;
                    } else if (sym == 18) {
                        if (!pinf_read_bits(&st, 7, &rep)) goto fail;
                        val = 0;
                        cnt = (int)rep + 11;
                    } else {
                        goto fail;
                    }
                    if (idx + cnt > total) goto fail;
                    memset(all_lens + idx, val, (size_t)cnt);
                    idx += cnt;
                }
            }

            if (all_lens[256] == 0) goto fail;
            if (!pinf_build_huff(&lit_h, all_lens, nlit)) goto fail;
            if (!pinf_build_huff(&dist_h, all_lens + nlit, ndist)) goto fail;
            if (!pinf_decode_block(&st, &lit_h, &dist_h)) goto fail;
        } else {
            goto fail;
        }
    }

    *out_buf = st.dst;
    *out_len = st.dst_pos;
    return 1;

fail:
    /* Some PDFs truncate trailing bits/adler32; accept if substantial data decoded?
       No, strict failure on corrupt stream, caller may retry raw deflate if zlib header failed. */
    free(st.dst);
    return 0;
}

static int pdf_zlib_inflate_alloc(
    const uint8_t *src, size_t src_len,
    size_t max_out, size_t hint_out,
    uint8_t **out_buf, size_t *out_len)
{
    size_t skip = 0;
    if (!src || src_len < 2)
        return 0;

    /* Standard zlib header check (RFC 1950) */
    if ((src[0] & 0x0Fu) == 8u && (((unsigned)src[0] * 256u + (unsigned)src[1]) % 31u) == 0u) {
        skip = 2;
        if (src[1] & 0x20u)
            skip += 4; /* FDICT */
        if (skip < src_len &&
            pdf_raw_inflate_alloc(src + skip, src_len - skip, max_out, hint_out, out_buf, out_len))
            return 1;
    }

    /* Fallback: raw DEFLATE without zlib header */
    return pdf_raw_inflate_alloc(src, src_len, max_out, hint_out, out_buf, out_len);
}

/* =========================================================================
 * Additional PDF stream filters (ASCIIHex, ASCII85, RunLength, LZW, CCITT)
 * ========================================================================= */

static int filter_ascii_hex(const uint8_t *src, size_t len, uint8_t **out, size_t *out_len)
{
    uint8_t *dst = (uint8_t *)malloc(len / 2 + 2);
    size_t i = 0, pos = 0;
    int hi = -1;
    if (!dst) return 0;
    for (i = 0; i < len; i++) {
        uint8_t c = src[i];
        int v = -1;
        if (c == '>') break;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        else continue;
        if (hi < 0) hi = v;
        else {
            dst[pos++] = (uint8_t)((hi << 4) | v);
            hi = -1;
        }
    }
    if (hi >= 0)
        dst[pos++] = (uint8_t)(hi << 4);
    *out = dst;
    *out_len = pos;
    return 1;
}

static int filter_ascii85(const uint8_t *src, size_t len, uint8_t **out, size_t *out_len)
{
    uint8_t *dst = (uint8_t *)malloc(len + 8);
    size_t i = 0, pos = 0;
    uint32_t acc = 0;
    int cnt = 0;
    if (!dst) return 0;
    for (i = 0; i < len; i++) {
        uint8_t c = src[i];
        if (c == '~') break;
        if (c <= ' ') continue;
        if (c == 'z' && cnt == 0) {
            dst[pos++] = 0; dst[pos++] = 0; dst[pos++] = 0; dst[pos++] = 0;
            continue;
        }
        if (c < '!' || c > 'u') {
            free(dst);
            return 0;
        }
        acc = acc * 85u + (uint32_t)(c - '!');
        cnt++;
        if (cnt == 5) {
            dst[pos++] = (uint8_t)(acc >> 24);
            dst[pos++] = (uint8_t)(acc >> 16);
            dst[pos++] = (uint8_t)(acc >> 8);
            dst[pos++] = (uint8_t)(acc);
            acc = 0;
            cnt = 0;
        }
    }
    if (cnt >= 2) {
        int pad;
        for (pad = cnt; pad < 5; pad++)
            acc = acc * 85u + 84u;
        if (cnt >= 2) dst[pos++] = (uint8_t)(acc >> 24);
        if (cnt >= 3) dst[pos++] = (uint8_t)(acc >> 16);
        if (cnt >= 4) dst[pos++] = (uint8_t)(acc >> 8);
    }
    *out = dst;
    *out_len = pos;
    return 1;
}

static int filter_runlength(const uint8_t *src, size_t len, size_t max_out, uint8_t **out, size_t *out_len)
{
    size_t cap = len * 2 + 256, pos = 0, i = 0;
    uint8_t *dst;
    if (cap > max_out) cap = max_out;
    dst = (uint8_t *)malloc(cap);
    if (!dst) return 0;

    while (i < len) {
        uint8_t b = src[i++];
        if (b == 128) break;
        if (b < 128) {
            size_t run = (size_t)b + 1;
            if (i + run > len) run = len - i;
            if (pos + run > cap) {
                size_t ncap = (pos + run) * 2;
                if (ncap > max_out) ncap = max_out;
                if (pos + run > ncap) { free(dst); return 0; }
                uint8_t *nb = (uint8_t *)realloc(dst, ncap);
                if (!nb) { free(dst); return 0; }
                dst = nb; cap = ncap;
            }
            memcpy(dst + pos, src + i, run);
            pos += run;
            i += run;
        } else {
            size_t run = 257u - (size_t)b;
            uint8_t v;
            if (i >= len) break;
            v = src[i++];
            if (pos + run > cap) {
                size_t ncap = (pos + run) * 2;
                if (ncap > max_out) ncap = max_out;
                if (pos + run > ncap) { free(dst); return 0; }
                uint8_t *nb = (uint8_t *)realloc(dst, ncap);
                if (!nb) { free(dst); return 0; }
                dst = nb; cap = ncap;
            }
            memset(dst + pos, v, run);
            pos += run;
        }
    }
    *out = dst;
    *out_len = pos;
    return 1;
}

static int filter_lzw(const uint8_t *src, size_t len, int early_change, size_t max_out, uint8_t **out, size_t *out_len)
{
    uint16_t prefix[4096];
    uint8_t  suffix[4096];
    uint8_t  stack[4096];
    size_t   bit_pos = 0, total_bits = len * 8;
    int      code_bits = 9, next_code = 258, prev_code = -1;
    uint8_t  first_char = 0;
    size_t   cap = len * 4 + 4096, pos = 0;
    uint8_t *dst;
    int      i;

    if (cap > max_out) cap = max_out;
    dst = (uint8_t *)malloc(cap);
    if (!dst) return 0;

    for (i = 0; i < 256; i++) {
        prefix[i] = 0;
        suffix[i] = (uint8_t)i;
    }

    while (bit_pos + (size_t)code_bits <= total_bits) {
        int code = 0, b;
        for (b = 0; b < code_bits; b++) {
            size_t bp = bit_pos + (size_t)b;
            code = (code << 1) | ((src[bp >> 3] >> (7 - (bp & 7))) & 1);
        }
        bit_pos += (size_t)code_bits;

        if (code == 256) {
            code_bits = 9;
            next_code = 258;
            prev_code = -1;
            continue;
        }
        if (code == 257)
            break;

        {
            int cur = code;
            int sp = 0;
            if (cur >= next_code) {
                if (prev_code < 0 || cur > next_code) {
                    free(dst);
                    return 0;
                }
                stack[sp++] = first_char;
                cur = prev_code;
            }
            while (cur >= 256 && sp < 4096) {
                stack[sp++] = suffix[cur];
                cur = prefix[cur];
            }
            first_char = (uint8_t)cur;
            if (sp < 4096)
                stack[sp++] = first_char;

            if (pos + (size_t)sp > cap) {
                size_t ncap = (pos + (size_t)sp) * 2;
                if (ncap > max_out) ncap = max_out;
                if (pos + (size_t)sp > ncap) { free(dst); return 0; }
                uint8_t *nb = (uint8_t *)realloc(dst, ncap);
                if (!nb) { free(dst); return 0; }
                dst = nb; cap = ncap;
            }
            while (sp > 0)
                dst[pos++] = stack[--sp];

            if (prev_code >= 0 && next_code < 4096) {
                prefix[next_code] = (uint16_t)prev_code;
                suffix[next_code] = first_char;
                next_code++;
                {
                    int limit = (1 << code_bits) - (early_change ? 1 : 0);
                    if (next_code >= limit && code_bits < 12)
                        code_bits++;
                }
            }
            prev_code = code;
        }
    }

    *out = dst;
    *out_len = pos;
    return 1;
}

/* =========================================================================
 * CCITT Group 3 (1D) & Group 4 (2D) Fax decoder for B&W scanned manga PDFs
 * ========================================================================= */

typedef struct CcittCode {
    uint16_t code;
    uint8_t  bits;
    int16_t  run;
} CcittCode;

static const CcittCode g_ccitt_white[] = {
    /* Terminating 0..63 */
    {0x35,8,0},{0x07,6,1},{0x07,4,2},{0x08,4,3},{0x0B,4,4},{0x0C,4,5},{0x0E,4,6},{0x0F,4,7},
    {0x13,5,8},{0x14,5,9},{0x07,5,10},{0x08,5,11},{0x08,6,12},{0x03,6,13},{0x34,6,14},{0x35,6,15},
    {0x2A,6,16},{0x2B,6,17},{0x27,7,18},{0x0C,7,19},{0x08,7,20},{0x17,7,21},{0x03,7,22},{0x04,7,23},
    {0x28,7,24},{0x2B,7,25},{0x13,7,26},{0x24,7,27},{0x18,7,28},{0x02,8,29},{0x03,8,30},{0x1A,8,31},
    {0x1B,8,32},{0x12,8,33},{0x13,8,34},{0x14,8,35},{0x15,8,36},{0x16,8,37},{0x17,8,38},{0x28,8,39},
    {0x29,8,40},{0x2A,8,41},{0x2B,8,42},{0x2C,8,43},{0x2D,8,44},{0x04,8,45},{0x05,8,46},{0x0A,8,47},
    {0x0B,8,48},{0x52,8,49},{0x53,8,50},{0x54,8,51},{0x55,8,52},{0x24,8,53},{0x25,8,54},{0x58,8,55},
    {0x59,8,56},{0x5A,8,57},{0x5B,8,58},{0x4A,8,59},{0x4B,8,60},{0x32,8,61},{0x33,8,62},{0x34,8,63},
    /* Make-up 64..1728 */
    {0x1B,5,64},{0x12,5,128},{0x17,6,192},{0x37,7,256},{0x36,8,320},{0x37,8,384},{0x64,8,448},{0x65,8,512},
    {0x68,8,576},{0x67,8,640},{0xCC,9,704},{0xCD,9,768},{0xD2,9,832},{0xD3,9,896},{0xD4,9,960},{0xD5,9,1024},
    {0xD6,9,1088},{0xD7,9,1152},{0xD8,9,1216},{0xD9,9,1280},{0xDA,9,1344},{0xDB,9,1408},{0x98,9,1472},{0x99,9,1536},
    {0x9A,9,1600},{0x18,6,1664},{0x9B,9,1728},
    /* Extended make-up 1792..2560 */
    {0x08,11,1792},{0x0C,11,1856},{0x0D,11,1920},{0x12,12,1984},{0x13,12,2048},{0x14,12,2112},{0x15,12,2176},
    {0x16,12,2240},{0x17,12,2304},{0x1C,12,2368},{0x1D,12,2432},{0x1E,12,2496},{0x1F,12,2560}
};

static const CcittCode g_ccitt_black[] = {
    /* Terminating 0..63 */
    {0x37,10,0},{0x02,3,1},{0x03,2,2},{0x02,2,3},{0x03,3,4},{0x03,4,5},{0x02,4,6},{0x03,5,7},
    {0x05,6,8},{0x04,6,9},{0x04,7,10},{0x05,7,11},{0x07,7,12},{0x04,8,13},{0x07,8,14},{0x18,9,15},
    {0x17,10,16},{0x18,10,17},{0x08,10,18},{0x67,11,19},{0x68,11,20},{0x6C,11,21},{0x37,11,22},{0x28,11,23},
    {0x17,11,24},{0x18,11,25},{0xCA,12,26},{0xCB,12,27},{0xCC,12,28},{0xCD,12,29},{0x68,12,30},{0x69,12,31},
    {0x6A,12,32},{0x6B,12,33},{0xD2,12,34},{0xD3,12,35},{0xD4,12,36},{0xD5,12,37},{0xD6,12,38},{0xD7,12,39},
    {0x6C,12,40},{0x6D,12,41},{0xDA,12,42},{0xDB,12,43},{0x54,12,44},{0x55,12,45},{0x56,12,46},{0x57,12,47},
    {0x64,12,48},{0x65,12,49},{0x52,12,50},{0x53,12,51},{0x24,12,52},{0x37,12,53},{0x38,12,54},{0x27,12,55},
    {0x28,12,56},{0x58,12,57},{0x59,12,58},{0x2B,12,59},{0x2C,12,60},{0x5A,12,61},{0x66,12,62},{0x67,12,63},
    /* Make-up 64..1728 */
    {0x0F,10,64},{0xC8,12,128},{0xC9,12,192},{0x5B,12,256},{0x33,12,320},{0x34,12,384},{0x35,12,448},{0x6C,13,512},
    {0x6D,13,576},{0x4A,13,640},{0x4B,13,704},{0x4C,13,768},{0x4D,13,832},{0x72,13,896},{0x73,13,960},{0x74,13,1024},
    {0x75,13,1088},{0x76,13,1152},{0x77,13,1216},{0x52,13,1280},{0x53,13,1344},{0x54,13,1408},{0x55,13,1472},{0x5A,13,1536},
    {0x5B,13,1600},{0x64,13,1664},{0x65,13,1728},
    /* Extended make-up 1792..2560 */
    {0x08,11,1792},{0x0C,11,1856},{0x0D,11,1920},{0x12,12,1984},{0x13,12,2048},{0x14,12,2112},{0x15,12,2176},
    {0x16,12,2240},{0x17,12,2304},{0x1C,12,2368},{0x1D,12,2432},{0x1E,12,2496},{0x1F,12,2560}
};

typedef struct CcittBits {
    const uint8_t *src;
    size_t         len;
    size_t         bit_pos;
} CcittBits;

static int ccitt_peek(const CcittBits *b, int n)
{
    int v = 0, i;
    size_t total = b->len * 8;
    for (i = 0; i < n; i++) {
        size_t bp = b->bit_pos + (size_t)i;
        v <<= 1;
        if (bp < total)
            v |= (b->src[bp >> 3] >> (7 - (bp & 7))) & 1;
    }
    return v;
}

static int ccitt_read_run(CcittBits *b, int is_black)
{
    const CcittCode *tbl = is_black ? g_ccitt_black : g_ccitt_white;
    size_t cnt = is_black ? (sizeof(g_ccitt_black) / sizeof(g_ccitt_black[0]))
                          : (sizeof(g_ccitt_white) / sizeof(g_ccitt_white[0]));
    int total = 0;
    for (;;) {
        int found = -1;
        size_t i;
        if (b->bit_pos >= b->len * 8)
            return total;
        for (i = 0; i < cnt; i++) {
            if (ccitt_peek(b, tbl[i].bits) == (int)tbl[i].code) {
                b->bit_pos += tbl[i].bits;
                found = tbl[i].run;
                break;
            }
        }
        if (found < 0)
            return -1;
        total += found;
        if (found < 64)
            return total;
    }
}

static int ccitt_find_b1(const uint8_t *ref, int width, int a0, int color)
{
    int x = (a0 < 0) ? 0 : a0;
    if (a0 >= 0) {
        /* Skip pixels of opposite color if starting on them? No: b1 is first changing element
           strictly to the right of a0 with opposite color to a0. */
        int start_c = ref[x];
        if (start_c != color) {
            while (x < width && ref[x] != color) x++;
        }
        while (x < width && ref[x] == color) x++;
    } else {
        while (x < width && ref[x] == color) x++;
    }
    return x;
}

static int ccitt_find_b2(const uint8_t *ref, int width, int b1)
{
    int x = b1;
    if (b1 >= width) return width;
    int c = ref[b1];
    while (x < width && ref[x] == c) x++;
    return x;
}

static int filter_ccitt(
    const uint8_t *src, size_t len,
    int width, int height, int k_param, int byte_align, int black_is_1,
    uint8_t **out, size_t *out_len)
{
    int row_bytes = (width + 7) / 8;
    uint8_t *dst = NULL;
    uint8_t *ref = NULL;
    uint8_t *cur = NULL;
    CcittBits bs;
    int y;

    if (width <= 0 || height <= 0 || width > 32768 || height > 32768)
        return 0;

    dst = (uint8_t *)calloc((size_t)row_bytes * (size_t)height, 1);
    ref = (uint8_t *)calloc((size_t)width, 1);
    cur = (uint8_t *)calloc((size_t)width, 1);
    if (!dst || !ref || !cur) {
        free(dst); free(ref); free(cur);
        return 0;
    }

    bs.src = src;
    bs.len = len;
    bs.bit_pos = 0;

    for (y = 0; y < height; y++) {
        int x = 0;
        memset(cur, 0, (size_t)width);
        if (byte_align && (bs.bit_pos & 7))
            bs.bit_pos = (bs.bit_pos + 7) & ~(size_t)7;

        if (k_param < 0) {
            /* Group 4 (2D MMR) */
            int a0 = -1;
            int color = 0; /* 0 = white, 1 = black */
            while (a0 < width) {
                int p = ccitt_peek(&bs, 12);
                if (bs.bit_pos >= bs.len * 8) break;
                if (p == 1) { /* EOFB (000000000001) */
                    bs.bit_pos += 12;
                    break;
                }
                if ((p >> 11) == 1) { /* V(0): 1 */
                    int b1 = ccitt_find_b1(ref, width, a0, color);
                    bs.bit_pos += 1;
                    int from = (a0 < 0) ? 0 : a0;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 9) == 3) { /* VR(1): 011 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) + 1;
                    bs.bit_pos += 3;
                    int from = (a0 < 0) ? 0 : a0;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 9) == 2) { /* VL(1): 010 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) - 1;
                    bs.bit_pos += 3;
                    int from = (a0 < 0) ? 0 : a0;
                    if (b1 < from) b1 = from;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 9) == 1) { /* Horizontal: 001 */
                    int r1, r2, from, to;
                    bs.bit_pos += 3;
                    r1 = ccitt_read_run(&bs, color);
                    r2 = ccitt_read_run(&bs, color ^ 1);
                    if (r1 < 0 || r2 < 0) break;
                    from = (a0 < 0) ? 0 : a0;
                    to = from + r1;
                    if (to > width) to = width;
                    if (color && to > from) memset(cur + from, 1, (size_t)(to - from));
                    from = to;
                    to = from + r2;
                    if (to > width) to = width;
                    if ((color ^ 1) && to > from) memset(cur + from, 1, (size_t)(to - from));
                    a0 = to;
                } else if ((p >> 8) == 1) { /* Pass: 0001 */
                    int b1 = ccitt_find_b1(ref, width, a0, color);
                    int b2 = ccitt_find_b2(ref, width, b1);
                    int from = (a0 < 0) ? 0 : a0;
                    bs.bit_pos += 4;
                    if (b2 > width) b2 = width;
                    if (color && b2 > from) memset(cur + from, 1, (size_t)(b2 - from));
                    a0 = b2;
                } else if ((p >> 6) == 3) { /* VR(2): 000011 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) + 2;
                    int from = (a0 < 0) ? 0 : a0;
                    bs.bit_pos += 6;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 6) == 2) { /* VL(2): 000010 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) - 2;
                    int from = (a0 < 0) ? 0 : a0;
                    bs.bit_pos += 6;
                    if (b1 < from) b1 = from;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 5) == 3) { /* VR(3): 0000011 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) + 3;
                    int from = (a0 < 0) ? 0 : a0;
                    bs.bit_pos += 7;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else if ((p >> 5) == 2) { /* VL(3): 0000010 */
                    int b1 = ccitt_find_b1(ref, width, a0, color) - 3;
                    int from = (a0 < 0) ? 0 : a0;
                    bs.bit_pos += 7;
                    if (b1 < from) b1 = from;
                    if (b1 > width) b1 = width;
                    if (color && b1 > from) memset(cur + from, 1, (size_t)(b1 - from));
                    a0 = b1;
                    color ^= 1;
                } else {
                    break;
                }
            }
            memcpy(ref, cur, (size_t)width);
        } else {
            /* Group 3 1D MH */
            int color = 0;
            /* Skip optional EOL (000000000001) */
            while (bs.bit_pos + 12 <= bs.len * 8 && ccitt_peek(&bs, 12) == 0)
                bs.bit_pos++;
            if (bs.bit_pos + 12 <= bs.len * 8 && ccitt_peek(&bs, 12) == 1)
                bs.bit_pos += 12;
            while (x < width) {
                int r = ccitt_read_run(&bs, color);
                if (r < 0) break;
                if (x + r > width) r = width - x;
                if (color && r > 0)
                    memset(cur + x, 1, (size_t)r);
                x += r;
                color ^= 1;
            }
        }

        /* Pack cur[] (0=white, 1=black) into 1-bit row */
        {
            uint8_t *row = dst + (size_t)y * (size_t)row_bytes;
            for (x = 0; x < width; x++) {
                /* PDF default: 0=black, 1=white (unless BlackIs1=true) */
                int bit = black_is_1 ? (cur[x] ? 1 : 0) : (cur[x] ? 0 : 1);
                if (bit)
                    row[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
            }
        }
    }

    free(ref);
    free(cur);
    *out = dst;
    *out_len = (size_t)row_bytes * (size_t)height;
    return 1;
}

/* =========================================================================
 * PNG / TIFF Predictor un-filtering
 * ========================================================================= */

static uint8_t paeth_predictor(int a, int b, int c)
{
    int p = a + b - c;
    int pa = p - a; if (pa < 0) pa = -pa;
    int pb = p - b; if (pb < 0) pb = -pb;
    int pc = p - c; if (pc < 0) pc = -pc;
    if (pa <= pb && pa <= pc) return (uint8_t)a;
    if (pb <= pc) return (uint8_t)b;
    return (uint8_t)c;
}

static int apply_predictor(
    uint8_t **buf_io, size_t *len_io,
    int predictor, int columns, int colors, int bpc)
{
    const uint8_t *src = *buf_io;
    size_t src_len = *len_io;
    size_t row_bytes;
    int bpp;

    if (predictor <= 1 || columns <= 0 || colors <= 0 || bpc <= 0)
        return 1;

    row_bytes = ((size_t)columns * (size_t)colors * (size_t)bpc + 7u) / 8u;
    bpp = (colors * bpc + 7) / 8;
    if (bpp < 1) bpp = 1;
    if (row_bytes == 0)
        return 1;

    if (predictor == 2) {
        /* TIFF Predictor 2 (horizontal differencing) */
        size_t rows = src_len / row_bytes;
        uint8_t *dst = (uint8_t *)malloc(rows * row_bytes);
        size_t y, x;
        if (!dst) return 0;
        memcpy(dst, src, rows * row_bytes);
        if (bpc == 8) {
            for (y = 0; y < rows; y++) {
                uint8_t *row = dst + y * row_bytes;
                for (x = (size_t)colors; x < row_bytes; x++)
                    row[x] = (uint8_t)(row[x] + row[x - (size_t)colors]);
            }
        }
        free(*buf_io);
        *buf_io = dst;
        *len_io = rows * row_bytes;
        return 1;
    }

    if (predictor >= 10 && predictor <= 15) {
        size_t stride = row_bytes + 1;
        size_t rows = src_len / stride;
        uint8_t *dst;
        size_t y, x;
        if (rows == 0)
            return 1;
        dst = (uint8_t *)malloc(rows * row_bytes);
        if (!dst) return 0;

        for (y = 0; y < rows; y++) {
            uint8_t ftype = src[y * stride];
            const uint8_t *in_row = src + y * stride + 1;
            uint8_t *out_row = dst + y * row_bytes;
            const uint8_t *prev = (y > 0) ? (dst + (y - 1) * row_bytes) : NULL;

            for (x = 0; x < row_bytes; x++) {
                int raw = in_row[x];
                int a = (x >= (size_t)bpp) ? out_row[x - (size_t)bpp] : 0;
                int b = prev ? prev[x] : 0;
                int c = (prev && x >= (size_t)bpp) ? prev[x - (size_t)bpp] : 0;
                uint8_t v = (uint8_t)raw;
                switch (ftype) {
                case 0: v = (uint8_t)raw; break;
                case 1: v = (uint8_t)(raw + a); break;
                case 2: v = (uint8_t)(raw + b); break;
                case 3: v = (uint8_t)(raw + ((a + b) >> 1)); break;
                case 4: v = (uint8_t)(raw + paeth_predictor(a, b, c)); break;
                default: v = (uint8_t)raw; break;
                }
                out_row[x] = v;
            }
        }
        free(*buf_io);
        *buf_io = dst;
        *len_io = rows * row_bytes;
        return 1;
    }

    return 1;
}

/* =========================================================================
 * PDF Data Types & Tokenizer
 * ========================================================================= */

enum {
    PDF_FILTER_NONE = 0,
    PDF_FILTER_FLATE,
    PDF_FILTER_DCT,
    PDF_FILTER_JPX,
    PDF_FILTER_ASCIIHEX,
    PDF_FILTER_ASCII85,
    PDF_FILTER_RUNLENGTH,
    PDF_FILTER_LZW,
    PDF_FILTER_CCITT,
    PDF_FILTER_UNKNOWN
};

enum {
    PDF_CS_GRAY = 1,
    PDF_CS_RGB  = 2,
    PDF_CS_CMYK = 3,
    PDF_CS_INDEXED = 4
};

#define PDF_MAX_FILTERS 4

typedef struct PdfFilterParams {
    int predictor;
    int columns;
    int colors;
    int bpc;
    int early_change;
    int ccitt_k;
    int ccitt_byte_align;
    int ccitt_black_is_1;
} PdfFilterParams;

typedef struct PdfImageEntry {
    wchar_t        *name;
    size_t          stream_off;
    size_t          stream_len;
    int             width;
    int             height;
    int             bpc;
    int             colorspace;
    int             decode_invert;
    int             num_filters;
    int             filters[PDF_MAX_FILTERS];
    PdfFilterParams fparams[PDF_MAX_FILTERS];
    uint8_t        *palette;       /* 3 * palette_count RGB bytes for Indexed */
    int             palette_count;
    uint64_t        est_size;
} PdfImageEntry;

struct PdfArchive {
#ifdef _WIN32
    HANDLE          hFile;
    HANDLE          hMap;
#endif
    const uint8_t  *data;
    size_t          size;
    int             owns_data;
    PdfImageEntry  *entries;
    size_t          num_entries;
};

static int pdf_is_ws(uint8_t c)
{
    return (c == 0x00 || c == 0x09 || c == 0x0A || c == 0x0C || c == 0x0D || c == 0x20);
}

static int pdf_is_delim(uint8_t c)
{
    return (c == '(' || c == ')' || c == '<' || c == '>' ||
            c == '[' || c == ']' || c == '{' || c == '}' ||
            c == '/' || c == '%');
}

static size_t pdf_skip_ws_comments(const uint8_t *buf, size_t len, size_t pos)
{
    while (pos < len) {
        if (pdf_is_ws(buf[pos])) {
            pos++;
        } else if (buf[pos] == '%') {
            while (pos < len && buf[pos] != '\n' && buf[pos] != '\r')
                pos++;
        } else {
            break;
        }
    }
    return pos;
}

static int hex_val(uint8_t c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Read a /Name token starting at pos (must point at '/'). Returns new pos. */
static size_t pdf_read_name(const uint8_t *buf, size_t len, size_t pos, char *out, size_t out_cap)
{
    size_t o = 0;
    if (pos < len && buf[pos] == '/')
        pos++;
    while (pos < len && !pdf_is_ws(buf[pos]) && !pdf_is_delim(buf[pos])) {
        uint8_t c = buf[pos++];
        if (c == '#' && pos + 1 < len) {
            int h1 = hex_val(buf[pos]), h2 = hex_val(buf[pos + 1]);
            if (h1 >= 0 && h2 >= 0) {
                c = (uint8_t)((h1 << 4) | h2);
                pos += 2;
            }
        }
        if (out && o + 1 < out_cap)
            out[o++] = (char)c;
    }
    if (out && out_cap > 0)
        out[o] = '\0';
    return pos;
}

/* Skip any single PDF value (dict, array, string, hex string, name, number, keyword, or "N G R"). */
static size_t pdf_skip_value(const uint8_t *buf, size_t len, size_t pos)
{
    pos = pdf_skip_ws_comments(buf, len, pos);
    if (pos >= len) return len;

    if (buf[pos] == '<' && pos + 1 < len && buf[pos + 1] == '<') {
        int depth = 1;
        pos += 2;
        while (pos < len && depth > 0) {
            if (buf[pos] == '(') {
                pos = pdf_skip_value(buf, len, pos);
            } else if (buf[pos] == '%') {
                pos = pdf_skip_ws_comments(buf, len, pos);
            } else if (buf[pos] == '<' && pos + 1 < len && buf[pos + 1] == '<') {
                depth++;
                pos += 2;
            } else if (buf[pos] == '>' && pos + 1 < len && buf[pos + 1] == '>') {
                depth--;
                pos += 2;
            } else {
                pos++;
            }
        }
        return pos;
    }
    if (buf[pos] == '<') {
        pos++;
        while (pos < len && buf[pos] != '>') pos++;
        if (pos < len) pos++;
        return pos;
    }
    if (buf[pos] == '(') {
        int depth = 1;
        pos++;
        while (pos < len && depth > 0) {
            if (buf[pos] == '\\' && pos + 1 < len) {
                pos += 2;
            } else if (buf[pos] == '(') {
                depth++;
                pos++;
            } else if (buf[pos] == ')') {
                depth--;
                pos++;
            } else {
                pos++;
            }
        }
        return pos;
    }
    if (buf[pos] == '[') {
        int depth = 1;
        pos++;
        while (pos < len && depth > 0) {
            pos = pdf_skip_ws_comments(buf, len, pos);
            if (pos >= len) break;
            if (buf[pos] == '[') { depth++; pos++; }
            else if (buf[pos] == ']') { depth--; pos++; }
            else if (buf[pos] == '(' || buf[pos] == '<') pos = pdf_skip_value(buf, len, pos);
            else pos++;
        }
        return pos;
    }
    if (buf[pos] == '/') {
        return pdf_read_name(buf, len, pos, NULL, 0);
    }

    /* Scalar token; also check if it's an indirect reference "N G R" */
    {
        size_t s1 = pos;
        while (pos < len && !pdf_is_ws(buf[pos]) && !pdf_is_delim(buf[pos]))
            pos++;
        if (pos > s1 && isdigit(buf[s1])) {
            size_t p2 = pdf_skip_ws_comments(buf, len, pos);
            if (p2 < len && isdigit(buf[p2])) {
                size_t e2 = p2;
                while (e2 < len && isdigit(buf[e2])) e2++;
                size_t p3 = pdf_skip_ws_comments(buf, len, e2);
                if (p3 < len && buf[p3] == 'R' &&
                    (p3 + 1 >= len || pdf_is_ws(buf[p3 + 1]) || pdf_is_delim(buf[p3 + 1]))) {
                    return p3 + 1;
                }
            }
        }
    }
    return pos;
}

/* Find key "/Key" in a dictionary slice [dict_start, dict_end) where buf[dict_start..+2] == "<<".
   Writes value start offset into *val_pos and returns 1 if found. */
static int pdf_dict_find(
    const uint8_t *buf, size_t dict_start, size_t dict_end,
    const char *key, size_t *val_pos)
{
    size_t pos = dict_start;
    if (pos + 2 > dict_end || buf[pos] != '<' || buf[pos + 1] != '<')
        return 0;
    pos += 2;

    while (pos < dict_end) {
        char name[128];
        pos = pdf_skip_ws_comments(buf, dict_end, pos);
        if (pos + 1 < dict_end && buf[pos] == '>' && buf[pos + 1] == '>')
            break;
        if (pos >= dict_end || buf[pos] != '/')
            break;
        pos = pdf_read_name(buf, dict_end, pos, name, sizeof(name));
        pos = pdf_skip_ws_comments(buf, dict_end, pos);
        if (strcmp(name, key) == 0) {
            *val_pos = pos;
            return 1;
        }
        pos = pdf_skip_value(buf, dict_end, pos);
    }
    return 0;
}

/* Parse an unsigned or signed integer at pos. Returns 1 if matched (and NOT an indirect ref). */
static int pdf_parse_int(const uint8_t *buf, size_t len, size_t pos, int64_t *out, int *is_ref, int *ref_obj)
{
    size_t p = pdf_skip_ws_comments(buf, len, pos);
    int neg = 0;
    int64_t v = 0;
    size_t digits = 0;

    if (is_ref) *is_ref = 0;
    if (ref_obj) *ref_obj = 0;
    if (p >= len) return 0;

    if (buf[p] == '-') { neg = 1; p++; }
    else if (buf[p] == '+') { p++; }

    while (p < len && isdigit(buf[p])) {
        if (digits < 15)
            v = v * 10 + (buf[p] - '0');
        digits++;
        p++;
    }
    if (digits == 0) return 0;
    if (p < len && !pdf_is_ws(buf[p]) && !pdf_is_delim(buf[p]))
        return 0; /* e.g. float "12.5" */

    /* Check if followed by "<gen> R" */
    if (!neg) {
        size_t p2 = pdf_skip_ws_comments(buf, len, p);
        if (p2 < len && isdigit(buf[p2])) {
            size_t e2 = p2;
            while (e2 < len && isdigit(buf[e2])) e2++;
            size_t p3 = pdf_skip_ws_comments(buf, len, e2);
            if (p3 < len && buf[p3] == 'R' &&
                (p3 + 1 >= len || pdf_is_ws(buf[p3 + 1]) || pdf_is_delim(buf[p3 + 1]))) {
                if (is_ref) *is_ref = 1;
                if (ref_obj) *ref_obj = (int)v;
                return 0;
            }
        }
    }

    *out = neg ? -v : v;
    return 1;
}

static int pdf_parse_ref(const uint8_t *buf, size_t len, size_t pos, int *out_obj)
{
    int64_t dummy = 0;
    int is_ref = 0, ref_obj = 0;
    pdf_parse_int(buf, len, pos, &dummy, &is_ref, &ref_obj);
    if (is_ref && ref_obj > 0) {
        *out_obj = ref_obj;
        return 1;
    }
    return 0;
}

/* =========================================================================
 * PDF Object Table (top-level objects + decompressed ObjStm objects)
 * ========================================================================= */

typedef struct PdfObjLoc {
    int            obj_num;
    const uint8_t *buf;        /* Points to main file data OR ObjStm decompressed buffer */
    size_t         start;      /* Offset of object body (after "N G obj") */
    size_t         end;        /* Offset of object end */
    int            has_stream;
    size_t         stream_off; /* Offset in main file data (only for top-level streams) */
    size_t         stream_len;
} PdfObjLoc;

typedef struct PdfObjTable {
    PdfObjLoc *items;
    size_t     count;
    size_t     cap;
    int       *hash_idx; /* Open-addressing hash table: index+1 into items[], 0=empty */
    size_t     hash_cap;

    uint8_t  **owned_bufs; /* Decompressed ObjStm buffers, freed after parsing */
    size_t     owned_cnt;
    size_t     owned_cap;
} PdfObjTable;

static void objtab_free(PdfObjTable *t)
{
    size_t i;
    free(t->items);
    free(t->hash_idx);
    for (i = 0; i < t->owned_cnt; i++)
        free(t->owned_bufs[i]);
    free(t->owned_bufs);
    memset(t, 0, sizeof(*t));
}

static void objtab_add_owned(PdfObjTable *t, uint8_t *buf)
{
    if (t->owned_cnt >= t->owned_cap) {
        size_t ncap = t->owned_cap ? t->owned_cap * 2 : 16;
        uint8_t **nb = (uint8_t **)realloc(t->owned_bufs, ncap * sizeof(uint8_t *));
        if (!nb) { free(buf); return; }
        t->owned_bufs = nb;
        t->owned_cap = ncap;
    }
    t->owned_bufs[t->owned_cnt++] = buf;
}

static void objtab_rehash(PdfObjTable *t, size_t new_cap)
{
    int *ht = (int *)calloc(new_cap, sizeof(int));
    size_t i;
    if (!ht) return;
    for (i = 0; i < t->count; i++) {
        size_t h = ((size_t)(unsigned)t->items[i].obj_num * 2654435761u) & (new_cap - 1);
        while (ht[h] != 0)
            h = (h + 1) & (new_cap - 1);
        ht[h] = (int)(i + 1);
    }
    free(t->hash_idx);
    t->hash_idx = ht;
    t->hash_cap = new_cap;
}

static PdfObjLoc *objtab_find(const PdfObjTable *t, int obj_num)
{
    size_t h;
    if (obj_num <= 0 || t->hash_cap == 0)
        return NULL;
    h = ((size_t)(unsigned)obj_num * 2654435761u) & (t->hash_cap - 1);
    while (t->hash_idx[h] != 0) {
        PdfObjLoc *loc = &t->items[t->hash_idx[h] - 1];
        if (loc->obj_num == obj_num)
            return loc;
        h = (h + 1) & (t->hash_cap - 1);
    }
    return NULL;
}

static void objtab_put(PdfObjTable *t, const PdfObjLoc *loc)
{
    PdfObjLoc *existing = objtab_find(t, loc->obj_num);
    if (existing) {
        *existing = *loc; /* Incremental update: later definition wins */
        return;
    }
    if (t->count >= t->cap) {
        size_t ncap = t->cap ? t->cap * 2 : 256;
        PdfObjLoc *ni = (PdfObjLoc *)realloc(t->items, ncap * sizeof(PdfObjLoc));
        if (!ni) return;
        t->items = ni;
        t->cap = ncap;
    }
    if (t->hash_cap == 0 || (t->count + 1) * 2 >= t->hash_cap) {
        size_t ncap = t->hash_cap ? t->hash_cap * 2 : 512;
        while ((t->count + 1) * 2 >= ncap) ncap *= 2;
        objtab_rehash(t, ncap);
    }
    t->items[t->count] = *loc;
    {
        size_t h = ((size_t)(unsigned)loc->obj_num * 2654435761u) & (t->hash_cap - 1);
        while (t->hash_idx[h] != 0)
            h = (h + 1) & (t->hash_cap - 1);
        t->hash_idx[h] = (int)(t->count + 1);
    }
    t->count++;
}

static int resolve_int_value(const PdfObjTable *t, const uint8_t *buf, size_t len, size_t pos, int64_t *out)
{
    int is_ref = 0, ref_obj = 0;
    if (pdf_parse_int(buf, len, pos, out, &is_ref, &ref_obj))
        return 1;
    if (is_ref && ref_obj > 0) {
        const PdfObjLoc *loc = objtab_find(t, ref_obj);
        if (loc)
            return pdf_parse_int(loc->buf, loc->end, loc->start, out, NULL, NULL);
    }
    return 0;
}

/* Search for needle bytes in [start, end). */
static int find_bytes(const uint8_t *buf, size_t start, size_t end, const char *needle, size_t nlen, size_t *out_pos)
{
    size_t i;
    if (nlen == 0 || end < start || end - start < nlen)
        return 0;
    for (i = start; i <= end - nlen; i++) {
        if (buf[i] == (uint8_t)needle[0] && memcmp(buf + i, needle, nlen) == 0) {
            *out_pos = i;
            return 1;
        }
    }
    return 0;
}

static int parse_filter_name(const char *name)
{
    if (strcmp(name, "FlateDecode") == 0 || strcmp(name, "Fl") == 0) return PDF_FILTER_FLATE;
    if (strcmp(name, "DCTDecode") == 0 || strcmp(name, "DCT") == 0) return PDF_FILTER_DCT;
    if (strcmp(name, "JPXDecode") == 0 || strcmp(name, "JPX") == 0) return PDF_FILTER_JPX;
    if (strcmp(name, "ASCIIHexDecode") == 0 || strcmp(name, "AHx") == 0) return PDF_FILTER_ASCIIHEX;
    if (strcmp(name, "ASCII85Decode") == 0 || strcmp(name, "A85") == 0) return PDF_FILTER_ASCII85;
    if (strcmp(name, "RunLengthDecode") == 0 || strcmp(name, "RL") == 0) return PDF_FILTER_RUNLENGTH;
    if (strcmp(name, "LZWDecode") == 0 || strcmp(name, "LZW") == 0) return PDF_FILTER_LZW;
    if (strcmp(name, "CCITTFaxDecode") == 0 || strcmp(name, "CCF") == 0) return PDF_FILTER_CCITT;
    return PDF_FILTER_UNKNOWN;
}

static void init_filter_params(PdfFilterParams *fp)
{
    memset(fp, 0, sizeof(*fp));
    fp->predictor = 1;
    fp->columns = 1;
    fp->colors = 1;
    fp->bpc = 8;
    fp->early_change = 1;
    fp->ccitt_k = 0;
    fp->ccitt_byte_align = 0;
    fp->ccitt_black_is_1 = 0;
}

static void parse_decode_parms_dict(
    const PdfObjTable *t, const uint8_t *buf, size_t dstart, size_t dend,
    PdfFilterParams *fp)
{
    size_t vp;
    int64_t iv;
    if (dstart + 2 > dend || buf[dstart] != '<' || buf[dstart + 1] != '<')
        return;
    if (pdf_dict_find(buf, dstart, dend, "Predictor", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->predictor = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "Columns", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->columns = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "Colors", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->colors = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "BitsPerComponent", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->bpc = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "EarlyChange", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->early_change = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "K", &vp) && resolve_int_value(t, buf, dend, vp, &iv))
        fp->ccitt_k = (int)iv;
    if (pdf_dict_find(buf, dstart, dend, "EncodedByteAlign", &vp)) {
        if (vp + 4 <= dend && memcmp(buf + vp, "true", 4) == 0)
            fp->ccitt_byte_align = 1;
    }
    if (pdf_dict_find(buf, dstart, dend, "BlackIs1", &vp)) {
        if (vp + 4 <= dend && memcmp(buf + vp, "true", 4) == 0)
            fp->ccitt_black_is_1 = 1;
    }
}

static void parse_filters_from_dict(
    const PdfObjTable *t, const uint8_t *buf, size_t dstart, size_t dend,
    int *filters, PdfFilterParams *fparams, int *num_filters)
{
    size_t vp;
    int i;
    *num_filters = 0;
    for (i = 0; i < PDF_MAX_FILTERS; i++) {
        filters[i] = PDF_FILTER_NONE;
        init_filter_params(&fparams[i]);
    }

    if (pdf_dict_find(buf, dstart, dend, "Filter", &vp) ||
        pdf_dict_find(buf, dstart, dend, "F", &vp)) {
        const uint8_t *fb = buf;
        size_t flen = dend;
        int ref_obj = 0;
        if (pdf_parse_ref(buf, dend, vp, &ref_obj)) {
            const PdfObjLoc *loc = objtab_find(t, ref_obj);
            if (loc) {
                fb = loc->buf;
                flen = loc->end;
                vp = pdf_skip_ws_comments(fb, flen, loc->start);
            }
        }
        if (vp < flen && fb[vp] == '/') {
            char fname[64];
            pdf_read_name(fb, flen, vp, fname, sizeof(fname));
            filters[0] = parse_filter_name(fname);
            *num_filters = 1;
        } else if (vp < flen && fb[vp] == '[') {
            size_t p = vp + 1;
            while (p < flen && *num_filters < PDF_MAX_FILTERS) {
                p = pdf_skip_ws_comments(fb, flen, p);
                if (p >= flen || fb[p] == ']') break;
                if (fb[p] == '/') {
                    char fname[64];
                    p = pdf_read_name(fb, flen, p, fname, sizeof(fname));
                    filters[(*num_filters)++] = parse_filter_name(fname);
                } else {
                    p = pdf_skip_value(fb, flen, p);
                }
            }
        }
    }

    if (pdf_dict_find(buf, dstart, dend, "DecodeParms", &vp) ||
        pdf_dict_find(buf, dstart, dend, "DP", &vp)) {
        const uint8_t *db = buf;
        size_t dlen = dend;
        int ref_obj = 0;
        if (pdf_parse_ref(buf, dend, vp, &ref_obj)) {
            const PdfObjLoc *loc = objtab_find(t, ref_obj);
            if (loc) {
                db = loc->buf;
                dlen = loc->end;
                vp = pdf_skip_ws_comments(db, dlen, loc->start);
            }
        }
        if (vp + 1 < dlen && db[vp] == '<' && db[vp + 1] == '<') {
            size_t ve = pdf_skip_value(db, dlen, vp);
            parse_decode_parms_dict(t, db, vp, ve, &fparams[0]);
        } else if (vp < dlen && db[vp] == '[') {
            size_t p = vp + 1;
            int fi = 0;
            while (p < dlen && fi < PDF_MAX_FILTERS) {
                p = pdf_skip_ws_comments(db, dlen, p);
                if (p >= dlen || db[p] == ']') break;
                if (p + 1 < dlen && db[p] == '<' && db[p + 1] == '<') {
                    size_t ve = pdf_skip_value(db, dlen, p);
                    parse_decode_parms_dict(t, db, p, ve, &fparams[fi]);
                    p = ve;
                } else if (pdf_parse_ref(db, dlen, p, &ref_obj)) {
                    const PdfObjLoc *loc = objtab_find(t, ref_obj);
                    if (loc) {
                        size_t lp = pdf_skip_ws_comments(loc->buf, loc->end, loc->start);
                        if (lp + 1 < loc->end && loc->buf[lp] == '<' && loc->buf[lp + 1] == '<') {
                            size_t lve = pdf_skip_value(loc->buf, loc->end, lp);
                            parse_decode_parms_dict(t, loc->buf, lp, lve, &fparams[fi]);
                        }
                    }
                    p = pdf_skip_value(db, dlen, p);
                } else {
                    p = pdf_skip_value(db, dlen, p);
                }
                fi++;
            }
        }
    }
}

/* Scan top-level objects "N G obj ... endobj" across the entire PDF. */
static void pdf_scan_objects(const uint8_t *data, size_t size, PdfObjTable *tab)
{
    size_t pos = 0;
    while (pos < size) {
        /* Look for "<digits> <ws> <digits> <ws> obj<ws|delim>" at start of line or after ws/delim */
        if (isdigit(data[pos]) &&
            (pos == 0 || pdf_is_ws(data[pos - 1]) || pdf_is_delim(data[pos - 1]))) {
            size_t p = pos;
            int64_t obj_num = 0, gen_num = 0;
            size_t d1 = 0, d2 = 0;
            while (p < size && isdigit(data[p])) {
                if (d1 < 9) obj_num = obj_num * 10 + (data[p] - '0');
                d1++;
                p++;
            }
            if (d1 > 0 && d1 <= 9 && obj_num > 0 && p < size && pdf_is_ws(data[p])) {
                while (p < size && pdf_is_ws(data[p])) p++;
                while (p < size && isdigit(data[p])) {
                    if (d2 < 6) gen_num = gen_num * 10 + (data[p] - '0');
                    d2++;
                    p++;
                }
                if (d2 > 0 && d2 <= 6 && p < size && pdf_is_ws(data[p])) {
                    while (p < size && pdf_is_ws(data[p])) p++;
                    if (p + 3 <= size && memcmp(data + p, "obj", 3) == 0 &&
                        (p + 3 >= size || pdf_is_ws(data[p + 3]) || pdf_is_delim(data[p + 3]))) {
                        PdfObjLoc loc;
                        size_t body_start = pdf_skip_ws_comments(data, size, p + 3);
                        size_t cur = body_start;
                        int64_t direct_len = -1;

                        memset(&loc, 0, sizeof(loc));
                        loc.obj_num = (int)obj_num;
                        loc.buf = data;
                        loc.start = body_start;

                        /* If body begins with a dictionary, skip it and check for "stream" */
                        if (cur + 1 < size && data[cur] == '<' && data[cur + 1] == '<') {
                            size_t dict_end = pdf_skip_value(data, size, cur);
                            size_t vp;
                            if (pdf_dict_find(data, cur, dict_end, "Length", &vp)) {
                                int64_t lv = 0;
                                if (pdf_parse_int(data, dict_end, vp, &lv, NULL, NULL) && lv >= 0)
                                    direct_len = lv;
                            }
                            cur = pdf_skip_ws_comments(data, size, dict_end);
                            if (cur + 6 <= size && memcmp(data + cur, "stream", 6) == 0 &&
                                (cur + 6 >= size || data[cur + 6] == '\r' || data[cur + 6] == '\n')) {
                                size_t sstart = cur + 6;
                                size_t send = sstart;
                                if (sstart < size && data[sstart] == '\r') sstart++;
                                if (sstart < size && data[sstart] == '\n') sstart++;

                                loc.has_stream = 1;
                                loc.stream_off = sstart;

                                if (direct_len >= 0 && sstart + (size_t)direct_len <= size) {
                                    size_t check = sstart + (size_t)direct_len;
                                    size_t ck2 = check;
                                    while (ck2 < size && (data[ck2] == '\r' || data[ck2] == '\n' || data[ck2] == ' '))
                                        ck2++;
                                    if (ck2 + 9 <= size && memcmp(data + ck2, "endstream", 9) == 0) {
                                        loc.stream_len = (size_t)direct_len;
                                        send = ck2 + 9;
                                    } else {
                                        /* Length slightly off; search endstream from check or sstart */
                                        size_t es = 0;
                                        if (find_bytes(data, sstart, size, "endstream", 9, &es)) {
                                            size_t slen = es - sstart;
                                            if (slen > 0 && data[sstart + slen - 1] == '\n') slen--;
                                            if (slen > 0 && data[sstart + slen - 1] == '\r') slen--;
                                            loc.stream_len = slen;
                                            send = es + 9;
                                        }
                                    }
                                } else {
                                    size_t es = 0;
                                    if (find_bytes(data, sstart, size, "endstream", 9, &es)) {
                                        size_t slen = es - sstart;
                                        if (slen > 0 && data[sstart + slen - 1] == '\n') slen--;
                                        if (slen > 0 && data[sstart + slen - 1] == '\r') slen--;
                                        loc.stream_len = slen;
                                        send = es + 9;
                                    }
                                }
                                loc.end = dict_end;
                                objtab_put(tab, &loc);
                                pos = send;
                                continue;
                            }
                        }

                        /* Non-stream object: find endobj */
                        {
                            size_t eo = 0;
                            if (find_bytes(data, cur, size, "endobj", 6, &eo)) {
                                loc.end = eo;
                                objtab_put(tab, &loc);
                                pos = eo + 6;
                                continue;
                            } else {
                                loc.end = size;
                                objtab_put(tab, &loc);
                                break;
                            }
                        }
                    }
                }
            }
        }
        pos++;
    }
}

/* Decode a non-image PDF stream (ObjStm, Contents, ICC/Indexed lookup). */
static int pdf_decode_stream_raw(
    const PdfObjTable *tab,
    const PdfObjLoc *loc,
    size_t max_out,
    uint8_t **out_buf, size_t *out_len)
{
    int filters[PDF_MAX_FILTERS];
    PdfFilterParams fparams[PDF_MAX_FILTERS];
    int nfilters = 0, i;
    size_t slen = loc->stream_len;
    uint8_t *cur = NULL;
    size_t cur_len = 0;

    *out_buf = NULL;
    *out_len = 0;
    if (!loc || !loc->has_stream)
        return 0;

    /* Resolve indirect /Length if stream_len was 0 or approximate */
    {
        size_t vp;
        int64_t lv = 0;
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Length", &vp) &&
            resolve_int_value(tab, loc->buf, loc->end, vp, &lv) && lv > 0) {
            if ((size_t)lv <= loc->stream_len + 2)
                slen = (size_t)lv;
        }
    }

    parse_filters_from_dict(tab, loc->buf, loc->start, loc->end, filters, fparams, &nfilters);

    if (nfilters == 0) {
        if (slen == 0 || slen > max_out) return 0;
        cur = (uint8_t *)malloc(slen);
        if (!cur) return 0;
        memcpy(cur, loc->buf + loc->stream_off, slen);
        *out_buf = cur;
        *out_len = slen;
        return 1;
    }

    cur_len = slen;
    cur = (uint8_t *)malloc(cur_len ? cur_len : 1);
    if (!cur) return 0;
    if (cur_len) memcpy(cur, loc->buf + loc->stream_off, cur_len);

    for (i = 0; i < nfilters; i++) {
        uint8_t *next = NULL;
        size_t next_len = 0;
        int ok = 0;
        switch (filters[i]) {
        case PDF_FILTER_FLATE:
            ok = pdf_zlib_inflate_alloc(cur, cur_len, max_out, cur_len * 4 + 4096, &next, &next_len);
            if (ok && fparams[i].predictor > 1)
                ok = apply_predictor(&next, &next_len, fparams[i].predictor,
                                     fparams[i].columns, fparams[i].colors, fparams[i].bpc);
            break;
        case PDF_FILTER_ASCIIHEX:
            ok = filter_ascii_hex(cur, cur_len, &next, &next_len);
            break;
        case PDF_FILTER_ASCII85:
            ok = filter_ascii85(cur, cur_len, &next, &next_len);
            break;
        case PDF_FILTER_RUNLENGTH:
            ok = filter_runlength(cur, cur_len, max_out, &next, &next_len);
            break;
        case PDF_FILTER_LZW:
            ok = filter_lzw(cur, cur_len, fparams[i].early_change, max_out, &next, &next_len);
            if (ok && fparams[i].predictor > 1)
                ok = apply_predictor(&next, &next_len, fparams[i].predictor,
                                     fparams[i].columns, fparams[i].colors, fparams[i].bpc);
            break;
        default:
            ok = 0;
            break;
        }
        free(cur);
        if (!ok || !next) {
            free(next);
            return 0;
        }
        cur = next;
        cur_len = next_len;
    }

    *out_buf = cur;
    *out_len = cur_len;
    return 1;
}

/* Expand all /Type /ObjStm (PDF 1.5+ compressed object streams) into the object table. */
static void pdf_expand_objstms(PdfObjTable *tab)
{
    size_t orig_count = tab->count;
    size_t i;

    for (i = 0; i < orig_count; i++) {
        PdfObjLoc loc = tab->items[i]; /* Copy by value: tab->items may realloc */
        size_t vp;
        char tname[64];
        int64_t n_objs = 0, first_off = 0;
        uint8_t *dec = NULL;
        size_t dec_len = 0;

        if (!loc.has_stream) continue;
        if (!pdf_dict_find(loc.buf, loc.start, loc.end, "Type", &vp)) continue;
        if (vp >= loc.end || loc.buf[vp] != '/') continue;
        pdf_read_name(loc.buf, loc.end, vp, tname, sizeof(tname));
        if (strcmp(tname, "ObjStm") != 0) continue;

        if (!pdf_dict_find(loc.buf, loc.start, loc.end, "N", &vp) ||
            !resolve_int_value(tab, loc.buf, loc.end, vp, &n_objs) || n_objs <= 0 || n_objs > 65536)
            continue;
        if (!pdf_dict_find(loc.buf, loc.start, loc.end, "First", &vp) ||
            !resolve_int_value(tab, loc.buf, loc.end, vp, &first_off) || first_off < 0)
            continue;

        if (!pdf_decode_stream_raw(tab, &loc, 32u * 1024u * 1024u, &dec, &dec_len))
            continue;
        if ((size_t)first_off >= dec_len) {
            free(dec);
            continue;
        }

        objtab_add_owned(tab, dec);

        {
            int *nums = (int *)malloc((size_t)n_objs * sizeof(int));
            size_t *offs = (size_t *)malloc((size_t)n_objs * sizeof(size_t));
            int64_t k, got = 0;
            size_t hp = 0;
            if (nums && offs) {
                for (k = 0; k < n_objs; k++) {
                    int64_t on = 0, ro = 0;
                    hp = pdf_skip_ws_comments(dec, (size_t)first_off, hp);
                    if (!pdf_parse_int(dec, (size_t)first_off, hp, &on, NULL, NULL)) break;
                    hp = pdf_skip_value(dec, (size_t)first_off, hp);
                    hp = pdf_skip_ws_comments(dec, (size_t)first_off, hp);
                    if (!pdf_parse_int(dec, (size_t)first_off, hp, &ro, NULL, NULL)) break;
                    hp = pdf_skip_value(dec, (size_t)first_off, hp);
                    if (on > 0 && ro >= 0 && (size_t)first_off + (size_t)ro < dec_len) {
                        nums[got] = (int)on;
                        offs[got] = (size_t)first_off + (size_t)ro;
                        got++;
                    }
                }
                for (k = 0; k < got; k++) {
                    PdfObjLoc sub;
                    memset(&sub, 0, sizeof(sub));
                    sub.obj_num = nums[k];
                    sub.buf = dec;
                    sub.start = offs[k];
                    sub.end = (k + 1 < got && offs[k + 1] > offs[k]) ? offs[k + 1] : dec_len;
                    /* Do not overwrite an existing top-level stream object */
                    if (!objtab_find(tab, sub.obj_num))
                        objtab_put(tab, &sub);
                }
            }
            free(nums);
            free(offs);
        }
    }
}

/* =========================================================================
 * ColorSpace & Image XObject Parsing
 * ========================================================================= */

static int parse_pdf_string_bytes(const uint8_t *buf, size_t len, size_t pos, uint8_t **out, size_t *out_len)
{
    pos = pdf_skip_ws_comments(buf, len, pos);
    if (pos >= len) return 0;

    if (buf[pos] == '<') {
        size_t end = pos + 1;
        while (end < len && buf[end] != '>') end++;
        return filter_ascii_hex(buf + pos + 1, end - (pos + 1), out, out_len);
    }
    if (buf[pos] == '(') {
        size_t cap = 256, o = 0;
        uint8_t *dst = (uint8_t *)malloc(cap);
        int depth = 1;
        if (!dst) return 0;
        pos++;
        while (pos < len && depth > 0) {
            uint8_t c = buf[pos++];
            if (c == '\\' && pos < len) {
                uint8_t e = buf[pos++];
                if (e == 'n') c = '\n';
                else if (e == 'r') c = '\r';
                else if (e == 't') c = '\t';
                else if (e == 'b') c = '\b';
                else if (e == 'f') c = '\f';
                else if (e >= '0' && e <= '7') {
                    int ov = e - '0';
                    if (pos < len && buf[pos] >= '0' && buf[pos] <= '7') { ov = (ov << 3) | (buf[pos++] - '0'); }
                    if (pos < len && buf[pos] >= '0' && buf[pos] <= '7') { ov = (ov << 3) | (buf[pos++] - '0'); }
                    c = (uint8_t)ov;
                } else if (e == '\r') {
                    if (pos < len && buf[pos] == '\n') pos++;
                    continue;
                } else if (e == '\n') {
                    continue;
                } else {
                    c = e;
                }
            } else if (c == '(') {
                depth++;
            } else if (c == ')') {
                depth--;
                if (depth == 0) break;
            }
            if (o >= cap) {
                cap *= 2;
                uint8_t *nb = (uint8_t *)realloc(dst, cap);
                if (!nb) { free(dst); return 0; }
                dst = nb;
            }
            dst[o++] = c;
        }
        *out = dst;
        *out_len = o;
        return 1;
    }
    return 0;
}

static int parse_colorspace(
    const PdfObjTable *tab,
    const uint8_t *buf, size_t len, size_t pos,
    int *out_cs, uint8_t **out_pal, int *out_pal_cnt)
{
    int ref_obj = 0;
    *out_cs = PDF_CS_RGB;
    *out_pal = NULL;
    *out_pal_cnt = 0;

    pos = pdf_skip_ws_comments(buf, len, pos);
    if (pdf_parse_ref(buf, len, pos, &ref_obj)) {
        const PdfObjLoc *loc = objtab_find(tab, ref_obj);
        if (!loc) return 0;
        return parse_colorspace(tab, loc->buf, loc->end, loc->start, out_cs, out_pal, out_pal_cnt);
    }

    if (pos < len && buf[pos] == '/') {
        char name[64];
        pdf_read_name(buf, len, pos, name, sizeof(name));
        if (strcmp(name, "DeviceGray") == 0 || strcmp(name, "G") == 0 || strcmp(name, "CalGray") == 0)
            *out_cs = PDF_CS_GRAY;
        else if (strcmp(name, "DeviceCMYK") == 0 || strcmp(name, "CMYK") == 0)
            *out_cs = PDF_CS_CMYK;
        else
            *out_cs = PDF_CS_RGB;
        return 1;
    }

    if (pos < len && buf[pos] == '[') {
        size_t p = pdf_skip_ws_comments(buf, len, pos + 1);
        char name[64];
        if (p >= len || buf[p] != '/') return 0;
        p = pdf_read_name(buf, len, p, name, sizeof(name));
        p = pdf_skip_ws_comments(buf, len, p);

        if (strcmp(name, "ICCBased") == 0) {
            int icc_ref = 0;
            if (pdf_parse_ref(buf, len, p, &icc_ref)) {
                const PdfObjLoc *loc = objtab_find(tab, icc_ref);
                size_t vp;
                int64_t nch = 3;
                if (loc && pdf_dict_find(loc->buf, loc->start, loc->end, "N", &vp))
                    resolve_int_value(tab, loc->buf, loc->end, vp, &nch);
                if (nch == 1) *out_cs = PDF_CS_GRAY;
                else if (nch == 4) *out_cs = PDF_CS_CMYK;
                else *out_cs = PDF_CS_RGB;
            }
            return 1;
        }
        if (strcmp(name, "CalGray") == 0 || strcmp(name, "Separation") == 0) {
            *out_cs = PDF_CS_GRAY;
            return 1;
        }
        if (strcmp(name, "CalRGB") == 0 || strcmp(name, "Lab") == 0) {
            *out_cs = PDF_CS_RGB;
            return 1;
        }
        if (strcmp(name, "Indexed") == 0 || strcmp(name, "I") == 0) {
            int base_cs = PDF_CS_RGB;
            uint8_t *dummy_pal = NULL;
            int dummy_cnt = 0;
            int64_t hival = 255;
            uint8_t *lookup = NULL;
            size_t lookup_len = 0;
            int lref = 0;

            parse_colorspace(tab, buf, len, p, &base_cs, &dummy_pal, &dummy_cnt);
            free(dummy_pal);
            p = pdf_skip_value(buf, len, p);
            p = pdf_skip_ws_comments(buf, len, p);
            resolve_int_value(tab, buf, len, p, &hival);
            if (hival < 0) hival = 0;
            if (hival > 255) hival = 255;
            p = pdf_skip_value(buf, len, p);
            p = pdf_skip_ws_comments(buf, len, p);

            if (pdf_parse_ref(buf, len, p, &lref)) {
                const PdfObjLoc *lloc = objtab_find(tab, lref);
                if (lloc) {
                    if (lloc->has_stream)
                        pdf_decode_stream_raw(tab, lloc, 65536, &lookup, &lookup_len);
                    else
                        parse_pdf_string_bytes(lloc->buf, lloc->end, lloc->start, &lookup, &lookup_len);
                }
            } else {
                parse_pdf_string_bytes(buf, len, p, &lookup, &lookup_len);
            }

            if (lookup && lookup_len > 0) {
                int cnt = (int)hival + 1;
                uint8_t *rgb_pal = (uint8_t *)calloc((size_t)cnt * 3, 1);
                if (rgb_pal) {
                    int idx;
                    for (idx = 0; idx < cnt; idx++) {
                        if (base_cs == PDF_CS_GRAY) {
                            uint8_t g = ((size_t)idx < lookup_len) ? lookup[idx] : 0;
                            rgb_pal[idx * 3 + 0] = g;
                            rgb_pal[idx * 3 + 1] = g;
                            rgb_pal[idx * 3 + 2] = g;
                        } else if (base_cs == PDF_CS_CMYK) {
                            if ((size_t)idx * 4 + 3 < lookup_len) {
                                int c = lookup[idx * 4 + 0], m = lookup[idx * 4 + 1];
                                int y = lookup[idx * 4 + 2], k = lookup[idx * 4 + 3];
                                rgb_pal[idx * 3 + 0] = (uint8_t)(((255 - c) * (255 - k)) / 255);
                                rgb_pal[idx * 3 + 1] = (uint8_t)(((255 - m) * (255 - k)) / 255);
                                rgb_pal[idx * 3 + 2] = (uint8_t)(((255 - y) * (255 - k)) / 255);
                            }
                        } else {
                            if ((size_t)idx * 3 + 2 < lookup_len) {
                                rgb_pal[idx * 3 + 0] = lookup[idx * 3 + 0];
                                rgb_pal[idx * 3 + 1] = lookup[idx * 3 + 1];
                                rgb_pal[idx * 3 + 2] = lookup[idx * 3 + 2];
                            }
                        }
                    }
                    *out_cs = PDF_CS_INDEXED;
                    *out_pal = rgb_pal;
                    *out_pal_cnt = cnt;
                }
                free(lookup);
                return 1;
            }
            free(lookup);
        }
    }
    return 0;
}

static int is_image_xobject(const PdfObjLoc *loc, int *out_is_mask)
{
    size_t vp;
    char sname[64];
    if (out_is_mask) *out_is_mask = 0;
    if (!loc || !loc->has_stream || loc->stream_len == 0)
        return 0;
    if (!pdf_dict_find(loc->buf, loc->start, loc->end, "Subtype", &vp))
        return 0;
    if (vp >= loc->end || loc->buf[vp] != '/')
        return 0;
    pdf_read_name(loc->buf, loc->end, vp, sname, sizeof(sname));
    if (strcmp(sname, "Image") != 0)
        return 0;
    if (pdf_dict_find(loc->buf, loc->start, loc->end, "ImageMask", &vp)) {
        if (vp + 4 <= loc->end && memcmp(loc->buf + vp, "true", 4) == 0) {
            if (out_is_mask) *out_is_mask = 1;
            return 1;
        }
    }
    return 1;
}

static int build_image_entry(
    const PdfObjTable *tab, const PdfObjLoc *loc, int page_num,
    PdfImageEntry *out)
{
    size_t vp;
    int64_t w = 0, h = 0, bpc = 8, lv = 0;
    int is_mask = 0;
    int last_filter;
    const wchar_t *ext = L"bmp";
    wchar_t name_buf[64];

    memset(out, 0, sizeof(*out));
    if (!is_image_xobject(loc, &is_mask) || is_mask)
        return 0;

    if (!pdf_dict_find(loc->buf, loc->start, loc->end, "Width", &vp) &&
        !pdf_dict_find(loc->buf, loc->start, loc->end, "W", &vp))
        return 0;
    if (!resolve_int_value(tab, loc->buf, loc->end, vp, &w) || w <= 0 || w > 65535)
        return 0;

    if (!pdf_dict_find(loc->buf, loc->start, loc->end, "Height", &vp) &&
        !pdf_dict_find(loc->buf, loc->start, loc->end, "H", &vp))
        return 0;
    if (!resolve_int_value(tab, loc->buf, loc->end, vp, &h) || h <= 0 || h > 65535)
        return 0;

    if (pdf_dict_find(loc->buf, loc->start, loc->end, "BitsPerComponent", &vp) ||
        pdf_dict_find(loc->buf, loc->start, loc->end, "BPC", &vp))
        resolve_int_value(tab, loc->buf, loc->end, vp, &bpc);
    if (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16)
        bpc = 8;

    out->stream_off = loc->stream_off;
    out->stream_len = loc->stream_len;
    if (pdf_dict_find(loc->buf, loc->start, loc->end, "Length", &vp) &&
        resolve_int_value(tab, loc->buf, loc->end, vp, &lv) && lv > 0) {
        if ((size_t)lv <= loc->stream_len + 2)
            out->stream_len = (size_t)lv;
    }

    out->width = (int)w;
    out->height = (int)h;
    out->bpc = (int)bpc;

    parse_filters_from_dict(tab, loc->buf, loc->start, loc->end,
                            out->filters, out->fparams, &out->num_filters);

    /* Reject unsupported filters (e.g. JBIG2Decode) */
    {
        int i;
        for (i = 0; i < out->num_filters; i++) {
            if (out->filters[i] == PDF_FILTER_UNKNOWN)
                return 0;
        }
    }

    if (pdf_dict_find(loc->buf, loc->start, loc->end, "ColorSpace", &vp) ||
        pdf_dict_find(loc->buf, loc->start, loc->end, "CS", &vp)) {
        parse_colorspace(tab, loc->buf, loc->end, vp, &out->colorspace, &out->palette, &out->palette_count);
    } else {
        out->colorspace = (bpc == 1) ? PDF_CS_GRAY : PDF_CS_RGB;
    }

    /* Check /Decode [1 0 ...] for inversion */
    if (pdf_dict_find(loc->buf, loc->start, loc->end, "Decode", &vp)) {
        size_t p = pdf_skip_ws_comments(loc->buf, loc->end, vp);
        if (p < loc->end && loc->buf[p] == '[') {
            int64_t d0 = 0, d1 = 1;
            p = pdf_skip_ws_comments(loc->buf, loc->end, p + 1);
            if (pdf_parse_int(loc->buf, loc->end, p, &d0, NULL, NULL)) {
                p = pdf_skip_value(loc->buf, loc->end, p);
                p = pdf_skip_ws_comments(loc->buf, loc->end, p);
                if (pdf_parse_int(loc->buf, loc->end, p, &d1, NULL, NULL)) {
                    if (d0 == 1 && d1 == 0)
                        out->decode_invert = 1;
                }
            }
        }
    }

    last_filter = (out->num_filters > 0) ? out->filters[out->num_filters - 1] : PDF_FILTER_NONE;
    if (last_filter == PDF_FILTER_DCT) {
        ext = L"jpg";
        out->est_size = (uint64_t)out->stream_len;
    } else if (last_filter == PDF_FILTER_JPX) {
        ext = L"jp2";
        out->est_size = (uint64_t)out->stream_len;
    } else {
        uint64_t stride = ((uint64_t)w * 3u + 3u) & ~3ULL;
        ext = L"bmp";
        out->est_size = 54ULL + stride * (uint64_t)h;
    }

    swprintf(name_buf, 64, L"page_%04d.%ls", page_num, ext);
    {
        size_t nlen = wcslen(name_buf);
        out->name = (wchar_t *)malloc((nlen + 1) * sizeof(wchar_t));
        if (!out->name) {
            free(out->palette);
            out->palette = NULL;
            return 0;
        }
        memcpy(out->name, name_buf, (nlen + 1) * sizeof(wchar_t));
    }
    return 1;
}

/* =========================================================================
 * Page Tree Traversal & Image Collection
 * ========================================================================= */

typedef struct IntList {
    int   *items;
    size_t count;
    size_t cap;
} IntList;

static void intlist_push(IntList *l, int v)
{
    if (l->count >= l->cap) {
        size_t ncap = l->cap ? l->cap * 2 : 64;
        int *ni = (int *)realloc(l->items, ncap * sizeof(int));
        if (!ni) return;
        l->items = ni;
        l->cap = ncap;
    }
    l->items[l->count++] = v;
}

static int intlist_contains(const IntList *l, int v)
{
    size_t i;
    for (i = 0; i < l->count; i++) {
        if (l->items[i] == v) return 1;
    }
    return 0;
}

/* Mark all objects referenced as /SMask or /Mask by any image object. */
static void collect_mask_refs(const PdfObjTable *tab, IntList *masks)
{
    size_t i;
    for (i = 0; i < tab->count; i++) {
        const PdfObjLoc *loc = &tab->items[i];
        size_t vp;
        int ref_obj = 0;
        if (!loc->has_stream) continue;
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "SMask", &vp) &&
            pdf_parse_ref(loc->buf, loc->end, vp, &ref_obj)) {
            if (!intlist_contains(masks, ref_obj))
                intlist_push(masks, ref_obj);
        }
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Mask", &vp) &&
            pdf_parse_ref(loc->buf, loc->end, vp, &ref_obj)) {
            if (!intlist_contains(masks, ref_obj))
                intlist_push(masks, ref_obj);
        }
    }
}

typedef struct XObjMapEntry {
    char name[64];
    int  obj_num;
} XObjMapEntry;

static int parse_xobject_dict(
    const PdfObjTable *tab,
    const uint8_t *res_buf, size_t res_start, size_t res_end,
    XObjMapEntry **out_list, size_t *out_cnt)
{
    size_t vp, pos;
    const uint8_t *xb;
    size_t xstart, xend;
    int ref_obj = 0;
    XObjMapEntry *list = NULL;
    size_t cnt = 0, cap = 0;

    *out_list = NULL;
    *out_cnt = 0;
    if (!res_buf || !pdf_dict_find(res_buf, res_start, res_end, "XObject", &vp))
        return 0;

    xb = res_buf;
    xstart = vp;
    xend = res_end;
    if (pdf_parse_ref(res_buf, res_end, vp, &ref_obj)) {
        const PdfObjLoc *loc = objtab_find(tab, ref_obj);
        if (!loc) return 0;
        xb = loc->buf;
        xstart = pdf_skip_ws_comments(xb, loc->end, loc->start);
        xend = loc->end;
    }
    if (xstart + 2 > xend || xb[xstart] != '<' || xb[xstart + 1] != '<')
        return 0;
    xend = pdf_skip_value(xb, xend, xstart);

    pos = xstart + 2;
    while (pos < xend) {
        char name[64];
        int oref = 0;
        pos = pdf_skip_ws_comments(xb, xend, pos);
        if (pos + 1 < xend && xb[pos] == '>' && xb[pos + 1] == '>') break;
        if (pos >= xend || xb[pos] != '/') break;
        pos = pdf_read_name(xb, xend, pos, name, sizeof(name));
        pos = pdf_skip_ws_comments(xb, xend, pos);
        if (pdf_parse_ref(xb, xend, pos, &oref)) {
            if (cnt >= cap) {
                size_t ncap = cap ? cap * 2 : 8;
                XObjMapEntry *nl = (XObjMapEntry *)realloc(list, ncap * sizeof(XObjMapEntry));
                if (!nl) break;
                list = nl;
                cap = ncap;
            }
            strncpy(list[cnt].name, name, 63);
            list[cnt].name[63] = '\0';
            list[cnt].obj_num = oref;
            cnt++;
        }
        pos = pdf_skip_value(xb, xend, pos);
    }

    *out_list = list;
    *out_cnt = cnt;
    return cnt > 0;
}

/* Scan a content stream for "/Name Do" invocations in drawing order. */
static void collect_do_names(const uint8_t *cs, size_t cs_len, char (*names)[64], int *cnt, int max_cnt)
{
    size_t pos = 0;
    char last_name[64] = "";
    while (pos < cs_len && *cnt < max_cnt) {
        pos = pdf_skip_ws_comments(cs, cs_len, pos);
        if (pos >= cs_len) break;
        if (cs[pos] == '/') {
            pos = pdf_read_name(cs, cs_len, pos, last_name, sizeof(last_name));
        } else if (cs[pos] == '(' || cs[pos] == '<' || cs[pos] == '[') {
            pos = pdf_skip_value(cs, cs_len, pos);
            last_name[0] = '\0';
        } else {
            size_t ts = pos;
            while (pos < cs_len && !pdf_is_ws(cs[pos]) && !pdf_is_delim(cs[pos]))
                pos++;
            if (pos - ts == 2 && cs[ts] == 'D' && cs[ts + 1] == 'o' && last_name[0]) {
                memcpy(names[*cnt], last_name, 64);
                names[*cnt][63] = '\0';
                (*cnt)++;
            }
            last_name[0] = '\0';
        }
    }
}

static void collect_images_from_xobjects(
    const PdfObjTable *tab,
    const IntList *masks,
    const uint8_t *res_buf, size_t res_start, size_t res_end,
    const uint8_t *content_buf, size_t content_len,
    IntList *page_imgs,
    int depth)
{
    XObjMapEntry *xobjs = NULL;
    size_t xcnt = 0, i;
    char do_names[64][64];
    int do_cnt = 0, d;
    int added_from_do = 0;

    if (depth > 4) return;
    if (!parse_xobject_dict(tab, res_buf, res_start, res_end, &xobjs, &xcnt))
        return;

    if (content_buf && content_len > 0)
        collect_do_names(content_buf, content_len, do_names, &do_cnt, 64);

    /* First pass: in content-stream "Do" order */
    for (d = 0; d < do_cnt; d++) {
        for (i = 0; i < xcnt; i++) {
            if (strcmp(xobjs[i].name, do_names[d]) == 0) {
                const PdfObjLoc *xloc = objtab_find(tab, xobjs[i].obj_num);
                size_t vp;
                char sname[64];
                if (!xloc) break;
                if (pdf_dict_find(xloc->buf, xloc->start, xloc->end, "Subtype", &vp) &&
                    vp < xloc->end && xloc->buf[vp] == '/') {
                    pdf_read_name(xloc->buf, xloc->end, vp, sname, sizeof(sname));
                    if (strcmp(sname, "Image") == 0) {
                        int is_mask = 0;
                        if (is_image_xobject(xloc, &is_mask) && !is_mask &&
                            !intlist_contains(masks, xloc->obj_num) &&
                            !intlist_contains(page_imgs, xloc->obj_num)) {
                            intlist_push(page_imgs, xloc->obj_num);
                            added_from_do = 1;
                        }
                    } else if (strcmp(sname, "Form") == 0) {
                        uint8_t *fcs = NULL;
                        size_t fcs_len = 0;
                        const uint8_t *fres_b = NULL;
                        size_t fres_s = 0, fres_e = 0;
                        if (pdf_dict_find(xloc->buf, xloc->start, xloc->end, "Resources", &vp)) {
                            int rref = 0;
                            if (pdf_parse_ref(xloc->buf, xloc->end, vp, &rref)) {
                                const PdfObjLoc *rloc = objtab_find(tab, rref);
                                if (rloc) {
                                    fres_b = rloc->buf;
                                    fres_s = pdf_skip_ws_comments(rloc->buf, rloc->end, rloc->start);
                                    fres_e = rloc->end;
                                }
                            } else {
                                fres_b = xloc->buf;
                                fres_s = vp;
                                fres_e = pdf_skip_value(xloc->buf, xloc->end, vp);
                            }
                        }
                        if (fres_b) {
                            size_t before = page_imgs->count;
                            pdf_decode_stream_raw(tab, xloc, 512 * 1024, &fcs, &fcs_len);
                            collect_images_from_xobjects(tab, masks, fres_b, fres_s, fres_e, fcs, fcs_len, page_imgs, depth + 1);
                            free(fcs);
                            if (page_imgs->count > before)
                                added_from_do = 1;
                        }
                    }
                }
                break;
            }
        }
    }

    /* Fallback if no images were found via "Do" (e.g. unparsed content stream) */
    if (!added_from_do) {
        for (i = 0; i < xcnt; i++) {
            const PdfObjLoc *xloc = objtab_find(tab, xobjs[i].obj_num);
            size_t vp;
            char sname[64];
            if (!xloc) continue;
            if (pdf_dict_find(xloc->buf, xloc->start, xloc->end, "Subtype", &vp) &&
                vp < xloc->end && xloc->buf[vp] == '/') {
                pdf_read_name(xloc->buf, xloc->end, vp, sname, sizeof(sname));
                if (strcmp(sname, "Image") == 0) {
                    int is_mask = 0;
                    if (is_image_xobject(xloc, &is_mask) && !is_mask &&
                        !intlist_contains(masks, xloc->obj_num) &&
                        !intlist_contains(page_imgs, xloc->obj_num)) {
                        intlist_push(page_imgs, xloc->obj_num);
                    }
                } else if (strcmp(sname, "Form") == 0) {
                    const uint8_t *fres_b = NULL;
                    size_t fres_s = 0, fres_e = 0;
                    if (pdf_dict_find(xloc->buf, xloc->start, xloc->end, "Resources", &vp)) {
                        int rref = 0;
                        if (pdf_parse_ref(xloc->buf, xloc->end, vp, &rref)) {
                            const PdfObjLoc *rloc = objtab_find(tab, rref);
                            if (rloc) {
                                fres_b = rloc->buf;
                                fres_s = pdf_skip_ws_comments(rloc->buf, rloc->end, rloc->start);
                                fres_e = rloc->end;
                            }
                        } else {
                            fres_b = xloc->buf;
                            fres_s = vp;
                            fres_e = pdf_skip_value(xloc->buf, xloc->end, vp);
                        }
                    }
                    if (fres_b)
                        collect_images_from_xobjects(tab, masks, fres_b, fres_s, fres_e, NULL, 0, page_imgs, depth + 1);
                }
            }
        }
    }

    free(xobjs);
}

static void walk_pages_tree(
    const PdfObjTable *tab,
    const IntList *masks,
    int node_obj,
    const uint8_t *inh_res_buf, size_t inh_res_s, size_t inh_res_e,
    IntList *visited,
    IntList *ordered_imgs,
    int depth)
{
    const PdfObjLoc *loc;
    size_t vp;
    char tname[64];
    const uint8_t *res_buf = inh_res_buf;
    size_t res_s = inh_res_s, res_e = inh_res_e;

    if (depth > 32 || ordered_imgs->count >= 50000)
        return;
    if (intlist_contains(visited, node_obj))
        return;
    intlist_push(visited, node_obj);

    loc = objtab_find(tab, node_obj);
    if (!loc) return;

    /* Check inherited or local /Resources */
    if (pdf_dict_find(loc->buf, loc->start, loc->end, "Resources", &vp)) {
        int rref = 0;
        if (pdf_parse_ref(loc->buf, loc->end, vp, &rref)) {
            const PdfObjLoc *rloc = objtab_find(tab, rref);
            if (rloc) {
                res_buf = rloc->buf;
                res_s = pdf_skip_ws_comments(rloc->buf, rloc->end, rloc->start);
                res_e = rloc->end;
            }
        } else if (vp + 1 < loc->end && loc->buf[vp] == '<' && loc->buf[vp + 1] == '<') {
            res_buf = loc->buf;
            res_s = vp;
            res_e = pdf_skip_value(loc->buf, loc->end, vp);
        }
    }

    tname[0] = '\0';
    if (pdf_dict_find(loc->buf, loc->start, loc->end, "Type", &vp) &&
        vp < loc->end && loc->buf[vp] == '/') {
        pdf_read_name(loc->buf, loc->end, vp, tname, sizeof(tname));
    }

    if (strcmp(tname, "Pages") == 0 ||
        (tname[0] == '\0' && pdf_dict_find(loc->buf, loc->start, loc->end, "Kids", &vp))) {
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Kids", &vp)) {
            const uint8_t *kb = loc->buf;
            size_t klen = loc->end;
            int kref = 0;
            if (pdf_parse_ref(loc->buf, loc->end, vp, &kref)) {
                const PdfObjLoc *kloc = objtab_find(tab, kref);
                if (kloc) {
                    kb = kloc->buf;
                    klen = kloc->end;
                    vp = pdf_skip_ws_comments(kb, klen, kloc->start);
                }
            }
            if (vp < klen && kb[vp] == '[') {
                size_t p = vp + 1;
                while (p < klen) {
                    int kid_obj = 0;
                    p = pdf_skip_ws_comments(kb, klen, p);
                    if (p >= klen || kb[p] == ']') break;
                    if (pdf_parse_ref(kb, klen, p, &kid_obj)) {
                        walk_pages_tree(tab, masks, kid_obj, res_buf, res_s, res_e, visited, ordered_imgs, depth + 1);
                    }
                    p = pdf_skip_value(kb, klen, p);
                }
            }
        }
    } else {
        /* Leaf /Page node */
        IntList page_imgs;
        uint8_t *cs = NULL;
        size_t cs_len = 0;
        memset(&page_imgs, 0, sizeof(page_imgs));

        if (res_buf) {
            /* Decode /Contents (single stream or first stream in array) to preserve Do order */
            if (pdf_dict_find(loc->buf, loc->start, loc->end, "Contents", &vp)) {
                int cref = 0;
                if (pdf_parse_ref(loc->buf, loc->end, vp, &cref)) {
                    const PdfObjLoc *cloc = objtab_find(tab, cref);
                    if (cloc && cloc->has_stream)
                        pdf_decode_stream_raw(tab, cloc, 512 * 1024, &cs, &cs_len);
                } else if (vp < loc->end && loc->buf[vp] == '[') {
                    size_t p = vp + 1;
                    size_t total_cap = 0;
                    while (p < loc->end) {
                        int sref = 0;
                        p = pdf_skip_ws_comments(loc->buf, loc->end, p);
                        if (p >= loc->end || loc->buf[p] == ']') break;
                        if (pdf_parse_ref(loc->buf, loc->end, p, &sref)) {
                            const PdfObjLoc *sloc = objtab_find(tab, sref);
                            uint8_t *part = NULL;
                            size_t plen = 0;
                            if (sloc && sloc->has_stream &&
                                pdf_decode_stream_raw(tab, sloc, 256 * 1024, &part, &plen)) {
                                if (cs_len + plen + 1 > total_cap) {
                                    total_cap = (cs_len + plen + 1) * 2;
                                    uint8_t *nc = (uint8_t *)realloc(cs, total_cap);
                                    if (nc) cs = nc;
                                    else { free(part); break; }
                                }
                                memcpy(cs + cs_len, part, plen);
                                cs_len += plen;
                                cs[cs_len++] = '\n';
                                free(part);
                            }
                        }
                        p = pdf_skip_value(loc->buf, loc->end, p);
                    }
                }
            }

            collect_images_from_xobjects(tab, masks, res_buf, res_s, res_e, cs, cs_len, &page_imgs, 0);
            free(cs);
        }

        /* Filter out tiny decorative icons if the page has a large main image */
        if (page_imgs.count > 1) {
            int has_large = 0;
            size_t k;
            for (k = 0; k < page_imgs.count; k++) {
                const PdfObjLoc *iloc = objtab_find(tab, page_imgs.items[k]);
                int64_t iw = 0, ih = 0;
                size_t ivp;
                if (iloc &&
                    (pdf_dict_find(iloc->buf, iloc->start, iloc->end, "Width", &ivp) ||
                     pdf_dict_find(iloc->buf, iloc->start, iloc->end, "W", &ivp)) &&
                    resolve_int_value(tab, iloc->buf, iloc->end, ivp, &iw) &&
                    (pdf_dict_find(iloc->buf, iloc->start, iloc->end, "Height", &ivp) ||
                     pdf_dict_find(iloc->buf, iloc->start, iloc->end, "H", &ivp)) &&
                    resolve_int_value(tab, iloc->buf, iloc->end, ivp, &ih)) {
                    if (iw >= 200 && ih >= 200) {
                        has_large = 1;
                        break;
                    }
                }
            }
            for (k = 0; k < page_imgs.count; k++) {
                if (has_large) {
                    const PdfObjLoc *iloc = objtab_find(tab, page_imgs.items[k]);
                    int64_t iw = 0, ih = 0;
                    size_t ivp;
                    if (iloc &&
                        (pdf_dict_find(iloc->buf, iloc->start, iloc->end, "Width", &ivp) ||
                         pdf_dict_find(iloc->buf, iloc->start, iloc->end, "W", &ivp)) &&
                        resolve_int_value(tab, iloc->buf, iloc->end, ivp, &iw) &&
                        (pdf_dict_find(iloc->buf, iloc->start, iloc->end, "Height", &ivp) ||
                         pdf_dict_find(iloc->buf, iloc->start, iloc->end, "H", &ivp)) &&
                        resolve_int_value(tab, iloc->buf, iloc->end, ivp, &ih)) {
                        if (iw <= 32 || ih <= 32)
                            continue;
                    }
                }
                intlist_push(ordered_imgs, page_imgs.items[k]);
            }
        } else if (page_imgs.count == 1) {
            intlist_push(ordered_imgs, page_imgs.items[0]);
        }

        free(page_imgs.items);
    }
}

static int find_catalog_obj(const uint8_t *data, size_t size, const PdfObjTable *tab)
{
    size_t i;
    /* 1. Search from end for last trailer /Root */
    size_t search_start = (size > 65536) ? (size - 65536) : 0;
    size_t pos = search_start;
    int last_root = 0;
    while (pos < size) {
        size_t tp = 0;
        if (!find_bytes(data, pos, size, "trailer", 7, &tp))
            break;
        size_t ds = pdf_skip_ws_comments(data, size, tp + 7);
        if (ds + 1 < size && data[ds] == '<' && data[ds + 1] == '<') {
            size_t de = pdf_skip_value(data, size, ds);
            size_t vp;
            int rref = 0;
            if (pdf_dict_find(data, ds, de, "Root", &vp) && pdf_parse_ref(data, de, vp, &rref))
                last_root = rref;
            pos = de;
        } else {
            pos = tp + 7;
        }
    }
    if (last_root > 0 && objtab_find(tab, last_root))
        return last_root;

    /* 2. Check /Type /XRef streams for /Root (PDF 1.5+) */
    for (i = tab->count; i > 0; i--) {
        const PdfObjLoc *loc = &tab->items[i - 1];
        size_t vp;
        char tname[64];
        int rref = 0;
        if (!loc->has_stream) continue;
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Type", &vp) &&
            vp < loc->end && loc->buf[vp] == '/') {
            pdf_read_name(loc->buf, loc->end, vp, tname, sizeof(tname));
            if (strcmp(tname, "XRef") == 0 &&
                pdf_dict_find(loc->buf, loc->start, loc->end, "Root", &vp) &&
                pdf_parse_ref(loc->buf, loc->end, vp, &rref)) {
                if (objtab_find(tab, rref))
                    return rref;
            }
        }
    }

    /* 3. Scan object table for /Type /Catalog */
    for (i = 0; i < tab->count; i++) {
        const PdfObjLoc *loc = &tab->items[i];
        size_t vp;
        char tname[64];
        if (loc->has_stream) continue;
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Type", &vp) &&
            vp < loc->end && loc->buf[vp] == '/') {
            pdf_read_name(loc->buf, loc->end, vp, tname, sizeof(tname));
            if (strcmp(tname, "Catalog") == 0)
                return loc->obj_num;
        }
    }
    return 0;
}

static int pdf_is_encrypted(const uint8_t *data, size_t size, const PdfObjTable *tab)
{
    size_t search_start = (size > 65536) ? (size - 65536) : 0;
    size_t pos = search_start;
    size_t i;
    while (pos < size) {
        size_t tp = 0;
        if (!find_bytes(data, pos, size, "trailer", 7, &tp))
            break;
        size_t ds = pdf_skip_ws_comments(data, size, tp + 7);
        if (ds + 1 < size && data[ds] == '<' && data[ds + 1] == '<') {
            size_t de = pdf_skip_value(data, size, ds);
            size_t vp;
            if (pdf_dict_find(data, ds, de, "Encrypt", &vp))
                return 1;
            pos = de;
        } else {
            pos = tp + 7;
        }
    }
    for (i = tab->count; i > 0; i--) {
        const PdfObjLoc *loc = &tab->items[i - 1];
        size_t vp;
        char tname[64];
        if (!loc->has_stream) continue;
        if (pdf_dict_find(loc->buf, loc->start, loc->end, "Type", &vp) &&
            vp < loc->end && loc->buf[vp] == '/') {
            pdf_read_name(loc->buf, loc->end, vp, tname, sizeof(tname));
            if (strcmp(tname, "XRef") == 0 &&
                pdf_dict_find(loc->buf, loc->start, loc->end, "Encrypt", &vp))
                return 1;
        }
    }
    return 0;
}

/* =========================================================================
 * Raw Pixels -> 24-bit BGR Windows BMP encoder
 * ========================================================================= */

static void wr16le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void wr32le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t read_sample_bits(const uint8_t *row, size_t row_len, size_t bit_idx, int bpc)
{
    size_t byte_idx = bit_idx >> 3;
    if (bpc == 8) {
        return (byte_idx < row_len) ? row[byte_idx] : 0;
    }
    if (bpc == 16) {
        return (byte_idx < row_len) ? row[byte_idx] : 0; /* High byte = 8-bit sample */
    }
    if (byte_idx >= row_len) return 0;
    {
        int shift = 8 - (int)(bit_idx & 7) - bpc;
        uint32_t mask = (1u << bpc) - 1u;
        return (row[byte_idx] >> shift) & mask;
    }
}

static uint8_t scale_sample_to_8bit(uint32_t v, int bpc)
{
    if (bpc == 8 || bpc == 16) return (uint8_t)v;
    if (bpc == 1) return v ? 255 : 0;
    if (bpc == 2) return (uint8_t)(v * 85u);
    if (bpc == 4) return (uint8_t)(v * 17u);
    return (uint8_t)v;
}

static int encode_raw_to_bmp24(
    const PdfImageEntry *e,
    const uint8_t *raw, size_t raw_len,
    size_t max_bytes,
    uint8_t **out_buf, size_t *out_size)
{
    int w = e->width, h = e->height, bpc = e->bpc;
    int comps = (e->colorspace == PDF_CS_RGB) ? 3 :
                (e->colorspace == PDF_CS_CMYK) ? 4 : 1;
    size_t src_row_bytes = ((size_t)w * (size_t)comps * (size_t)bpc + 7u) / 8u;
    size_t bmp_stride = ((size_t)w * 3u + 3u) & ~(size_t)3u;
    uint64_t bmp_size64 = 54ULL + (uint64_t)bmp_stride * (uint64_t)h;
    uint8_t *bmp;
    int y, x;

    if (bmp_size64 > (uint64_t)max_bytes || bmp_size64 > 256ULL * 1024ULL * 1024ULL)
        return 0;

    bmp = (uint8_t *)calloc(1, (size_t)bmp_size64);
    if (!bmp) return 0;

    /* BITMAPFILEHEADER (14 bytes) */
    bmp[0] = 'B';
    bmp[1] = 'M';
    wr32le(bmp + 2, (uint32_t)bmp_size64);
    wr32le(bmp + 10, 54);

    /* BITMAPINFOHEADER (40 bytes) */
    wr32le(bmp + 14, 40);
    wr32le(bmp + 18, (uint32_t)w);
    wr32le(bmp + 22, (uint32_t)h); /* Bottom-up DIB for maximum compatibility */
    wr16le(bmp + 26, 1);
    wr16le(bmp + 28, 24);
    wr32le(bmp + 30, 0); /* BI_RGB */
    wr32le(bmp + 34, (uint32_t)(bmp_stride * (size_t)h));

    for (y = 0; y < h; y++) {
        size_t s_off = (size_t)y * src_row_bytes;
        const uint8_t *srow = (s_off < raw_len) ? (raw + s_off) : NULL;
        size_t srow_rem = (s_off < raw_len) ? (raw_len - s_off) : 0;
        uint8_t *drow = bmp + 54 + (size_t)(h - 1 - y) * bmp_stride;

        if (!srow) continue;

        if (e->colorspace == PDF_CS_RGB && bpc == 8 && !e->decode_invert) {
            for (x = 0; x < w; x++) {
                size_t si = (size_t)x * 3;
                if (si + 2 < srow_rem) {
                    drow[x * 3 + 0] = srow[si + 2];
                    drow[x * 3 + 1] = srow[si + 1];
                    drow[x * 3 + 2] = srow[si + 0];
                }
            }
        } else if (e->colorspace == PDF_CS_GRAY && bpc == 8) {
            for (x = 0; x < w; x++) {
                uint8_t g = ((size_t)x < srow_rem) ? srow[x] : 0;
                if (e->decode_invert) g = (uint8_t)(255 - g);
                drow[x * 3 + 0] = g;
                drow[x * 3 + 1] = g;
                drow[x * 3 + 2] = g;
            }
        } else {
            for (x = 0; x < w; x++) {
                uint8_t r = 0, g = 0, b = 0;
                if (e->colorspace == PDF_CS_INDEXED) {
                    uint32_t idx = read_sample_bits(srow, srow_rem, (size_t)x * (size_t)bpc, bpc);
                    if (e->palette && (int)idx < e->palette_count) {
                        r = e->palette[idx * 3 + 0];
                        g = e->palette[idx * 3 + 1];
                        b = e->palette[idx * 3 + 2];
                    }
                } else if (e->colorspace == PDF_CS_GRAY) {
                    uint32_t v = read_sample_bits(srow, srow_rem, (size_t)x * (size_t)bpc, bpc);
                    uint8_t gv = scale_sample_to_8bit(v, bpc);
                    if (e->decode_invert) gv = (uint8_t)(255 - gv);
                    r = g = b = gv;
                } else if (e->colorspace == PDF_CS_RGB) {
                    size_t bi = (size_t)x * 3u * (size_t)bpc;
                    r = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi, bpc), bpc);
                    g = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi + (size_t)bpc, bpc), bpc);
                    b = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi + (size_t)bpc * 2u, bpc), bpc);
                    if (e->decode_invert) {
                        r = (uint8_t)(255 - r);
                        g = (uint8_t)(255 - g);
                        b = (uint8_t)(255 - b);
                    }
                } else if (e->colorspace == PDF_CS_CMYK) {
                    size_t bi = (size_t)x * 4u * (size_t)bpc;
                    int c = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi, bpc), bpc);
                    int m = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi + (size_t)bpc, bpc), bpc);
                    int yy = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi + (size_t)bpc * 2u, bpc), bpc);
                    int k = scale_sample_to_8bit(read_sample_bits(srow, srow_rem, bi + (size_t)bpc * 3u, bpc), bpc);
                    if (e->decode_invert) {
                        c = 255 - c; m = 255 - m; yy = 255 - yy; k = 255 - k;
                    }
                    r = (uint8_t)(((255 - c) * (255 - k)) / 255);
                    g = (uint8_t)(((255 - m) * (255 - k)) / 255);
                    b = (uint8_t)(((255 - yy) * (255 - k)) / 255);
                }
                drow[x * 3 + 0] = b;
                drow[x * 3 + 1] = g;
                drow[x * 3 + 2] = r;
            }
        }
    }

    *out_buf = bmp;
    *out_size = (size_t)bmp_size64;
    return 1;
}

/* =========================================================================
 * Public API
 * ========================================================================= */

PdfArchive *pdf_reader_open_mem(const uint8_t *data, size_t size, int take_ownership)
{
    PdfArchive *pdf = NULL;
    PdfObjTable tab;
    IntList masks, visited, ordered_imgs;
    int catalog_obj = 0;
    size_t i, cap = 0;

    if (!data || size < 16) {
        if (take_ownership) free((void *)data);
        return NULL;
    }

    /* Check "%PDF-" header within first 1024 bytes */
    {
        size_t hdr_pos = 0;
        size_t hdr_lim = (size < 1024) ? size : 1024;
        if (!find_bytes(data, 0, hdr_lim, "%PDF-", 5, &hdr_pos)) {
            if (take_ownership) free((void *)data);
            return NULL;
        }
    }

    memset(&tab, 0, sizeof(tab));
    memset(&masks, 0, sizeof(masks));
    memset(&visited, 0, sizeof(visited));
    memset(&ordered_imgs, 0, sizeof(ordered_imgs));

    pdf_scan_objects(data, size, &tab);
    if (tab.count == 0) {
        objtab_free(&tab);
        if (take_ownership) free((void *)data);
        return NULL;
    }

    if (pdf_is_encrypted(data, size, &tab)) {
        objtab_free(&tab);
        if (take_ownership) free((void *)data);
        return NULL;
    }

    /* Expand PDF 1.5+ compressed ObjStm objects so Page Tree is accessible */
    pdf_expand_objstms(&tab);

    /* Identify alpha/mask images so they aren't listed as standalone pages */
    collect_mask_refs(&tab, &masks);

    /* Walk Page Tree to collect images in exact page order */
    catalog_obj = find_catalog_obj(data, size, &tab);
    if (catalog_obj > 0) {
        const PdfObjLoc *cloc = objtab_find(&tab, catalog_obj);
        size_t vp;
        int pages_obj = 0;
        if (cloc && pdf_dict_find(cloc->buf, cloc->start, cloc->end, "Pages", &vp) &&
            pdf_parse_ref(cloc->buf, cloc->end, vp, &pages_obj)) {
            walk_pages_tree(&tab, &masks, pages_obj, NULL, 0, 0, &visited, &ordered_imgs, 0);
        }
    }

    /* Fallback: if Page Tree yielded no images, collect all image XObjects in file order */
    if (ordered_imgs.count == 0) {
        for (i = 0; i < tab.count; i++) {
            const PdfObjLoc *loc = &tab.items[i];
            int is_mask = 0;
            if (is_image_xobject(loc, &is_mask) && !is_mask &&
                !intlist_contains(&masks, loc->obj_num)) {
                intlist_push(&ordered_imgs, loc->obj_num);
            }
        }
    }

    if (ordered_imgs.count == 0) {
        free(masks.items);
        free(visited.items);
        free(ordered_imgs.items);
        objtab_free(&tab);
        if (take_ownership) free((void *)data);
        return NULL;
    }

    pdf = (PdfArchive *)calloc(1, sizeof(PdfArchive));
    if (!pdf) {
        free(masks.items);
        free(visited.items);
        free(ordered_imgs.items);
        objtab_free(&tab);
        if (take_ownership) free((void *)data);
        return NULL;
    }
#ifdef _WIN32
    pdf->hFile = INVALID_HANDLE_VALUE;
#endif
    pdf->data = data;
    pdf->size = size;
    pdf->owns_data = take_ownership;

    cap = ordered_imgs.count;
    pdf->entries = (PdfImageEntry *)calloc(cap, sizeof(PdfImageEntry));
    if (!pdf->entries) {
        free(masks.items);
        free(visited.items);
        free(ordered_imgs.items);
        objtab_free(&tab);
        pdf_reader_close(pdf);
        return NULL;
    }

    for (i = 0; i < ordered_imgs.count; i++) {
        const PdfObjLoc *loc = objtab_find(&tab, ordered_imgs.items[i]);
        PdfImageEntry ent;
        if (!loc) continue;
        if (build_image_entry(&tab, loc, (int)(pdf->num_entries + 1), &ent)) {
            pdf->entries[pdf->num_entries++] = ent;
        }
    }

    free(masks.items);
    free(visited.items);
    free(ordered_imgs.items);
    objtab_free(&tab);

    if (pdf->num_entries == 0) {
        pdf_reader_close(pdf);
        return NULL;
    }
    return pdf;
}

#ifdef _WIN32
PdfArchive *pdf_reader_open(const wchar_t *path)
{
    HANDLE hFile, hMap;
    LARGE_INTEGER fsize;
    const uint8_t *view;
    PdfArchive *pdf;

    if (!path || !path[0])
        return NULL;

    hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return NULL;

    if (!GetFileSizeEx(hFile, &fsize) || fsize.QuadPart < 16 || fsize.QuadPart > (LONGLONG)(2ULL * 1024ULL * 1024ULL * 1024ULL)) {
        CloseHandle(hFile);
        return NULL;
    }

    hMap = CreateFileMappingW(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hMap) {
        CloseHandle(hFile);
        return NULL;
    }

    view = (const uint8_t *)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
    if (!view) {
        CloseHandle(hMap);
        CloseHandle(hFile);
        return NULL;
    }

    pdf = pdf_reader_open_mem(view, (size_t)fsize.QuadPart, 0);
    if (!pdf) {
        UnmapViewOfFile(view);
        CloseHandle(hMap);
        CloseHandle(hFile);
        return NULL;
    }

    pdf->hFile = hFile;
    pdf->hMap = hMap;
    return pdf;
}
#else
PdfArchive *pdf_reader_open(const wchar_t *path)
{
    (void)path;
    return NULL;
}
#endif

void pdf_reader_close(PdfArchive *pdf)
{
    size_t i;
    if (!pdf) return;
    if (pdf->entries) {
        for (i = 0; i < pdf->num_entries; i++) {
            free(pdf->entries[i].name);
            free(pdf->entries[i].palette);
        }
        free(pdf->entries);
    }
#ifdef _WIN32
    if (pdf->hMap) {
        if (pdf->data) UnmapViewOfFile(pdf->data);
        CloseHandle(pdf->hMap);
    }
    if (pdf->hFile != INVALID_HANDLE_VALUE)
        CloseHandle(pdf->hFile);
#endif
    if (pdf->owns_data && pdf->data)
        free((void *)pdf->data);
    free(pdf);
}

size_t pdf_reader_count(const PdfArchive *pdf)
{
    return pdf ? pdf->num_entries : 0;
}

const wchar_t *pdf_reader_entry_name(const PdfArchive *pdf, size_t index)
{
    if (!pdf || index >= pdf->num_entries) return NULL;
    return pdf->entries[index].name;
}

uint64_t pdf_reader_entry_size(const PdfArchive *pdf, size_t index)
{
    if (!pdf || index >= pdf->num_entries) return 0;
    return pdf->entries[index].est_size;
}

int pdf_reader_extract(
    const PdfArchive *pdf,
    size_t index,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size)
{
    const PdfImageEntry *e;
    uint8_t *cur = NULL;
    size_t cur_len = 0;
    int i;
    int is_encoded_img = 0;

    if (!pdf || index >= pdf->num_entries || !out_buf || !out_size)
        return 0;
    *out_buf = NULL;
    *out_size = 0;

    e = &pdf->entries[index];
    if (e->stream_off >= pdf->size || e->stream_len == 0 ||
        e->stream_off + e->stream_len > pdf->size)
        return 0;

    /* Fast path: single DCTDecode (JPEG) or JPXDecode (JP2) -> direct copy */
    if (e->num_filters == 1 &&
        (e->filters[0] == PDF_FILTER_DCT || e->filters[0] == PDF_FILTER_JPX)) {
        if (e->stream_len > max_bytes) return 0;
        cur = (uint8_t *)malloc(e->stream_len);
        if (!cur) return 0;
        memcpy(cur, pdf->data + e->stream_off, e->stream_len);
        *out_buf = cur;
        *out_size = e->stream_len;
        return 1;
    }

    cur_len = e->stream_len;
    cur = (uint8_t *)malloc(cur_len);
    if (!cur) return 0;
    memcpy(cur, pdf->data + e->stream_off, cur_len);

    for (i = 0; i < e->num_filters; i++) {
        uint8_t *next = NULL;
        size_t next_len = 0;
        int ok = 0;
        switch (e->filters[i]) {
        case PDF_FILTER_DCT:
        case PDF_FILTER_JPX:
            /* Remaining buffer is already a complete JPEG / JP2 image */
            is_encoded_img = 1;
            ok = 1;
            next = cur;
            next_len = cur_len;
            cur = NULL;
            break;
        case PDF_FILTER_FLATE: {
            int comps = (e->colorspace == PDF_CS_RGB) ? 3 :
                        (e->colorspace == PDF_CS_CMYK) ? 4 : 1;
            size_t hint = ((size_t)e->width * (size_t)comps * (size_t)e->bpc + 7u) / 8u * (size_t)e->height + (size_t)e->height + 64u;
            size_t lim = (max_bytes > 64u * 1024u * 1024u) ? max_bytes : (64u * 1024u * 1024u);
            ok = pdf_zlib_inflate_alloc(cur, cur_len, lim, hint, &next, &next_len);
            if (ok && e->fparams[i].predictor > 1) {
                int cols = (e->fparams[i].columns > 1) ? e->fparams[i].columns : e->width;
                int clrs = (e->fparams[i].colors > 1) ? e->fparams[i].colors : comps;
                int pbpc = (e->fparams[i].bpc > 0) ? e->fparams[i].bpc : e->bpc;
                ok = apply_predictor(&next, &next_len, e->fparams[i].predictor, cols, clrs, pbpc);
            }
            break;
        }
        case PDF_FILTER_ASCIIHEX:
            ok = filter_ascii_hex(cur, cur_len, &next, &next_len);
            break;
        case PDF_FILTER_ASCII85:
            ok = filter_ascii85(cur, cur_len, &next, &next_len);
            break;
        case PDF_FILTER_RUNLENGTH:
            ok = filter_runlength(cur, cur_len, 64u * 1024u * 1024u, &next, &next_len);
            break;
        case PDF_FILTER_LZW: {
            int comps = (e->colorspace == PDF_CS_RGB) ? 3 :
                        (e->colorspace == PDF_CS_CMYK) ? 4 : 1;
            ok = filter_lzw(cur, cur_len, e->fparams[i].early_change, 64u * 1024u * 1024u, &next, &next_len);
            if (ok && e->fparams[i].predictor > 1) {
                int cols = (e->fparams[i].columns > 1) ? e->fparams[i].columns : e->width;
                int clrs = (e->fparams[i].colors > 1) ? e->fparams[i].colors : comps;
                int pbpc = (e->fparams[i].bpc > 0) ? e->fparams[i].bpc : e->bpc;
                ok = apply_predictor(&next, &next_len, e->fparams[i].predictor, cols, clrs, pbpc);
            }
            break;
        }
        case PDF_FILTER_CCITT: {
            int cols = (e->fparams[i].columns > 1) ? e->fparams[i].columns : e->width;
            ok = filter_ccitt(cur, cur_len, cols, e->height,
                              e->fparams[i].ccitt_k,
                              e->fparams[i].ccitt_byte_align,
                              e->fparams[i].ccitt_black_is_1,
                              &next, &next_len);
            break;
        }
        default:
            ok = 0;
            break;
        }
        free(cur);
        if (!ok || !next) {
            free(next);
            return 0;
        }
        cur = next;
        cur_len = next_len;
        if (is_encoded_img)
            break;
    }

    if (is_encoded_img) {
        if (cur_len > max_bytes) {
            free(cur);
            return 0;
        }
        *out_buf = cur;
        *out_size = cur_len;
        return 1;
    }

    /* Convert raw decoded pixels to 24-bit BGR BMP */
    {
        int ok = encode_raw_to_bmp24(e, cur, cur_len, max_bytes, out_buf, out_size);
        free(cur);
        return ok;
    }
}
