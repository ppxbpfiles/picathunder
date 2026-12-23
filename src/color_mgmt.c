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
    if (GetStandardColorSpaceProfileW(NULL, LCS_sRGB, srgb_path, &sz) && srgb_path[0]) {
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
    if (!g_cm_cs_init) {
        InitializeCriticalSection(&g_cm_cs);
        g_cm_cs_init = 1;
    }
}

void color_mgmt_shutdown(void)
{
    if (g_cm_cs_init) EnterCriticalSection(&g_cm_cs);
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
    HPROFILE hSrc = NULL;
    HPROFILE hDst = NULL;
    int close_src = 0;
    HPROFILE profs[2];
    DWORD intents[1] = { INTENT_PERCEPTUAL };
    HTRANSFORM hXform = NULL;
    int ok = 0;

    if (!color_mgmt_get_enabled() || !bgr || w <= 0 || h <= 0 || stride < w * 3)
        return 0;

    ensure_dst_profiles();
    hDst = g_dst_profile;
    if (!hDst)
        return 0;

    if (src_icc && src_icc_sz >= 128) {
        PROFILE p;
        memset(&p, 0, sizeof(p));
        p.dwType = PROFILE_MEMBUFFER;
        p.pProfileData = (PVOID)src_icc;
        p.cbDataSize = (DWORD)src_icc_sz;
        hSrc = OpenColorProfileW(&p, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);
        if (!hSrc)
            return 0;
        close_src = 1;
    } else {
        if (!g_dst_is_custom || !g_srgb_profile)
            return 0;
        hSrc = g_srgb_profile;
    }

    profs[0] = hSrc;
    profs[1] = hDst;
    hXform = CreateMultiProfileTransform(profs, 2, intents, 1, NORMAL_MODE, INDEX_DONT_CARE);
    if (hXform) {
        if (TranslateBitmapBits(
                hXform,
                bgr, BM_RGBTRIPLETS, (DWORD)w, (DWORD)h, (DWORD)stride,
                bgr, BM_RGBTRIPLETS, (DWORD)stride,
                NULL, 0)) {
            ok = 1;
        }
        DeleteColorTransform(hXform);
    }

    if (close_src && hSrc)
        CloseColorProfile(hSrc);
    return ok;
}
