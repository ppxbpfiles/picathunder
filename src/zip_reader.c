#include "zip_reader.h"
#include "pdf_reader.h"
#include <objbase.h>
#include <oleauto.h>
#include <propidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

/* -------------------------------------------------------------------------
 * Strict RFC 1951 raw DEFLATE decompressor
 * ------------------------------------------------------------------------- */

#define INF_MAX_BITS 15
#define INF_MAX_LIT  288
#define INF_MAX_DIST 32

typedef struct InfHuff {
    uint16_t count[INF_MAX_BITS + 1];
    uint16_t symbol[INF_MAX_LIT];
} InfHuff;

typedef struct InfState {
    const uint8_t *src;
    size_t         src_len;
    size_t         src_pos;
    uint32_t       bit_buf;
    int            bit_cnt;

    uint8_t       *dst;
    size_t         dst_cap;
    size_t         dst_pos;
} InfState;

static int inf_need_bits(InfState *s, int n)
{
    while (s->bit_cnt < n) {
        if (s->src_pos >= s->src_len)
            return 0;
        s->bit_buf |= (uint32_t)s->src[s->src_pos++] << s->bit_cnt;
        s->bit_cnt += 8;
    }
    return 1;
}

static int inf_read_bits(InfState *s, int n, uint32_t *out)
{
    if (n == 0) {
        *out = 0;
        return 1;
    }
    if (!inf_need_bits(s, n))
        return 0;
    *out = s->bit_buf & ((1u << n) - 1u);
    s->bit_buf >>= n;
    s->bit_cnt -= n;
    return 1;
}

static int inf_build_huff(InfHuff *h, const uint8_t *lengths, int num_syms)
{
    uint16_t offs[INF_MAX_BITS + 1];
    int i, left;

    memset(h->count, 0, sizeof(h->count));
    for (i = 0; i < num_syms; i++) {
        if (lengths[i] > INF_MAX_BITS)
            return 0;
        h->count[lengths[i]]++;
    }
    if (h->count[0] == num_syms)
        return 1;

    left = 1;
    for (i = 1; i <= INF_MAX_BITS; i++) {
        left <<= 1;
        left -= h->count[i];
        if (left < 0)
            return 0;
    }

    offs[1] = 0;
    for (i = 1; i < INF_MAX_BITS; i++)
        offs[i + 1] = (uint16_t)(offs[i] + h->count[i]);

    for (i = 0; i < num_syms; i++) {
        if (lengths[i] != 0)
            h->symbol[offs[lengths[i]]++] = (uint16_t)i;
    }
    return 1;
}

static int inf_decode_sym(InfState *s, const InfHuff *h, int *out_sym)
{
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= INF_MAX_BITS; len++) {
        uint32_t bit = 0;
        int cnt;
        if (!inf_read_bits(s, 1, &bit))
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

static int inf_decode_block(InfState *s, const InfHuff *lit_h, const InfHuff *dist_h)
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
        if (!inf_decode_sym(s, lit_h, &sym))
            return 0;
        if (sym < 256) {
            if (s->dst_pos >= s->dst_cap)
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
            if (!inf_read_bits(s, len_extra[sym], &extra)) return 0;
            length = (size_t)len_base[sym] + (size_t)extra;

            if (!inf_decode_sym(s, dist_h, &dsym)) return 0;
            if (dsym >= 30) return 0;
            if (!inf_read_bits(s, dist_extra[dsym], &extra)) return 0;
            dist = (size_t)dist_base[dsym] + (size_t)extra;

            if (dist == 0 || dist > s->dst_pos || s->dst_pos + length > s->dst_cap)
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

static int raw_inflate(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap, size_t *out_len)
{
    InfState st;
    int bfinal = 0;

    memset(&st, 0, sizeof(st));
    st.src = src;
    st.src_len = src_len;
    st.dst = dst;
    st.dst_cap = dst_cap;

    while (!bfinal) {
        uint32_t hdr_bfinal = 0, btype = 0;
        if (!inf_read_bits(&st, 1, &hdr_bfinal) || !inf_read_bits(&st, 2, &btype))
            return 0;
        bfinal = (int)hdr_bfinal;

        if (btype == 0) {
            uint16_t len, nlen;
            st.bit_buf = 0;
            st.bit_cnt = 0;
            if (st.src_pos + 4 > st.src_len) return 0;
            len = rd16(st.src + st.src_pos);
            nlen = rd16(st.src + st.src_pos + 2);
            st.src_pos += 4;
            if ((uint16_t)(len ^ 0xFFFFu) != nlen) return 0;
            if (st.src_pos + len > st.src_len || st.dst_pos + len > st.dst_cap) return 0;
            memcpy(st.dst + st.dst_pos, st.src + st.src_pos, len);
            st.src_pos += len;
            st.dst_pos += len;
        } else if (btype == 1) {
            uint8_t lengths[INF_MAX_LIT];
            InfHuff lit_h, dist_h;
            int i;
            for (i = 0; i <= 143; i++) lengths[i] = 8;
            for (; i <= 255; i++) lengths[i] = 9;
            for (; i <= 279; i++) lengths[i] = 7;
            for (; i <= 287; i++) lengths[i] = 8;
            if (!inf_build_huff(&lit_h, lengths, 288)) return 0;
            for (i = 0; i < 32; i++) lengths[i] = 5;
            if (!inf_build_huff(&dist_h, lengths, 32)) return 0;
            if (!inf_decode_block(&st, &lit_h, &dist_h)) return 0;
        } else if (btype == 2) {
            static const uint8_t cl_order[19] = {
                16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
            };
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            uint8_t cl_lens[19];
            uint8_t all_lens[INF_MAX_LIT + INF_MAX_DIST];
            InfHuff cl_h, lit_h, dist_h;
            int nlit, ndist, ncl, total, idx, i;

            if (!inf_read_bits(&st, 5, &hlit) ||
                !inf_read_bits(&st, 5, &hdist) ||
                !inf_read_bits(&st, 4, &hclen))
                return 0;
            nlit = (int)hlit + 257;
            ndist = (int)hdist + 1;
            ncl = (int)hclen + 4;
            if (nlit > 286 || ndist > 30) return 0;

            memset(cl_lens, 0, sizeof(cl_lens));
            for (i = 0; i < ncl; i++) {
                uint32_t v = 0;
                if (!inf_read_bits(&st, 3, &v)) return 0;
                cl_lens[cl_order[i]] = (uint8_t)v;
            }
            if (!inf_build_huff(&cl_h, cl_lens, 19)) return 0;

            total = nlit + ndist;
            idx = 0;
            while (idx < total) {
                int sym = 0;
                if (!inf_decode_sym(&st, &cl_h, &sym)) return 0;
                if (sym < 16) {
                    all_lens[idx++] = (uint8_t)sym;
                } else {
                    uint8_t val = 0;
                    uint32_t rep = 0;
                    int cnt = 0;
                    if (sym == 16) {
                        if (idx == 0 || !inf_read_bits(&st, 2, &rep)) return 0;
                        val = all_lens[idx - 1];
                        cnt = (int)rep + 3;
                    } else if (sym == 17) {
                        if (!inf_read_bits(&st, 3, &rep)) return 0;
                        val = 0;
                        cnt = (int)rep + 3;
                    } else if (sym == 18) {
                        if (!inf_read_bits(&st, 7, &rep)) return 0;
                        val = 0;
                        cnt = (int)rep + 11;
                    } else {
                        return 0;
                    }
                    if (idx + cnt > total) return 0;
                    memset(all_lens + idx, val, (size_t)cnt);
                    idx += cnt;
                }
            }

            if (all_lens[256] == 0) return 0;
            if (!inf_build_huff(&lit_h, all_lens, nlit)) return 0;
            if (!inf_build_huff(&dist_h, all_lens + nlit, ndist)) return 0;
            if (!inf_decode_block(&st, &lit_h, &dist_h)) return 0;
        } else {
            return 0;
        }
    }

    if (out_len)
        *out_len = st.dst_pos;
    return 1;
}

/* -------------------------------------------------------------------------
 * 7-Zip COM interface (7z.dll) for RAR / 7z / TAR / LZH / special ZIP
 * ------------------------------------------------------------------------- */

static const GUID Z7_IID_IUnknown =
    { 0x00000000, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID Z7_IID_IProgress =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00 } };
static const GUID Z7_IID_ISequentialInStream =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x03, 0x00, 0x01, 0x00, 0x00 } };
static const GUID Z7_IID_ISequentialOutStream =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x03, 0x00, 0x02, 0x00, 0x00 } };
static const GUID Z7_IID_IInStream =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x03, 0x00, 0x03, 0x00, 0x00 } };
static const GUID Z7_IID_IArchiveOpenCallback =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x06, 0x00, 0x10, 0x00, 0x00 } };
static const GUID Z7_IID_IArchiveExtractCallback =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x06, 0x00, 0x20, 0x00, 0x00 } };
static const GUID Z7_IID_IInArchive =
    { 0x23170F69, 0x40C1, 0x278A, { 0x00, 0x00, 0x00, 0x06, 0x00, 0x60, 0x00, 0x00 } };

enum {
    Z7_HPID_Name            = 0,
    Z7_HPID_ClassID         = 1,
    Z7_HPID_Signature       = 6,
    Z7_HPID_MultiSignature  = 7,
    Z7_HPID_SignatureOffset = 8
};

enum {
    Z7_KPID_Path      = 3,
    Z7_KPID_IsDir     = 6,
    Z7_KPID_Size      = 7,
    Z7_KPID_Solid     = 14,
    Z7_KPID_Encrypted = 15
};

enum {
    Z7_ASK_EXTRACT = 0,
    Z7_OPRES_OK    = 0
};

typedef struct Z7InArchive Z7InArchive;
typedef struct Z7InArchiveVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(Z7InArchive *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(Z7InArchive *This);
    ULONG   (STDMETHODCALLTYPE *Release)(Z7InArchive *This);
    HRESULT (STDMETHODCALLTYPE *Open)(Z7InArchive *This, void *stream, const uint64_t *maxCheckStartPosition, void *openCallback);
    HRESULT (STDMETHODCALLTYPE *Close)(Z7InArchive *This);
    HRESULT (STDMETHODCALLTYPE *GetNumberOfItems)(Z7InArchive *This, uint32_t *numItems);
    HRESULT (STDMETHODCALLTYPE *GetProperty)(Z7InArchive *This, uint32_t index, PROPID propID, PROPVARIANT *value);
    HRESULT (STDMETHODCALLTYPE *Extract)(Z7InArchive *This, const uint32_t *indices, uint32_t numItems, int32_t testMode, void *extractCallback);
    HRESULT (STDMETHODCALLTYPE *GetArchiveProperty)(Z7InArchive *This, PROPID propID, PROPVARIANT *value);
    HRESULT (STDMETHODCALLTYPE *GetNumberOfProperties)(Z7InArchive *This, uint32_t *numProps);
    HRESULT (STDMETHODCALLTYPE *GetPropertyInfo)(Z7InArchive *This, uint32_t index, BSTR *name, PROPID *propID, VARTYPE *varType);
    HRESULT (STDMETHODCALLTYPE *GetNumberOfArchiveProperties)(Z7InArchive *This, uint32_t *numProps);
    HRESULT (STDMETHODCALLTYPE *GetArchivePropertyInfo)(Z7InArchive *This, uint32_t index, BSTR *name, PROPID *propID, VARTYPE *varType);
} Z7InArchiveVtbl;

struct Z7InArchive {
    const Z7InArchiveVtbl *lpVtbl;
};

typedef HRESULT (WINAPI *Z7_CreateObject_fn)(const GUID *clsid, const GUID *iid, void **outObject);
typedef HRESULT (WINAPI *Z7_GetNumberOfFormats_fn)(uint32_t *numFormats);
typedef HRESULT (WINAPI *Z7_GetHandlerProperty2_fn)(uint32_t index, PROPID propID, PROPVARIANT *value);

#define Z7_MAX_SIGS_PER_FMT 8
#define Z7_MAX_SIG_LEN      32
#define Z7_MAX_FORMATS      16

typedef struct Z7Sig {
    uint8_t bytes[Z7_MAX_SIG_LEN];
    size_t  len;
} Z7Sig;

typedef struct Z7Format {
    wchar_t  name[32];
    GUID     clsid;
    uint32_t sig_offset;
    int      num_sigs;
    Z7Sig    sigs[Z7_MAX_SIGS_PER_FMT];
} Z7Format;

static LONG               g_z7_init_state = 0; /* 0=uninit, 1=initing, 2=done */
static int                g_z7_ready = 0;
static HMODULE            g_z7_mod = NULL;
static Z7_CreateObject_fn g_z7_create = NULL;
static Z7Format           g_z7_formats[Z7_MAX_FORMATS];
static int                g_z7_num_formats = 0;
static wchar_t            g_z7_custom_dir[MAX_PATH * 2] = L"";
static wchar_t            g_z7_extra_dir[MAX_PATH * 2]  = L"";

static volatile LONG        g_urar_init_state = 0;
static int                  g_urar_ready      = 0;

void zip_reader_set_dll_dir(const wchar_t *dir)
{
    if (dir && dir[0]) {
        wcsncpy(g_z7_custom_dir, dir, MAX_PATH * 2 - 1);
        g_z7_custom_dir[MAX_PATH * 2 - 1] = L'\0';
    } else {
        g_z7_custom_dir[0] = L'\0';
    }
    if (!g_z7_ready && InterlockedCompareExchange(&g_z7_init_state, 0, 0) == 2)
        InterlockedExchange(&g_z7_init_state, 0);
    if (!g_urar_ready && InterlockedCompareExchange(&g_urar_init_state, 0, 0) == 2)
        InterlockedExchange(&g_urar_init_state, 0);
}

void zip_reader_set_extra_dir(const wchar_t *dir)
{
    if (dir && dir[0]) {
        wcsncpy(g_z7_extra_dir, dir, MAX_PATH * 2 - 1);
        g_z7_extra_dir[MAX_PATH * 2 - 1] = L'\0';
    } else {
        g_z7_extra_dir[0] = L'\0';
    }
    if (!g_z7_ready && InterlockedCompareExchange(&g_z7_init_state, 0, 0) == 2)
        InterlockedExchange(&g_z7_init_state, 0);
    if (!g_urar_ready && InterlockedCompareExchange(&g_urar_init_state, 0, 0) == 2)
        InterlockedExchange(&g_urar_init_state, 0);
}

static int z7_is_wanted_format(const wchar_t *name)
{
    static const wchar_t *const wanted[] = {
        L"zip", L"rar", L"rar5", L"7z", L"tar", L"lzh"
    };
    size_t i;
    if (!name) return 0;
    for (i = 0; i < sizeof(wanted) / sizeof(wanted[0]); i++) {
        if (_wcsicmp(name, wanted[i]) == 0)
            return 1;
    }
    return 0;
}

static HMODULE z7_load_dll(void)
{
    wchar_t exe_dir[MAX_PATH * 2];
    wchar_t cand[MAX_PATH * 2];
    wchar_t *slash;
    HMODULE m = NULL;

    if (g_z7_extra_dir[0]) {
        size_t len = wcslen(g_z7_extra_dir);
        _snwprintf(cand, MAX_PATH * 2 - 1, L"%ls%ls7z.dll",
            g_z7_extra_dir,
            (len > 0 && g_z7_extra_dir[len - 1] != L'\\' && g_z7_extra_dir[len - 1] != L'/') ? L"\\" : L"");
        cand[MAX_PATH * 2 - 1] = L'\0';
        m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (m) return m;
    }

    if (g_z7_custom_dir[0]) {
        size_t len = wcslen(g_z7_custom_dir);
        _snwprintf(cand, MAX_PATH * 2 - 1, L"%ls%ls7z.dll",
            g_z7_custom_dir,
            (len > 0 && g_z7_custom_dir[len - 1] != L'\\' && g_z7_custom_dir[len - 1] != L'/') ? L"\\" : L"");
        cand[MAX_PATH * 2 - 1] = L'\0';
        m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (m) return m;
    }

    if (GetModuleFileNameW(NULL, exe_dir, MAX_PATH * 2) > 0) {
        slash = wcsrchr(exe_dir, L'\\');
        if (slash) {
            *(slash + 1) = L'\0';
            _snwprintf(cand, MAX_PATH * 2 - 1, L"%ls7z.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;

            _snwprintf(cand, MAX_PATH * 2 - 1, L"%lsplugins\\7z.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;

            _snwprintf(cand, MAX_PATH * 2 - 1, L"%lsspi\\7z.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;
        }
    }
    return LoadLibraryExW(L"7z.dll", NULL, 0x00000200u | 0x00000800u);
}

static int z7_ensure_loaded(void)
{
    Z7_GetNumberOfFormats_fn get_num;
    Z7_GetHandlerProperty2_fn get_prop2;
    uint32_t count = 0, i;

    if (InterlockedCompareExchange(&g_z7_init_state, 0, 0) == 2)
        return g_z7_ready;

    if (InterlockedCompareExchange(&g_z7_init_state, 1, 0) != 0) {
        while (InterlockedCompareExchange(&g_z7_init_state, 0, 0) != 2)
            Sleep(1);
        return g_z7_ready;
    }

    g_z7_mod = z7_load_dll();
    if (g_z7_mod) {
        g_z7_create = (Z7_CreateObject_fn)GetProcAddress(g_z7_mod, "CreateObject");
        get_num     = (Z7_GetNumberOfFormats_fn)GetProcAddress(g_z7_mod, "GetNumberOfFormats");
        get_prop2   = (Z7_GetHandlerProperty2_fn)GetProcAddress(g_z7_mod, "GetHandlerProperty2");

        if (g_z7_create && get_num && get_prop2 && SUCCEEDED(get_num(&count))) {
            for (i = 0; i < count && g_z7_num_formats < Z7_MAX_FORMATS; i++) {
                PROPVARIANT pv;
                Z7Format fmt;
                memset(&fmt, 0, sizeof(fmt));

                PropVariantInit(&pv);
                if (FAILED(get_prop2(i, Z7_HPID_Name, &pv)) || pv.vt != VT_BSTR || !pv.bstrVal) {
                    PropVariantClear(&pv);
                    continue;
                }
                if (!z7_is_wanted_format(pv.bstrVal)) {
                    PropVariantClear(&pv);
                    continue;
                }
                wcsncpy(fmt.name, pv.bstrVal, 31);
                fmt.name[31] = L'\0';
                PropVariantClear(&pv);

                PropVariantInit(&pv);
                if (FAILED(get_prop2(i, Z7_HPID_ClassID, &pv)) ||
                    pv.vt != VT_BSTR || !pv.bstrVal ||
                    SysStringByteLen(pv.bstrVal) != sizeof(GUID)) {
                    PropVariantClear(&pv);
                    continue;
                }
                memcpy(&fmt.clsid, pv.bstrVal, sizeof(GUID));
                PropVariantClear(&pv);

                PropVariantInit(&pv);
                if (SUCCEEDED(get_prop2(i, Z7_HPID_SignatureOffset, &pv)) && pv.vt == VT_UI4)
                    fmt.sig_offset = pv.ulVal;
                PropVariantClear(&pv);

                PropVariantInit(&pv);
                if (SUCCEEDED(get_prop2(i, Z7_HPID_Signature, &pv)) &&
                    pv.vt == VT_BSTR && pv.bstrVal) {
                    UINT blen = SysStringByteLen(pv.bstrVal);
                    if (blen > 0 && blen <= Z7_MAX_SIG_LEN) {
                        memcpy(fmt.sigs[0].bytes, pv.bstrVal, blen);
                        fmt.sigs[0].len = blen;
                        fmt.num_sigs = 1;
                    }
                }
                PropVariantClear(&pv);

                if (fmt.num_sigs == 0) {
                    PropVariantInit(&pv);
                    if (SUCCEEDED(get_prop2(i, Z7_HPID_MultiSignature, &pv)) &&
                        pv.vt == VT_BSTR && pv.bstrVal) {
                        const uint8_t *p = (const uint8_t *)pv.bstrVal;
                        UINT rem = SysStringByteLen(pv.bstrVal);
                        while (rem > 0 && fmt.num_sigs < Z7_MAX_SIGS_PER_FMT) {
                            UINT slen = *p++;
                            rem--;
                            if (slen > rem) break;
                            if (slen > 0 && slen <= Z7_MAX_SIG_LEN) {
                                memcpy(fmt.sigs[fmt.num_sigs].bytes, p, slen);
                                fmt.sigs[fmt.num_sigs].len = slen;
                                fmt.num_sigs++;
                            }
                            p += slen;
                            rem -= slen;
                        }
                    }
                    PropVariantClear(&pv);
                }

                g_z7_formats[g_z7_num_formats++] = fmt;
            }
        }
        g_z7_ready = (g_z7_num_formats > 0);
    }

    InterlockedExchange(&g_z7_init_state, 2);
    return g_z7_ready;
}

typedef struct Z7InStream Z7InStream;
typedef struct Z7InStreamVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(Z7InStream *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(Z7InStream *This);
    ULONG   (STDMETHODCALLTYPE *Release)(Z7InStream *This);
    HRESULT (STDMETHODCALLTYPE *Read)(Z7InStream *This, void *data, uint32_t size, uint32_t *processedSize);
    HRESULT (STDMETHODCALLTYPE *Seek)(Z7InStream *This, int64_t offset, uint32_t seekOrigin, uint64_t *newPosition);
} Z7InStreamVtbl;

#define Z7_INSTREAM_BUF_SIZE 65536

struct Z7InStream {
    const Z7InStreamVtbl *lpVtbl;
    LONG     ref_count;
    HANDLE   hFile;
    uint64_t length;
    uint64_t pos;
    uint64_t file_pos;
    uint64_t buf_start;
    size_t   buf_len;
    uint8_t *buf;
};

static HRESULT STDMETHODCALLTYPE Z7InStream_QI(Z7InStream *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &Z7_IID_IUnknown) ||
        IsEqualIID(riid, &Z7_IID_ISequentialInStream) ||
        IsEqualIID(riid, &Z7_IID_IInStream)) {
        *ppv = This;
        InterlockedIncrement(&This->ref_count);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE Z7InStream_AddRef(Z7InStream *This)
{
    return (ULONG)InterlockedIncrement(&This->ref_count);
}

static ULONG STDMETHODCALLTYPE Z7InStream_Release(Z7InStream *This)
{
    LONG c = InterlockedDecrement(&This->ref_count);
    if (c == 0) {
        if (This->hFile != INVALID_HANDLE_VALUE)
            CloseHandle(This->hFile);
        free(This->buf);
        free(This);
    }
    return (ULONG)c;
}

static HRESULT STDMETHODCALLTYPE Z7InStream_Read(Z7InStream *This, void *data, uint32_t size, uint32_t *processedSize)
{
    uint32_t to_read;
    if (processedSize) *processedSize = 0;
    if (size == 0 || This->pos >= This->length) return S_OK;

    {
        uint64_t rem = This->length - This->pos;
        to_read = (rem < (uint64_t)size) ? (uint32_t)rem : size;
    }

    if (This->buf && This->buf_len > 0 &&
        This->pos >= This->buf_start &&
        This->pos < This->buf_start + (uint64_t)This->buf_len) {
        size_t off = (size_t)(This->pos - This->buf_start);
        size_t avail = This->buf_len - off;
        uint32_t take = ((uint64_t)avail < (uint64_t)to_read) ? (uint32_t)avail : to_read;
        memcpy(data, This->buf + off, take);
        This->pos += take;
        if (processedSize) *processedSize = take;
        return S_OK;
    }

    if (This->file_pos != This->pos) {
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)This->pos;
        if (!SetFilePointerEx(This->hFile, li, NULL, FILE_BEGIN))
            return HRESULT_FROM_WIN32(GetLastError());
        This->file_pos = This->pos;
    }

    if (!This->buf || to_read >= Z7_INSTREAM_BUF_SIZE) {
        DWORD got = 0;
        if (!ReadFile(This->hFile, data, to_read, &got, NULL))
            return HRESULT_FROM_WIN32(GetLastError());
        This->pos += got;
        This->file_pos += got;
        if (processedSize) *processedSize = got;
        return S_OK;
    }

    {
        uint64_t rem = This->length - This->pos;
        DWORD want = (rem < Z7_INSTREAM_BUF_SIZE) ? (DWORD)rem : Z7_INSTREAM_BUF_SIZE;
        DWORD got = 0;
        if (!ReadFile(This->hFile, This->buf, want, &got, NULL))
            return HRESULT_FROM_WIN32(GetLastError());
        This->buf_start = This->pos;
        This->buf_len = got;
        This->file_pos += got;
        {
            uint32_t take = (got < to_read) ? got : to_read;
            if (take > 0) memcpy(data, This->buf, take);
            This->pos += take;
            if (processedSize) *processedSize = take;
        }
        return S_OK;
    }
}

static HRESULT STDMETHODCALLTYPE Z7InStream_Seek(Z7InStream *This, int64_t offset, uint32_t seekOrigin, uint64_t *newPosition)
{
    int64_t target;
    switch (seekOrigin) {
    case STREAM_SEEK_SET: target = offset; break;
    case STREAM_SEEK_CUR: target = (int64_t)This->pos + offset; break;
    case STREAM_SEEK_END: target = (int64_t)This->length + offset; break;
    default: return STG_E_INVALIDFUNCTION;
    }
    if (target < 0)
        return HRESULT_FROM_WIN32(ERROR_NEGATIVE_SEEK);
    This->pos = (uint64_t)target;
    if (newPosition) *newPosition = This->pos;
    return S_OK;
}

static const Z7InStreamVtbl g_z7_instream_vtbl = {
    Z7InStream_QI, Z7InStream_AddRef, Z7InStream_Release, Z7InStream_Read, Z7InStream_Seek
};

static Z7InStream *z7_instream_create(const wchar_t *path)
{
    Z7InStream *obj;
    LARGE_INTEGER fsize;
    HANDLE h = CreateFileW(
        path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &fsize) || fsize.QuadPart <= 0) {
        CloseHandle(h);
        return NULL;
    }
    obj = (Z7InStream *)calloc(1, sizeof(Z7InStream));
    if (!obj) {
        CloseHandle(h);
        return NULL;
    }
    obj->lpVtbl = &g_z7_instream_vtbl;
    obj->ref_count = 1;
    obj->hFile = h;
    obj->length = (uint64_t)fsize.QuadPart;
    obj->buf = (uint8_t *)malloc(Z7_INSTREAM_BUF_SIZE);
    return obj;
}

typedef struct Z7OpenCb Z7OpenCb;
typedef struct Z7OpenCbVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(Z7OpenCb *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(Z7OpenCb *This);
    ULONG   (STDMETHODCALLTYPE *Release)(Z7OpenCb *This);
    HRESULT (STDMETHODCALLTYPE *SetTotal)(Z7OpenCb *This, const uint64_t *files, const uint64_t *bytes);
    HRESULT (STDMETHODCALLTYPE *SetCompleted)(Z7OpenCb *This, const uint64_t *files, const uint64_t *bytes);
} Z7OpenCbVtbl;

struct Z7OpenCb {
    const Z7OpenCbVtbl *lpVtbl;
    LONG ref_count;
};

static HRESULT STDMETHODCALLTYPE Z7OpenCb_QI(Z7OpenCb *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &Z7_IID_IUnknown) || IsEqualIID(riid, &Z7_IID_IArchiveOpenCallback)) {
        *ppv = This;
        InterlockedIncrement(&This->ref_count);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE Z7OpenCb_AddRef(Z7OpenCb *This) { return (ULONG)InterlockedIncrement(&This->ref_count); }
static ULONG STDMETHODCALLTYPE Z7OpenCb_Release(Z7OpenCb *This) { return (ULONG)InterlockedDecrement(&This->ref_count); }
static HRESULT STDMETHODCALLTYPE Z7OpenCb_SetTotal(Z7OpenCb *This, const uint64_t *f, const uint64_t *b) { (void)This; (void)f; (void)b; return S_OK; }
static HRESULT STDMETHODCALLTYPE Z7OpenCb_SetCompleted(Z7OpenCb *This, const uint64_t *f, const uint64_t *b) { (void)This; (void)f; (void)b; return S_OK; }

static const Z7OpenCbVtbl g_z7_opencb_vtbl = {
    Z7OpenCb_QI, Z7OpenCb_AddRef, Z7OpenCb_Release, Z7OpenCb_SetTotal, Z7OpenCb_SetCompleted
};

typedef struct Z7MemOut Z7MemOut;
typedef struct Z7MemOutVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(Z7MemOut *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(Z7MemOut *This);
    ULONG   (STDMETHODCALLTYPE *Release)(Z7MemOut *This);
    HRESULT (STDMETHODCALLTYPE *Write)(Z7MemOut *This, const void *data, uint32_t size, uint32_t *processedSize);
} Z7MemOutVtbl;

struct Z7MemOut {
    const Z7MemOutVtbl *lpVtbl;
    LONG     ref_count;
    uint8_t *buf;
    size_t   size;
    size_t   cap;
    size_t   max_bytes;
    int      overflow;
};

static HRESULT STDMETHODCALLTYPE Z7MemOut_QI(Z7MemOut *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &Z7_IID_IUnknown) || IsEqualIID(riid, &Z7_IID_ISequentialOutStream)) {
        *ppv = This;
        InterlockedIncrement(&This->ref_count);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE Z7MemOut_AddRef(Z7MemOut *This) { return (ULONG)InterlockedIncrement(&This->ref_count); }
static ULONG STDMETHODCALLTYPE Z7MemOut_Release(Z7MemOut *This)
{
    LONG c = InterlockedDecrement(&This->ref_count);
    if (c == 0) {
        free(This->buf);
        free(This);
    }
    return (ULONG)c;
}
static HRESULT STDMETHODCALLTYPE Z7MemOut_Write(Z7MemOut *This, const void *data, uint32_t size, uint32_t *processedSize)
{
    if (processedSize) *processedSize = 0;
    if (size == 0) return S_OK;
    if (This->size + (size_t)size > This->max_bytes) {
        This->overflow = 1;
        return E_ABORT;
    }
    if (This->size + (size_t)size > This->cap) {
        size_t new_cap = This->cap ? This->cap * 2 : 65536;
        uint8_t *nb;
        while (new_cap < This->size + (size_t)size) new_cap *= 2;
        if (new_cap > This->max_bytes) new_cap = This->max_bytes;
        nb = (uint8_t *)realloc(This->buf, new_cap);
        if (!nb) return E_OUTOFMEMORY;
        This->buf = nb;
        This->cap = new_cap;
    }
    memcpy(This->buf + This->size, data, size);
    This->size += size;
    if (processedSize) *processedSize = size;
    return S_OK;
}

static const Z7MemOutVtbl g_z7_memout_vtbl = {
    Z7MemOut_QI, Z7MemOut_AddRef, Z7MemOut_Release, Z7MemOut_Write
};

typedef struct Z7ExtractCb Z7ExtractCb;
typedef struct Z7ExtractCbVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(Z7ExtractCb *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(Z7ExtractCb *This);
    ULONG   (STDMETHODCALLTYPE *Release)(Z7ExtractCb *This);
    HRESULT (STDMETHODCALLTYPE *SetTotal)(Z7ExtractCb *This, uint64_t total);
    HRESULT (STDMETHODCALLTYPE *SetCompleted)(Z7ExtractCb *This, const uint64_t *completeValue);
    HRESULT (STDMETHODCALLTYPE *GetStream)(Z7ExtractCb *This, uint32_t index, void **outStream, int32_t askExtractMode);
    HRESULT (STDMETHODCALLTYPE *PrepareOperation)(Z7ExtractCb *This, int32_t askExtractMode);
    HRESULT (STDMETHODCALLTYPE *SetOperationResult)(Z7ExtractCb *This, int32_t opRes);
} Z7ExtractCbVtbl;

#define Z7_BATCH_MAX       32
#define Z7_CACHE_SLOTS     32
#define Z7_CACHE_MAX_BYTES (64ULL * 1024ULL * 1024ULL)

typedef struct Z7CacheSlot {
    size_t   index;
    uint8_t *data;
    size_t   size;
    uint64_t stamp;
} Z7CacheSlot;

typedef struct Z7BatchItem {
    uint32_t  index;
    Z7MemOut *stream;
    int32_t   op_res;
    int       got_stream;
} Z7BatchItem;

struct Z7ExtractCb {
    const Z7ExtractCbVtbl *lpVtbl;
    LONG         ref_count;
    Z7BatchItem *items;
    int          count;
    int          cur_slot;
    size_t       max_bytes;
};

static HRESULT STDMETHODCALLTYPE Z7ExtractCb_QI(Z7ExtractCb *This, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &Z7_IID_IUnknown) ||
        IsEqualIID(riid, &Z7_IID_IProgress) ||
        IsEqualIID(riid, &Z7_IID_IArchiveExtractCallback)) {
        *ppv = This;
        InterlockedIncrement(&This->ref_count);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE Z7ExtractCb_AddRef(Z7ExtractCb *This) { return (ULONG)InterlockedIncrement(&This->ref_count); }
static ULONG STDMETHODCALLTYPE Z7ExtractCb_Release(Z7ExtractCb *This) { return (ULONG)InterlockedDecrement(&This->ref_count); }
static HRESULT STDMETHODCALLTYPE Z7ExtractCb_SetTotal(Z7ExtractCb *This, uint64_t t) { (void)This; (void)t; return S_OK; }
static HRESULT STDMETHODCALLTYPE Z7ExtractCb_SetCompleted(Z7ExtractCb *This, const uint64_t *v) { (void)This; (void)v; return S_OK; }
static HRESULT STDMETHODCALLTYPE Z7ExtractCb_GetStream(Z7ExtractCb *This, uint32_t index, void **outStream, int32_t askExtractMode)
{
    int i;
    if (!outStream) return E_POINTER;
    *outStream = NULL;
    This->cur_slot = -1;
    if (askExtractMode != Z7_ASK_EXTRACT)
        return S_OK;
    for (i = 0; i < This->count; i++) {
        if (This->items[i].index == index) {
            Z7MemOut *ms = (Z7MemOut *)calloc(1, sizeof(Z7MemOut));
            if (!ms) return E_OUTOFMEMORY;
            ms->lpVtbl = &g_z7_memout_vtbl;
            ms->ref_count = 1;
            ms->max_bytes = This->max_bytes;
            if (This->items[i].stream)
                Z7MemOut_Release(This->items[i].stream);
            This->items[i].stream = ms;
            This->items[i].got_stream = 1;
            This->items[i].op_res = -1;
            This->cur_slot = i;
            Z7MemOut_AddRef(ms);
            *outStream = ms;
            break;
        }
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE Z7ExtractCb_PrepareOperation(Z7ExtractCb *This, int32_t mode) { (void)This; (void)mode; return S_OK; }
static HRESULT STDMETHODCALLTYPE Z7ExtractCb_SetOperationResult(Z7ExtractCb *This, int32_t opRes)
{
    if (This->cur_slot >= 0 && This->cur_slot < This->count)
        This->items[This->cur_slot].op_res = opRes;
    This->cur_slot = -1;
    return S_OK;
}

static const Z7ExtractCbVtbl g_z7_extractcb_vtbl = {
    Z7ExtractCb_QI, Z7ExtractCb_AddRef, Z7ExtractCb_Release,
    Z7ExtractCb_SetTotal, Z7ExtractCb_SetCompleted,
    Z7ExtractCb_GetStream, Z7ExtractCb_PrepareOperation, Z7ExtractCb_SetOperationResult
};

static int z7_format_matches_header(const Z7Format *fmt, const uint8_t *hdr, size_t hdr_len)
{
    int s;
    for (s = 0; s < fmt->num_sigs; s++) {
        if (fmt->sigs[s].len > 0 &&
            (size_t)fmt->sig_offset + fmt->sigs[s].len <= hdr_len &&
            memcmp(hdr + fmt->sig_offset, fmt->sigs[s].bytes, fmt->sigs[s].len) == 0) {
            return 1;
        }
    }
    return 0;
}

static int z7_format_matches_ext(const Z7Format *fmt, const wchar_t *path)
{
    const wchar_t *dot = path ? wcsrchr(path, L'.') : NULL;
    if (!dot || !dot[1]) return 0;
    dot++;
    if (_wcsicmp(fmt->name, L"zip") == 0)
        return (_wcsicmp(dot, L"zip") == 0 || _wcsicmp(dot, L"cbz") == 0);
    if (_wcsicmp(fmt->name, L"rar5") == 0 || _wcsicmp(fmt->name, L"rar") == 0)
        return (_wcsicmp(dot, L"rar") == 0 || _wcsicmp(dot, L"cbr") == 0);
    if (_wcsicmp(fmt->name, L"7z") == 0)
        return (_wcsicmp(dot, L"7z") == 0 || _wcsicmp(dot, L"cb7") == 0);
    if (_wcsicmp(fmt->name, L"tar") == 0)
        return (_wcsicmp(dot, L"tar") == 0 || _wcsicmp(dot, L"cbt") == 0);
    if (_wcsicmp(fmt->name, L"lzh") == 0)
        return (_wcsicmp(dot, L"lzh") == 0 || _wcsicmp(dot, L"lha") == 0);
    return 0;
}

static Z7InArchive *z7_try_open_format(const Z7Format *fmt, Z7InStream *stream, Z7OpenCb *open_cb)
{
    Z7InArchive *arc = NULL;
    uint64_t max_check = 65536;
    uint64_t new_pos = 0;

    if (FAILED(g_z7_create(&fmt->clsid, &Z7_IID_IInArchive, (void **)&arc)) || !arc)
        return NULL;
    Z7InStream_Seek(stream, 0, STREAM_SEEK_SET, &new_pos);
    if (arc->lpVtbl->Open(arc, stream, &max_check, open_cb) == S_OK)
        return arc;
    arc->lpVtbl->Close(arc);
    arc->lpVtbl->Release(arc);
    return NULL;
}

/* -------------------------------------------------------------------------
 * Thread-safe archive reader (native ZIP fast path + 7z.dll backend)
 * ------------------------------------------------------------------------- */

struct ZipArchive {
    CRITICAL_SECTION cs;
    HANDLE           hFile;
    uint64_t         size;
    int              is_7z;
    int              is_unrar;
    int              is_solid;
    wchar_t          arc_path[MAX_PATH * 2];
    HANDLE           unrar_stream;
    size_t           unrar_stream_pos;
    Z7InArchive     *z7_arc;
    Z7InStream      *z7_stream;
    PdfArchive      *pdf_arc;
    Z7CacheSlot      z7_cache[Z7_CACHE_SLOTS];
    size_t           z7_cache_bytes;
    uint64_t         z7_cache_clock;
    ZipEntry        *entries;
    size_t           num_entries;
};

static int z7_cache_find_locked(ZipArchive *z, size_t index)
{
    int i;
    for (i = 0; i < Z7_CACHE_SLOTS; i++) {
        if (z->z7_cache[i].data && z->z7_cache[i].index == index)
            return i;
    }
    return -1;
}

static void z7_cache_evict_one_locked(ZipArchive *z)
{
    int i, victim = -1;
    uint64_t oldest = UINT64_MAX;
    for (i = 0; i < Z7_CACHE_SLOTS; i++) {
        if (z->z7_cache[i].data && z->z7_cache[i].stamp < oldest) {
            oldest = z->z7_cache[i].stamp;
            victim = i;
        }
    }
    if (victim >= 0) {
        z->z7_cache_bytes -= z->z7_cache[victim].size;
        free(z->z7_cache[victim].data);
        memset(&z->z7_cache[victim], 0, sizeof(z->z7_cache[victim]));
    }
}

static void z7_cache_put_locked(ZipArchive *z, size_t index, uint8_t *owned_buf, size_t size)
{
    int slot;
    if (!owned_buf || size == 0 || size > Z7_CACHE_MAX_BYTES / 2) {
        free(owned_buf);
        return;
    }
    slot = z7_cache_find_locked(z, index);
    if (slot >= 0) {
        z->z7_cache_bytes -= z->z7_cache[slot].size;
        free(z->z7_cache[slot].data);
        z->z7_cache[slot].data = owned_buf;
        z->z7_cache[slot].size = size;
        z->z7_cache[slot].stamp = ++z->z7_cache_clock;
        z->z7_cache_bytes += size;
        return;
    }
    while (z->z7_cache_bytes + size > Z7_CACHE_MAX_BYTES) {
        int before = (int)z->z7_cache_bytes;
        z7_cache_evict_one_locked(z);
        if ((int)z->z7_cache_bytes == before)
            break;
    }
    slot = -1;
    {
        int i;
        for (i = 0; i < Z7_CACHE_SLOTS; i++) {
            if (!z->z7_cache[i].data) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) {
        z7_cache_evict_one_locked(z);
        {
            int i;
            for (i = 0; i < Z7_CACHE_SLOTS; i++) {
                if (!z->z7_cache[i].data) {
                    slot = i;
                    break;
                }
            }
        }
    }
    if (slot >= 0) {
        z->z7_cache[slot].index = index;
        z->z7_cache[slot].data = owned_buf;
        z->z7_cache[slot].size = size;
        z->z7_cache[slot].stamp = ++z->z7_cache_clock;
        z->z7_cache_bytes += size;
    } else {
        free(owned_buf);
    }
}

static int zip_read_at_locked(ZipArchive *z, uint64_t pos, void *buf, size_t len)
{
    LARGE_INTEGER li;
    size_t total = 0;
    uint8_t *p = (uint8_t *)buf;

    if (len == 0) return 1;
    if (pos > z->size || len > z->size - pos) return 0;

    li.QuadPart = (LONGLONG)pos;
    if (!SetFilePointerEx(z->hFile, li, NULL, FILE_BEGIN))
        return 0;
    while (total < len) {
        DWORD chunk = (len - total > 0x1000000u) ? 0x1000000u : (DWORD)(len - total);
        DWORD got = 0;
        if (!ReadFile(z->hFile, p + total, chunk, &got, NULL) || got == 0)
            return 0;
        total += got;
    }
    return 1;
}

static wchar_t *decode_zip_filename(const char *raw, size_t len, uint16_t flags)
{
    UINT cp = CP_UTF8;
    DWORD mb_flags = MB_ERR_INVALID_CHARS;
    int need;
    wchar_t *w;

    if (len == 0) return NULL;
    if (flags & 0x0800u) {
        cp = CP_UTF8;
        mb_flags = 0;
    } else {
        need = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, (int)len, NULL, 0);
        if (need <= 0) {
            cp = CP_ACP;
            mb_flags = 0;
        }
    }

    need = MultiByteToWideChar(cp, mb_flags, raw, (int)len, NULL, 0);
    if (need <= 0) return NULL;
    w = (wchar_t *)malloc(((size_t)need + 1) * sizeof(wchar_t));
    if (!w) return NULL;
    if (MultiByteToWideChar(cp, mb_flags, raw, (int)len, w, need) <= 0) {
        free(w);
        return NULL;
    }
    w[need] = L'\0';
    return w;
}

static ZipArchive *zip_reader_open_native(const wchar_t *path)
{
    ZipArchive *z = NULL;
    LARGE_INTEGER fsize;
    uint8_t sig[4];
    uint8_t *tail = NULL;
    uint8_t *cd_buf = NULL;
    size_t tail_len, pos, idx;
    uint64_t tail_pos, eocd_pos, cd_offset, cd_size, total_entries;
    int64_t eocd_rel = -1;

    if (!path || !path[0]) return NULL;

    z = (ZipArchive *)calloc(1, sizeof(ZipArchive));
    if (!z) return NULL;
    InitializeCriticalSection(&z->cs);
    z->hFile = CreateFileW(
        path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (z->hFile == INVALID_HANDLE_VALUE)
        goto fail;

    if (!GetFileSizeEx(z->hFile, &fsize) || fsize.QuadPart < 22)
        goto fail;
    z->size = (uint64_t)fsize.QuadPart;

    if (!zip_read_at_locked(z, 0, sig, 4) ||
        sig[0] != 'P' || sig[1] != 'K' ||
        !((sig[2] == 3 && sig[3] == 4) || (sig[2] == 5 && sig[3] == 6)))
        goto fail;

    tail_len = (z->size < 65557ULL) ? (size_t)z->size : 65557u;
    tail_pos = z->size - (uint64_t)tail_len;
    tail = (uint8_t *)malloc(tail_len);
    if (!tail || !zip_read_at_locked(z, tail_pos, tail, tail_len))
        goto fail;

    for (pos = tail_len - 22; ; pos--) {
        if (rd32(tail + pos) == 0x06054b50u) {
            uint16_t comment_len = rd16(tail + pos + 20);
            if (pos + 22 + comment_len == tail_len) {
                eocd_rel = (int64_t)pos;
                break;
            }
        }
        if (pos == 0) break;
    }
    if (eocd_rel < 0) goto fail;

    eocd_pos = tail_pos + (uint64_t)eocd_rel;
    total_entries = rd16(tail + eocd_rel + 10);
    cd_size = rd32(tail + eocd_rel + 12);
    cd_offset = rd32(tail + eocd_rel + 16);

    if (eocd_pos >= 20 &&
        (total_entries == 0xFFFFu || cd_size == 0xFFFFFFFFu || cd_offset == 0xFFFFFFFFu)) {
        uint8_t loc[20];
        if (zip_read_at_locked(z, eocd_pos - 20, loc, 20) && rd32(loc) == 0x07064b50u) {
            uint64_t z64_pos = rd64(loc + 8);
            uint8_t rec[56];
            if (zip_read_at_locked(z, z64_pos, rec, 56) && rd32(rec) == 0x06064b50u) {
                total_entries = rd64(rec + 32);
                cd_size = rd64(rec + 40);
                cd_offset = rd64(rec + 48);
            }
        }
    }

    free(tail);
    tail = NULL;

    if (total_entries == 0 || total_entries > 200000ULL) goto fail;
    if (cd_size == 0 || cd_size > 64ULL * 1024ULL * 1024ULL) goto fail;
    if (cd_offset > z->size || cd_size > z->size - cd_offset) goto fail;

    cd_buf = (uint8_t *)malloc((size_t)cd_size);
    if (!cd_buf || !zip_read_at_locked(z, cd_offset, cd_buf, (size_t)cd_size))
        goto fail;

    z->entries = (ZipEntry *)calloc((size_t)total_entries, sizeof(ZipEntry));
    if (!z->entries) goto fail;

    pos = 0;
    idx = 0;
    while (pos + 46 <= (size_t)cd_size && idx < (size_t)total_entries) {
        uint16_t flags, method, fname_len, extra_len, cmt_len;
        uint64_t comp_sz, uncomp_sz, lhdr_off;
        uint32_t ext_attr;
        wchar_t *wname;
        size_t wlen;

        if (rd32(cd_buf + pos) != 0x02014b50u) break;
        flags = rd16(cd_buf + pos + 8);
        method = rd16(cd_buf + pos + 10);
        comp_sz = rd32(cd_buf + pos + 20);
        uncomp_sz = rd32(cd_buf + pos + 24);
        fname_len = rd16(cd_buf + pos + 28);
        extra_len = rd16(cd_buf + pos + 30);
        cmt_len = rd16(cd_buf + pos + 32);
        ext_attr = rd32(cd_buf + pos + 38);
        lhdr_off = rd32(cd_buf + pos + 42);

        if (pos + 46 + fname_len + extra_len + cmt_len > (size_t)cd_size)
            break;

        if (uncomp_sz == 0xFFFFFFFFu || comp_sz == 0xFFFFFFFFu || lhdr_off == 0xFFFFFFFFu) {
            const uint8_t *ex = cd_buf + pos + 46 + fname_len;
            size_t ex_pos = 0;
            while (ex_pos + 4 <= extra_len) {
                uint16_t hid = rd16(ex + ex_pos);
                uint16_t hsz = rd16(ex + ex_pos + 2);
                ex_pos += 4;
                if (ex_pos + hsz > extra_len) break;
                if (hid == 0x0001u) {
                    size_t p64 = 0;
                    if (uncomp_sz == 0xFFFFFFFFu && p64 + 8 <= hsz) { uncomp_sz = rd64(ex + ex_pos + p64); p64 += 8; }
                    if (comp_sz == 0xFFFFFFFFu && p64 + 8 <= hsz)   { comp_sz   = rd64(ex + ex_pos + p64); p64 += 8; }
                    if (lhdr_off == 0xFFFFFFFFu && p64 + 8 <= hsz)  { lhdr_off  = rd64(ex + ex_pos + p64); p64 += 8; }
                    break;
                }
                ex_pos += hsz;
            }
        }

        wname = decode_zip_filename((const char *)(cd_buf + pos + 46), fname_len, flags);
        if (wname && wname[0]) {
            wlen = wcslen(wname);
            z->entries[idx].path = wname;
            z->entries[idx].local_hdr_offset = lhdr_off;
            z->entries[idx].comp_size = comp_sz;
            z->entries[idx].uncomp_size = uncomp_sz;
            z->entries[idx].method = method;
            z->entries[idx].flags = flags;
            z->entries[idx].is_encrypted = (flags & 0x0001u) ? 1 : 0;
            z->entries[idx].is_dir =
                (wname[wlen - 1] == L'/' || wname[wlen - 1] == L'\\' ||
                 (ext_attr & 0x10u) != 0) ? 1 : 0;
            idx++;
        } else {
            free(wname);
        }

        pos += 46 + (size_t)fname_len + (size_t)extra_len + (size_t)cmt_len;
    }

    free(cd_buf);
    z->num_entries = idx;
    if (z->num_entries == 0) goto fail;
    return z;

fail:
    free(tail);
    free(cd_buf);
    zip_reader_close(z);
    return NULL;
}

static ZipArchive *zip_reader_open_7z(const wchar_t *path)
{
    Z7InStream *stream = NULL;
    Z7InArchive *arc = NULL;
    Z7OpenCb open_cb;
    uint8_t hdr[2048];
    uint32_t hdr_len = 0;
    uint64_t pos = 0;
    int tried[Z7_MAX_FORMATS];
    int fi;
    uint32_t num_items = 0, i;
    ZipArchive *z = NULL;

    if (!path || !path[0] || !z7_ensure_loaded())
        return NULL;

    stream = z7_instream_create(path);
    if (!stream) return NULL;

    memset(tried, 0, sizeof(tried));
    open_cb.lpVtbl = &g_z7_opencb_vtbl;
    open_cb.ref_count = 1;

    Z7InStream_Seek(stream, 0, STREAM_SEEK_SET, &pos);
    Z7InStream_Read(stream, hdr, sizeof(hdr), &hdr_len);

    /* Pass 1: header signature match */
    for (fi = 0; fi < g_z7_num_formats; fi++) {
        if (z7_format_matches_header(&g_z7_formats[fi], hdr, hdr_len)) {
            tried[fi] = 1;
            arc = z7_try_open_format(&g_z7_formats[fi], stream, &open_cb);
            if (arc) break;
        }
    }

    /* Pass 2: extension match */
    if (!arc) {
        for (fi = 0; fi < g_z7_num_formats; fi++) {
            if (!tried[fi] && z7_format_matches_ext(&g_z7_formats[fi], path)) {
                tried[fi] = 1;
                arc = z7_try_open_format(&g_z7_formats[fi], stream, &open_cb);
                if (arc) break;
            }
        }
    }

    if (!arc) {
        Z7InStream_Release(stream);
        return NULL;
    }

    if (FAILED(arc->lpVtbl->GetNumberOfItems(arc, &num_items)) || num_items == 0) {
        arc->lpVtbl->Close(arc);
        arc->lpVtbl->Release(arc);
        Z7InStream_Release(stream);
        return NULL;
    }

    z = (ZipArchive *)calloc(1, sizeof(ZipArchive));
    if (!z) {
        arc->lpVtbl->Close(arc);
        arc->lpVtbl->Release(arc);
        Z7InStream_Release(stream);
        return NULL;
    }
    InitializeCriticalSection(&z->cs);
    z->hFile = INVALID_HANDLE_VALUE;
    z->is_7z = 1;
    z->z7_arc = arc;
    z->z7_stream = stream;
    z->entries = (ZipEntry *)calloc((size_t)num_items, sizeof(ZipEntry));
    if (!z->entries) {
        zip_reader_close(z);
        return NULL;
    }
    z->num_entries = (size_t)num_items;

    for (i = 0; i < num_items; i++) {
        PROPVARIANT pv;
        ZipEntry *e = &z->entries[i];

        PropVariantInit(&pv);
        if (SUCCEEDED(arc->lpVtbl->GetProperty(arc, i, Z7_KPID_Path, &pv)) &&
            pv.vt == VT_BSTR && pv.bstrVal) {
            e->path = _wcsdup(pv.bstrVal);
        }
        PropVariantClear(&pv);

        PropVariantInit(&pv);
        if (SUCCEEDED(arc->lpVtbl->GetProperty(arc, i, Z7_KPID_IsDir, &pv)) &&
            pv.vt == VT_BOOL && pv.boolVal != VARIANT_FALSE) {
            e->is_dir = 1;
        }
        PropVariantClear(&pv);

        PropVariantInit(&pv);
        if (SUCCEEDED(arc->lpVtbl->GetProperty(arc, i, Z7_KPID_Size, &pv))) {
            if (pv.vt == VT_UI8)      e->uncomp_size = pv.uhVal.QuadPart;
            else if (pv.vt == VT_UI4) e->uncomp_size = pv.ulVal;
            else if (pv.vt == VT_I8 && pv.hVal.QuadPart > 0) e->uncomp_size = (uint64_t)pv.hVal.QuadPart;
            else if (pv.vt == VT_I4 && pv.lVal > 0)          e->uncomp_size = (uint64_t)pv.lVal;
        }
        PropVariantClear(&pv);

        PropVariantInit(&pv);
        if (SUCCEEDED(arc->lpVtbl->GetProperty(arc, i, Z7_KPID_Encrypted, &pv)) &&
            pv.vt == VT_BOOL && pv.boolVal != VARIANT_FALSE) {
            e->is_encrypted = 1;
        }
        PropVariantClear(&pv);
    }

    {
        PROPVARIANT pv;
        PropVariantInit(&pv);
        if (SUCCEEDED(arc->lpVtbl->GetArchiveProperty(arc, Z7_KPID_Solid, &pv)) &&
            pv.vt == VT_BOOL && pv.boolVal != VARIANT_FALSE) {
            z->is_solid = 1;
        }
        PropVariantClear(&pv);
    }

    return z;
}

/* -------------------------------------------------------------------------
 * Optional dynamic UnRAR64.dll streaming backend for .rar / .cbr
 * Keeps an open RAR_OM_EXTRACT handle for sequential solid-RAR speed.
 * ------------------------------------------------------------------------- */

#define URAR_OM_LIST        0
#define URAR_OM_EXTRACT     1
#define URAR_SKIP           0
#define URAR_TEST           1
#define URAR_UCM_PROCDATA   1
#define URAR_RHDF_ENCRYPTED 0x04
#define URAR_RHDF_SOLID     0x10
#define URAR_RHDF_DIRECTORY 0x20

typedef int (CALLBACK *URAR_Callback_fn)(UINT msg, LPARAM UserData, LPARAM P1, LPARAM P2);

typedef struct URAR_OpenArchiveDataEx {
    char            *ArcName;
    wchar_t         *ArcNameW;
    unsigned int     OpenMode;
    unsigned int     OpenResult;
    char            *CmtBuf;
    unsigned int     CmtBufSize;
    unsigned int     CmtSize;
    unsigned int     CmtState;
    unsigned int     Flags;
    URAR_Callback_fn Callback;
    LPARAM           UserData;
    unsigned int     OpFlags;
    wchar_t         *CmtBufW;
    unsigned int     Reserved[25];
} URAR_OpenArchiveDataEx;

typedef struct URAR_HeaderDataEx {
    char         ArcName[1024];
    wchar_t      ArcNameW[1024];
    char         FileName[1024];
    wchar_t      FileNameW[1024];
    unsigned int Flags;
    unsigned int PackSize;
    unsigned int PackSizeHigh;
    unsigned int UnpSize;
    unsigned int UnpSizeHigh;
    unsigned int HostOS;
    unsigned int FileCRC;
    unsigned int FileTime;
    unsigned int UnpVer;
    unsigned int Method;
    unsigned int FileAttr;
    char        *CmtBuf;
    unsigned int CmtBufSize;
    unsigned int CmtSize;
    unsigned int CmtState;
    unsigned int DictSize;
    unsigned int HashType;
    char         Hash[32];
    unsigned int RedirType;
    wchar_t     *RedirName;
    unsigned int RedirNameSize;
    unsigned int DirTarget;
    unsigned int MtimeLow;
    unsigned int MtimeHigh;
    unsigned int CtimeLow;
    unsigned int CtimeHigh;
    unsigned int AtimeLow;
    unsigned int AtimeHigh;
    wchar_t     *ArcNameEx;
    unsigned int ArcNameExSize;
    wchar_t     *FileNameEx;
    unsigned int FileNameExSize;
    unsigned int Reserved[982];
} URAR_HeaderDataEx;

typedef HANDLE (WINAPI *URAR_OpenArchiveEx_fn)(URAR_OpenArchiveDataEx *);
typedef int    (WINAPI *URAR_CloseArchive_fn)(HANDLE);
typedef int    (WINAPI *URAR_ReadHeaderEx_fn)(HANDLE, URAR_HeaderDataEx *);
typedef int    (WINAPI *URAR_ProcessFileW_fn)(HANDLE, int, wchar_t *, wchar_t *);
typedef void   (WINAPI *URAR_SetCallback_fn)(HANDLE, URAR_Callback_fn, LPARAM);

static HMODULE              g_urar_mod        = NULL;
static URAR_OpenArchiveEx_fn g_urar_open      = NULL;
static URAR_CloseArchive_fn  g_urar_close     = NULL;
static URAR_ReadHeaderEx_fn  g_urar_read_hdr  = NULL;
static URAR_ProcessFileW_fn  g_urar_proc_w    = NULL;
static URAR_SetCallback_fn   g_urar_set_cb    = NULL;

static HMODULE unrar_load_dll(void)
{
    wchar_t exe_dir[MAX_PATH * 2];
    wchar_t cand[MAX_PATH * 2];
    wchar_t *slash;
    HMODULE m = NULL;

    if (g_z7_extra_dir[0]) {
        size_t len = wcslen(g_z7_extra_dir);
        _snwprintf(cand, MAX_PATH * 2 - 1, L"%ls%lsUnRAR64.dll",
            g_z7_extra_dir,
            (len > 0 && g_z7_extra_dir[len - 1] != L'\\' && g_z7_extra_dir[len - 1] != L'/') ? L"\\" : L"");
        cand[MAX_PATH * 2 - 1] = L'\0';
        m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (m) return m;
    }

    if (g_z7_custom_dir[0]) {
        size_t len = wcslen(g_z7_custom_dir);
        _snwprintf(cand, MAX_PATH * 2 - 1, L"%ls%lsUnRAR64.dll",
            g_z7_custom_dir,
            (len > 0 && g_z7_custom_dir[len - 1] != L'\\' && g_z7_custom_dir[len - 1] != L'/') ? L"\\" : L"");
        cand[MAX_PATH * 2 - 1] = L'\0';
        m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (m) return m;
    }

    if (GetModuleFileNameW(NULL, exe_dir, MAX_PATH * 2) > 0) {
        slash = wcsrchr(exe_dir, L'\\');
        if (slash) {
            *(slash + 1) = L'\0';
            _snwprintf(cand, MAX_PATH * 2 - 1, L"%lsUnRAR64.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;

            _snwprintf(cand, MAX_PATH * 2 - 1, L"%lsplugins\\UnRAR64.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;

            _snwprintf(cand, MAX_PATH * 2 - 1, L"%lsspi\\UnRAR64.dll", exe_dir);
            cand[MAX_PATH * 2 - 1] = L'\0';
            m = LoadLibraryExW(cand, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) return m;
        }
    }
    return LoadLibraryExW(L"UnRAR64.dll", NULL, 0x00000200u | 0x00000800u);
}

static int unrar_ensure_loaded(void)
{
    if (InterlockedCompareExchange(&g_urar_init_state, 0, 0) == 2)
        return g_urar_ready;
    if (InterlockedCompareExchange(&g_urar_init_state, 1, 0) != 0) {
        while (InterlockedCompareExchange(&g_urar_init_state, 0, 0) != 2)
            Sleep(1);
        return g_urar_ready;
    }
    g_urar_mod = unrar_load_dll();
    if (g_urar_mod) {
        g_urar_open     = (URAR_OpenArchiveEx_fn)GetProcAddress(g_urar_mod, "RAROpenArchiveEx");
        g_urar_close    = (URAR_CloseArchive_fn)GetProcAddress(g_urar_mod, "RARCloseArchive");
        g_urar_read_hdr = (URAR_ReadHeaderEx_fn)GetProcAddress(g_urar_mod, "RARReadHeaderEx");
        g_urar_proc_w   = (URAR_ProcessFileW_fn)GetProcAddress(g_urar_mod, "RARProcessFileW");
        g_urar_set_cb   = (URAR_SetCallback_fn)GetProcAddress(g_urar_mod, "RARSetCallback");
        g_urar_ready    = (g_urar_open && g_urar_close && g_urar_read_hdr && g_urar_proc_w && g_urar_set_cb) ? 1 : 0;
    }
    InterlockedExchange(&g_urar_init_state, 2);
    return g_urar_ready;
}

typedef struct UnrarMemCtx {
    uint8_t *buf;
    size_t   size;
    size_t   cap;
    size_t   max_bytes;
    int      overflow;
} UnrarMemCtx;

static int CALLBACK unrar_mem_cb(UINT msg, LPARAM user_data, LPARAM p1, LPARAM p2)
{
    UnrarMemCtx *ctx = (UnrarMemCtx *)user_data;
    if (msg == URAR_UCM_PROCDATA && ctx && p1 && p2 > 0) {
        size_t n = (size_t)p2;
        if (ctx->size + n > ctx->max_bytes) {
            ctx->overflow = 1;
            return -1;
        }
        if (ctx->size + n > ctx->cap) {
            size_t nc = ctx->cap ? ctx->cap * 2 : 65536;
            uint8_t *nb;
            while (nc < ctx->size + n) nc *= 2;
            if (nc > ctx->max_bytes) nc = ctx->max_bytes;
            nb = (uint8_t *)realloc(ctx->buf, nc);
            if (!nb) {
                ctx->overflow = 1;
                return -1;
            }
            ctx->buf = nb;
            ctx->cap = nc;
        }
        memcpy(ctx->buf + ctx->size, (const void *)p1, n);
        ctx->size += n;
        return 1;
    }
    return -1; /* cancel password/volume prompts */
}

static int is_rar_ext_w(const wchar_t *path)
{
    const wchar_t *dot = path ? wcsrchr(path, L'.') : NULL;
    if (!dot) return 0;
    return (_wcsicmp(dot, L".rar") == 0 || _wcsicmp(dot, L".cbr") == 0);
}

static ZipArchive *zip_reader_open_unrar(const wchar_t *path)
{
    URAR_OpenArchiveDataEx oad;
    URAR_HeaderDataEx *hdr;
    HANDLE h;
    ZipArchive *z;
    size_t cap = 64;

    if (!path || !path[0] || !is_rar_ext_w(path))
        return NULL;
    if (!unrar_ensure_loaded())
        return NULL;

    memset(&oad, 0, sizeof(oad));
    oad.ArcNameW = (wchar_t *)path;
    oad.OpenMode = URAR_OM_LIST;
    h = g_urar_open(&oad);
    if (!h || oad.OpenResult != 0) {
        if (h) g_urar_close(h);
        return NULL;
    }

    hdr = (URAR_HeaderDataEx *)calloc(1, sizeof(URAR_HeaderDataEx));
    z = (ZipArchive *)calloc(1, sizeof(ZipArchive));
    if (!hdr || !z) {
        free(hdr);
        free(z);
        g_urar_close(h);
        return NULL;
    }

    InitializeCriticalSection(&z->cs);
    z->hFile = INVALID_HANDLE_VALUE;
    z->is_unrar = 1;
    z->is_solid = (oad.Flags & 0x0008u) ? 1 : 0;
    wcsncpy(z->arc_path, path, MAX_PATH * 2 - 1);
    z->arc_path[MAX_PATH * 2 - 1] = L'\0';
    z->entries = (ZipEntry *)calloc(cap, sizeof(ZipEntry));
    if (!z->entries) {
        free(hdr);
        g_urar_close(h);
        zip_reader_close(z);
        return NULL;
    }

    while (g_urar_read_hdr(h, hdr) == 0) {
        ZipEntry *e;
        if (z->num_entries >= cap) {
            size_t nc = cap * 2;
            ZipEntry *ne = (ZipEntry *)realloc(z->entries, nc * sizeof(ZipEntry));
            if (!ne) break;
            memset(ne + cap, 0, (nc - cap) * sizeof(ZipEntry));
            z->entries = ne;
            cap = nc;
        }
        e = &z->entries[z->num_entries++];
        e->path = _wcsdup(hdr->FileNameW);
        e->comp_size = ((uint64_t)hdr->PackSizeHigh << 32) | (uint64_t)hdr->PackSize;
        e->uncomp_size = ((uint64_t)hdr->UnpSizeHigh << 32) | (uint64_t)hdr->UnpSize;
        e->is_dir = (hdr->Flags & URAR_RHDF_DIRECTORY) ? 1 : 0;
        e->is_encrypted = (hdr->Flags & URAR_RHDF_ENCRYPTED) ? 1 : 0;
        if (hdr->Flags & URAR_RHDF_SOLID)
            z->is_solid = 1;
        if (g_urar_proc_w(h, URAR_SKIP, NULL, NULL) != 0)
            break;
    }

    free(hdr);
    g_urar_close(h);

    if (z->num_entries == 0) {
        zip_reader_close(z);
        return NULL;
    }
    return z;
}

static int is_pdf_ext_w(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return 0;
    return (_wcsicmp(dot, L".pdf") == 0);
}

static ZipArchive *zip_reader_open_pdf(const wchar_t *path)
{
    PdfArchive *pdf = pdf_reader_open(path);
    ZipArchive *z;
    size_t n, i;

    if (!pdf) return NULL;
    n = pdf_reader_count(pdf);
    if (n == 0) {
        pdf_reader_close(pdf);
        return NULL;
    }

    z = (ZipArchive *)calloc(1, sizeof(ZipArchive));
    if (!z) {
        pdf_reader_close(pdf);
        return NULL;
    }
    InitializeCriticalSection(&z->cs);
    z->hFile = INVALID_HANDLE_VALUE;
    z->pdf_arc = pdf;
    wcsncpy(z->arc_path, path, MAX_PATH * 2 - 1);
    z->arc_path[MAX_PATH * 2 - 1] = L'\0';

    z->entries = (ZipEntry *)calloc(n, sizeof(ZipEntry));
    if (!z->entries) {
        zip_reader_close(z);
        return NULL;
    }
    z->num_entries = n;
    for (i = 0; i < n; i++) {
        const wchar_t *nm = pdf_reader_entry_name(pdf, i);
        z->entries[i].path = nm ? _wcsdup(nm) : NULL;
        z->entries[i].uncomp_size = pdf_reader_entry_size(pdf, i);
        z->entries[i].comp_size = z->entries[i].uncomp_size;
    }
    return z;
}

ZipArchive *zip_reader_open(const wchar_t *path)
{
    ZipArchive *z;
    if (is_pdf_ext_w(path)) {
        return zip_reader_open_pdf(path);
    }
    if (is_rar_ext_w(path)) {
        z = zip_reader_open_unrar(path);
        if (z) return z;
        return zip_reader_open_7z(path);
    }
    z = zip_reader_open_native(path);
    if (z) {
        /* If ZIP uses unsupported compression (e.g. Deflate64/LZMA), try 7z.dll */
        size_t i;
        int has_unsupported = 0;
        for (i = 0; i < z->num_entries; i++) {
            const ZipEntry *e = &z->entries[i];
            if (!e->is_dir && !e->is_encrypted && e->method != 0 && e->method != 8) {
                has_unsupported = 1;
                break;
            }
        }
        if (has_unsupported) {
            ZipArchive *z7 = zip_reader_open_7z(path);
            if (z7) {
                zip_reader_close(z);
                return z7;
            }
        }
        return z;
    }
    return zip_reader_open_7z(path);
}

void zip_reader_close(ZipArchive *z)
{
    size_t i;
    int c;
    if (!z) return;
    for (c = 0; c < Z7_CACHE_SLOTS; c++) {
        free(z->z7_cache[c].data);
        z->z7_cache[c].data = NULL;
    }
    if (z->entries) {
        for (i = 0; i < z->num_entries; i++)
            free(z->entries[i].path);
        free(z->entries);
    }
    if (z->pdf_arc) {
        pdf_reader_close(z->pdf_arc);
        z->pdf_arc = NULL;
    }
    if (z->unrar_stream && g_urar_close) {
        g_urar_close(z->unrar_stream);
        z->unrar_stream = NULL;
    }
    if (z->z7_arc) {
        z->z7_arc->lpVtbl->Close(z->z7_arc);
        z->z7_arc->lpVtbl->Release(z->z7_arc);
    }
    if (z->z7_stream) {
        Z7InStream_Release(z->z7_stream);
    }
    if (z->hFile != INVALID_HANDLE_VALUE)
        CloseHandle(z->hFile);
    DeleteCriticalSection(&z->cs);
    free(z);
}

size_t zip_reader_count(const ZipArchive *z)
{
    return z ? z->num_entries : 0;
}

const ZipEntry *zip_reader_get(const ZipArchive *z, size_t index)
{
    if (!z || index >= z->num_entries) return NULL;
    return &z->entries[index];
}

int zip_reader_is_7z(const ZipArchive *z)
{
    return (z && (z->is_7z || z->is_unrar)) ? 1 : 0;
}

int zip_reader_extract(
    ZipArchive *z,
    size_t index,
    size_t max_bytes,
    uint8_t **out_buf,
    size_t *out_size)
{
    const ZipEntry *e;
    uint8_t lhdr[30];
    uint16_t lfname_len, lextra_len;
    uint64_t data_off;
    uint8_t *raw = NULL;
    size_t raw_size;

    if (!z || index >= z->num_entries || !out_buf || !out_size)
        return 0;
    *out_buf = NULL;
    *out_size = 0;

    e = &z->entries[index];
    if (e->is_dir || e->is_encrypted) return 0;

    if (z->pdf_arc) {
        return pdf_reader_extract(z->pdf_arc, index, max_bytes, out_buf, out_size);
    }

    if (e->uncomp_size > (uint64_t)max_bytes) return 0;

    if (z->is_unrar) {
        int slot, ok = 0;
        URAR_HeaderDataEx *hdr;

        EnterCriticalSection(&z->cs);

        slot = z7_cache_find_locked(z, index);
        if (slot >= 0) {
            uint8_t *copy = (uint8_t *)malloc(z->z7_cache[slot].size);
            if (copy) {
                memcpy(copy, z->z7_cache[slot].data, z->z7_cache[slot].size);
                z->z7_cache[slot].stamp = ++z->z7_cache_clock;
                *out_buf = copy;
                *out_size = z->z7_cache[slot].size;
                ok = 1;
            }
            LeaveCriticalSection(&z->cs);
            return ok;
        }

        if (!z->unrar_stream || z->unrar_stream_pos > index) {
            URAR_OpenArchiveDataEx oad;
            if (z->unrar_stream) {
                g_urar_close(z->unrar_stream);
                z->unrar_stream = NULL;
            }
            memset(&oad, 0, sizeof(oad));
            oad.ArcNameW = z->arc_path;
            oad.OpenMode = URAR_OM_EXTRACT;
            z->unrar_stream = g_urar_open(&oad);
            z->unrar_stream_pos = 0;
            if (!z->unrar_stream || oad.OpenResult != 0) {
                if (z->unrar_stream) {
                    g_urar_close(z->unrar_stream);
                    z->unrar_stream = NULL;
                }
                LeaveCriticalSection(&z->cs);
                return 0;
            }
        }

        hdr = (URAR_HeaderDataEx *)calloc(1, sizeof(URAR_HeaderDataEx));
        if (hdr) {
            while (z->unrar_stream_pos <= index) {
                size_t cur = z->unrar_stream_pos;
                if (g_urar_read_hdr(z->unrar_stream, hdr) != 0) {
                    g_urar_close(z->unrar_stream);
                    z->unrar_stream = NULL;
                    z->unrar_stream_pos = 0;
                    break;
                }
                z->unrar_stream_pos++;

                if (cur < index) {
                    if (g_urar_proc_w(z->unrar_stream, URAR_SKIP, NULL, NULL) != 0) {
                        g_urar_close(z->unrar_stream);
                        z->unrar_stream = NULL;
                        z->unrar_stream_pos = 0;
                        break;
                    }
                } else {
                    UnrarMemCtx ctx;
                    int pret;
                    memset(&ctx, 0, sizeof(ctx));
                    ctx.max_bytes = max_bytes;
                    if (e->uncomp_size > 0 && e->uncomp_size <= max_bytes) {
                        ctx.buf = (uint8_t *)malloc((size_t)e->uncomp_size);
                        if (ctx.buf) ctx.cap = (size_t)e->uncomp_size;
                    }
                    g_urar_set_cb(z->unrar_stream, unrar_mem_cb, (LPARAM)&ctx);
                    pret = g_urar_proc_w(z->unrar_stream, URAR_TEST, NULL, NULL);
                    g_urar_set_cb(z->unrar_stream, NULL, 0);
                    if (pret == 0 && !ctx.overflow && ctx.buf && ctx.size > 0) {
                        uint8_t *copy = (uint8_t *)malloc(ctx.size);
                        if (copy) {
                            memcpy(copy, ctx.buf, ctx.size);
                            *out_buf = copy;
                            *out_size = ctx.size;
                            ok = 1;
                        }
                        z7_cache_put_locked(z, index, ctx.buf, ctx.size);
                    } else {
                        free(ctx.buf);
                        if (pret != 0) {
                            g_urar_close(z->unrar_stream);
                            z->unrar_stream = NULL;
                            z->unrar_stream_pos = 0;
                        }
                    }
                    break;
                }
            }
            free(hdr);
        }

        LeaveCriticalSection(&z->cs);
        return ok;
    }

    if (z->is_7z) {
        Z7BatchItem items[Z7_BATCH_MAX];
        uint32_t indices[Z7_BATCH_MAX];
        Z7ExtractCb cb;
        int batch_cnt = 0;
        int max_batch = z->is_solid ? 24 : 8;
        uint64_t batch_budget = z->is_solid ? (48ULL * 1024ULL * 1024ULL) : (24ULL * 1024ULL * 1024ULL);
        uint64_t batch_bytes = 0;
        size_t scan;
        int slot, i, ok = 0;
        HRESULT hr;

        if (!z->z7_arc) return 0;

        EnterCriticalSection(&z->cs);

        /* Fast path: serve from decompressed RAM cache */
        slot = z7_cache_find_locked(z, index);
        if (slot >= 0) {
            uint8_t *copy = (uint8_t *)malloc(z->z7_cache[slot].size);
            if (copy) {
                memcpy(copy, z->z7_cache[slot].data, z->z7_cache[slot].size);
                z->z7_cache[slot].stamp = ++z->z7_cache_clock;
                *out_buf = copy;
                *out_size = z->z7_cache[slot].size;
                ok = 1;
            }
            LeaveCriticalSection(&z->cs);
            return ok;
        }

        /* Batch-extract requested item + following uncached items in one pass */
        memset(items, 0, sizeof(items));
        for (scan = index; scan < z->num_entries && batch_cnt < max_batch; scan++) {
            const ZipEntry *se = &z->entries[scan];
            if (se->is_dir || se->is_encrypted) continue;
            if (se->uncomp_size > (uint64_t)max_bytes) continue;
            if (scan != index) {
                if (z7_cache_find_locked(z, scan) >= 0) continue;
                if (batch_bytes + se->uncomp_size > batch_budget) break;
            }
            indices[batch_cnt] = (uint32_t)scan;
            items[batch_cnt].index = (uint32_t)scan;
            items[batch_cnt].op_res = -1;
            batch_bytes += (se->uncomp_size > 0) ? se->uncomp_size : (1024ULL * 1024ULL);
            batch_cnt++;
        }

        memset(&cb, 0, sizeof(cb));
        cb.lpVtbl = &g_z7_extractcb_vtbl;
        cb.ref_count = 1;
        cb.items = items;
        cb.count = batch_cnt;
        cb.cur_slot = -1;
        cb.max_bytes = max_bytes;

        hr = z->z7_arc->lpVtbl->Extract(z->z7_arc, indices, (uint32_t)batch_cnt, 0, &cb);
        (void)hr;

        for (i = 0; i < batch_cnt; i++) {
            Z7MemOut *ms = items[i].stream;
            if (!ms) continue;
            if (items[i].got_stream && items[i].op_res == Z7_OPRES_OK &&
                !ms->overflow && ms->buf && ms->size > 0) {
                if (items[i].index == (uint32_t)index) {
                    /* Return a copy to caller and keep original in cache */
                    uint8_t *copy = (uint8_t *)malloc(ms->size);
                    if (copy) {
                        memcpy(copy, ms->buf, ms->size);
                        *out_buf = copy;
                        *out_size = ms->size;
                        ok = 1;
                    }
                }
                z7_cache_put_locked(z, (size_t)items[i].index, ms->buf, ms->size);
                ms->buf = NULL;
                ms->size = 0;
            }
            Z7MemOut_Release(ms);
        }

        LeaveCriticalSection(&z->cs);
        return ok;
    }

    if (e->uncomp_size == 0) return 0;
    if (e->method != 0 && e->method != 8) return 0;

    raw_size = (e->method == 0) ? (size_t)e->uncomp_size : (size_t)e->comp_size;
    if (raw_size == 0 || raw_size > max_bytes + 65536u) return 0;

    raw = (uint8_t *)malloc(raw_size);
    if (!raw) return 0;

    EnterCriticalSection(&z->cs);
    if (!zip_read_at_locked(z, e->local_hdr_offset, lhdr, 30) ||
        rd32(lhdr) != 0x04034b50u) {
        LeaveCriticalSection(&z->cs);
        free(raw);
        return 0;
    }
    lfname_len = rd16(lhdr + 26);
    lextra_len = rd16(lhdr + 28);
    data_off = e->local_hdr_offset + 30ULL + (uint64_t)lfname_len + (uint64_t)lextra_len;
    if (!zip_read_at_locked(z, data_off, raw, raw_size)) {
        LeaveCriticalSection(&z->cs);
        free(raw);
        return 0;
    }
    LeaveCriticalSection(&z->cs);

    if (e->method == 0) {
        *out_buf = raw;
        *out_size = raw_size;
        return 1;
    } else {
        uint8_t *out = (uint8_t *)malloc((size_t)e->uncomp_size);
        size_t actual = 0;
        if (!out) {
            free(raw);
            return 0;
        }
        if (!raw_inflate(raw, raw_size, out, (size_t)e->uncomp_size, &actual) || actual == 0) {
            free(raw);
            free(out);
            return 0;
        }
        free(raw);
        *out_buf = out;
        *out_size = actual;
        return 1;
    }
}
