#include "color_mgmt.h"
#include <icm.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static CRITICAL_SECTION g_cm_cs;
static int g_cm_cs_init = 0;
static volatile LONG g_cm_enabled = 1;

static int g_cm_probed = 0;
static HPROFILE g_dst_profile = NULL;  /* Monitor ICC profile, or sRGB fallback */
static HPROFILE g_srgb_profile = NULL; /* Standard sRGB profile */
static int g_dst_is_custom = 0;        /* 1 if monitor has a non-sRGB custom profile */

#define CM_XFORM_SLOTS 4

typedef struct CmXformSlot {
    uint64_t         hash;
    size_t           sz;
    HTRANSFORM       xform;
    uint64_t         stamp;
    CRITICAL_SECTION cs;
    int              cs_init;
} CmXformSlot;

static CmXformSlot g_xforms[CM_XFORM_SLOTS];
static uint64_t    g_xform_clock = 0;

static uint64_t icc_hash_fnv1a(const uint8_t *data, size_t sz)
{
    uint64_t h = 14695981039346656037ULL;
    size_t i;
    if (!data || sz == 0)
        return 1; /* sentinel for sRGB-without-embedded-ICC */
    for (i = 0; i < sz; i++) {
        h ^= (uint64_t)data[i];
        h *= 1099511628211ULL;
    }
    return h ? h : 2;
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

static int ascii_icontains(const char *hay, const char *needle)
{
    size_t nlen = strlen(needle);
    if (!hay || !needle || nlen == 0) return 0;
    for (; *hay; hay++) {
        size_t i;
        for (i = 0; i < nlen; i++) {
            char a = hay[i], b = needle[i];
            if (!a) return 0;
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) break;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

/* Returns 1 if embedded ICC profile is a standard sRGB profile (safe to skip when monitor is sRGB) */
static int icc_looks_like_srgb(const uint8_t *icc, size_t sz)
{
    uint32_t tag_cnt, i;
    char desc[160];
    size_t dlen = 0;

    if (!icc || sz < 132)
        return 0;
    /* Color space in ICC header (bytes 16..19) must be "RGB " */
    if (memcmp(icc + 16, "RGB ", 4) != 0)
        return 0;

    tag_cnt = read_be32(icc + 128);
    if (tag_cnt > 256) tag_cnt = 256;
    desc[0] = '\0';

    for (i = 0; i < tag_cnt; i++) {
        size_t ent = 132 + (size_t)i * 12;
        uint32_t sig, off, tsz;
        if (ent + 12 > sz) break;
        sig = read_be32(icc + ent);
        off = read_be32(icc + ent + 4);
        tsz = read_be32(icc + ent + 8);
        if (sig == 0x64657363u /* 'desc' */ && off < sz && tsz >= 12 && (size_t)off + tsz <= sz) {
            const uint8_t *tp = icc + off;
            if (memcmp(tp, "desc", 4) == 0 && tsz >= 12) {
                uint32_t slen = read_be32(tp + 8);
                uint32_t k;
                if (12 + slen > tsz) slen = tsz - 12;
                for (k = 0; k < slen && dlen + 1 < sizeof(desc); k++) {
                    uint8_t c = tp[12 + k];
                    if (c == 0) break;
                    desc[dlen++] = (char)c;
                }
                desc[dlen] = '\0';
            } else if (memcmp(tp, "mluc", 4) == 0 && tsz >= 28) {
                uint32_t nrec = read_be32(tp + 8);
                if (nrec >= 1) {
                    uint32_t slen = read_be32(tp + 20);
                    uint32_t soff = read_be32(tp + 24);
                    uint32_t k;
                    if (soff < tsz) {
                        if (soff + slen > tsz) slen = tsz - soff;
                        for (k = 0; k + 1 < slen && dlen + 1 < sizeof(desc); k += 2) {
                            uint16_t wc = ((uint16_t)tp[soff + k] << 8) | tp[soff + k + 1];
                            if (wc == 0) break;
                            desc[dlen++] = (wc < 128) ? (char)wc : ' ';
                        }
                        desc[dlen] = '\0';
                    }
                }
            }
            break;
        }
    }

    if (dlen == 0)
        return 0;
    if (!ascii_icontains(desc, "srgb"))
        return 0;
    /* Reject wide-gamut / linear / extended variants that happen to contain "srgb" */
    if (ascii_icontains(desc, "linear") || ascii_icontains(desc, "p3") ||
        ascii_icontains(desc, "adobe")  || ascii_icontains(desc, "prophoto") ||
        ascii_icontains(desc, "2020")   || ascii_icontains(desc, "scrgb") ||
        ascii_icontains(desc, "wide")   || ascii_icontains(desc, "cmyk"))
        return 0;
    return 1;
}

static HPROFILE open_profile_path(const wchar_t *path)
{
    PROFILE prof;
    if (!path || !path[0])
        return NULL;
    memset(&prof, 0, sizeof(prof));
    prof.dwType = PROFILE_FILENAME;
    prof.pProfileData = (PVOID)path;
    prof.cbDataSize = (DWORD)((wcslen(path) + 1) * sizeof(wchar_t));
    return OpenColorProfileW(&prof, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);
}

static void ensure_dst_profiles(void)
{
    wchar_t mon_path[MAX_PATH * 2];
    wchar_t srgb_path[MAX_PATH * 2];
    DWORD sz;
    HDC hdc;

    if (g_cm_cs_init) EnterCriticalSection(&g_cm_cs);
    if (g_cm_probed) {
        if (g_cm_cs_init) LeaveCriticalSection(&g_cm_cs);
        return;
    }
    g_cm_probed = 1;

    mon_path[0] = L'\0';
    srgb_path[0] = L'\0';

    sz = MAX_PATH * 2;
    if (GetStandardColorSpaceProfileW(NULL, 0x73524742u /* LCS_sRGB */, srgb_path, &sz) && srgb_path[0]) {
        g_srgb_profile = open_profile_path(srgb_path);
    }

    hdc = GetDC(NULL);
    if (hdc) {
        sz = MAX_PATH * 2;
        if (GetICMProfileW(hdc, &sz, mon_path) && mon_path[0]) {
            g_dst_profile = open_profile_path(mon_path);
            if (g_dst_profile) {
                if (!srgb_path[0] || _wcsicmp(mon_path, srgb_path) != 0)
                    g_dst_is_custom = 1;
            }
        }
        ReleaseDC(NULL, hdc);
    }

    if (!g_dst_profile && g_srgb_profile) {
        g_dst_profile = g_srgb_profile;
        g_dst_is_custom = 0;
    }

    if (g_cm_cs_init) LeaveCriticalSection(&g_cm_cs);
}

void color_mgmt_init(void)
{
    int i;
    if (!g_cm_cs_init) {
        InitializeCriticalSection(&g_cm_cs);
        g_cm_cs_init = 1;
    }
    for (i = 0; i < CM_XFORM_SLOTS; i++) {
        if (!g_xforms[i].cs_init) {
            InitializeCriticalSection(&g_xforms[i].cs);
            g_xforms[i].cs_init = 1;
        }
    }
}

void color_mgmt_shutdown(void)
{
    int i;
    if (g_cm_cs_init) EnterCriticalSection(&g_cm_cs);
    for (i = 0; i < CM_XFORM_SLOTS; i++) {
        if (g_xforms[i].cs_init) EnterCriticalSection(&g_xforms[i].cs);
        if (g_xforms[i].xform) {
            DeleteColorTransform(g_xforms[i].xform);
            g_xforms[i].xform = NULL;
        }
        g_xforms[i].hash = 0;
        g_xforms[i].sz = 0;
        g_xforms[i].stamp = 0;
        if (g_xforms[i].cs_init) {
            LeaveCriticalSection(&g_xforms[i].cs);
            DeleteCriticalSection(&g_xforms[i].cs);
            g_xforms[i].cs_init = 0;
        }
    }
    if (g_dst_profile && g_dst_profile != g_srgb_profile)
        CloseColorProfile(g_dst_profile);
    if (g_srgb_profile)
        CloseColorProfile(g_srgb_profile);
    g_dst_profile = NULL;
    g_srgb_profile = NULL;
    g_dst_is_custom = 0;
    g_cm_probed = 0;
    if (g_cm_cs_init) {
        LeaveCriticalSection(&g_cm_cs);
        DeleteCriticalSection(&g_cm_cs);
        g_cm_cs_init = 0;
    }
}

void color_mgmt_set_enabled(int enable)
{
    InterlockedExchange(&g_cm_enabled, enable ? 1 : 0);
}

int color_mgmt_get_enabled(void)
{
    return (int)InterlockedCompareExchange(&g_cm_enabled, 0, 0);
}

int color_mgmt_extract_jpeg_icc(
    const uint8_t *jpg,
    size_t size,
    uint8_t **out_icc,
    size_t *out_sz)
{
    const uint8_t *chunks[256];
    size_t chunk_len[256];
    int total_chunks = 0;
    size_t pos = 2;
    size_t total_size = 0;
    int i;
    uint8_t *buf;

    *out_icc = NULL;
    *out_sz = 0;

    if (!jpg || size < 4 || jpg[0] != 0xFF || jpg[1] != 0xD8)
        return 0;

    memset(chunks, 0, sizeof(chunks));
    memset(chunk_len, 0, sizeof(chunk_len));

    while (pos + 4 <= size) {
        uint8_t marker;
        size_t seg_len;

        if (jpg[pos] != 0xFF)
            break;
        while (pos < size && jpg[pos] == 0xFF)
            pos++;
        if (pos >= size)
            break;
        marker = jpg[pos++];

        if (marker == 0xD9 || marker == 0xDA) /* EOI or SOS */
            break;
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7))
            continue;
        if (pos + 2 > size)
            break;
        seg_len = ((size_t)jpg[pos] << 8) | (size_t)jpg[pos + 1];
        if (seg_len < 2 || pos + seg_len > size)
            break;

        if (marker == 0xE2 && seg_len > 16 &&
            memcmp(jpg + pos + 2, "ICC_PROFILE\0", 12) == 0) {
            int seq = jpg[pos + 14];
            int cnt = jpg[pos + 15];
            if (seq >= 1 && seq <= 255 && cnt >= 1 && cnt <= 255 && seq <= cnt) {
                chunks[seq] = jpg + pos + 16;
                chunk_len[seq] = seg_len - 16;
                if (cnt > total_chunks)
                    total_chunks = cnt;
            }
        }
        pos += seg_len;
    }

    if (total_chunks <= 0)
        return 0;

    for (i = 1; i <= total_chunks; i++) {
        if (!chunks[i] || chunk_len[i] == 0)
            return 0;
        total_size += chunk_len[i];
    }
    if (total_size < 128 || total_size > (8u << 20))
        return 0;

    buf = (uint8_t *)malloc(total_size);
    if (!buf)
        return 0;

    pos = 0;
    for (i = 1; i <= total_chunks; i++) {
        memcpy(buf + pos, chunks[i], chunk_len[i]);
        pos += chunk_len[i];
    }

    *out_icc = buf;
    *out_sz = total_size;
    return 1;
}

int color_mgmt_apply_bgr24(
    uint8_t *bgr,
    int w,
    int h,
    int stride,
    const uint8_t *src_icc,
    size_t src_icc_sz)
{
    HPROFILE hDst = NULL;
    uint64_t key_hash;
    size_t key_sz;
    int slot = -1, i;
    int ok = 0;

    if (!color_mgmt_get_enabled() || !bgr || w <= 0 || h <= 0 || stride < w * 3)
        return 0;

    ensure_dst_profiles();
    hDst = g_dst_profile;
    if (!hDst)
        return 0;

    if (src_icc && src_icc_sz >= 128) {
        /* Fast path: skip sRGB -> sRGB no-op transform */
        if (!g_dst_is_custom && icc_looks_like_srgb(src_icc, src_icc_sz))
            return 0;
        key_hash = icc_hash_fnv1a(src_icc, src_icc_sz);
        key_sz = src_icc_sz;
    } else {
        if (!g_dst_is_custom || !g_srgb_profile)
            return 0;
        key_hash = 1;
        key_sz = 0;
    }

    if (g_cm_cs_init) EnterCriticalSection(&g_cm_cs);

    for (i = 0; i < CM_XFORM_SLOTS; i++) {
        if (g_xforms[i].xform && g_xforms[i].hash == key_hash && g_xforms[i].sz == key_sz) {
            slot = i;
            g_xforms[i].stamp = ++g_xform_clock;
            break;
        }
    }

    if (slot < 0) {
        HPROFILE hSrc = NULL;
        int close_src = 0;
        HPROFILE profs[2];
        DWORD intents[1] = { INTENT_PERCEPTUAL };
        HTRANSFORM new_xform = NULL;

        if (src_icc && src_icc_sz >= 128) {
            PROFILE p;
            memset(&p, 0, sizeof(p));
            p.dwType = PROFILE_MEMBUFFER;
            p.pProfileData = (PVOID)src_icc;
            p.cbDataSize = (DWORD)src_icc_sz;
            hSrc = OpenColorProfileW(&p, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);
            if (hSrc) close_src = 1;
        } else {
            hSrc = g_srgb_profile;
        }

        if (hSrc) {
            profs[0] = hSrc;
            profs[1] = hDst;
            new_xform = CreateMultiProfileTransform(
                profs, 2, intents, 1, FAST_TRANSLATE, INDEX_DONT_CARE);
            if (close_src)
                CloseColorProfile(hSrc);
        }

        if (new_xform) {
            uint64_t oldest = UINT64_MAX;
            int victim = 0;
            for (i = 0; i < CM_XFORM_SLOTS; i++) {
                if (!g_xforms[i].xform) { victim = i; break; }
                if (g_xforms[i].stamp < oldest) { oldest = g_xforms[i].stamp; victim = i; }
            }
            if (g_xforms[victim].cs_init) EnterCriticalSection(&g_xforms[victim].cs);
            if (g_xforms[victim].xform)
                DeleteColorTransform(g_xforms[victim].xform);
            g_xforms[victim].xform = new_xform;
            g_xforms[victim].hash  = key_hash;
            g_xforms[victim].sz    = key_sz;
            g_xforms[victim].stamp = ++g_xform_clock;
            slot = victim;
            if (g_xforms[victim].cs_init) LeaveCriticalSection(&g_xforms[victim].cs);
        }
    }

    if (slot >= 0) {
        if (g_xforms[slot].cs_init) EnterCriticalSection(&g_xforms[slot].cs);
        if (g_cm_cs_init) LeaveCriticalSection(&g_cm_cs);

        if (g_xforms[slot].xform &&
            TranslateBitmapBits(
                g_xforms[slot].xform,
                bgr, BM_RGBTRIPLETS, (DWORD)w, (DWORD)h, (DWORD)stride,
                bgr, BM_RGBTRIPLETS, (DWORD)stride,
                NULL, 0)) {
            ok = 1;
        }

        if (g_xforms[slot].cs_init) LeaveCriticalSection(&g_xforms[slot].cs);
    } else {
        if (g_cm_cs_init) LeaveCriticalSection(&g_cm_cs);
    }

    return ok;
}
