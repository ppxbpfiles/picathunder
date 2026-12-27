#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <stdio.h>

#include "migemo_search.h"

/* -------------------------------------------------------------------------
 * Dynamic C/Migemo DLL loader (migemo.DLL next to executable)
 * ------------------------------------------------------------------------- */

typedef void *(__cdecl *pfn_migemo_open)(const char *dict);
typedef void  (__cdecl *pfn_migemo_close)(void *obj);
typedef unsigned char *(__cdecl *pfn_migemo_query)(void *obj, const unsigned char *query);
typedef void  (__cdecl *pfn_migemo_release)(void *obj, unsigned char *str);
typedef int   (__cdecl *pfn_migemo_is_enable)(void *obj);

static HMODULE              g_migemo_dll   = NULL;
static void                *g_migemo_obj   = NULL;
static UINT                 g_migemo_cp    = CP_UTF8;
static pfn_migemo_open      g_fn_open      = NULL;
static pfn_migemo_close     g_fn_close     = NULL;
static pfn_migemo_query     g_fn_query     = NULL;
static pfn_migemo_release   g_fn_release   = NULL;
static pfn_migemo_is_enable g_fn_is_enable = NULL;
static int                  g_migemo_inited = 0;
static wchar_t              g_migemo_extra_dir[MAX_PATH * 2] = L"";

void migemo_search_set_extra_dir(const wchar_t *dir)
{
    if (dir && dir[0]) {
        size_t len;
        wcsncpy(g_migemo_extra_dir, dir, MAX_PATH * 2 - 2);
        g_migemo_extra_dir[MAX_PATH * 2 - 2] = L'\0';
        len = wcslen(g_migemo_extra_dir);
        if (len > 0 && g_migemo_extra_dir[len - 1] != L'\\' && g_migemo_extra_dir[len - 1] != L'/') {
            g_migemo_extra_dir[len] = L'\\';
            g_migemo_extra_dir[len + 1] = L'\0';
        }
    } else {
        g_migemo_extra_dir[0] = L'\0';
    }
    if (!g_migemo_obj)
        g_migemo_inited = 0;
}

static void get_exe_dir_w(wchar_t *out, DWORD cap)
{
    DWORD len = GetModuleFileNameW(NULL, out, cap);
    if (len == 0 || len >= cap) { out[0] = L'\0'; return; }
    while (len > 0 && out[len - 1] != L'\\' && out[len - 1] != L'/') len--;
    out[len] = L'\0';
}

void migemo_search_init(void)
{
    wchar_t dir[MAX_PATH * 2];
    wchar_t dll_path[MAX_PATH * 2];
    const wchar_t *search_dirs[2];
    int n_dirs = 0, di;
    static const wchar_t *dict_rel[4] = {
        L"dict\\UTF-8\\migemo-dict",
        L"dict\\utf-8\\migemo-dict",
        L"dict\\migemo-dict",
        L"dict\\cp932\\migemo-dict"
    };
    static const UINT dict_cp[4] = { CP_UTF8, CP_UTF8, CP_UTF8, 932 };

    if (g_migemo_inited) return;
    g_migemo_inited = 1;

    if (g_migemo_extra_dir[0])
        search_dirs[n_dirs++] = g_migemo_extra_dir;
    get_exe_dir_w(dir, MAX_PATH * 2);
    if (dir[0])
        search_dirs[n_dirs++] = dir;
    if (n_dirs == 0) return;

    for (di = 0; di < n_dirs && !g_migemo_dll; di++) {
        _snwprintf(dll_path, MAX_PATH * 2 - 1, L"%lsmigemo.DLL", search_dirs[di]);
        dll_path[MAX_PATH * 2 - 1] = L'\0';
        g_migemo_dll = LoadLibraryW(dll_path);
        if (!g_migemo_dll) {
            _snwprintf(dll_path, MAX_PATH * 2 - 1, L"%lsmigemo.dll", search_dirs[di]);
            dll_path[MAX_PATH * 2 - 1] = L'\0';
            g_migemo_dll = LoadLibraryW(dll_path);
        }
    }
    if (!g_migemo_dll) return;

    g_fn_open      = (pfn_migemo_open)GetProcAddress(g_migemo_dll, "migemo_open");
    g_fn_close     = (pfn_migemo_close)GetProcAddress(g_migemo_dll, "migemo_close");
    g_fn_query     = (pfn_migemo_query)GetProcAddress(g_migemo_dll, "migemo_query");
    g_fn_release   = (pfn_migemo_release)GetProcAddress(g_migemo_dll, "migemo_release");
    g_fn_is_enable = (pfn_migemo_is_enable)GetProcAddress(g_migemo_dll, "migemo_is_enable");

    if (!g_fn_open || !g_fn_close || !g_fn_query || !g_fn_release) {
        FreeLibrary(g_migemo_dll);
        g_migemo_dll = NULL;
        return;
    }

    for (di = 0; di < n_dirs && !g_migemo_obj; di++) {
        for (int i = 0; i < 4; i++) {
            wchar_t dpath_w[MAX_PATH * 2];
            char dpath_a[MAX_PATH * 4];
            _snwprintf(dpath_w, MAX_PATH * 2 - 1, L"%ls%ls", search_dirs[di], dict_rel[i]);
            dpath_w[MAX_PATH * 2 - 1] = L'\0';
            if (GetFileAttributesW(dpath_w) == INVALID_FILE_ATTRIBUTES)
                continue;
            if (WideCharToMultiByte(CP_ACP, 0, dpath_w, -1, dpath_a, sizeof(dpath_a), NULL, NULL) > 0) {
                void *obj = g_fn_open(dpath_a);
                if (obj) {
                    if (!g_fn_is_enable || g_fn_is_enable(obj)) {
                        g_migemo_obj = obj;
                        g_migemo_cp = dict_cp[i];
                        break;
                    }
                    g_fn_close(obj);
                }
            }
        }
    }
}

void migemo_search_shutdown(void)
{
    if (g_migemo_obj && g_fn_close) {
        g_fn_close(g_migemo_obj);
        g_migemo_obj = NULL;
    }
    if (g_migemo_dll) {
        FreeLibrary(g_migemo_dll);
        g_migemo_dll = NULL;
    }
    g_migemo_inited = 0;
}

int migemo_search_has_dll(void)
{
    return (g_migemo_obj != NULL) ? 1 : 0;
}

/* -------------------------------------------------------------------------
 * Lightweight UTF-16 Regex AST for C/Migemo patterns: (), |, [], \x, literals
 * ------------------------------------------------------------------------- */

enum {
    RX_LIT   = 0,
    RX_CLASS = 1,
    RX_SEQ   = 2,
    RX_ALT   = 3
};

typedef struct RxRange {
    wchar_t lo;
    wchar_t hi;
} RxRange;

typedef struct RxNode {
    int             type;
    wchar_t         ch;       /* RX_LIT (lowercased) */
    int             neg;      /* RX_CLASS */
    RxRange        *ranges;
    int             range_cnt;
    struct RxNode **kids;     /* RX_SEQ / RX_ALT */
    int             kid_cnt;
    int             kid_cap;
} RxNode;

static RxNode *rx_new(int type)
{
    RxNode *n = (RxNode *)calloc(1, sizeof(RxNode));
    if (n) n->type = type;
    return n;
}

static void rx_free(RxNode *n)
{
    if (!n) return;
    free(n->ranges);
    for (int i = 0; i < n->kid_cnt; i++)
        rx_free(n->kids[i]);
    free(n->kids);
    free(n);
}

static void rx_add_kid(RxNode *p, RxNode *k)
{
    if (!p || !k) return;
    if (p->kid_cnt >= p->kid_cap) {
        int nc = p->kid_cap ? p->kid_cap * 2 : 4;
        RxNode **nk = (RxNode **)realloc(p->kids, (size_t)nc * sizeof(RxNode *));
        if (!nk) { rx_free(k); return; }
        p->kids = nk;
        p->kid_cap = nc;
    }
    p->kids[p->kid_cnt++] = k;
}

typedef struct RxParser {
    const wchar_t *p;
} RxParser;

static RxNode *rx_parse_alt(RxParser *ps);

static wchar_t rx_norm_ch(wchar_t c)
{
    if (c >= L'A' && c <= L'Z') return (wchar_t)(c - L'A' + L'a');
    return c;
}

static RxNode *rx_parse_class(RxParser *ps)
{
    RxNode *n = rx_new(RX_CLASS);
    int cap = 8;
    if (!n) return NULL;
    n->ranges = (RxRange *)malloc((size_t)cap * sizeof(RxRange));
    if (!n->ranges) { rx_free(n); return NULL; }
    if (*ps->p == L'^') { n->neg = 1; ps->p++; }
    while (*ps->p && *ps->p != L']') {
        wchar_t c1 = *ps->p++;
        wchar_t c2 = c1;
        if (c1 == L'\\' && *ps->p) c1 = c2 = *ps->p++;
        if (ps->p[0] == L'-' && ps->p[1] && ps->p[1] != L']') {
            ps->p++;
            c2 = *ps->p++;
            if (c2 == L'\\' && *ps->p) c2 = *ps->p++;
        }
        if (n->range_cnt >= cap) {
            cap *= 2;
            RxRange *nr = (RxRange *)realloc(n->ranges, (size_t)cap * sizeof(RxRange));
            if (!nr) break;
            n->ranges = nr;
        }
        n->ranges[n->range_cnt].lo = rx_norm_ch(c1);
        n->ranges[n->range_cnt].hi = rx_norm_ch(c2);
        n->range_cnt++;
    }
    if (*ps->p == L']') ps->p++;
    return n;
}

static RxNode *rx_parse_atom(RxParser *ps)
{
    wchar_t c = *ps->p;
    if (!c || c == L')' || c == L'|') return NULL;
    if (c == L'(') {
        RxNode *inner;
        ps->p++;
        if (ps->p[0] == L'?' && ps->p[1] == L':') ps->p += 2;
        inner = rx_parse_alt(ps);
        if (*ps->p == L')') ps->p++;
        return inner;
    }
    if (c == L'[') {
        ps->p++;
        return rx_parse_class(ps);
    }
    if (c == L'\\') {
        ps->p++;
        if (*ps->p) c = *ps->p++;
        RxNode *lit = rx_new(RX_LIT);
        if (lit) lit->ch = rx_norm_ch(c);
        return lit;
    }
    ps->p++;
    {
        RxNode *lit = rx_new(RX_LIT);
        if (lit) lit->ch = rx_norm_ch(c);
        return lit;
    }
}

static RxNode *rx_parse_seq(RxParser *ps)
{
    RxNode *seq = rx_new(RX_SEQ);
    if (!seq) return NULL;
    while (*ps->p && *ps->p != L')' && *ps->p != L'|') {
        RxNode *a = rx_parse_atom(ps);
        if (!a) break;
        /* Ignore trailing quantifiers if any */
        while (*ps->p == L'*' || *ps->p == L'+' || *ps->p == L'?') ps->p++;
        rx_add_kid(seq, a);
    }
    if (seq->kid_cnt == 1) {
        RxNode *only = seq->kids[0];
        seq->kid_cnt = 0;
        rx_free(seq);
        return only;
    }
    return seq;
}

static RxNode *rx_parse_alt(RxParser *ps)
{
    RxNode *first = rx_parse_seq(ps);
    if (*ps->p != L'|') return first;
    RxNode *alt = rx_new(RX_ALT);
    if (!alt) { rx_free(first); return NULL; }
    rx_add_kid(alt, first);
    while (*ps->p == L'|') {
        ps->p++;
        rx_add_kid(alt, rx_parse_seq(ps));
    }
    return alt;
}

/* Match AST at exact position s; returns pointer after match or NULL */
static const wchar_t *rx_match_at(const RxNode *n, const wchar_t *s)
{
    if (!n) return s;
    switch (n->type) {
    case RX_LIT:
        if (!*s) return NULL;
        return (rx_norm_ch(*s) == n->ch) ? (s + 1) : NULL;
    case RX_CLASS: {
        wchar_t c;
        int hit = 0;
        if (!*s) return NULL;
        c = rx_norm_ch(*s);
        for (int i = 0; i < n->range_cnt; i++) {
            if (c >= n->ranges[i].lo && c <= n->ranges[i].hi) { hit = 1; break; }
        }
        if (n->neg) hit = !hit;
        return hit ? (s + 1) : NULL;
    }
    case RX_SEQ: {
        const wchar_t *cur = s;
        for (int i = 0; i < n->kid_cnt; i++) {
            cur = rx_match_at(n->kids[i], cur);
            if (!cur) return NULL;
        }
        return cur;
    }
    case RX_ALT:
        for (int i = 0; i < n->kid_cnt; i++) {
            const wchar_t *end = rx_match_at(n->kids[i], s);
            if (end) return end;
        }
        return NULL;
    }
    return NULL;
}

static int rx_search(const RxNode *root, const wchar_t *text)
{
    if (!root) return 1;
    for (const wchar_t *p = text; *p; p++) {
        if (rx_match_at(root, p) != NULL)
            return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Built-in Romaji -> Hiragana/Katakana fallback (when migemo.DLL is absent)
 * ------------------------------------------------------------------------- */

typedef struct RomaMap {
    const char *r;
    const wchar_t *hira;
} RomaMap;

static const RomaMap g_roma_tbl[] = {
    {"sha", L"\u3057\u3083"}, {"shi", L"\u3057"}, {"shu", L"\u3057\u3085"}, {"sho", L"\u3057\u3087"},
    {"chi", L"\u3061"}, {"tsu", L"\u3064"}, {"cha", L"\u3061\u3083"}, {"chu", L"\u3061\u3085"}, {"cho", L"\u3061\u3087"},
    {"kya", L"\u304D\u3083"}, {"kyu", L"\u304D\u3085"}, {"kyo", L"\u304D\u3087"},
    {"nya", L"\u306B\u3083"}, {"nyu", L"\u306B\u3085"}, {"nyo", L"\u306B\u3087"},
    {"hya", L"\u3072\u3083"}, {"hyu", L"\u3072\u3085"}, {"hyo", L"\u3072\u3087"},
    {"mya", L"\u307F\u3083"}, {"myu", L"\u307F\u3085"}, {"myo", L"\u307F\u3087"},
    {"rya", L"\u308A\u3083"}, {"ryu", L"\u308A\u3085"}, {"ryo", L"\u308A\u3087"},
    {"gya", L"\u304E\u3083"}, {"gyu", L"\u304E\u3085"}, {"gyo", L"\u304E\u3087"},
    {"bya", L"\u3073\u3083"}, {"byu", L"\u3073\u3085"}, {"byo", L"\u3073\u3087"},
    {"pya", L"\u3074\u3083"}, {"pyu", L"\u3074\u3085"}, {"pyo", L"\u3074\u3087"},
    {"ka", L"\u304B"}, {"ki", L"\u304D"}, {"ku", L"\u304F"}, {"ke", L"\u3051"}, {"ko", L"\u3053"},
    {"sa", L"\u3055"}, {"si", L"\u3057"}, {"su", L"\u3059"}, {"se", L"\u305B"}, {"so", L"\u305D"},
    {"ta", L"\u305F"}, {"ti", L"\u3061"}, {"tu", L"\u3064"}, {"te", L"\u3066"}, {"to", L"\u3068"},
    {"na", L"\u306A"}, {"ni", L"\u306B"}, {"nu", L"\u306C"}, {"ne", L"\u306D"}, {"no", L"\u306E"},
    {"ha", L"\u306F"}, {"hi", L"\u3072"}, {"fu", L"\u3075"}, {"hu", L"\u3075"}, {"he", L"\u3078"}, {"ho", L"\u307B"},
    {"ma", L"\u307E"}, {"mi", L"\u307F"}, {"mu", L"\u3080"}, {"me", L"\u3081"}, {"mo", L"\u3082"},
    {"ya", L"\u3084"}, {"yu", L"\u3086"}, {"yo", L"\u3088"},
    {"ra", L"\u3089"}, {"ri", L"\u308A"}, {"ru", L"\u308B"}, {"re", L"\u308C"}, {"ro", L"\u308D"},
    {"wa", L"\u308F"}, {"wo", L"\u3092"}, {"nn", L"\u3093"},
    {"ga", L"\u304C"}, {"gi", L"\u304E"}, {"gu", L"\u3050"}, {"ge", L"\u3052"}, {"go", L"\u3054"},
    {"za", L"\u3056"}, {"ji", L"\u3058"}, {"zi", L"\u3058"}, {"zu", L"\u305A"}, {"ze", L"\u305C"}, {"zo", L"\u305E"},
    {"da", L"\u3060"}, {"di", L"\u3062"}, {"du", L"\u3065"}, {"de", L"\u3067"}, {"do", L"\u3069"},
    {"ba", L"\u3070"}, {"bi", L"\u3073"}, {"bu", L"\u3076"}, {"be", L"\u3079"}, {"bo", L"\u307C"},
    {"pa", L"\u3071"}, {"pi", L"\u3074"}, {"pu", L"\u3077"}, {"pe", L"\u307A"}, {"po", L"\u307D"},
    {"a", L"\u3042"}, {"i", L"\u3044"}, {"u", L"\u3046"}, {"e", L"\u3048"}, {"o", L"\u304A"},
    {"n", L"\u3093"}, {NULL, NULL}
};

static void romaji_to_kana(const wchar_t *q, wchar_t *hira, wchar_t *kata, size_t cap)
{
    size_t out = 0;
    const wchar_t *p = q;
    while (*p && out + 3 < cap) {
        int matched = 0;
        if (*p >= L'A' && *p <= L'z') {
            for (int i = 0; g_roma_tbl[i].r; i++) {
                size_t rlen = strlen(g_roma_tbl[i].r);
                int ok = 1;
                for (size_t k = 0; k < rlen; k++) {
                    if (!p[k] || rx_norm_ch(p[k]) != (wchar_t)g_roma_tbl[i].r[k]) { ok = 0; break; }
                }
                if (ok) {
                    const wchar_t *h = g_roma_tbl[i].hira;
                    while (*h && out + 1 < cap) {
                        hira[out] = *h;
                        kata[out] = (wchar_t)(*h + 0x60);
                        out++;
                        h++;
                    }
                    p += rlen;
                    matched = 1;
                    break;
                }
            }
        }
        if (!matched) {
            hira[out] = *p;
            kata[out] = *p;
            out++;
            p++;
        }
    }
    hira[out] = L'\0';
    kata[out] = L'\0';
}

static int substr_ci(const wchar_t *hay, const wchar_t *needle)
{
    size_t nlen;
    if (!needle || !needle[0]) return 1;
    nlen = wcslen(needle);
    for (const wchar_t *p = hay; *p; p++) {
        if (_wcsnicmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Public MigemoMatcher API
 * ------------------------------------------------------------------------- */

struct MigemoMatcher {
    wchar_t  raw[128];
    wchar_t  hira[128];
    wchar_t  kata[128];
    RxNode  *rx;
};

MigemoMatcher *migemo_matcher_compile(const wchar_t *query)
{
    MigemoMatcher *m = (MigemoMatcher *)calloc(1, sizeof(MigemoMatcher));
    if (!m) return NULL;
    if (!query || !query[0]) return m;

    wcsncpy(m->raw, query, 127);
    m->raw[127] = L'\0';
    romaji_to_kana(m->raw, m->hira, m->kata, 128);

    migemo_search_init();
    if (g_migemo_obj && g_fn_query && g_fn_release) {
        char q_mb[512];
        if (WideCharToMultiByte(g_migemo_cp, 0, m->raw, -1, q_mb, sizeof(q_mb), NULL, NULL) > 0) {
            unsigned char *pat = g_fn_query(g_migemo_obj, (const unsigned char *)q_mb);
            if (pat) {
                int wlen = MultiByteToWideChar(g_migemo_cp, 0, (const char *)pat, -1, NULL, 0);
                if (wlen > 0 && wlen < 65536) {
                    wchar_t *wpat = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
                    if (wpat) {
                        MultiByteToWideChar(g_migemo_cp, 0, (const char *)pat, -1, wpat, wlen);
                        RxParser ps = { wpat };
                        m->rx = rx_parse_alt(&ps);
                        free(wpat);
                    }
                }
                g_fn_release(g_migemo_obj, pat);
            }
        }
    }
    return m;
}

void migemo_matcher_free(MigemoMatcher *m)
{
    if (!m) return;
    rx_free(m->rx);
    free(m);
}

int migemo_matcher_match(const MigemoMatcher *m, const wchar_t *text)
{
    if (!m || !m->raw[0]) return 1;
    if (!text || !text[0]) return 0;
    if (substr_ci(text, m->raw)) return 1;
    if (m->rx && rx_search(m->rx, text)) return 1;
    if (m->hira[0] && substr_ci(text, m->hira)) return 1;
    if (m->kata[0] && substr_ci(text, m->kata)) return 1;
    return 0;
}
