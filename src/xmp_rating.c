#include "xmp_rating.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

/* -------------------------------------------------------------------------
 * Lightweight Adobe XMP Rating (xmp:Rating 0..5) reader & writer
 * - Reads from sidecar (<stem>.xmp / <file>.xmp) or JPEG APP1 XMP segment
 * - Writes embedded XMP APP1 for JPEG (preserving EXIF, ICC, and file mtime)
 * - Writes/updates <stem>.xmp sidecar for RAW/PNG/WebP/AVIF/TIFF/etc.
 * ------------------------------------------------------------------------- */

static const char XMP_APP1_HDR[] = "http://ns.adobe.com/xap/1.0/";
#define XMP_APP1_HDR_LEN 29 /* includes terminating NUL */

void xmp_format_stars(int rating, wchar_t *out, size_t cap)
{
    int i;
    if (!out || cap < 6) return;
    if (rating < 0) rating = 0;
    if (rating > 5) rating = 5;
    for (i = 0; i < 5; i++)
        out[i] = (i < rating) ? L'\u2605' : L'\u2606';
    out[5] = L'\0';
}

static int is_jpeg_ext(const wchar_t *path)
{
    const wchar_t *ext = wcsrchr(path, L'.');
    if (!ext) return 0;
    return (_wcsicmp(ext, L".jpg") == 0 || _wcsicmp(ext, L".jpeg") == 0 || _wcsicmp(ext, L".jpe") == 0);
}

static void make_sidecar_paths(const wchar_t *img_path, wchar_t *stem_xmp, size_t cap1,
                               wchar_t *full_xmp, size_t cap2)
{
    const wchar_t *dot = wcsrchr(img_path, L'.');
    const wchar_t *sl1 = wcsrchr(img_path, L'\\');
    const wchar_t *sl2 = wcsrchr(img_path, L'/');
    const wchar_t *sl  = (sl2 && (!sl1 || sl2 > sl1)) ? sl2 : sl1;

    if (dot && (!sl || dot > sl)) {
        size_t n = (size_t)(dot - img_path);
        if (n > cap1 - 5) n = cap1 - 5;
        memcpy(stem_xmp, img_path, n * sizeof(wchar_t));
        wcscpy(stem_xmp + n, L".xmp");
    } else {
        _snwprintf(stem_xmp, cap1 - 1, L"%ls.xmp", img_path);
        stem_xmp[cap1 - 1] = L'\0';
    }
    _snwprintf(full_xmp, cap2 - 1, L"%ls.xmp", img_path);
    full_xmp[cap2 - 1] = L'\0';
}

/* Parse xmp:Rating from UTF-8 XML buffer. Returns 0..5, or -1 if not found. */
static int parse_xmp_rating_xml(const char *xml, size_t len)
{
    const char *p = xml;
    const char *end = xml + len;
    if (!xml || len == 0) return -1;

    while (p < end) {
        const char *hit = NULL;
        /* Search for "xmp:Rating" or "xap:Rating" */
        for (; p + 10 <= end; p++) {
            if ((p[0] == 'x' && p[1] == 'm' && p[2] == 'p' && p[3] == ':' && memcmp(p + 4, "Rating", 6) == 0) ||
                (p[0] == 'x' && p[1] == 'a' && p[2] == 'p' && p[3] == ':' && memcmp(p + 4, "Rating", 6) == 0)) {
                hit = p + 10;
                break;
            }
        }
        if (!hit) break;
        while (hit < end && (*hit == ' ' || *hit == '\t' || *hit == '\r' || *hit == '\n')) hit++;
        if (hit < end && *hit == '=') {
            /* Attribute form: xmp:Rating="3" */
            hit++;
            while (hit < end && (*hit == ' ' || *hit == '\t')) hit++;
            if (hit < end && (*hit == '"' || *hit == '\'')) {
                char q = *hit++;
                int val = 0, neg = 0, has_d = 0;
                if (hit < end && *hit == '-') { neg = 1; hit++; }
                while (hit < end && *hit >= '0' && *hit <= '9') {
                    val = val * 10 + (*hit - '0');
                    has_d = 1;
                    hit++;
                }
                if (has_d && hit < end && *hit == q) {
                    if (neg || val < 0) return 0;
                    if (val > 5) val = 5;
                    return val;
                }
            }
        } else if (hit < end && *hit == '>') {
            /* Element form: <xmp:Rating>3</xmp:Rating> */
            int val = 0, neg = 0, has_d = 0;
            hit++;
            while (hit < end && (*hit == ' ' || *hit == '\t' || *hit == '\r' || *hit == '\n')) hit++;
            if (hit < end && *hit == '-') { neg = 1; hit++; }
            while (hit < end && *hit >= '0' && *hit <= '9') {
                val = val * 10 + (*hit - '0');
                has_d = 1;
                hit++;
            }
            if (has_d) {
                if (neg || val < 0) return 0;
                if (val > 5) val = 5;
                return val;
            }
        }
        p = hit;
    }
    return -1;
}

static char *read_whole_file_alloc(const wchar_t *path, size_t *out_len, size_t max_bytes)
{
    HANDLE h;
    LARGE_INTEGER fsz;
    char *buf;
    DWORD rd = 0;
    if (out_len) *out_len = 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart <= 0 || (uint64_t)fsz.QuadPart > max_bytes) {
        CloseHandle(h);
        return NULL;
    }
    buf = (char *)malloc((size_t)fsz.QuadPart + 1);
    if (!buf) { CloseHandle(h); return NULL; }
    if (!ReadFile(h, buf, (DWORD)fsz.QuadPart, &rd, NULL)) {
        free(buf);
        CloseHandle(h);
        return NULL;
    }
    CloseHandle(h);
    buf[rd] = '\0';
    if (out_len) *out_len = (size_t)rd;
    return buf;
}

static int read_sidecar_rating(const wchar_t *xmp_path)
{
    size_t len = 0;
    char *xml = read_whole_file_alloc(xmp_path, &len, 512 * 1024);
    int r = -1;
    if (!xml) return -1;
    r = parse_xmp_rating_xml(xml, len);
    free(xml);
    return r;
}

static int read_jpeg_xmp_rating(const wchar_t *jpg_path)
{
    HANDLE h;
    uint8_t hdr[2];
    DWORD rd = 0;
    int result = -1;

    h = CreateFileW(jpg_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!ReadFile(h, hdr, 2, &rd, NULL) || rd != 2 || hdr[0] != 0xFF || hdr[1] != 0xD8) {
        CloseHandle(h);
        return -1;
    }

    for (;;) {
        uint8_t mk[4];
        uint16_t seg_len;
        if (!ReadFile(h, mk, 2, &rd, NULL) || rd != 2) break;
        while (mk[0] == 0xFF && mk[1] == 0xFF) {
            mk[0] = mk[1];
            if (!ReadFile(h, &mk[1], 1, &rd, NULL) || rd != 1) { mk[0] = 0; break; }
        }
        if (mk[0] != 0xFF) break;
        if (mk[1] == 0xDA || mk[1] == 0xD9) break; /* SOS / EOI */
        if (mk[1] == 0x01 || (mk[1] >= 0xD0 && mk[1] <= 0xD7)) continue;
        if (!ReadFile(h, mk + 2, 2, &rd, NULL) || rd != 2) break;
        seg_len = (uint16_t)(((uint16_t)mk[2] << 8) | mk[3]);
        if (seg_len < 2) break;
        {
            uint32_t payload = (uint32_t)(seg_len - 2);
            if (mk[1] == 0xE1 && payload > XMP_APP1_HDR_LEN) {
                char *seg = (char *)malloc(payload + 1);
                if (!seg) break;
                if (ReadFile(h, seg, payload, &rd, NULL) && rd == payload) {
                    seg[payload] = '\0';
                    if (memcmp(seg, XMP_APP1_HDR, XMP_APP1_HDR_LEN) == 0) {
                        result = parse_xmp_rating_xml(seg + XMP_APP1_HDR_LEN, payload - XMP_APP1_HDR_LEN);
                        free(seg);
                        break;
                    }
                }
                free(seg);
            } else {
                LARGE_INTEGER mv;
                mv.QuadPart = (LONGLONG)payload;
                if (!SetFilePointerEx(h, mv, NULL, FILE_CURRENT)) break;
            }
        }
    }
    CloseHandle(h);
    return result;
}

int xmp_read_rating(const wchar_t *img_path)
{
    wchar_t stem_xmp[MAX_PATH * 2], full_xmp[MAX_PATH * 2];
    int r;
    if (!img_path || !img_path[0] || wcsstr(img_path, L"::") != NULL)
        return 0;

    make_sidecar_paths(img_path, stem_xmp, MAX_PATH * 2, full_xmp, MAX_PATH * 2);
    r = read_sidecar_rating(stem_xmp);
    if (r >= 0) return r;
    r = read_sidecar_rating(full_xmp);
    if (r >= 0) return r;

    if (is_jpeg_ext(img_path)) {
        r = read_jpeg_xmp_rating(img_path);
        if (r >= 0) return r;
    }
    return 0;
}

/* Build updated XMP XML packet with xmp:Rating="rating" */
static char *build_updated_xmp_xml(const char *old_xml, size_t old_len, int rating, size_t *out_len)
{
    char rbuf[32];
    _snprintf(rbuf, 31, "%d", rating);
    rbuf[31] = '\0';

    if (old_xml && old_len > 20) {
        /* 1. Try replacing existing xmp:Rating="..." attribute */
        const char *p = old_xml;
        const char *end = old_xml + old_len;
        while (p + 10 <= end) {
            if ((p[0] == 'x' && p[1] == 'm' && p[2] == 'p' && p[3] == ':' && memcmp(p + 4, "Rating", 6) == 0) ||
                (p[0] == 'x' && p[1] == 'a' && p[2] == 'p' && p[3] == ':' && memcmp(p + 4, "Rating", 6) == 0)) {
                const char *q = p + 10;
                while (q < end && (*q == ' ' || *q == '\t')) q++;
                if (q < end && *q == '=') {
                    q++;
                    while (q < end && (*q == ' ' || *q == '\t')) q++;
                    if (q < end && (*q == '"' || *q == '\'')) {
                        char qc = *q++;
                        const char *vs = q;
                        while (q < end && *q != qc) q++;
                        if (q < end) {
                            size_t pre = (size_t)(vs - old_xml);
                            size_t suf = (size_t)(end - q);
                            size_t rlen = strlen(rbuf);
                            char *out = (char *)malloc(pre + rlen + suf + 1);
                            if (!out) return NULL;
                            memcpy(out, old_xml, pre);
                            memcpy(out + pre, rbuf, rlen);
                            memcpy(out + pre + rlen, q, suf);
                            out[pre + rlen + suf] = '\0';
                            if (out_len) *out_len = pre + rlen + suf;
                            return out;
                        }
                    }
                } else if (q < end && *q == '>') {
                    const char *vs = q + 1;
                    const char *ve = vs;
                    while (ve < end && *ve != '<') ve++;
                    if (ve < end) {
                        size_t pre = (size_t)(vs - old_xml);
                        size_t suf = (size_t)(end - ve);
                        size_t rlen = strlen(rbuf);
                        char *out = (char *)malloc(pre + rlen + suf + 1);
                        if (!out) return NULL;
                        memcpy(out, old_xml, pre);
                        memcpy(out + pre, rbuf, rlen);
                        memcpy(out + pre + rlen, ve, suf);
                        out[pre + rlen + suf] = '\0';
                        if (out_len) *out_len = pre + rlen + suf;
                        return out;
                    }
                }
            }
            p++;
        }

        /* 2. Insert xmp:Rating="..." into <rdf:Description ...> */
        {
            const char *desc = strstr(old_xml, "<rdf:Description");
            if (desc) {
                const char *ins = desc + 16;
                char add[128];
                int has_ns = (strstr(old_xml, "xmlns:xmp=") != NULL);
                size_t pre = (size_t)(ins - old_xml);
                size_t suf = old_len - pre;
                size_t alen;
                char *out;
                if (has_ns)
                    _snprintf(add, 127, " xmp:Rating=\"%d\"", rating);
                else
                    _snprintf(add, 127, " xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\" xmp:Rating=\"%d\"", rating);
                add[127] = '\0';
                alen = strlen(add);
                out = (char *)malloc(old_len + alen + 1);
                if (!out) return NULL;
                memcpy(out, old_xml, pre);
                memcpy(out + pre, add, alen);
                memcpy(out + pre + alen, ins, suf);
                out[old_len + alen] = '\0';
                if (out_len) *out_len = old_len + alen;
                return out;
            }
        }
    }

    /* 3. Create fresh standard XMP packet */
    {
        char *out = (char *)malloc(1024);
        int n;
        if (!out) return NULL;
        n = _snprintf(out, 1023,
            "<?xpacket begin=\"\xEF\xBB\xBF\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n"
            "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\">\n"
            " <rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">\n"
            "  <rdf:Description rdf:about=\"\"\n"
            "    xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\"\n"
            "    xmp:Rating=\"%d\"/>\n"
            " </rdf:RDF>\n"
            "</x:xmpmeta>\n"
            "<?xpacket end=\"w\"?>",
            rating);
        if (n < 0) { free(out); return NULL; }
        out[n] = '\0';
        if (out_len) *out_len = (size_t)n;
        return out;
    }
}

static int write_sidecar_file(const wchar_t *xmp_path, int rating)
{
    size_t old_len = 0, new_len = 0;
    char *old_xml = read_whole_file_alloc(xmp_path, &old_len, 512 * 1024);
    char *new_xml = build_updated_xmp_xml(old_xml, old_len, rating, &new_len);
    HANDLE h;
    DWORD wr = 0;
    int ok = 0;
    free(old_xml);
    if (!new_xml) return 0;

    h = CreateFileW(xmp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        if (WriteFile(h, new_xml, (DWORD)new_len, &wr, NULL) && wr == (DWORD)new_len)
            ok = 1;
        CloseHandle(h);
    }
    free(new_xml);
    return ok;
}

static int write_jpeg_embedded_xmp(const wchar_t *jpg_path, int rating)
{
    HANDLE h;
    LARGE_INTEGER fsz;
    FILETIME ft_create, ft_access, ft_write;
    int has_ft = 0;
    uint8_t *buf = NULL;
    DWORD rd = 0, wr = 0;
    size_t len, pos = 2;
    size_t xmp_seg_start = 0, xmp_seg_end = 0;
    const char *old_xml = NULL;
    size_t old_xml_len = 0;
    char *new_xml = NULL;
    size_t new_xml_len = 0;
    wchar_t tmp_path[MAX_PATH * 2 + 16];
    HANDLE ho;
    int ok = 0;

    h = CreateFileW(jpg_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (GetFileTime(h, &ft_create, &ft_access, &ft_write)) has_ft = 1;
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart < 4 || fsz.QuadPart > 128LL * 1024 * 1024) {
        CloseHandle(h);
        return 0;
    }
    len = (size_t)fsz.QuadPart;
    buf = (uint8_t *)malloc(len);
    if (!buf) { CloseHandle(h); return 0; }
    if (!ReadFile(h, buf, (DWORD)len, &rd, NULL) || rd != (DWORD)len) {
        free(buf);
        CloseHandle(h);
        return 0;
    }
    CloseHandle(h);

    if (buf[0] != 0xFF || buf[1] != 0xD8) {
        free(buf);
        return 0;
    }

    /* Locate existing XMP APP1 segment if present */
    while (pos + 4 <= len) {
        uint8_t m0 = buf[pos], m1 = buf[pos + 1];
        uint16_t seg_len;
        if (m0 != 0xFF) break;
        while (pos + 1 < len && buf[pos + 1] == 0xFF) pos++;
        if (pos + 1 >= len) break;
        m1 = buf[pos + 1];
        if (m1 == 0xDA || m1 == 0xD9) break;
        if (m1 == 0x01 || (m1 >= 0xD0 && m1 <= 0xD7)) { pos += 2; continue; }
        if (pos + 4 > len) break;
        seg_len = (uint16_t)(((uint16_t)buf[pos + 2] << 8) | buf[pos + 3]);
        if (seg_len < 2 || pos + 2 + seg_len > len) break;
        if (m1 == 0xE1 && seg_len > 2 + XMP_APP1_HDR_LEN &&
            memcmp(buf + pos + 4, XMP_APP1_HDR, XMP_APP1_HDR_LEN) == 0) {
            xmp_seg_start = pos;
            xmp_seg_end   = pos + 2 + seg_len;
            old_xml       = (const char *)(buf + pos + 4 + XMP_APP1_HDR_LEN);
            old_xml_len   = (size_t)(seg_len - 2 - XMP_APP1_HDR_LEN);
            break;
        }
        pos += 2 + seg_len;
    }

    new_xml = build_updated_xmp_xml(old_xml, old_xml_len, rating, &new_xml_len);
    if (!new_xml || new_xml_len + XMP_APP1_HDR_LEN + 2 > 65535) {
        free(new_xml);
        free(buf);
        return 0;
    }

    _snwprintf(tmp_path, MAX_PATH * 2 + 15, L"%ls.pt_xmp_tmp", jpg_path);
    tmp_path[MAX_PATH * 2 + 15] = L'\0';
    ho = CreateFileW(tmp_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (ho != INVALID_HANDLE_VALUE) {
        uint16_t app1_len = (uint16_t)(2 + XMP_APP1_HDR_LEN + new_xml_len);
        uint8_t seg_hdr[4] = { 0xFF, 0xE1, (uint8_t)(app1_len >> 8), (uint8_t)(app1_len & 0xFF) };
        size_t cut_a = (xmp_seg_start > 0) ? xmp_seg_start : 2;
        size_t cut_b = (xmp_seg_end > 0)   ? xmp_seg_end   : 2;
        ok = 1;
        if (cut_a > 0 && (!WriteFile(ho, buf, (DWORD)cut_a, &wr, NULL) || wr != (DWORD)cut_a)) ok = 0;
        if (ok && (!WriteFile(ho, seg_hdr, 4, &wr, NULL) || wr != 4)) ok = 0;
        if (ok && (!WriteFile(ho, XMP_APP1_HDR, XMP_APP1_HDR_LEN, &wr, NULL) || wr != XMP_APP1_HDR_LEN)) ok = 0;
        if (ok && (!WriteFile(ho, new_xml, (DWORD)new_xml_len, &wr, NULL) || wr != (DWORD)new_xml_len)) ok = 0;
        if (ok && len > cut_b && (!WriteFile(ho, buf + cut_b, (DWORD)(len - cut_b), &wr, NULL) || wr != (DWORD)(len - cut_b))) ok = 0;
        if (ok && has_ft) SetFileTime(ho, &ft_create, &ft_access, &ft_write);
        CloseHandle(ho);
        if (ok) {
            if (!MoveFileExW(tmp_path, jpg_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                DeleteFileW(tmp_path);
                ok = 0;
            }
        } else {
            DeleteFileW(tmp_path);
        }
    }

    free(new_xml);
    free(buf);
    return ok;
}

int xmp_write_rating(const wchar_t *img_path, int rating)
{
    wchar_t stem_xmp[MAX_PATH * 2], full_xmp[MAX_PATH * 2];
    if (!img_path || !img_path[0] || wcsstr(img_path, L"::") != NULL)
        return 0;
    if (rating < 0) rating = 0;
    if (rating > 5) rating = 5;

    make_sidecar_paths(img_path, stem_xmp, MAX_PATH * 2, full_xmp, MAX_PATH * 2);

    if (is_jpeg_ext(img_path)) {
        int ok = write_jpeg_embedded_xmp(img_path, rating);
        /* Also keep existing sidecar in sync if user already has one */
        if (GetFileAttributesW(stem_xmp) != INVALID_FILE_ATTRIBUTES)
            write_sidecar_file(stem_xmp, rating);
        else if (GetFileAttributesW(full_xmp) != INVALID_FILE_ATTRIBUTES)
            write_sidecar_file(full_xmp, rating);
        return ok;
    }

    /* RAW / PNG / WebP / AVIF / TIFF / others -> Adobe standard <stem>.xmp sidecar */
    if (GetFileAttributesW(full_xmp) != INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesW(stem_xmp) == INVALID_FILE_ATTRIBUTES) {
        return write_sidecar_file(full_xmp, rating);
    }
    return write_sidecar_file(stem_xmp, rating);
}
