#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "filer_mode.h"
#include "lang.h"
#include "img_cache.h"
#include "xmp_rating.h"
#include "migemo_search.h"
#include "zip_reader.h"

#define FILER_TOOLBAR_H 34
#define FILER_COLHDR_H  24
#define FILER_BOTBAR_H  50
#define FILER_ROW_H     24

/* -------------------------------------------------------------------------
 * Helpers: extension checks, wildcard match, size formatting
 * ------------------------------------------------------------------------- */

static int filer_is_image_ext(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    return (_wcsicmp(dot, L".jpg") == 0 || _wcsicmp(dot, L".jpeg") == 0 ||
            _wcsicmp(dot, L".jpe") == 0 || _wcsicmp(dot, L".png") == 0 ||
            _wcsicmp(dot, L".bmp") == 0 || _wcsicmp(dot, L".dib") == 0 ||
            _wcsicmp(dot, L".gif") == 0 || _wcsicmp(dot, L".webp") == 0 ||
            _wcsicmp(dot, L".tif") == 0 || _wcsicmp(dot, L".tiff") == 0 ||
            _wcsicmp(dot, L".ico") == 0 || _wcsicmp(dot, L".tga") == 0 ||
            _wcsicmp(dot, L".heic") == 0 || _wcsicmp(dot, L".heif") == 0 ||
            _wcsicmp(dot, L".avif") == 0 || _wcsicmp(dot, L".jxl") == 0 ||
            _wcsicmp(dot, L".psd") == 0 || _wcsicmp(dot, L".dds") == 0 ||
            _wcsicmp(dot, L".wdp") == 0 || _wcsicmp(dot, L".hdp") == 0 ||
            _wcsicmp(dot, L".jxr") == 0 || _wcsicmp(dot, L".dng") == 0 ||
            _wcsicmp(dot, L".cr2") == 0 || _wcsicmp(dot, L".nef") == 0 ||
            _wcsicmp(dot, L".arw") == 0 || _wcsicmp(dot, L".rw2") == 0 ||
            _wcsicmp(dot, L".orf") == 0 || _wcsicmp(dot, L".raf") == 0 ||
            _wcsicmp(dot, L".pef") == 0);
}

static int filer_is_archive_ext(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    return (_wcsicmp(dot, L".zip") == 0 || _wcsicmp(dot, L".cbz") == 0 ||
            _wcsicmp(dot, L".rar") == 0 || _wcsicmp(dot, L".cbr") == 0 ||
            _wcsicmp(dot, L".7z")  == 0 || _wcsicmp(dot, L".cb7") == 0 ||
            _wcsicmp(dot, L".lzh") == 0 || _wcsicmp(dot, L".pdf") == 0 ||
            _wcsicmp(dot, L".epub") == 0 || _wcsicmp(dot, L".tar") == 0);
}

static int filer_is_text_ext(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    return (_wcsicmp(dot, L".txt") == 0 || _wcsicmp(dot, L".ini") == 0 ||
            _wcsicmp(dot, L".log") == 0 || _wcsicmp(dot, L".md") == 0 ||
            _wcsicmp(dot, L".cfg") == 0 || _wcsicmp(dot, L".inf") == 0 ||
            _wcsicmp(dot, L".csv") == 0 || _wcsicmp(dot, L".json") == 0 ||
            _wcsicmp(dot, L".xml") == 0 || _wcsicmp(dot, L".bat") == 0 ||
            _wcsicmp(dot, L".cmd") == 0 || _wcsicmp(dot, L".c") == 0 ||
            _wcsicmp(dot, L".h") == 0 || _wcsicmp(dot, L".cpp") == 0 ||
            _wcsicmp(dot, L".py") == 0 || _wcsicmp(dot, L".reg") == 0);
}

static int wildcard_match_ci(const wchar_t *pat, const wchar_t *str)
{
    while (*pat) {
        if (*pat == L'*') {
            pat++;
            if (!*pat) return 1;
            while (*str) {
                if (wildcard_match_ci(pat, str)) return 1;
                str++;
            }
            return 0;
        } else if (*pat == L'?') {
            if (!*str) return 0;
            pat++;
            str++;
        } else {
            if (towlower(*pat) != towlower(*str)) return 0;
            pat++;
            str++;
        }
    }
    return *str == L'\0';
}

static int filer_matches_filter(const wchar_t *name, const wchar_t *flt)
{
    if (!flt || !flt[0]) return 1;
    if (wcschr(flt, L'*') || wcschr(flt, L'?'))
        return wildcard_match_ci(flt, name);
    /* Substring case-insensitive match */
    {
        size_t flen = wcslen(flt);
        const wchar_t *p = name;
        while (*p) {
            if (_wcsnicmp(p, flt, flen) == 0) return 1;
            p++;
        }
    }
    return 0;
}

static void fmt_size_short(uint64_t sz, wchar_t *out, size_t cap)
{
    if (sz < 1024ULL)
        _snwprintf(out, cap - 1, L"%llu B", (unsigned long long)sz);
    else if (sz < 1024ULL * 1024ULL)
        _snwprintf(out, cap - 1, L"%.1f K", (double)sz / 1024.0);
    else if (sz < 1024ULL * 1024ULL * 1024ULL)
        _snwprintf(out, cap - 1, L"%.1f M", (double)sz / (1024.0 * 1024.0));
    else
        _snwprintf(out, cap - 1, L"%.2f G", (double)sz / (1024.0 * 1024.0 * 1024.0));
    out[cap - 1] = L'\0';
}

static void fmt_attrs_str(DWORD a, wchar_t out[5])
{
    out[0] = (a & FILE_ATTRIBUTE_READONLY) ? L'R' : L'-';
    out[1] = (a & FILE_ATTRIBUTE_HIDDEN)   ? L'H' : L'-';
    out[2] = (a & FILE_ATTRIBUTE_SYSTEM)   ? L'S' : L'-';
    out[3] = (a & FILE_ATTRIBUTE_ARCHIVE)  ? L'A' : L'-';
    out[4] = L'\0';
}

static void normalize_dir_path(wchar_t *dir)
{
    size_t len = wcslen(dir);
    for (size_t i = 0; i < len; i++) {
        if (dir[i] == L'/') dir[i] = L'\\';
    }
    while (len > 3 && dir[len - 1] == L'\\') {
        dir[--len] = L'\0';
    }
    if (len == 2 && dir[1] == L':') {
        dir[2] = L'\\';
        dir[3] = L'\0';
    }
}

static void join_dir_name(const wchar_t *dir, const wchar_t *name, wchar_t *out, size_t cap)
{
    size_t len = wcslen(dir);
    if (len > 0 && dir[len - 1] == L'\\')
        _snwprintf(out, cap - 1, L"%ls%ls", dir, name);
    else
        _snwprintf(out, cap - 1, L"%ls\\%ls", dir, name);
    out[cap - 1] = L'\0';
}

/* -------------------------------------------------------------------------
 * Simple modal text-input dialog (in-memory DLGTEMPLATE)
 * ------------------------------------------------------------------------- */

typedef struct PromptCtx {
    const wchar_t *title;
    const wchar_t *label;
    wchar_t       *buf;
    size_t         cap;
} PromptCtx;

#define IDC_PROMPT_EDIT 4101

static INT_PTR CALLBACK prompt_dlg_proc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
    PromptCtx *ctx = (PromptCtx *)GetWindowLongPtrW(hdlg, GWLP_USERDATA);
    switch (msg) {
    case WM_INITDIALOG:
        ctx = (PromptCtx *)lp;
        SetWindowLongPtrW(hdlg, GWLP_USERDATA, (LONG_PTR)ctx);
        if (ctx) {
            SetWindowTextW(hdlg, ctx->title ? ctx->title : L"PICathunder");
            SetDlgItemTextW(hdlg, 4100, ctx->label ? ctx->label : L"");
            SetDlgItemTextW(hdlg, IDC_PROMPT_EDIT, ctx->buf ? ctx->buf : L"");
            SendDlgItemMessageW(hdlg, IDC_PROMPT_EDIT, EM_SETSEL, 0, -1);
            SetWindowPos(hdlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            SetForegroundWindow(hdlg);
            SetFocus(GetDlgItem(hdlg, IDC_PROMPT_EDIT));
        }
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (ctx && ctx->buf && ctx->cap > 0)
                GetDlgItemTextW(hdlg, IDC_PROMPT_EDIT, ctx->buf, (int)ctx->cap);
            EndDialog(hdlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(hdlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static BYTE *dlg_align4(BYTE *p)
{
    uintptr_t u = ((uintptr_t)p + 3u) & ~(uintptr_t)3u;
    return (BYTE *)u;
}

static BYTE *dlg_put_wstr(BYTE *p, const wchar_t *s)
{
    size_t n = (wcslen(s) + 1) * sizeof(wchar_t);
    memcpy(p, s, n);
    return p + n;
}

static BYTE *dlg_add_item(BYTE *p, DWORD style, short x, short y, short cx, short cy,
                          WORD id, WORD cls_atom, const wchar_t *text)
{
    DLGITEMTEMPLATE it;
    p = dlg_align4(p);
    memset(&it, 0, sizeof(it));
    it.style = style | WS_CHILD | WS_VISIBLE;
    it.x = x; it.y = y; it.cx = cx; it.cy = cy;
    it.id = id;
    memcpy(p, &it, sizeof(it));
    p += sizeof(it);
    *(WORD *)p = 0xFFFF; p += 2;
    *(WORD *)p = cls_atom; p += 2;
    p = dlg_put_wstr(p, text ? text : L"");
    *(WORD *)p = 0; p += 2;
    return p;
}

static int filer_prompt_text(HWND owner, const wchar_t *title, const wchar_t *label,
                             wchar_t *buf, size_t cap)
{
    BYTE mem[2048];
    BYTE *p = mem;
    DLGTEMPLATE dt;
    PromptCtx ctx;

    memset(mem, 0, sizeof(mem));
    memset(&dt, 0, sizeof(dt));
    dt.style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dt.cdit = 4;
    dt.cx = 260;
    dt.cy = 72;
    memcpy(p, &dt, sizeof(dt)); p += sizeof(dt);
    *(WORD *)p = 0; p += 2; /* menu */
    *(WORD *)p = 0; p += 2; /* class */
    p = dlg_put_wstr(p, title ? title : L"PICathunder");
    *(WORD *)p = 9; p += 2; /* font size */
    p = dlg_put_wstr(p, L"Meiryo UI");

    p = dlg_add_item(p, SS_LEFT, 8, 8, 244, 14, 4100, 0x0082, label);
    p = dlg_add_item(p, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 8, 24, 244, 15, IDC_PROMPT_EDIT, 0x0081, L"");
    p = dlg_add_item(p, WS_TABSTOP | BS_DEFPUSHBUTTON, 144, 48, 50, 16, IDOK, 0x0080, L"OK");
    p = dlg_add_item(p, WS_TABSTOP | BS_PUSHBUTTON, 202, 48, 50, 16, IDCANCEL, 0x0080, L"\u30AD\u30E3\u30F3\u30BB\u30EB");

    ctx.title = title;
    ctx.label = label;
    ctx.buf   = buf;
    ctx.cap   = cap;

    return DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)mem,
                                   owner, prompt_dlg_proc, (LPARAM)&ctx) == IDOK;
}

/* -------------------------------------------------------------------------
 * Sorting
 * ------------------------------------------------------------------------- */

static int g_filer_sort_mode = 0;
static int g_filer_sort_desc = 0;

static int filer_cmp_entry(const void *pa, const void *pb)
{
    const FilerEntry *a = (const FilerEntry *)pa;
    const FilerEntry *b = (const FilerEntry *)pb;
    int r = 0;

    if (a->is_parent != b->is_parent)
        return a->is_parent ? -1 : 1;
    if (a->is_dir != b->is_dir)
        return a->is_dir ? -1 : 1;

    switch (g_filer_sort_mode) {
    case 1: { /* Ext */
        const wchar_t *ea = wcsrchr(a->name, L'.');
        const wchar_t *eb = wcsrchr(b->name, L'.');
        r = _wcsicmp(ea ? ea : L"", eb ? eb : L"");
        if (r == 0) r = _wcsicmp(a->name, b->name);
        break;
    }
    case 2: /* Size */
        if (a->size < b->size) r = -1;
        else if (a->size > b->size) r = 1;
        else r = _wcsicmp(a->name, b->name);
        break;
    case 3: /* Date */
        r = CompareFileTime(&a->mtime, &b->mtime);
        if (r == 0) r = _wcsicmp(a->name, b->name);
        break;
    default: /* Name */
        r = _wcsicmp(a->name, b->name);
        break;
    }
    return g_filer_sort_desc ? -r : r;
}

/* -------------------------------------------------------------------------
 * Live MIEL preview loader (non-blocking cache + background prefetch + HBITMAP)
 * ------------------------------------------------------------------------- */

static void filer_free_preview_hbm(FilerState *fs)
{
    if (fs->preview_hbm) {
        DeleteObject(fs->preview_hbm);
        fs->preview_hbm = NULL;
    }
    fs->preview_hbm_w = 0;
    fs->preview_hbm_h = 0;
    fs->preview_hbm_dirty = 1;
}

static void filer_clear_preview(FilerState *fs)
{
    img_loader_free(&fs->preview_img);
    filer_free_preview_hbm(fs);
    fs->preview_path[0] = L'\0';
    fs->preview_want_path[0] = L'\0';
    fs->preview_is_thumb = 0;
    fs->preview_pending = 0;
    fs->preview_is_text = 0;
    fs->preview_text[0] = L'\0';
    fs->preview_err = 0;
}

static int filer_can_image_preview(const FilerEntry *e)
{
    if (!e || e->is_dir || e->is_parent) return 0;
    return (e->is_image || e->is_archive || img_loader_is_susie_previewable(e->path)) ? 1 : 0;
}

static void filer_schedule_prefetch(const FilerState *fs)
{
    const wchar_t *jobs[7];
    int nj = 0;
    static const int offsets[7] = { 0, 1, -1, 2, -2, 3, -3 };
    for (int k = 0; k < 7; k++) {
        int idx = fs->cursor + offsets[k];
        if (idx >= 0 && idx < fs->count && filer_can_image_preview(&fs->entries[idx])) {
            jobs[nj++] = fs->entries[idx].path;
        }
    }
    if (nj > 0)
        img_cache_set_prefetch(jobs, nj);
}

static void filer_load_text_preview(FilerState *fs, const wchar_t *path)
{
    HANDLE hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf != INVALID_HANDLE_VALUE) {
        char raw[4096];
        DWORD rd = 0;
        if (ReadFile(hf, raw, sizeof(raw) - 1, &rd, NULL) && rd > 0) {
            int n;
            raw[rd] = '\0';
            n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, (int)rd,
                                    fs->preview_text, 2047);
            if (n <= 0)
                n = MultiByteToWideChar(CP_ACP, 0, raw, (int)rd, fs->preview_text, 2047);
            if (n > 0) {
                fs->preview_text[n] = L'\0';
                fs->preview_is_text = 1;
            }
        }
        CloseHandle(hf);
    }
}

static void filer_update_preview(FilerState *fs)
{
    const FilerEntry *e;
    if (fs->cursor < 0 || fs->cursor >= fs->count) {
        filer_clear_preview(fs);
        return;
    }
    e = &fs->entries[fs->cursor];
    if (e->is_dir || e->is_parent) {
        filer_clear_preview(fs);
        return;
    }
    if (_wcsicmp(fs->preview_want_path, e->path) == 0 && !fs->preview_pending)
        return;

    wcsncpy(fs->preview_want_path, e->path, MAX_PATH * 2 - 1);
    fs->preview_want_path[MAX_PATH * 2 - 1] = L'\0';
    fs->preview_req_tick = GetTickCount64();
    fs->preview_err = 0;

    if (filer_can_image_preview(e)) {
        LoadedImage tmp;
        memset(&tmp, 0, sizeof(tmp));
        /* 1. Instant RAM cache hit (0ms) */
        if (img_cache_get(e->path, &tmp)) {
            img_loader_free(&fs->preview_img);
            fs->preview_img = tmp;
            fs->preview_is_text = 0;
            fs->preview_text[0] = L'\0';
            fs->preview_is_thumb = 0;
            fs->preview_pending = 0;
            wcsncpy(fs->preview_path, e->path, MAX_PATH * 2 - 1);
            fs->preview_path[MAX_PATH * 2 - 1] = L'\0';
            fs->preview_hbm_dirty = 1;
            filer_schedule_prefetch(fs);
            return;
        }
        /* 2. Instant cached thumbnail fallback while full image decodes in background */
        if (img_cache_get_thumb(e->path, &tmp)) {
            img_loader_free(&fs->preview_img);
            fs->preview_img = tmp;
            fs->preview_is_text = 0;
            fs->preview_text[0] = L'\0';
            fs->preview_is_thumb = 1;
            wcsncpy(fs->preview_path, e->path, MAX_PATH * 2 - 1);
            fs->preview_path[MAX_PATH * 2 - 1] = L'\0';
            fs->preview_hbm_dirty = 1;
        } else {
            img_loader_free(&fs->preview_img);
            filer_free_preview_hbm(fs);
            fs->preview_is_text = 0;
            fs->preview_is_thumb = 0;
            fs->preview_path[0] = L'\0';
        }
        fs->preview_pending = 1;
        filer_schedule_prefetch(fs);
    } else if (filer_is_text_ext(e->name)) {
        img_loader_free(&fs->preview_img);
        filer_free_preview_hbm(fs);
        fs->preview_is_thumb = 0;
        fs->preview_is_text = 0;
        fs->preview_text[0] = L'\0';
        fs->preview_path[0] = L'\0';
        fs->preview_pending = 1; /* debounced load in filer_poll_preview */
    } else {
        filer_clear_preview(fs);
    }
}

int filer_poll_preview(FilerState *fs)
{
    ULONGLONG elapsed;
    if (!fs->preview_pending || !fs->preview_want_path[0])
        return 0;

    if (fs->cursor >= 0 && fs->cursor < fs->count && filer_can_image_preview(&fs->entries[fs->cursor])) {
        LoadedImage tmp;
        memset(&tmp, 0, sizeof(tmp));
        /* Check if background prefetch worker finished decoding it */
        if (img_cache_get(fs->preview_want_path, &tmp)) {
            img_loader_free(&fs->preview_img);
            fs->preview_img = tmp;
            fs->preview_is_thumb = 0;
            fs->preview_pending = 0;
            wcsncpy(fs->preview_path, fs->preview_want_path, MAX_PATH * 2 - 1);
            fs->preview_path[MAX_PATH * 2 - 1] = L'\0';
            fs->preview_hbm_dirty = 1;
            return 1;
        }
        /* After 120ms of cursor idle, if still not cached, load via img_cache_load */
        elapsed = GetTickCount64() - fs->preview_req_tick;
        if (elapsed >= 120ULL) {
            if (img_cache_load(fs->preview_want_path, &tmp)) {
                img_loader_free(&fs->preview_img);
                fs->preview_img = tmp;
                fs->preview_is_thumb = 0;
                wcsncpy(fs->preview_path, fs->preview_want_path, MAX_PATH * 2 - 1);
                fs->preview_path[MAX_PATH * 2 - 1] = L'\0';
                fs->preview_hbm_dirty = 1;
            } else {
                fs->preview_err = 1;
            }
            fs->preview_pending = 0;
            return 1;
        }
        return 0;
    }

    /* Text file preview after 60ms debounce */
    elapsed = GetTickCount64() - fs->preview_req_tick;
    if (elapsed >= 60ULL) {
        filer_load_text_preview(fs, fs->preview_want_path);
        wcsncpy(fs->preview_path, fs->preview_want_path, MAX_PATH * 2 - 1);
        fs->preview_path[MAX_PATH * 2 - 1] = L'\0';
        fs->preview_pending = 0;
        return 1;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * Init / Free / Directory enumeration
 * ------------------------------------------------------------------------- */

void filer_init(FilerState *fs)
{
    memset(fs, 0, sizeof(*fs));
    fs->split_ratio = 0.48;
    fs->right_pane_mode = 0; /* Default: Synchronized Thumbnail Pane */
    fs->thumb_layout_mode = 0; /* 0=Square Cover Tiles, 1=Justified Gallery */
    fs->thumb_tile_w = 116;
    fs->thumb_follow_cursor = 1;
    GetCurrentDirectoryW(MAX_PATH * 2 - 1, fs->cur_dir);
    normalize_dir_path(fs->cur_dir);
}

void filer_free(FilerState *fs)
{
    filer_clear_preview(fs);
    free(fs->entries);
    fs->entries = NULL;
    free(fs->isearch_match_flags);
    fs->isearch_match_flags = NULL;
    fs->isearch_flags_cap = 0;
    free(fs->thumb_rects);
    fs->thumb_rects = NULL;
    fs->thumb_rect_cnt = 0;
    fs->thumb_rect_cap = 0;
    free(fs->entry_aspects);
    fs->entry_aspects = NULL;
    fs->entry_aspects_cap = 0;
    fs->count = 0;
    fs->cap = 0;
}

static void filer_push_entry(FilerState *fs, const FilerEntry *e)
{
    if (fs->count >= fs->cap) {
        int ncap = fs->cap ? fs->cap * 2 : 128;
        FilerEntry *ne = (FilerEntry *)realloc(fs->entries, (size_t)ncap * sizeof(FilerEntry));
        if (!ne) return;
        fs->entries = ne;
        fs->cap = ncap;
    }
    fs->entries[fs->count++] = *e;
}

int filer_set_dir(FilerState *fs, const wchar_t *dir_path, const wchar_t *select_name)
{
    wchar_t norm[MAX_PATH * 2];
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hf;
    DWORD attr;
    size_t len;

    if (!dir_path || !dir_path[0]) return 0;
    wcsncpy(norm, dir_path, MAX_PATH * 2 - 1);
    norm[MAX_PATH * 2 - 1] = L'\0';
    normalize_dir_path(norm);

    attr = GetFileAttributesW(norm);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
        return 0;

    wcsncpy(fs->cur_dir, norm, MAX_PATH * 2 - 1);
    fs->cur_dir[MAX_PATH * 2 - 1] = L'\0';
    fs->count = 0;
    fs->cursor = 0;
    fs->scroll = 0;
    fs->scroll_follow_cursor = 1;
    fs->thumb_scroll_y = 0;
    fs->thumb_follow_cursor = 1;
    fs->isearch_active = 0;
    fs->isearch_query[0] = L'\0';
    fs->isearch_match_cnt = 0;

    /* Add ".." parent entry if not drive root */
    len = wcslen(fs->cur_dir);
    if (len > 3) {
        FilerEntry pe;
        wchar_t parent[MAX_PATH * 2];
        wchar_t *sl;
        memset(&pe, 0, sizeof(pe));
        wcscpy(pe.name, L"..");
        wcsncpy(parent, fs->cur_dir, MAX_PATH * 2 - 1);
        parent[MAX_PATH * 2 - 1] = L'\0';
        sl = wcsrchr(parent, L'\\');
        if (sl) {
            if (sl == parent + 2 && parent[1] == L':') sl[1] = L'\0';
            else *sl = L'\0';
        }
        wcsncpy(pe.path, parent, MAX_PATH * 2 - 1);
        pe.is_parent = 1;
        pe.is_dir = 1;
        filer_push_entry(fs, &pe);
    }

    join_dir_name(fs->cur_dir, L"*", pattern, MAX_PATH * 2);
    hf = FindFirstFileW(pattern, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            FilerEntry e;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
                continue;
            memset(&e, 0, sizeof(e));
            wcsncpy(e.name, fd.cFileName, MAX_PATH - 1);
            e.name[MAX_PATH - 1] = L'\0';
            join_dir_name(fs->cur_dir, e.name, e.path, MAX_PATH * 2);
            e.attrs = fd.dwFileAttributes;
            e.is_dir = (e.attrs & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0;
            if (!e.is_dir && !filer_matches_filter(e.name, fs->filter))
                continue;
            e.size = ((uint64_t)fd.nFileSizeHigh << 32) | (uint64_t)fd.nFileSizeLow;
            e.mtime = fd.ftLastWriteTime;
            if (!e.is_dir) {
                e.is_image = filer_is_image_ext(e.name);
                e.is_archive = filer_is_archive_ext(e.name);
                if (fs->min_rating > 0) {
                    if (!e.is_image) continue;
                    e.rating = xmp_read_rating(e.path);
                    if (e.rating < fs->min_rating) continue;
                }
            }
            filer_push_entry(fs, &e);
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    g_filer_sort_mode = fs->sort_mode;
    g_filer_sort_desc = fs->sort_desc;
    if (fs->count > 1)
        qsort(fs->entries, (size_t)fs->count, sizeof(FilerEntry), filer_cmp_entry);

    if (select_name && select_name[0]) {
        for (int i = 0; i < fs->count; i++) {
            if (_wcsicmp(fs->entries[i].name, select_name) == 0) {
                fs->cursor = i;
                break;
            }
        }
    }

    if (fs->count > fs->entry_aspects_cap) {
        int nc = fs->count + 64;
        float *na = (float *)realloc(fs->entry_aspects, (size_t)nc * sizeof(float));
        if (na) {
            fs->entry_aspects = na;
            fs->entry_aspects_cap = nc;
        }
    }
    if (fs->entry_aspects) {
        for (int i = 0; i < fs->count; i++)
            fs->entry_aspects[i] = 1.3333f;
    }

    filer_clear_preview(fs);
    filer_update_preview(fs);
    return 1;
}

void filer_refresh(FilerState *fs)
{
    wchar_t cur_name[MAX_PATH] = L"";
    if (fs->cursor >= 0 && fs->cursor < fs->count) {
        wcsncpy(cur_name, fs->entries[fs->cursor].name, MAX_PATH - 1);
        cur_name[MAX_PATH - 1] = L'\0';
    }
    filer_set_dir(fs, fs->cur_dir, cur_name);
}

/* -------------------------------------------------------------------------
 * Partner window discovery & cross-instance IPC
 * ------------------------------------------------------------------------- */

typedef struct PartnerSearch {
    HWND my_hwnd;
    HWND found;
} PartnerSearch;

static BOOL CALLBACK enum_partner_proc(HWND hwnd, LPARAM lp)
{
    PartnerSearch *ps = (PartnerSearch *)lp;
    wchar_t cls[64];
    if (hwnd == ps->my_hwnd) return TRUE;
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetClassNameW(hwnd, cls, 64) > 0 && wcscmp(cls, L"PicathunderWndClass") == 0) {
        DWORD_PTR res = 0;
        if (SendMessageTimeoutW(hwnd, WM_PIC_QUERY_DIR, 0, 0,
                                SMTO_ABORTIFHUNG | SMTO_NORMAL, 150, &res) && res == 1) {
            ps->found = hwnd;
            return FALSE; /* EnumWindows enumerates in Z-order: first filer match is most recent */
        }
    }
    return TRUE;
}

HWND filer_find_partner_window(HWND my_hwnd)
{
    PartnerSearch ps;
    ps.my_hwnd = my_hwnd;
    ps.found = NULL;
    EnumWindows(enum_partner_proc, (LPARAM)&ps);
    return ps.found;
}

void filer_handle_dir_reply(FilerState *fs, const wchar_t *dir)
{
    if (dir && dir[0]) {
        wcsncpy(fs->partner_dir, dir, MAX_PATH * 2 - 1);
        fs->partner_dir[MAX_PATH * 2 - 1] = L'\0';
        normalize_dir_path(fs->partner_dir);
        fs->partner_valid = 1;
    }
}

int filer_query_partner_dir(FilerState *fs, HWND my_hwnd)
{
    HWND hp = filer_find_partner_window(my_hwnd);
    fs->partner_hwnd = hp;
    fs->partner_valid = 0;
    fs->partner_dir[0] = L'\0';
    if (!hp) return 0;
    {
        DWORD_PTR res = 0;
        SendMessageTimeoutW(hp, WM_PIC_QUERY_DIR, (WPARAM)my_hwnd, 0,
                            SMTO_ABORTIFHUNG | SMTO_NORMAL, 250, &res);
    }
    return fs->partner_valid;
}

void filer_notify_partner_refresh(HWND partner_hwnd)
{
    COPYDATASTRUCT cds;
    if (!partner_hwnd || !IsWindow(partner_hwnd)) return;
    memset(&cds, 0, sizeof(cds));
    cds.dwData = PIC_COPYDATA_REFRESH;
    cds.lpData = NULL;
    cds.cbData = 0;
    SendMessageTimeoutW(partner_hwnd, WM_COPYDATA, 0, (LPARAM)&cds,
                        SMTO_ABORTIFHUNG | SMTO_NORMAL, 250, NULL);
}

static void filer_spawn_partner_window(FilerState *fs, HWND hwnd)
{
    wchar_t exe[MAX_PATH * 2];
    wchar_t cmd[MAX_PATH * 4];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    HMONITOR hmon;
    MONITORINFO mi;
    RECT wr;
    int half_w, h;

    if (GetModuleFileNameW(NULL, exe, MAX_PATH * 2) == 0)
        return;

    hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hmon, &mi))
        wr = mi.rcWork;
    else
        SetRect(&wr, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));

    half_w = (wr.right - wr.left) / 2;
    h = wr.bottom - wr.top;

    /* Tile current window to left half (if windowed) */
    if (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_OVERLAPPEDWINDOW) {
        SetWindowPos(hwnd, NULL, wr.left, wr.top, half_w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    _snwprintf(cmd, MAX_PATH * 4 - 1, L"\"%ls\" --new-window --filer --tile-right \"%ls\"",
               exe, fs->cur_dir);
    cmd[MAX_PATH * 4 - 1] = L'\0';

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        wcsncpy(fs->status_msg, L"\u76F8\u624B\u7A93\u3092\u8D77\u52D5\u3057\u307E\u3057\u305F", 255);
    }
}

/* -------------------------------------------------------------------------
 * FD File Operations (Copy / Move / Delete / Rename / Mkdir / Logdisk / Attrib)
 * ------------------------------------------------------------------------- */

static int filer_marked_count(const FilerState *fs, uint64_t *out_bytes)
{
    int cnt = 0;
    uint64_t sum = 0;
    for (int i = 0; i < fs->count; i++) {
        if (fs->entries[i].marked && !fs->entries[i].is_parent) {
            cnt++;
            sum += fs->entries[i].size;
        }
    }
    if (out_bytes) *out_bytes = sum;
    return cnt;
}

static wchar_t *filer_build_double_null_list(const FilerState *fs, int *out_cnt)
{
    int use_marks = filer_marked_count(fs, NULL) > 0;
    size_t total = 2;
    int cnt = 0;
    wchar_t *buf, *p;

    for (int i = 0; i < fs->count; i++) {
        int pick = use_marks ? (fs->entries[i].marked && !fs->entries[i].is_parent)
                             : (i == fs->cursor && !fs->entries[i].is_parent);
        if (pick) {
            total += wcslen(fs->entries[i].path) + 1;
            cnt++;
        }
    }
    if (out_cnt) *out_cnt = cnt;
    if (cnt == 0) return NULL;

    buf = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!buf) return NULL;
    p = buf;
    for (int i = 0; i < fs->count; i++) {
        int pick = use_marks ? (fs->entries[i].marked && !fs->entries[i].is_parent)
                             : (i == fs->cursor && !fs->entries[i].is_parent);
        if (pick) {
            size_t n = wcslen(fs->entries[i].path) + 1;
            memcpy(p, fs->entries[i].path, n * sizeof(wchar_t));
            p += n;
        }
    }
    *p = L'\0';
    return buf;
}

int filer_copy_or_move_to_dir(FilerState *fs, HWND hwnd, const wchar_t *dst_dir, int is_move)
{
    int cnt = 0;
    wchar_t *src_list = filer_build_double_null_list(fs, &cnt);
    wchar_t dst[MAX_PATH * 2 + 2];
    SHFILEOPSTRUCTW op;

    if (!src_list || cnt <= 0 || !dst_dir || !dst_dir[0]) {
        free(src_list);
        wcsncpy(fs->status_msg, L_(L"\u5BFE\u8C61\u30D5\u30A1\u30A4\u30EB\u304C\u3042\u308A\u307E\u305B\u3093", L"No target files"), 255);
        return 0;
    }

    memset(dst, 0, sizeof(dst));
    wcsncpy(dst, dst_dir, MAX_PATH * 2 - 1);
    normalize_dir_path(dst);
    dst[wcslen(dst) + 1] = L'\0'; /* double-null terminate */

    memset(&op, 0, sizeof(op));
    op.hwnd = NULL;
    op.wFunc = is_move ? FO_MOVE : FO_COPY;
    op.pFrom = src_list;
    op.pTo = dst;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR | FOF_SILENT | FOF_NOERRORUI | FOF_RENAMEONCOLLISION;

    if (SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted) {
        _snwprintf(fs->status_msg, 255,
                   L_(L"%d \u4EF6\u3092%ls\u3057\u307E\u3057\u305F", L"%d item(s) %ls"),
                   cnt, is_move ? L_(L"\u79FB\u52D5", L"moved") : L_(L"\u30B3\u30D4\u30FC", L"copied"));
        fs->status_msg[255] = L'\0';
        filer_refresh(fs);
        if (fs->partner_hwnd)
            filer_notify_partner_refresh(fs->partner_hwnd);
        if (hwnd && IsWindow(hwnd)) {
            EnableWindow(hwnd, TRUE);
            SetForegroundWindow(hwnd);
        }
        free(src_list);
        return 1;
    }
    if (hwnd && IsWindow(hwnd)) {
        EnableWindow(hwnd, TRUE);
        SetForegroundWindow(hwnd);
    }
    wcsncpy(fs->status_msg, L_(L"\u64CD\u4F5C\u304C\u30AD\u30E3\u30F3\u30BB\u30EB\u307E\u305F\u306F\u5931\u6557\u3057\u307E\u3057\u305F", L"Operation cancelled or failed"), 255);
    free(src_list);
    return 0;
}

static void filer_dest_populate(FilerState *fs, const wchar_t *dir)
{
    wchar_t norm[MAX_PATH * 2];
    wchar_t pat[MAX_PATH * 2 + 8];
    WIN32_FIND_DATAW fd;
    HANDLE hf;

    wcsncpy(norm, dir, MAX_PATH * 2 - 1);
    norm[MAX_PATH * 2 - 1] = L'\0';
    normalize_dir_path(norm);
    wcsncpy(fs->dest_dir, norm, MAX_PATH * 2 - 1);
    fs->dest_dir[MAX_PATH * 2 - 1] = L'\0';

    fs->dest_cnt = 0;
    fs->dest_sel = 0;
    fs->dest_scroll = 0;

    /* Item 0: Execute directly into dest_dir */
    _snwprintf(fs->dest_names[fs->dest_cnt], MAX_PATH - 1,
               L_(L"[\u25CF \u3053\u306E\u30D5\u30A9\u30EB\u30C0\u3078%ls]  %ls", L"[\u25CF %ls here]  %ls"),
               fs->dest_is_move ? L_(L"\u79FB\u52D5", L"Move") : L_(L"\u30B3\u30D4\u30FC", L"Copy"),
               fs->dest_dir);
    wcsncpy(fs->dest_paths[fs->dest_cnt], fs->dest_dir, MAX_PATH * 2 - 1);
    fs->dest_kinds[fs->dest_cnt] = 0;
    fs->dest_cnt++;

    /* Parent folder (..) */
    {
        wchar_t par[MAX_PATH * 2];
        wcsncpy(par, fs->dest_dir, MAX_PATH * 2 - 1);
        par[MAX_PATH * 2 - 1] = L'\0';
        size_t len = wcslen(par);
        if (len > 3) {
            if (par[len - 1] == L'\\' || par[len - 1] == L'/') par[--len] = L'\0';
            wchar_t *sl = wcsrchr(par, L'\\');
            if (sl) {
                if (sl == par + 2 && par[1] == L':') sl[1] = L'\0';
                else *sl = L'\0';
                wcsncpy(fs->dest_names[fs->dest_cnt], L_(L"[..]  \u4E0A\u306E\u30D5\u30A9\u30EB\u30C0\u3078", L"[..]  Parent Folder"), MAX_PATH - 1);
                wcsncpy(fs->dest_paths[fs->dest_cnt], par, MAX_PATH * 2 - 1);
                fs->dest_kinds[fs->dest_cnt] = 1;
                fs->dest_cnt++;
            }
        }
    }

    /* Partner window shortcut if open and different */
    if (fs->partner_valid && fs->partner_dir[0] && _wcsicmp(fs->partner_dir, fs->dest_dir) != 0 && fs->dest_cnt < 256) {
        _snwprintf(fs->dest_names[fs->dest_cnt], MAX_PATH - 1,
                   L_(L"[\u76F8\u624B\u7A93]  %ls", L"[Partner]  %ls"), fs->partner_dir);
        wcsncpy(fs->dest_paths[fs->dest_cnt], fs->partner_dir, MAX_PATH * 2 - 1);
        fs->dest_kinds[fs->dest_cnt] = 2;
        fs->dest_cnt++;
    }

    /* Subfolders inside dest_dir */
    {
        size_t len = wcslen(fs->dest_dir);
        _snwprintf(pat, MAX_PATH * 2 + 7, L"%ls%ls*",
                   fs->dest_dir, (len > 0 && fs->dest_dir[len - 1] == L'\\') ? L"" : L"\\");
        pat[MAX_PATH * 2 + 7] = L'\0';
        hf = FindFirstFileW(pat, &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do {
                if (fs->dest_cnt >= 256) break;
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
                _snwprintf(fs->dest_names[fs->dest_cnt], MAX_PATH - 1, L"[DIR]  %ls", fd.cFileName);
                _snwprintf(fs->dest_paths[fs->dest_cnt], MAX_PATH * 2 - 1, L"%ls%ls%ls",
                           fs->dest_dir, (len > 0 && fs->dest_dir[len - 1] == L'\\') ? L"" : L"\\", fd.cFileName);
                fs->dest_kinds[fs->dest_cnt] = 3;
                fs->dest_cnt++;
            } while (FindNextFileW(hf, &fd));
            FindClose(hf);
        }
    }
}

static void filer_do_copy_or_move(FilerState *fs, HWND hwnd, int is_move)
{
    int cnt = 0;
    wchar_t *src_list = filer_build_double_null_list(fs, &cnt);
    if (!src_list || cnt <= 0) {
        free(src_list);
        wcsncpy(fs->status_msg, L_(L"\u5BFE\u8C61\u30D5\u30A1\u30A4\u30EB\u304C\u3042\u308A\u307E\u305B\u3093", L"No target files"), 255);
        return;
    }
    free(src_list);

    filer_query_partner_dir(fs, hwnd);
    fs->dest_is_move = is_move;
    fs->dest_src_cnt = cnt;
    filer_dest_populate(fs, (fs->partner_valid && fs->partner_dir[0]) ? fs->partner_dir : fs->cur_dir);
    fs->overlay = FILER_OVL_DEST;
}

int filer_target_count(const FilerState *fs)
{
    int cnt = 0;
    if (!fs) return 0;
    for (int i = 0; i < fs->count; i++)
        if (fs->entries[i].marked && !fs->entries[i].is_parent) cnt++;
    if (cnt > 0) return cnt;
    if (fs->cursor >= 0 && fs->cursor < fs->count && !fs->entries[fs->cursor].is_parent)
        return 1;
    return 0;
}

static void filer_do_delete(FilerState *fs, HWND hwnd)
{
    int cnt = 0;
    wchar_t *src_list = filer_build_double_null_list(fs, &cnt);
    wchar_t msg[256];
    SHFILEOPSTRUCTW op;

    if (!src_list || cnt <= 0) {
        free(src_list);
        return;
    }

    _snwprintf(msg, 255, L"%d \u4EF6\u3092\u3054\u307F\u7BB1\u306B\u79FB\u52D5\u3057\u307E\u3059\u304B\uFF1F", cnt);
    msg[255] = L'\0';
    if (MessageBoxW(hwnd, msg, L_(L"\u524A\u9664\u78BA\u8A8D (Delete)", L"Confirm Delete"),
                    MB_YESNO | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND) != IDYES) {
        free(src_list);
        return;
    }

    memset(&op, 0, sizeof(op));
    op.hwnd = hwnd;
    op.hwnd = NULL;
    op.wFunc = FO_DELETE;
    op.pFrom = src_list;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;

    if (SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted) {
        _snwprintf(fs->status_msg, 255, L"%d \u4EF6\u3092\u524A\u9664\u3057\u307E\u3057\u305F", cnt);
        filer_refresh(fs);
    }
    free(src_list);
}

static void filer_do_rename(FilerState *fs, HWND hwnd)
{
    const FilerEntry *e;
    wchar_t new_name[MAX_PATH];
    wchar_t new_path[MAX_PATH * 2];

    if (fs->cursor < 0 || fs->cursor >= fs->count) return;
    e = &fs->entries[fs->cursor];
    if (e->is_parent) return;

    wcsncpy(new_name, e->name, MAX_PATH - 1);
    new_name[MAX_PATH - 1] = L'\0';

    if (!filer_prompt_text(hwnd, L"\u540D\u524D\u5909\u66F4 (Rename)",
                           L"\u65B0\u3057\u3044\u540D\u524D:", new_name, MAX_PATH - 1))
        return;
    if (!new_name[0] || wcscmp(new_name, e->name) == 0)
        return;

    join_dir_name(fs->cur_dir, new_name, new_path, MAX_PATH * 2);
    if (MoveFileW(e->path, new_path)) {
        wcsncpy(fs->status_msg, L"\u540D\u524D\u3092\u5909\u66F4\u3057\u307E\u3057\u305F", 255);
        filer_set_dir(fs, fs->cur_dir, new_name);
    } else {
        wcsncpy(fs->status_msg, L"\u540D\u524D\u5909\u66F4\u306B\u5931\u6557\u3057\u307E\u3057\u305F", 255);
    }
}

static void filer_do_mkdir(FilerState *fs, HWND hwnd)
{
    wchar_t name[MAX_PATH] = L"";
    wchar_t full[MAX_PATH * 2];

    if (!filer_prompt_text(hwnd, L"\u65B0\u898F\u30D5\u30A9\u30EB\u30C0\u4F5C\u6210 (Mkdir)",
                           L"\u4F5C\u6210\u3059\u308B\u30D5\u30A9\u30EB\u30C0\u540D:", name, MAX_PATH - 1))
        return;
    if (!name[0]) return;

    join_dir_name(fs->cur_dir, name, full, MAX_PATH * 2);
    if (CreateDirectoryW(full, NULL)) {
        wcsncpy(fs->status_msg, L"\u30D5\u30A9\u30EB\u30C0\u3092\u4F5C\u6210\u3057\u307E\u3057\u305F", 255);
        filer_set_dir(fs, fs->cur_dir, name);
    } else {
        wcsncpy(fs->status_msg, L"\u30D5\u30A9\u30EB\u30C0\u4F5C\u6210\u306B\u5931\u6557\u3057\u307E\u3057\u305F", 255);
    }
}

static void filer_do_filter(FilerState *fs, HWND hwnd)
{
    wchar_t flt[128];
    wcsncpy(flt, fs->filter, 127);
    flt[127] = L'\0';
    if (!filer_prompt_text(hwnd, L"\u30D5\u30A3\u30EB\u30BF (Find/Filter)",
                           L"\u30EF\u30A4\u30EB\u30C9\u30AB\u30FC\u30C9 / \u6587\u5B57\u5217 (\u7A7A\u3067\u89E3\u9664\u3001\u4F8B: *.jpg):",
                           flt, 127))
        return;
    wcsncpy(fs->filter, flt, 127);
    fs->filter[127] = L'\0';
    filer_refresh(fs);
}

static void filer_open_logdisk(FilerState *fs)
{
    DWORD mask = GetLogicalDrives();
    wchar_t cur_drv = towupper(fs->cur_dir[0]);
    fs->drive_cnt = 0;
    fs->drive_sel = 0;

    for (int i = 0; i < 26; i++) {
        if (!(mask & (1u << i))) continue;
        FilerDriveInfo *di = &fs->drives[fs->drive_cnt];
        UINT dt;
        ULARGE_INTEGER free_b = {{0}}, tot_b = {{0}};
        memset(di, 0, sizeof(*di));
        di->letter = (wchar_t)(L'A' + i);
        di->root[0] = di->letter;
        di->root[1] = L':';
        di->root[2] = L'\\';
        di->root[3] = L'\0';
        dt = GetDriveTypeW(di->root);
        switch (dt) {
        case DRIVE_REMOVABLE: wcscpy(di->type_str, L"Removable"); break;
        case DRIVE_FIXED:     wcscpy(di->type_str, L"Fixed");     break;
        case DRIVE_REMOTE:    wcscpy(di->type_str, L"Network");   break;
        case DRIVE_CDROM:     wcscpy(di->type_str, L"CD/DVD");    break;
        case DRIVE_RAMDISK:   wcscpy(di->type_str, L"RAMDisk");   break;
        default:              wcscpy(di->type_str, L"Drive");     break;
        }
        GetVolumeInformationW(di->root, di->label, 63, NULL, NULL, NULL, NULL, 0);
        if (GetDiskFreeSpaceExW(di->root, NULL, &tot_b, &free_b)) {
            di->free_bytes = free_b.QuadPart;
            di->total_bytes = tot_b.QuadPart;
        }
        if (di->letter == cur_drv)
            fs->drive_sel = fs->drive_cnt;
        fs->drive_cnt++;
    }
    fs->overlay = FILER_OVL_LOGDISK;
}

static void filer_open_attrib(FilerState *fs)
{
    int mcnt = filer_marked_count(fs, NULL);
    if (mcnt > 0) {
        fs->attrib_target_cnt = mcnt;
        /* Seed mask from first marked entry */
        fs->attrib_mask = 0;
        for (int i = 0; i < fs->count; i++) {
            if (fs->entries[i].marked && !fs->entries[i].is_parent) {
                fs->attrib_mask = fs->entries[i].attrs &
                    (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN |
                     FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE);
                break;
            }
        }
    } else if (fs->cursor >= 0 && fs->cursor < fs->count && !fs->entries[fs->cursor].is_parent) {
        fs->attrib_target_cnt = 1;
        fs->attrib_mask = fs->entries[fs->cursor].attrs &
            (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN |
             FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE);
    } else {
        return;
    }
    fs->overlay = FILER_OVL_ATTRIB;
}

static void filer_apply_attrib(FilerState *fs)
{
    int use_marks = filer_marked_count(fs, NULL) > 0;
    int ok_cnt = 0;
    const DWORD rhsa = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN |
                       FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE;

    for (int i = 0; i < fs->count; i++) {
        int pick = use_marks ? (fs->entries[i].marked && !fs->entries[i].is_parent)
                             : (i == fs->cursor && !fs->entries[i].is_parent);
        if (pick) {
            DWORD cur = GetFileAttributesW(fs->entries[i].path);
            if (cur != INVALID_FILE_ATTRIBUTES) {
                DWORD next = (cur & ~rhsa) | (fs->attrib_mask & rhsa);
                if (next == 0) next = FILE_ATTRIBUTE_NORMAL;
                if (SetFileAttributesW(fs->entries[i].path, next))
                    ok_cnt++;
            }
        }
    }
    fs->overlay = FILER_OVL_NONE;
    _snwprintf(fs->status_msg, 255, L"%d \u4EF6\u306E\u5C5E\u6027\u3092\u5909\u66F4\u3057\u307E\u3057\u305F", ok_cnt);
    filer_refresh(fs);
}

static void filer_open_separate_viewer(const wchar_t *path)
{
    wchar_t exe[MAX_PATH * 2];
    wchar_t cmd[MAX_PATH * 4];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    if (!path || !path[0]) return;
    if (GetModuleFileNameW(NULL, exe, MAX_PATH * 2) == 0) return;
    _snwprintf(cmd, MAX_PATH * 4 - 1, L"\"%ls\" --new-window --fitwin --no-on-exit \"%ls\"", exe, path);
    cmd[MAX_PATH * 4 - 1] = L'\0';
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    memset(&pi, 0, sizeof(pi));
    if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

/* -------------------------------------------------------------------------
 * Migemo Incremental Search
 * ------------------------------------------------------------------------- */

static void filer_isearch_recompute(FilerState *fs, int jump_from_cursor)
{
    MigemoMatcher *m;
    int first_hit = -1, next_hit = -1;

    if (fs->count > fs->isearch_flags_cap) {
        int nc = fs->count + 64;
        unsigned char *nf = (unsigned char *)realloc(fs->isearch_match_flags, (size_t)nc);
        if (nf) {
            fs->isearch_match_flags = nf;
            fs->isearch_flags_cap = nc;
        }
    }
    fs->isearch_match_cnt = 0;
    fs->isearch_match_idx = 0;
    if (!fs->isearch_match_flags || fs->count <= 0) return;
    memset(fs->isearch_match_flags, 0, (size_t)fs->count);

    if (!fs->isearch_query[0]) return;

    m = migemo_matcher_compile(fs->isearch_query);
    if (!m) return;
    for (int i = 0; i < fs->count; i++) {
        if (fs->entries[i].is_parent) continue;
        if (migemo_matcher_match(m, fs->entries[i].name)) {
            fs->isearch_match_flags[i] = 1;
            fs->isearch_match_cnt++;
            if (first_hit < 0) first_hit = i;
            if (next_hit < 0 && i >= fs->cursor) next_hit = i;
        }
    }
    migemo_matcher_free(m);

    if (jump_from_cursor && fs->isearch_match_cnt > 0) {
        int target = (next_hit >= 0) ? next_hit : first_hit;
        if (target >= 0) {
            fs->cursor = target;
            fs->scroll_follow_cursor = 1;
            fs->thumb_follow_cursor = 1;
            filer_update_preview(fs);
        }
    }
    /* Compute 1-based match index at cursor */
    if (fs->isearch_match_cnt > 0) {
        int ord = 0;
        for (int i = 0; i < fs->count; i++) {
            if (fs->isearch_match_flags[i]) {
                ord++;
                if (i == fs->cursor) { fs->isearch_match_idx = ord; break; }
            }
        }
    }
}

static void filer_isearch_step(FilerState *fs, int dir)
{
    if (!fs->isearch_match_flags || fs->isearch_match_cnt <= 0 || fs->count <= 0)
        return;
    for (int step = 1; step <= fs->count; step++) {
        int idx = (fs->cursor + dir * step + fs->count * 2) % fs->count;
        if (fs->isearch_match_flags[idx]) {
            fs->cursor = idx;
            fs->scroll_follow_cursor = 1;
            fs->thumb_follow_cursor = 1;
            filer_update_preview(fs);
            /* update ordinal */
            int ord = 0;
            for (int i = 0; i <= idx; i++)
                if (fs->isearch_match_flags[i]) ord++;
            fs->isearch_match_idx = ord;
            return;
        }
    }
}

static int filer_enter_current(FilerState *fs, HWND hwnd, wchar_t *out_path, size_t out_cap)
{
    const FilerEntry *e;
    int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (fs->cursor < 0 || fs->cursor >= fs->count) return FILER_ACT_NONE;
    e = &fs->entries[fs->cursor];

    if (e->is_parent) {
        /* Extract current folder basename so cursor lands on it after going up */
        wchar_t child[MAX_PATH] = L"";
        wchar_t parent[MAX_PATH * 2];
        const wchar_t *sl = wcsrchr(fs->cur_dir, L'\\');
        if (sl && sl[1]) {
            wcsncpy(child, sl + 1, MAX_PATH - 1);
            child[MAX_PATH - 1] = L'\0';
        }
        wcsncpy(parent, e->path, MAX_PATH * 2 - 1);
        parent[MAX_PATH * 2 - 1] = L'\0';
        filer_set_dir(fs, parent, child);
        return FILER_ACT_REDRAW;
    }
    if (e->is_dir) {
        wchar_t target[MAX_PATH * 2];
        wcsncpy(target, e->path, MAX_PATH * 2 - 1);
        target[MAX_PATH * 2 - 1] = L'\0';
        filer_set_dir(fs, target, NULL);
        return FILER_ACT_REDRAW;
    }
    if (e->is_image || e->is_archive || img_loader_is_susie_previewable(e->path)) {
        if (!shift && img_loader_is_preview_only_ext(e->path)) {
            ShellExecuteW(hwnd, L"open", e->path, NULL, fs->cur_dir, SW_SHOWNORMAL);
            return FILER_ACT_NONE;
        }
        if (!e->is_image && !e->is_archive && !shift) {
            ShellExecuteW(hwnd, L"open", e->path, NULL, fs->cur_dir, SW_SHOWNORMAL);
            return FILER_ACT_NONE;
        }
        if (!shift) {
            /* ViX / Susie style: open in a separate fitted window! */
            filer_open_separate_viewer(e->path);
            return FILER_ACT_NONE;
        }
        if (out_path && out_cap > 0) {
            wcsncpy(out_path, e->path, out_cap - 1);
            out_path[out_cap - 1] = L'\0';
        }
        return FILER_ACT_OPEN_VIEW;
    }
    ShellExecuteW(hwnd, L"open", e->path, NULL, fs->cur_dir, SW_SHOWNORMAL);
    return FILER_ACT_NONE;
}

static void filer_clamp_scroll(FilerState *fs, int list_h)
{
    int vis = list_h / FILER_ROW_H;
    if (vis < 1) vis = 1;
    if (fs->cursor < 0) fs->cursor = 0;
    if (fs->cursor >= fs->count) fs->cursor = fs->count > 0 ? fs->count - 1 : 0;
    if (fs->scroll_follow_cursor) {
        if (fs->cursor < fs->scroll) fs->scroll = fs->cursor;
        if (fs->cursor >= fs->scroll + vis) fs->scroll = fs->cursor - vis + 1;
        fs->scroll_follow_cursor = 0;
    }
    if (fs->scroll < 0) fs->scroll = 0;
    if (fs->scroll > fs->count - vis) {
        fs->scroll = fs->count - vis;
        if (fs->scroll < 0) fs->scroll = 0;
    }
}

/* -------------------------------------------------------------------------
 * Painting
 * ------------------------------------------------------------------------- */

static void fill_solid(HDC hdc, const RECT *r, COLORREF c)
{
    SetDCBrushColor(hdc, c);
    FillRect(hdc, r, (HBRUSH)GetStockObject(DC_BRUSH));
}

static void draw_box_border(HDC hdc, const RECT *r, COLORREF c)
{
    HGDIOBJ op = SelectObject(hdc, GetStockObject(DC_PEN));
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    SetDCPenColor(hdc, c);
    Rectangle(hdc, r->left, r->top, r->right, r->bottom);
    SelectObject(hdc, op);
    SelectObject(hdc, ob);
}

void filer_paint(FilerState *fs, HDC hdc, HFONT hfont_ui, HFONT hfont_small,
                 int left_x, int top_y, int cw, int ch, int tree_visible)
{
    int avail_w = cw - left_x;
    int content_top, content_bot, avail_h, upper_h;
    int list_top, list_bot, list_h, vis_rows;
    int mcnt;
    uint64_t mbytes = 0;
    RECT r_tb, r_hdr, r_list, r_prev, r_bot;
    const wchar_t *sort_names[4] = {
        L_(L"\u540D\u524D", L"Name"),
        L_(L"\u62E1\u5F35\u5B50", L"Ext"),
        L_(L"\u30B5\u30A4\u30BA", L"Size"),
        L_(L"\u65E5\u6642", L"Date")
    };

    if (avail_w < 200 || ch <= top_y + 180) return;

    content_top = top_y + FILER_TOOLBAR_H;
    content_bot = ch - FILER_BOTBAR_H;
    avail_h = content_bot - content_top;
    upper_h = (int)(avail_h * fs->split_ratio);
    if (upper_h < 100) upper_h = 100;
    if (upper_h > avail_h - 110) upper_h = avail_h - 110;

    list_top = content_top + FILER_COLHDR_H;
    list_bot = content_top + upper_h;
    list_h = list_bot - list_top;
    if (list_h < FILER_ROW_H) list_h = FILER_ROW_H;

    filer_clamp_scroll(fs, list_h);
    mcnt = filer_marked_count(fs, &mbytes);

    SetRect(&r_tb, left_x, top_y, cw, content_top);
    SetRect(&r_hdr, left_x, content_top, cw, list_top);
    SetRect(&r_list, left_x, list_top, cw, list_bot);
    SetRect(&r_prev, left_x, list_bot + 5, cw, content_bot);
    SetRect(&r_bot, left_x, content_bot, cw, ch);

    fs->rc_list = r_list;
    fs->rc_preview = r_prev;

    /* Background */
    fill_solid(hdc, &r_tb, RGB(20, 24, 34));
    fill_solid(hdc, &r_hdr, RGB(26, 31, 44));
    fill_solid(hdc, &r_list, RGB(14, 17, 24));
    fill_solid(hdc, &r_prev, RGB(12, 14, 19));
    fill_solid(hdc, &r_bot, RGB(18, 22, 32));

    /* Horizontal splitter bar between Top File List and Bottom Thumbnails */
    {
        RECT rs;
        SetRect(&rs, left_x, list_bot, cw, list_bot + 5);
        fill_solid(hdc, &rs, fs->dragging_split ? RGB(90, 155, 245) : RGB(42, 48, 66));
    }

    SetBkMode(hdc, TRANSPARENT);

    /* 1. Filer Toolbar: [ツリー(N)] [Current Path] [表示:タイル/ギャラリー(T)] [下:サムネ(V)] [相手窓起動(S+N)] */
    SetRect(&fs->rc_tree_btn, left_x + 8, top_y + 5, left_x + 76, top_y + FILER_TOOLBAR_H - 5);
    fill_solid(hdc, &fs->rc_tree_btn, tree_visible ? RGB(45, 105, 185) : RGB(38, 44, 58));
    draw_box_border(hdc, &fs->rc_tree_btn, RGB(78, 96, 130));
    SelectObject(hdc, hfont_small);
    SetTextColor(hdc, RGB(240, 246, 255));
    DrawTextW(hdc, L_(L"\u30C4\u30EA\u30FC(N)", L"Tree(N)"), -1, &fs->rc_tree_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&fs->rc_pair_btn, cw - 126, top_y + 5, cw - 8, top_y + FILER_TOOLBAR_H - 5);
    fill_solid(hdc, &fs->rc_pair_btn, RGB(40, 56, 82));
    draw_box_border(hdc, &fs->rc_pair_btn, RGB(80, 115, 165));
    DrawTextW(hdc, L_(L"\u76F8\u624B\u7A93\u8D77\u52D5(S+N)", L"Pair Win(S+N)"), -1, &fs->rc_pair_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&fs->rc_right_mode_btn, cw - 252, top_y + 5, cw - 132, top_y + FILER_TOOLBAR_H - 5);
    fill_solid(hdc, &fs->rc_right_mode_btn, (fs->right_pane_mode == 0) ? RGB(42, 92, 152) : RGB(46, 54, 74));
    draw_box_border(hdc, &fs->rc_right_mode_btn, RGB(80, 115, 165));
    DrawTextW(hdc, (fs->right_pane_mode == 0)
                   ? L_(L"\u4E0B:\u30B5\u30E0\u30CD\u30A4\u30EB(V)", L"Pane:Thumbnails(V)")
                   : L_(L"\u4E0B:1\u679A\u62E1\u5927(V)", L"Pane:Preview(V)"),
              -1, &fs->rc_right_mode_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&fs->rc_thumb_style_btn, cw - 372, top_y + 5, cw - 258, top_y + FILER_TOOLBAR_H - 5);
    fill_solid(hdc, &fs->rc_thumb_style_btn,
               (fs->right_pane_mode == 0)
                   ? (fs->thumb_layout_mode ? RGB(45, 115, 165) : RGB(42, 78, 128))
                   : RGB(34, 40, 54));
    draw_box_border(hdc, &fs->rc_thumb_style_btn,
                    (fs->right_pane_mode == 0) ? RGB(85, 130, 185) : RGB(62, 72, 94));
    SetTextColor(hdc, (fs->right_pane_mode == 0) ? RGB(240, 246, 255) : RGB(155, 166, 188));
    DrawTextW(hdc, fs->thumb_layout_mode
                   ? L_(L"\u8868\u793A:\u30AE\u30E3\u30E9\u30EA\u30FC(T)", L"View:Gallery(T)")
                   : L_(L"\u8868\u793A:\u30BF\u30A4\u30EB(T)", L"View:Tile(T)"),
              -1, &fs->rc_thumb_style_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SetRect(&fs->rc_rate_filter_btn, cw - 446, top_y + 5, cw - 378, top_y + FILER_TOOLBAR_H - 5);
    fill_solid(hdc, &fs->rc_rate_filter_btn,
               fs->min_rating > 0 ? RGB(118, 86, 22) : RGB(38, 44, 58));
    draw_box_border(hdc, &fs->rc_rate_filter_btn,
                    fs->min_rating > 0 ? RGB(235, 192, 64) : RGB(78, 96, 130));
    {
        wchar_t rlbl[24];
        if (fs->min_rating > 0)
            _snwprintf(rlbl, 23, fs->min_rating == 5 ? L"\u26055" : L"\u2605%d+", fs->min_rating);
        else
            wcsncpy(rlbl, L_(L"\u2605\u3059\u3079\u3066", L"\u2605All"), 23);
        rlbl[23] = L'\0';
        SetTextColor(hdc, fs->min_rating > 0 ? RGB(255, 224, 96) : RGB(220, 228, 242));
        DrawTextW(hdc, rlbl, -1, &fs->rc_rate_filter_btn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    {
        RECT rp;
        wchar_t path_hdr[MAX_PATH * 2 + 128];
        wchar_t msz[32];
        fmt_size_short(mbytes, msz, 32);
        if (fs->filter[0]) {
            _snwprintf(path_hdr, MAX_PATH * 2 + 127,
                       L"%ls   [%d\u4EF6 / \u30DE\u30FC\u30AF:%d (%ls)]  [\u4E26\u3073:%ls%ls]  [\u30D5\u30A3\u30EB\u30BF:%ls]",
                       fs->cur_dir, fs->count, mcnt, msz,
                       sort_names[fs->sort_mode & 3], fs->sort_desc ? L"\u2193" : L"\u2191",
                       fs->filter);
        } else {
            _snwprintf(path_hdr, MAX_PATH * 2 + 127,
                       L"%ls   [%d\u4EF6 / \u30DE\u30FC\u30AF:%d (%ls)]  [\u4E26\u3073:%ls%ls]",
                       fs->cur_dir, fs->count, mcnt, msz,
                       sort_names[fs->sort_mode & 3], fs->sort_desc ? L"\u2193" : L"\u2191");
        }
        path_hdr[MAX_PATH * 2 + 127] = L'\0';
        SetRect(&rp, left_x + 84, top_y, cw - 454, top_y + FILER_TOOLBAR_H);
        SelectObject(hdc, hfont_ui);
        SetTextColor(hdc, RGB(230, 238, 255));
        DrawTextW(hdc, path_hdr, -1, &rp, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* 2. Column Header */
    {
        int col_attr = r_hdr.right - 44;
        int col_date = col_attr - 108;
        int col_size = col_date - 70;
        RECT rc1, rc2, rc3, rc4;
        SelectObject(hdc, hfont_small);
        SetTextColor(hdc, RGB(155, 170, 200));
        SetRect(&rc1, r_hdr.left + 20, r_hdr.top, col_size - 4, r_hdr.bottom);
        SetRect(&rc2, col_size, r_hdr.top, col_date - 4, r_hdr.bottom);
        SetRect(&rc3, col_date, r_hdr.top, col_attr - 4, r_hdr.bottom);
        SetRect(&rc4, col_attr, r_hdr.top, r_hdr.right - 4, r_hdr.bottom);
        DrawTextW(hdc, L_(L"\u540D\u524D", L"Name"), -1, &rc1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L_(L"\u30B5\u30A4\u30BA", L"Size"), -1, &rc2, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L_(L"\u66F4\u65B0\u65E5\u6642", L"Modified"), -1, &rc3, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L_(L"\u5C5E\u6027", L"Attr"), -1, &rc4, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* 3. File List Rows */
    vis_rows = list_h / FILER_ROW_H + 1;
    {
        int saved = SaveDC(hdc);
        int col_attr = r_list.right - 44;
        int col_date = col_attr - 108;
        int col_size = col_date - 70;

        IntersectClipRect(hdc, r_list.left, r_list.top, r_list.right, r_list.bottom);
        SelectObject(hdc, hfont_small);

        for (int i = 0; i < vis_rows; i++) {
            int idx = fs->scroll + i;
            if (idx >= fs->count) break;
            const FilerEntry *e = &fs->entries[idx];
            int ry = r_list.top + i * FILER_ROW_H;
            RECT row_r, r_mk, r_nm, r_sz, r_dt, r_at;
            COLORREF fg = RGB(215, 222, 236);
            wchar_t sz_s[32], dt_s[32] = L"", at_s[5];

            SetRect(&row_r, r_list.left, ry, r_list.right, ry + FILER_ROW_H);
            if (idx == fs->cursor) {
                fill_solid(hdc, &row_r, e->marked ? RGB(58, 92, 148) : RGB(40, 74, 128));
            } else if (fs->isearch_active && fs->isearch_match_flags && idx < fs->count && fs->isearch_match_flags[idx]) {
                fill_solid(hdc, &row_r, RGB(46, 62, 42));
            } else if (e->marked) {
                fill_solid(hdc, &row_r, RGB(34, 48, 72));
            } else if (i & 1) {
                fill_solid(hdc, &row_r, RGB(17, 20, 28));
            }

            if (e->is_dir) fg = RGB(125, 205, 255);
            else if (e->is_archive) fg = RGB(255, 195, 110);
            else if (e->is_image) fg = RGB(150, 238, 170);
            if (e->marked) fg = RGB(255, 235, 130);

            SetRect(&r_mk, r_list.left + 4, ry, r_list.left + 18, ry + FILER_ROW_H);
            SetRect(&r_nm, r_list.left + 20, ry, col_size - 4, ry + FILER_ROW_H);
            SetRect(&r_sz, col_size, ry, col_date - 4, ry + FILER_ROW_H);
            SetRect(&r_dt, col_date, ry, col_attr - 4, ry + FILER_ROW_H);
            SetRect(&r_at, col_attr, ry, r_list.right - 4, ry + FILER_ROW_H);

            if (e->marked) {
                SetTextColor(hdc, RGB(255, 220, 80));
                DrawTextW(hdc, L"*", -1, &r_mk, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else if (idx == fs->cursor) {
                SetTextColor(hdc, RGB(130, 195, 255));
                DrawTextW(hdc, L">", -1, &r_mk, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }

            SetTextColor(hdc, fg);
            DrawTextW(hdc, e->name, -1, &r_nm, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

            if (e->is_dir) wcscpy(sz_s, L"<DIR>");
            else fmt_size_short(e->size, sz_s, 32);
            SetTextColor(hdc, RGB(168, 180, 204));
            DrawTextW(hdc, sz_s, -1, &r_sz, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

            if (!e->is_parent) {
                FILETIME lft;
                SYSTEMTIME st;
                if (FileTimeToLocalFileTime(&e->mtime, &lft) && FileTimeToSystemTime(&lft, &st)) {
                    _snwprintf(dt_s, 31, L"%02d/%02d/%02d %02d:%02d",
                               st.wYear % 100, st.wMonth, st.wDay, st.wHour, st.wMinute);
                }
                fmt_attrs_str(e->attrs, at_s);
                DrawTextW(hdc, dt_s, -1, &r_dt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                DrawTextW(hdc, at_s, -1, &r_at, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
        RestoreDC(hdc, saved);
    }

    /* 4. Bottom Pane: Thumbnail Grid / Justified Gallery (mode 0) OR Single Preview (mode 1) */
    if (fs->right_pane_mode == 0) {
        int pw = r_prev.right - r_prev.left;
        int ph = r_prev.bottom - r_prev.top;
        int img_cnt = 0;
        int pass;
        int saved;
        const wchar_t *pf_jobs[32];
        int pf_cnt = 0;

        for (int i = 0; i < fs->count; i++) {
            if (filer_can_image_preview(&fs->entries[i]))
                img_cnt++;
        }

        if (img_cnt > fs->thumb_rect_cap) {
            int nc = img_cnt + 64;
            FilerThumbRect *nr = (FilerThumbRect *)realloc(fs->thumb_rects, (size_t)nc * sizeof(FilerThumbRect));
            if (nr) {
                fs->thumb_rects = nr;
                fs->thumb_rect_cap = nc;
            }
        }

        saved = SaveDC(hdc);
        IntersectClipRect(hdc, r_prev.left, r_prev.top, r_prev.right, r_prev.bottom);
        SelectObject(hdc, hfont_small);

        if (img_cnt == 0 || !fs->thumb_rects) {
            fs->thumb_rect_cnt = 0;
            fs->thumb_total_h = 0;
            SetTextColor(hdc, RGB(145, 160, 190));
            DrawTextW(hdc, L"\u3053\u306E\u30D5\u30A9\u30EB\u30C0\u306B\u753B\u50CF\u306F\u3042\u308A\u307E\u305B\u3093\n(V \u30671\u679A\u30D7\u30EC\u30D3\u30E5\u30FC\u3078\u5207\u66FF)",
                      -1, &r_prev, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        } else {
            for (pass = 0; pass < 2; pass++) {
                int relayout_needed = 0;
                int max_sc;
                int cur_ord = -1;
                int ord = 0;

                /* Collect image entry indices */
                for (int i = 0; i < fs->count; i++) {
                    if (!filer_can_image_preview(&fs->entries[i])) continue;
                    fs->thumb_rects[ord].entry_idx = i;
                    if (i == fs->cursor) cur_ord = ord;
                    ord++;
                }
                fs->thumb_rect_cnt = ord;

                if (fs->thumb_layout_mode == 0) {
                    /* Mode 0: Square cover tiles packed edge-to-edge */
                    int pad = 2, gap = 2;
                    int target_w = fs->thumb_tile_w > 56 ? fs->thumb_tile_w : 112;
                    int cols = (pw - pad * 2 + gap) / (target_w + gap);
                    int cell_w, cell_h, total_rows;
                    if (cols < 1) cols = 1;
                    fs->thumb_cols = cols;
                    cell_w = (pw - pad * 2 - gap * (cols - 1)) / cols;
                    if (cell_w < 48) cell_w = 48;
                    cell_h = cell_w;

                    for (int k = 0; k < fs->thumb_rect_cnt; k++) {
                        int col = k % cols;
                        int row = k / cols;
                        int tx = pad + col * (cell_w + gap);
                        int tw = (col == cols - 1) ? ((pw - pad) - tx) : cell_w;
                        int ty = pad + row * (cell_h + gap);
                        fs->thumb_rects[k].x = tx;
                        fs->thumb_rects[k].y = ty;
                        fs->thumb_rects[k].w = tw;
                        fs->thumb_rects[k].h = cell_h;
                    }
                    total_rows = (fs->thumb_rect_cnt + cols - 1) / cols;
                    fs->thumb_total_h = pad * 2 + total_rows * cell_h + (total_rows > 0 ? (total_rows - 1) * gap : 0);
                } else {
                    /* Mode 1: Justified aspect-fit gallery */
                    int pad = 4, gap = 4;
                    int avail_w = pw - pad * 2;
                    int target_h = fs->thumb_tile_w > 56 ? fs->thumb_tile_w : 116;
                    int row_start = 0;
                    int y = pad;
                    if (avail_w < 64) avail_w = 64;
                    fs->thumb_cols = 1;

                    while (row_start < fs->thumb_rect_cnt) {
                        double sum_ar = 0.0;
                        int row_end = row_start;
                        int row_cnt = 0;
                        int is_last_row = 0;
                        double row_h = (double)target_h;
                        int ih, x;

                        while (row_end < fs->thumb_rect_cnt) {
                            int ei = fs->thumb_rects[row_end].entry_idx;
                            double ar = (fs->entry_aspects && ei < fs->entry_aspects_cap)
                                            ? (double)fs->entry_aspects[ei] : 1.3333;
                            if (ar < 0.35) ar = 0.35;
                            if (ar > 3.20) ar = 3.20;
                            sum_ar += ar;
                            row_cnt++;
                            row_end++;
                            if (sum_ar * (double)target_h + (double)(gap * (row_cnt - 1)) >= (double)avail_w)
                                break;
                        }
                        if (row_end == fs->thumb_rect_cnt &&
                            sum_ar * (double)target_h + (double)(gap * (row_cnt - 1)) < (double)avail_w * 0.85) {
                            is_last_row = 1;
                        }
                        if (!is_last_row && sum_ar > 0.01) {
                            row_h = ((double)avail_w - (double)(gap * (row_cnt - 1))) / sum_ar;
                            if (row_h < (double)target_h * 0.55) row_h = (double)target_h * 0.55;
                            if (row_h > (double)target_h * 1.65) row_h = (double)target_h * 1.65;
                        }
                        ih = (int)(row_h + 0.5);
                        if (ih < 40) ih = 40;
                        x = pad;
                        for (int k = row_start; k < row_end; k++) {
                            int ei = fs->thumb_rects[k].entry_idx;
                            double ar = (fs->entry_aspects && ei < fs->entry_aspects_cap)
                                            ? (double)fs->entry_aspects[ei] : 1.3333;
                            int iw;
                            if (ar < 0.35) ar = 0.35;
                            if (ar > 3.20) ar = 3.20;
                            if (!is_last_row && k == row_end - 1) {
                                iw = (pad + avail_w) - x;
                                if (iw < 24) iw = (int)(ar * row_h + 0.5);
                            } else {
                                iw = (int)(ar * row_h + 0.5);
                                if (iw < 24) iw = 24;
                            }
                            fs->thumb_rects[k].x = x;
                            fs->thumb_rects[k].y = y;
                            fs->thumb_rects[k].w = iw;
                            fs->thumb_rects[k].h = ih;
                            x += iw + gap;
                        }
                        y += ih + gap;
                        row_start = row_end;
                    }
                    fs->thumb_total_h = y + pad;
                }

                max_sc = fs->thumb_total_h - ph;
                if (max_sc < 0) max_sc = 0;
                if (fs->thumb_follow_cursor && cur_ord >= 0) {
                    int cy0 = fs->thumb_rects[cur_ord].y;
                    int cy1 = cy0 + fs->thumb_rects[cur_ord].h;
                    if (cy0 < fs->thumb_scroll_y) fs->thumb_scroll_y = cy0 - 4;
                    else if (cy1 > fs->thumb_scroll_y + ph) fs->thumb_scroll_y = cy1 - ph + 4;
                    if (pass == 1 || fs->thumb_layout_mode == 0)
                        fs->thumb_follow_cursor = 0;
                }
                if (fs->thumb_scroll_y < 0) fs->thumb_scroll_y = 0;
                if (fs->thumb_scroll_y > max_sc) fs->thumb_scroll_y = max_sc;

                /* On pass 0 in gallery mode, probe visible cached thumbs for true aspect ratio before painting */
                if (pass == 0 && fs->thumb_layout_mode == 1 && fs->entry_aspects) {
                    for (int k = 0; k < fs->thumb_rect_cnt; k++) {
                        const FilerThumbRect *tr = &fs->thumb_rects[k];
                        int ty = r_prev.top + tr->y - fs->thumb_scroll_y;
                        int ei = tr->entry_idx;
                        LoadedImage th;
                        if (ty + tr->h < r_prev.top - ph || ty > r_prev.bottom + ph) continue;
                        memset(&th, 0, sizeof(th));
                        if (img_cache_get_thumb(fs->entries[ei].path, &th) && th.w > 0 && th.h > 0) {
                            float real_ar = (float)th.w / (float)th.h;
                            if (ei < fs->entry_aspects_cap && fabsf(real_ar - fs->entry_aspects[ei]) > 0.02f) {
                                fs->entry_aspects[ei] = real_ar;
                                relayout_needed = 1;
                            }
                            img_loader_free(&th);
                        }
                    }
                    if (relayout_needed) continue;
                }

                fs->thumb_follow_cursor = 0;
                pf_cnt = 0;
                for (int k = 0; k < fs->thumb_rect_cnt; k++) {
                    const FilerThumbRect *tr = &fs->thumb_rects[k];
                    int i = tr->entry_idx;
                    const FilerEntry *e = &fs->entries[i];
                    int tx = r_prev.left + tr->x;
                    int ty = r_prev.top + tr->y - fs->thumb_scroll_y;
                    int tw = tr->w;
                    int th_h = tr->h;
                    RECT tile_r;
                    if (ty + th_h < r_prev.top || ty > r_prev.bottom) continue;

                    SetRect(&tile_r, tx, ty, tx + tw, ty + th_h);
                    fill_solid(hdc, &tile_r, RGB(22, 26, 36));
                    {
                        LoadedImage th;
                        memset(&th, 0, sizeof(th));
                        if (img_cache_get_thumb(e->path, &th) && th.bgr && th.w > 0 && th.h > 0) {
                            BITMAPINFO bmi;
                            memset(&bmi, 0, sizeof(bmi));
                            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                            bmi.bmiHeader.biWidth = th.w;
                            bmi.bmiHeader.biHeight = -th.h;
                            bmi.bmiHeader.biPlanes = 1;
                            bmi.bmiHeader.biBitCount = 24;
                            bmi.bmiHeader.biCompression = BI_RGB;

                            if (fs->thumb_layout_mode == 0) {
                                /* Center-crop cover fill (edge-to-edge tight tiles) */
                                double tile_ar = (double)tw / (double)th_h;
                                double img_ar  = (double)th.w / (double)th.h;
                                int sx = 0, sy = 0, sw = th.w, sh = th.h;
                                if (img_ar > tile_ar) {
                                    sw = (int)(th.h * tile_ar + 0.5);
                                    if (sw < 1) sw = 1;
                                    if (sw > th.w) sw = th.w;
                                    sx = (th.w - sw) / 2;
                                } else {
                                    sh = (int)(th.w / tile_ar + 0.5);
                                    if (sh < 1) sh = 1;
                                    if (sh > th.h) sh = th.h;
                                    sy = (th.h - sh) / 2;
                                }
                                SetStretchBltMode(hdc, COLORONCOLOR);
                                StretchDIBits(hdc, tx, ty, tw, th_h,
                                              sx, th.h - sy - sh, sw, sh,
                                              th.bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                            } else {
                                /* Justified gallery: draw full image preserving aspect ratio */
                                SetStretchBltMode(hdc, HALFTONE);
                                SetBrushOrgEx(hdc, 0, 0, NULL);
                                StretchDIBits(hdc, tx, ty, tw, th_h,
                                              0, 0, th.w, th.h,
                                              th.bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                            }
                            img_loader_free(&th);
                        } else if (pf_cnt < 32) {
                            pf_jobs[pf_cnt++] = e->path;
                        }
                    }

                    if (i == fs->cursor) {
                        /* Thick, high-contrast cursor frame: 1px black + 4px bright yellow + 1px dark inner */
                        RECT b = tile_r;
                        draw_box_border(hdc, &b, RGB(10, 12, 16));
                        for (int k = 0; k < 4; k++) {
                            InflateRect(&b, -1, -1);
                            draw_box_border(hdc, &b, RGB(255, 228, 45));
                        }
                        InflateRect(&b, -1, -1);
                        draw_box_border(hdc, &b, RGB(18, 22, 30));
                        /* Bottom filename strip on active thumbnail */
                        if (th_h >= 48) {
                            RECT cap_r;
                            SetRect(&cap_r, tx + 5, ty + th_h - 22, tx + tw - 5, ty + th_h - 5);
                            fill_solid(hdc, &cap_r, RGB(16, 20, 30));
                            SelectObject(hdc, hfont_small);
                            SetTextColor(hdc, RGB(255, 236, 110));
                            DrawTextW(hdc, e->name, -1, &cap_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                        }
                    } else if (e->marked) {
                        RECT b2 = tile_r;
                        draw_box_border(hdc, &tile_r, RGB(255, 210, 80));
                        InflateRect(&b2, -1, -1);
                        draw_box_border(hdc, &b2, RGB(255, 210, 80));
                    } else if (fs->isearch_active && fs->isearch_match_flags && fs->isearch_match_flags[i]) {
                        RECT b2 = tile_r;
                        draw_box_border(hdc, &tile_r, RGB(120, 235, 145));
                        InflateRect(&b2, -1, -1);
                        draw_box_border(hdc, &b2, RGB(120, 235, 145));
                    }

                    if (e->rating > 0 && tw >= 140 && th_h >= 110) {
                        wchar_t stars[8];
                        int j;
                        RECT sr;
                        int bw = e->rating * 11 + 8;
                        if (bw > tw - 10) bw = tw - 10;
                        for (j = 0; j < e->rating && j < 5; j++) stars[j] = L'\u2605';
                        stars[j] = L'\0';
                        SetRect(&sr, tx + 5, ty + 5, tx + 5 + bw, ty + 21);
                        fill_solid(hdc, &sr, RGB(14, 16, 24));
                        SelectObject(hdc, hfont_small);
                        SetTextColor(hdc, RGB(255, 214, 64));
                        DrawTextW(hdc, stars, -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }

                    if (e->marked) {
                        RECT mk_r;
                        SetRect(&mk_r, tx + 3, ty + 3, tx + 19, ty + 19);
                        fill_solid(hdc, &mk_r, RGB(230, 185, 45));
                        SetTextColor(hdc, RGB(18, 18, 18));
                        DrawTextW(hdc, L"*", -1, &mk_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                }
                if (pf_cnt > 0)
                    img_cache_set_thumb_prefetch(pf_jobs, pf_cnt);
                break;
            }
        }
        RestoreDC(hdc, saved);
    } else {
        int pw = r_prev.right - r_prev.left;
        int ph = r_prev.bottom - r_prev.top;
        int info_h = 30;
        RECT r_img_area, r_info;
        SetRect(&r_img_area, r_prev.left + 10, r_prev.top + 10, r_prev.right - 10, r_prev.bottom - info_h - 6);
        SetRect(&r_info, r_prev.left + 8, r_prev.bottom - info_h, r_prev.right - 8, r_prev.bottom - 2);

        if (fs->preview_img.bgr && fs->preview_img.w > 0 && fs->preview_img.h > 0) {
            int aw = r_img_area.right - r_img_area.left;
            int ah = r_img_area.bottom - r_img_area.top;
            if (aw > 8 && ah > 8) {
                double sx = (double)aw / (double)fs->preview_img.w;
                double sy = (double)ah / (double)fs->preview_img.h;
                double sc = (sx < sy) ? sx : sy;
                if (sc > 1.0) sc = 1.0;
                int dw = (int)(fs->preview_img.w * sc + 0.5);
                int dh = (int)(fs->preview_img.h * sc + 0.5);
                int dx = r_img_area.left + (aw - dw) / 2;
                int dy = r_img_area.top + (ah - dh) / 2;
                if (dw > 0 && dh > 0) {
                    if (!fs->preview_hbm || fs->preview_hbm_dirty ||
                        fs->preview_hbm_w != dw || fs->preview_hbm_h != dh) {
                        HDC hTmp = CreateCompatibleDC(hdc);
                        HBITMAP hNew = CreateCompatibleBitmap(hdc, dw, dh);
                        if (hTmp && hNew) {
                            HGDIOBJ old = SelectObject(hTmp, hNew);
                            BITMAPINFO bmi;
                            memset(&bmi, 0, sizeof(bmi));
                            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                            bmi.bmiHeader.biWidth = fs->preview_img.w;
                            bmi.bmiHeader.biHeight = -fs->preview_img.h;
                            bmi.bmiHeader.biPlanes = 1;
                            bmi.bmiHeader.biBitCount = 24;
                            bmi.bmiHeader.biCompression = BI_RGB;
                            SetStretchBltMode(hTmp, HALFTONE);
                            SetBrushOrgEx(hTmp, 0, 0, NULL);
                            StretchDIBits(hTmp, 0, 0, dw, dh, 0, 0, fs->preview_img.w, fs->preview_img.h,
                                          fs->preview_img.bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
                            SelectObject(hTmp, old);
                            if (fs->preview_hbm) DeleteObject(fs->preview_hbm);
                            fs->preview_hbm = hNew;
                            fs->preview_hbm_w = dw;
                            fs->preview_hbm_h = dh;
                            fs->preview_hbm_dirty = 0;
                        } else {
                            if (hNew) DeleteObject(hNew);
                        }
                        if (hTmp) DeleteDC(hTmp);
                    }
                    if (fs->preview_hbm) {
                        HDC hSrc = CreateCompatibleDC(hdc);
                        if (hSrc) {
                            HGDIOBJ old = SelectObject(hSrc, fs->preview_hbm);
                            BitBlt(hdc, dx, dy, dw, dh, hSrc, 0, 0, SRCCOPY);
                            SelectObject(hSrc, old);
                            DeleteDC(hSrc);
                        }
                    }
                }
            }
        } else if (fs->preview_is_text && fs->preview_text[0]) {
            SelectObject(hdc, hfont_small);
            SetTextColor(hdc, RGB(212, 224, 240));
            DrawTextW(hdc, fs->preview_text, -1, &r_img_area,
                      DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        } else if (fs->cursor >= 0 && fs->cursor < fs->count) {
            const FilerEntry *e = &fs->entries[fs->cursor];
            wchar_t card[256];
            if (e->is_parent) wcscpy(card, L"[\u89AA\u30D5\u30A9\u30EB\u30C0\u3078\u623B\u308B]\n\nEnter / Backspace");
            else if (e->is_dir) _snwprintf(card, 255, L"[\u30D5\u30A9\u30EB\u30C0]\n%ls\n\nEnter \u3067\u958B\u304F", e->name);
            else if (e->is_archive) _snwprintf(card, 255, L"[\u66F8\u5EAB\u30D5\u30A1\u30A4\u30EB]\n%ls\n\nEnter \u3067\u8868\u793A\u30E2\u30FC\u30C9\u3078", e->name);
            else if (fs->preview_err) _snwprintf(card, 255, L"\u30D7\u30EC\u30D3\u30E5\u30FC\u3092\u8AAD\u307F\u8FBC\u3081\u307E\u305B\u3093\u3067\u3057\u305F\n%ls", e->name);
            else _snwprintf(card, 255, L"%ls\n\nEnter \u3067\u95A2\u9023\u4ED8\u3051\u8D77\u52D5", e->name);
            card[255] = L'\0';
            SelectObject(hdc, hfont_ui);
            SetTextColor(hdc, RGB(150, 165, 195));
            DrawTextW(hdc, card, -1, &r_img_area, DT_CENTER | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX);
        }

        /* Preview footer info */
        if (pw > 100 && ph > 60 && fs->cursor >= 0 && fs->cursor < fs->count) {
            const FilerEntry *e = &fs->entries[fs->cursor];
            wchar_t info[320], sz_s[32], at_s[5];
            fmt_size_short(e->size, sz_s, 32);
            fmt_attrs_str(e->attrs, at_s);
            if (fs->preview_img.bgr) {
                _snwprintf(info, 319, L"%ls   |   %d x %d px   |   %ls   |   [%ls]",
                           e->name, fs->preview_img.w, fs->preview_img.h, sz_s, at_s);
            } else {
                _snwprintf(info, 319, L"%ls   |   %ls   |   [%ls]",
                           e->name, e->is_dir ? L"<DIR>" : sz_s, at_s);
            }
            info[319] = L'\0';
            SelectObject(hdc, hfont_small);
            SetTextColor(hdc, RGB(195, 210, 235));
            DrawTextW(hdc, info, -1, &r_info, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
    }

    /* 4.5. Migemo Incremental Search bar (floating at bottom of content when active) */
    if (fs->isearch_active) {
        RECT r_sb;
        wchar_t sline[320];
        SetRect(&r_sb, left_x + 4, content_bot - 30, cw - 4, content_bot - 2);
        fill_solid(hdc, &r_sb, RGB(22, 34, 52));
        draw_box_border(hdc, &r_sb, RGB(110, 185, 255));
        _snwprintf(sline, 319,
                   L_(L"  Migemo\u691C\u7D22 [%ls]:  %ls_    (%d/%d\u4EF6)    [\u2193/\u2191:\u524D\u5F8C  Enter:\u78BA\u5B9A  Esc:\u89E3\u9664]",
                      L"  Migemo Search [%ls]:  %ls_    (%d/%d)    [Down/Up:Next/Prev  Enter:OK  Esc:Cancel]"),
                   migemo_search_has_dll() ? L"DLL" : L_(L"\u304B\u306A", L"Kana"),
                   fs->isearch_query, fs->isearch_match_idx, fs->isearch_match_cnt);
        sline[319] = L'\0';
        SelectObject(hdc, hfont_small);
        SetTextColor(hdc, RGB(255, 238, 155));
        DrawTextW(hdc, sline, -1, &r_sb, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }

    /* 5. Bottom FD Status & Command Bar */
    {
        RECT r_pinfo;
        wchar_t ptxt[MAX_PATH * 2 + 64];
        SetRect(&r_pinfo, r_bot.left + 10, r_bot.top + 2, r_bot.right - 10, r_bot.top + 22);
        SelectObject(hdc, hfont_small);
        if (fs->partner_valid && fs->partner_dir[0]) {
            _snwprintf(ptxt, MAX_PATH * 2 + 63,
                       L_(L"\u76F8\u624B\u7A93 (\u51E6\u7406\u5148): %ls   [Tab: \u76F8\u624B\u7A93\u3078\u79FB\u52D5]",
                          L"Partner (Dest): %ls   [Tab: Switch to Partner]"),
                       fs->partner_dir);
            SetTextColor(hdc, RGB(130, 225, 175));
        } else {
            wcscpy(ptxt, L_(L"\u76F8\u624B\u7A93: \u306A\u3057  (Shift+N \u3067\u76F8\u624B\u7A93\u3092\u8D77\u52D5 / 2\u679A\u76EE\u3092\u958B\u304F\u3068\u81EA\u52D5\u9023\u52D5)",
                            L"Partner: None  (Shift+N to open a partner File Manager window)"));
            SetTextColor(hdc, RGB(165, 175, 198));
        }
        ptxt[MAX_PATH * 2 + 63] = L'\0';
        DrawTextW(hdc, ptxt, -1, &r_pinfo, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        /* Interactive FD key buttons */
        {
            const wchar_t *cmds[11] = {
                L"[SPC]Mark", L"[C]Copy", L"[M]Move", L"[D]Del", L"[R]Ren",
                L"[K]Mkdir", L"[L]Logdisk", L"[A]Attrib", L"[F]Filter", L"[S]Sort",
                L_(L"[Tab]\u76F8\u624B\u7A93", L"[Tab]Partner")
            };
            int bx = r_bot.left + 8;
            int by1 = r_bot.top + 24;
            int by2 = r_bot.bottom - 4;
            fs->cmd_btn_cnt = 11;
            for (int i = 0; i < 11; i++) {
                SIZE sz = {0, 0};
                int bw;
                GetTextExtentPoint32W(hdc, cmds[i], (int)wcslen(cmds[i]), &sz);
                bw = sz.cx + 12;
                if (bx + bw > r_bot.right - 6) {
                    SetRectEmpty(&fs->rc_cmd_btns[i]);
                    continue;
                }
                SetRect(&fs->rc_cmd_btns[i], bx, by1, bx + bw, by2);
                fill_solid(hdc, &fs->rc_cmd_btns[i], RGB(34, 42, 58));
                draw_box_border(hdc, &fs->rc_cmd_btns[i], RGB(64, 78, 108));
                SetTextColor(hdc, RGB(228, 236, 250));
                DrawTextW(hdc, cmds[i], -1, &fs->rc_cmd_btns[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                bx += bw + 4;
            }
        }
    }

    /* 6. FD Overlays: Logdisk (L) / Attrib (A) */
    if (fs->overlay == FILER_OVL_LOGDISK) {
        int ow = 420;
        int row_h = 26;
        int oh = 64 + fs->drive_cnt * row_h;
        int ox = left_x + (avail_w - ow) / 2;
        int oy = top_y + (ch - top_y - oh) / 2;
        RECT box, hdr;
        if (oy < top_y + 12) oy = top_y + 12;
        SetRect(&box, ox, oy, ox + ow, oy + oh);
        fill_solid(hdc, &box, RGB(22, 27, 40));
        draw_box_border(hdc, &box, RGB(105, 165, 255));

        SetRect(&hdr, ox + 12, oy + 8, ox + ow - 12, oy + 32);
        SelectObject(hdc, hfont_ui);
        SetTextColor(hdc, RGB(255, 225, 125));
        DrawTextW(hdc, L"Logdisk (\u30C9\u30E9\u30A4\u30D6\u5207\u66FF)  -  \u30AD\u30FC A-Z / Enter / Esc",
                  -1, &hdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, hfont_small);
        for (int i = 0; i < fs->drive_cnt; i++) {
            const FilerDriveInfo *di = &fs->drives[i];
            RECT rr;
            wchar_t line[160], fsz[32], tsz[32];
            SetRect(&rr, ox + 10, oy + 38 + i * row_h, ox + ow - 10, oy + 38 + (i + 1) * row_h - 2);
            fs->drive_rects[i] = rr;
            if (i == fs->drive_sel)
                fill_solid(hdc, &rr, RGB(46, 86, 150));
            fmt_size_short(di->free_bytes, fsz, 32);
            fmt_size_short(di->total_bytes, tsz, 32);
            _snwprintf(line, 159, L"  [%lc:]  %-10ls  %-14ls  \u7A7A\u304D %ls / %ls",
                       di->letter, di->type_str, di->label[0] ? di->label : L"-", fsz, tsz);
            line[159] = L'\0';
            SetTextColor(hdc, (i == fs->drive_sel) ? RGB(255, 255, 255) : RGB(220, 228, 244));
            DrawTextW(hdc, line, -1, &rr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    } else if (fs->overlay == FILER_OVL_ATTRIB) {
        int ow = 360, oh = 210;
        int ox = left_x + (avail_w - ow) / 2;
        int oy = top_y + (ch - top_y - oh) / 2;
        RECT box, hdr;
        static const DWORD bits[4] = {
            FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN,
            FILE_ATTRIBUTE_SYSTEM, FILE_ATTRIBUTE_ARCHIVE
        };
        static const wchar_t *lbls[4] = {
            L"[R] \u8AAD\u307F\u53D6\u308A\u5C02\u7528 (ReadOnly)",
            L"[H] \u96A0\u3057\u30D5\u30A1\u30A4\u30EB (Hidden)",
            L"[S] \u30B7\u30B9\u30C6\u30E0 (System)",
            L"[A] \u30A2\u30FC\u30AB\u30A4\u30D6 (Archive)"
        };
        wchar_t title[96];

        SetRect(&box, ox, oy, ox + ow, oy + oh);
        fill_solid(hdc, &box, RGB(22, 27, 40));
        draw_box_border(hdc, &box, RGB(105, 165, 255));

        _snwprintf(title, 95, L"Attrib (\u5C5E\u6027\u5909\u66F4) - \u5BFE\u8C61: %d \u4EF6", fs->attrib_target_cnt);
        SetRect(&hdr, ox + 14, oy + 10, ox + ow - 14, oy + 34);
        SelectObject(hdc, hfont_ui);
        SetTextColor(hdc, RGB(255, 225, 125));
        DrawTextW(hdc, title, -1, &hdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, hfont_small);
        for (int i = 0; i < 4; i++) {
            RECT rr;
            int on = (fs->attrib_mask & bits[i]) != 0;
            wchar_t line[96];
            SetRect(&rr, ox + 18, oy + 44 + i * 28, ox + ow - 18, oy + 44 + i * 28 + 24);
            fs->attrib_rects[i] = rr;
            fill_solid(hdc, &rr, on ? RGB(42, 82, 136) : RGB(32, 38, 52));
            draw_box_border(hdc, &rr, on ? RGB(100, 165, 250) : RGB(62, 74, 98));
            _snwprintf(line, 95, L"  %ls  %ls", on ? L"[x]" : L"[ ]", lbls[i]);
            SetTextColor(hdc, on ? RGB(255, 255, 255) : RGB(200, 210, 230));
            DrawTextW(hdc, line, -1, &rr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }

        SetRect(&fs->attrib_rects[4], ox + ow - 166, oy + oh - 36, ox + ow - 92, oy + oh - 10);
        SetRect(&fs->attrib_rects[5], ox + ow - 84,  oy + oh - 36, ox + ow - 14, oy + oh - 10);
        fill_solid(hdc, &fs->attrib_rects[4], RGB(44, 125, 76));
        fill_solid(hdc, &fs->attrib_rects[5], RGB(78, 56, 62));
        SetTextColor(hdc, RGB(255, 255, 255));
        DrawTextW(hdc, L"\u9069\u7528(Enter)", -1, &fs->attrib_rects[4], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DrawTextW(hdc, L"\u4E2D\u6B62(Esc)", -1, &fs->attrib_rects[5], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (fs->overlay == FILER_OVL_DEST) {
        int avail_w = cw - left_x - 32;
        int avail_h = ch - top_y - 36;
        int ow = (avail_w > 940) ? 940 : avail_w;
        int oh = (avail_h > 580) ? 580 : avail_h;
        if (ow < 420) ow = 420;
        if (oh < 280) oh = 280;
        int ox = left_x + (cw - left_x - ow) / 2;
        int oy = top_y + (ch - top_y - oh) / 2;
        RECT ov = { ox, oy, ox + ow, oy + oh };
        RECT hdr = { ox + 12, oy + 8, ox + ow - 12, oy + 32 };
        RECT pth = { ox + 12, oy + 34, ox + ow - 12, oy + 54 };
        RECT guide = { ox + 12, oy + oh - 58, ox + ow - 12, oy + oh - 40 };
        wchar_t title[128];
        int row_h = 22;
        int cols = (ow >= 740) ? 3 : ((ow >= 500) ? 2 : 1);
        int vis_rows, col_w, page_cap;

        fill_solid(hdc, &ov, RGB(22, 26, 36));
        draw_box_border(hdc, &ov, fs->dest_is_move ? RGB(235, 175, 70) : RGB(95, 165, 250));

        _snwprintf(title, 127,
                   L_(L"%ls\u5148\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E  (%d \u4EF6 / \u5019\u88DC %d)", L"Select %ls Destination  (%d item(s) / %d folders)"),
                   fs->dest_is_move ? L_(L"\u79FB\u52D5", L"Move") : L_(L"\u30B3\u30D4\u30FC", L"Copy"),
                   fs->dest_src_cnt, fs->dest_cnt);
        title[127] = L'\0';
        SelectObject(hdc, hfont_ui);
        SetTextColor(hdc, fs->dest_is_move ? RGB(255, 215, 120) : RGB(150, 210, 255));
        DrawTextW(hdc, title, -1, &hdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        fill_solid(hdc, &pth, RGB(14, 17, 24));
        draw_box_border(hdc, &pth, RGB(52, 62, 82));
        SelectObject(hdc, hfont_small);
        SetTextColor(hdc, RGB(220, 232, 248));
        pth.left += 6;
        DrawTextW(hdc, fs->dest_dir, -1, &pth, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

        SetRect(&fs->dest_list_rc, ox + 12, oy + 60, ox + ow - 12, oy + oh - 62);
        fill_solid(hdc, &fs->dest_list_rc, RGB(16, 19, 26));
        draw_box_border(hdc, &fs->dest_list_rc, RGB(52, 62, 82));

        vis_rows = (fs->dest_list_rc.bottom - fs->dest_list_rc.top - 4) / row_h;
        if (vis_rows < 1) vis_rows = 1;
        fs->dest_cols = cols;
        fs->dest_vis_rows = vis_rows;
        col_w = (fs->dest_list_rc.right - fs->dest_list_rc.left - 4) / cols;
        page_cap = vis_rows * cols;

        if (fs->dest_sel < fs->dest_scroll) fs->dest_scroll = (fs->dest_sel / vis_rows) * vis_rows;
        if (fs->dest_sel >= fs->dest_scroll + page_cap)
            fs->dest_scroll = ((fs->dest_sel - page_cap + vis_rows) / vis_rows) * vis_rows;
        if (fs->dest_scroll < 0) fs->dest_scroll = 0;

        /* Subtle vertical column dividers */
        if (cols > 1) {
            HPEN dpen = CreatePen(PS_SOLID, 1, RGB(34, 40, 54));
            HGDIOBJ op = SelectObject(hdc, dpen);
            for (int c = 1; c < cols; c++) {
                int lx = fs->dest_list_rc.left + 2 + c * col_w;
                MoveToEx(hdc, lx, fs->dest_list_rc.top + 2, NULL);
                LineTo(hdc, lx, fs->dest_list_rc.bottom - 2);
            }
            SelectObject(hdc, op);
            DeleteObject(dpen);
        }

        for (int slot = 0; slot < page_cap; slot++) {
            int idx = fs->dest_scroll + slot;
            if (idx >= fs->dest_cnt) break;
            int c = slot / vis_rows;
            int r = slot % vis_rows;
            RECT rr = {
                fs->dest_list_rc.left + 3 + c * col_w,
                fs->dest_list_rc.top + 2 + r * row_h,
                fs->dest_list_rc.left + 2 + (c + 1) * col_w - 2,
                fs->dest_list_rc.top + 2 + (r + 1) * row_h - 1
            };
            int is_sel = (idx == fs->dest_sel);
            if (is_sel)
                fill_solid(hdc, &rr, (fs->dest_kinds[idx] == 0) ? RGB(38, 108, 72) : RGB(45, 92, 165));
            SetTextColor(hdc, is_sel ? RGB(255, 255, 255)
                             : (fs->dest_kinds[idx] == 0 ? RGB(140, 235, 175)
                                : (fs->dest_kinds[idx] == 2 ? RGB(255, 215, 120) : RGB(215, 224, 240))));
            rr.left += 6;
            DrawTextW(hdc, fs->dest_names[idx], -1, &rr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }

        SetTextColor(hdc, RGB(150, 162, 185));
        DrawTextW(hdc, L_(L"[Enter]\u5B9F\u884C  [\u2192/W\u30AF\u30EA\u30C3\u30AF]\u4E2D\u3078  [\u2190/BS]\u4E0A\u3078  [L]\u30C9\u30E9\u30A4\u30D6  [K]\u65B0\u898F\u30D5\u30A9\u30EB\u30C0  [Tab]\u30D1\u30B9\u5165\u529B",
                          L"[Enter]Run  [Right/DblClk]Open  [Left/BS]Up  [L]Drives  [K]NewDir  [Tab]Type Path"),
                  -1, &guide, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        {
            int by = oy + oh - 34, bh = 24;
            SetRect(&fs->dest_btns[0], ox + 12,       by, ox + 148, by + bh);
            SetRect(&fs->dest_btns[1], ox + 156,      by, ox + 264, by + bh);
            SetRect(&fs->dest_btns[2], ox + 272,      by, ox + 372, by + bh);
            SetRect(&fs->dest_btns[3], ox + ow - 102, by, ox + ow - 12, by + bh);
            fill_solid(hdc, &fs->dest_btns[0], fs->dest_is_move ? RGB(175, 110, 32) : RGB(40, 120, 76));
            fill_solid(hdc, &fs->dest_btns[1], RGB(44, 72, 118));
            fill_solid(hdc, &fs->dest_btns[2], RGB(52, 62, 82));
            fill_solid(hdc, &fs->dest_btns[3], RGB(78, 54, 60));
            SetTextColor(hdc, RGB(255, 255, 255));
            DrawTextW(hdc, fs->dest_is_move ? L_(L"\u3053\u3053\u3078\u79FB\u52D5(Enter)", L"Move Here(Enter)")
                                            : L_(L"\u3053\u3053\u3078\u30B3\u30D4\u30FC(Enter)", L"Copy Here(Enter)"),
                      -1, &fs->dest_btns[0], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawTextW(hdc, L_(L"\u4E2D\u306B\u5165\u308B(\u2192)", L"Open(\u2192)"), -1, &fs->dest_btns[1], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawTextW(hdc, L_(L"\u65B0\u898F\u30D5\u30A9\u30EB\u30C0(K)", L"NewDir(K)"), -1, &fs->dest_btns[2], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DrawTextW(hdc, L_(L"\u4E2D\u6B62(Esc)", L"Cancel(Esc)"), -1, &fs->dest_btns[3], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

/* -------------------------------------------------------------------------
 * Keyboard & Mouse handlers
 * ------------------------------------------------------------------------- */

int filer_on_keydown(FilerState *fs, HWND hwnd, WPARAM vk, wchar_t *out_path, size_t out_cap)
{
    int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    fs->status_msg[0] = L'\0';

    /* Overlay key handling first */
    if (fs->overlay == FILER_OVL_LOGDISK) {
        if (vk == VK_ESCAPE) {
            fs->overlay = FILER_OVL_NONE;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_UP && fs->drive_cnt > 0) {
            fs->drive_sel = (fs->drive_sel + fs->drive_cnt - 1) % fs->drive_cnt;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_DOWN && fs->drive_cnt > 0) {
            fs->drive_sel = (fs->drive_sel + 1) % fs->drive_cnt;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_RETURN && fs->drive_sel >= 0 && fs->drive_sel < fs->drive_cnt) {
            wchar_t root[4];
            wcscpy(root, fs->drives[fs->drive_sel].root);
            fs->overlay = FILER_OVL_NONE;
            filer_set_dir(fs, root, NULL);
            return FILER_ACT_REDRAW;
        }
        if (vk >= 'A' && vk <= 'Z') {
            for (int i = 0; i < fs->drive_cnt; i++) {
                if (fs->drives[i].letter == (wchar_t)vk) {
                    wchar_t root[4];
                    wcscpy(root, fs->drives[i].root);
                    fs->overlay = FILER_OVL_NONE;
                    filer_set_dir(fs, root, NULL);
                    return FILER_ACT_REDRAW;
                }
            }
        }
        return FILER_ACT_NONE;
    }

    if (fs->overlay == FILER_OVL_DEST) {
        if (vk == VK_ESCAPE) {
            fs->overlay = FILER_OVL_NONE;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_UP && fs->dest_cnt > 0) {
            fs->dest_sel = (fs->dest_sel + fs->dest_cnt - 1) % fs->dest_cnt;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_DOWN && fs->dest_cnt > 0) {
            fs->dest_sel = (fs->dest_sel + 1) % fs->dest_cnt;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_LEFT || vk == VK_BACK) {
            for (int i = 0; i < fs->dest_cnt; i++) {
                if (fs->dest_kinds[i] == 1) {
                    wchar_t par[MAX_PATH * 2];
                    wcsncpy(par, fs->dest_paths[i], MAX_PATH * 2 - 1);
                    par[MAX_PATH * 2 - 1] = L'\0';
                    filer_dest_populate(fs, par);
                    return FILER_ACT_REDRAW;
                }
            }
            return FILER_ACT_NONE;
        }
        if (vk == VK_RIGHT && fs->dest_sel >= 0 && fs->dest_sel < fs->dest_cnt) {
            if (fs->dest_kinds[fs->dest_sel] != 0) {
                wchar_t nxt[MAX_PATH * 2];
                wcsncpy(nxt, fs->dest_paths[fs->dest_sel], MAX_PATH * 2 - 1);
                nxt[MAX_PATH * 2 - 1] = L'\0';
                filer_dest_populate(fs, nxt);
                return FILER_ACT_REDRAW;
            }
            return FILER_ACT_NONE;
        }
        if (vk == 'L') {
            DWORD drv = GetLogicalDrives();
            fs->dest_cnt = 0;
            fs->dest_sel = 0;
            fs->dest_scroll = 0;
            for (int d = 0; d < 26 && fs->dest_cnt < 256; d++) {
                if (drv & (1u << d)) {
                    wchar_t rt[4] = { (wchar_t)(L'A' + d), L':', L'\\', L'\0' };
                    wchar_t vol[64] = L"";
                    GetVolumeInformationW(rt, vol, 63, NULL, NULL, NULL, NULL, 0);
                    _snwprintf(fs->dest_names[fs->dest_cnt], MAX_PATH - 1, L"[%lc:\\]  %ls",
                               (wchar_t)(L'A' + d), vol[0] ? vol : L"Drive");
                    wcscpy(fs->dest_paths[fs->dest_cnt], rt);
                    fs->dest_kinds[fs->dest_cnt] = 1; /* Enter opens drive */
                    fs->dest_cnt++;
                }
            }
            return FILER_ACT_REDRAW;
        }
        if (vk == 'K') {
            wchar_t name[MAX_PATH] = L"";
            if (filer_prompt_text(hwnd, L_(L"\u65B0\u898F\u30D5\u30A9\u30EB\u30C0\u4F5C\u6210", L"New Folder"),
                                  L_(L"\u4F5C\u6210\u3059\u308B\u30D5\u30A9\u30EB\u30C0\u540D:", L"Folder name:"),
                                  name, MAX_PATH - 1) && name[0]) {
                wchar_t full[MAX_PATH * 2];
                size_t len = wcslen(fs->dest_dir);
                _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls%ls",
                           fs->dest_dir, (len > 0 && fs->dest_dir[len - 1] == L'\\') ? L"" : L"\\", name);
                full[MAX_PATH * 2 - 1] = L'\0';
                if (CreateDirectoryW(full, NULL))
                    filer_dest_populate(fs, full);
            }
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_TAB) {
            wchar_t typed[MAX_PATH * 2];
            wcsncpy(typed, fs->dest_dir, MAX_PATH * 2 - 1);
            typed[MAX_PATH * 2 - 1] = L'\0';
            if (filer_prompt_text(hwnd, fs->dest_is_move ? L_(L"\u79FB\u52D5\u5148\u30D1\u30B9\u5165\u529B", L"Move Destination")
                                                         : L_(L"\u30B3\u30D4\u30FC\u5148\u30D1\u30B9\u5165\u529B", L"Copy Destination"),
                                  L_(L"\u5B9B\u5148\u30D5\u30A9\u30EB\u30C0\u30D1\u30B9:", L"Destination folder path:"),
                                  typed, MAX_PATH * 2 - 1) && typed[0]) {
                fs->overlay = FILER_OVL_NONE;
                filer_copy_or_move_to_dir(fs, hwnd, typed, fs->dest_is_move);
            }
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_RETURN && fs->dest_sel >= 0 && fs->dest_sel < fs->dest_cnt) {
            int kind = fs->dest_kinds[fs->dest_sel];
            wchar_t target[MAX_PATH * 2];
            wcsncpy(target, fs->dest_paths[fs->dest_sel], MAX_PATH * 2 - 1);
            target[MAX_PATH * 2 - 1] = L'\0';
            if (kind == 1) {
                filer_dest_populate(fs, target);
                return FILER_ACT_REDRAW;
            }
            fs->overlay = FILER_OVL_NONE;
            filer_copy_or_move_to_dir(fs, hwnd, target, fs->dest_is_move);
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    }

    if (fs->overlay == FILER_OVL_ATTRIB) {
        if (vk == VK_ESCAPE) {
            fs->overlay = FILER_OVL_NONE;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_RETURN) {
            filer_apply_attrib(fs);
            return FILER_ACT_REDRAW;
        }
        if (vk == 'R') { fs->attrib_mask ^= FILE_ATTRIBUTE_READONLY; return FILER_ACT_REDRAW; }
        if (vk == 'H') { fs->attrib_mask ^= FILE_ATTRIBUTE_HIDDEN;   return FILER_ACT_REDRAW; }
        if (vk == 'S') { fs->attrib_mask ^= FILE_ATTRIBUTE_SYSTEM;   return FILER_ACT_REDRAW; }
        if (vk == 'A') { fs->attrib_mask ^= FILE_ATTRIBUTE_ARCHIVE;  return FILER_ACT_REDRAW; }
        return FILER_ACT_NONE;
    }

    if (fs->isearch_active) {
        if (vk == VK_ESCAPE) {
            fs->isearch_active = 0;
            fs->isearch_query[0] = L'\0';
            fs->isearch_match_cnt = 0;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_RETURN) {
            fs->isearch_active = 0;
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_BACK) {
            size_t len = wcslen(fs->isearch_query);
            if (len > 0) {
                fs->isearch_query[len - 1] = L'\0';
                filer_isearch_recompute(fs, 1);
            } else {
                fs->isearch_active = 0;
            }
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_DOWN || (ctrl && vk == 'N')) {
            filer_isearch_step(fs, 1);
            return FILER_ACT_REDRAW;
        }
        if (vk == VK_UP || (ctrl && vk == 'P')) {
            filer_isearch_step(fs, -1);
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    }

    switch (vk) {
    case VK_UP:
        if (fs->cursor > 0) {
            fs->cursor--;
            fs->scroll_follow_cursor = 1;
            fs->thumb_follow_cursor = 1;
            if (fs->right_pane_mode == 1) filer_update_preview(fs);
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    case VK_DOWN:
        if (fs->cursor + 1 < fs->count) {
            fs->cursor++;
            fs->scroll_follow_cursor = 1;
            fs->thumb_follow_cursor = 1;
            if (fs->right_pane_mode == 1) filer_update_preview(fs);
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    case VK_PRIOR:
        fs->cursor -= 15;
        if (fs->cursor < 0) fs->cursor = 0;
        fs->scroll_follow_cursor = 1;
        fs->thumb_follow_cursor = 1;
        if (fs->right_pane_mode == 1) filer_update_preview(fs);
        return FILER_ACT_REDRAW;
    case VK_NEXT:
        fs->cursor += 15;
        if (fs->cursor >= fs->count) fs->cursor = fs->count > 0 ? fs->count - 1 : 0;
        fs->scroll_follow_cursor = 1;
        fs->thumb_follow_cursor = 1;
        if (fs->right_pane_mode == 1) filer_update_preview(fs);
        return FILER_ACT_REDRAW;
    case VK_HOME:
        fs->cursor = 0;
        fs->scroll_follow_cursor = 1;
        fs->thumb_follow_cursor = 1;
        if (fs->right_pane_mode == 1) filer_update_preview(fs);
        return FILER_ACT_REDRAW;
    case VK_END:
        fs->cursor = fs->count > 0 ? fs->count - 1 : 0;
        fs->scroll_follow_cursor = 1;
        fs->thumb_follow_cursor = 1;
        if (fs->right_pane_mode == 1) filer_update_preview(fs);
        return FILER_ACT_REDRAW;
    case VK_RETURN:
        return filer_enter_current(fs, hwnd, out_path, out_cap);
    case VK_BACK:
        if (fs->count > 0 && fs->entries[0].is_parent) {
            fs->cursor = 0;
            return filer_enter_current(fs, hwnd, out_path, out_cap);
        }
        return FILER_ACT_NONE;
    case VK_SPACE:
        if (fs->cursor >= 0 && fs->cursor < fs->count && !fs->entries[fs->cursor].is_parent) {
            fs->entries[fs->cursor].marked = !fs->entries[fs->cursor].marked;
            if (fs->cursor + 1 < fs->count) {
                fs->cursor++;
                fs->scroll_follow_cursor = 1;
                filer_update_preview(fs);
            }
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    case VK_MULTIPLY:
        for (int i = 0; i < fs->count; i++) {
            if (!fs->entries[i].is_parent)
                fs->entries[i].marked = !fs->entries[i].marked;
        }
        return FILER_ACT_REDRAW;
    case VK_TAB: {
        HWND hp = filer_find_partner_window(hwnd);
        if (hp) {
            if (IsIconic(hp)) ShowWindow(hp, SW_RESTORE);
            SetForegroundWindow(hp);
        } else {
            wcsncpy(fs->status_msg, L"\u76F8\u624B\u7A93\u304C\u898B\u3064\u304B\u308A\u307E\u305B\u3093 (Shift+N \u3067\u8D77\u52D5)", 255);
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    }
    case VK_F5:
        filer_refresh(fs);
        filer_query_partner_dir(fs, hwnd);
        wcsncpy(fs->status_msg, L"\u6700\u65B0\u306E\u72B6\u614B\u306B\u66F4\u65B0\u3057\u307E\u3057\u305F", 255);
        return FILER_ACT_REDRAW;
    case 'C':
        if (!ctrl) {
            filer_do_copy_or_move(fs, hwnd, 0);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'M':
        if (!ctrl) {
            filer_do_copy_or_move(fs, hwnd, 1);
            return FILER_ACT_REDRAW;
        }
        break;
    case VK_NUMPAD0:
    case VK_NUMPAD1:
    case VK_NUMPAD2:
    case VK_NUMPAD3:
    case VK_NUMPAD4:
    case VK_NUMPAD5:
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
        if (ctrl && shift && vk >= '0' && vk <= '5') {
            int mr = (int)(vk - '0');
            fs->min_rating = mr;
            filer_refresh(fs);
            if (mr > 0)
                _snwprintf(fs->status_msg, 127, L"%ls: \u2605%d+",
                           L_(L"\u2605\u30D5\u30A3\u30EB\u30BF", L"Rating Filter"), mr);
            else
                wcsncpy(fs->status_msg, L_(L"\u2605\u30D5\u30A3\u30EB\u30BF: \u89E3\u9664", L"Rating Filter: All"), 127);
            fs->status_msg[127] = L'\0';
            return FILER_ACT_REDRAW;
        }
        if ((vk >= VK_NUMPAD0 && vk <= VK_NUMPAD5) || (shift && !ctrl && vk >= '0' && vk <= '5')) {
            int r = (vk >= VK_NUMPAD0) ? (int)(vk - VK_NUMPAD0) : (int)(vk - '0');
            int marked_cnt = 0, applied = 0;
            for (int i = 0; i < fs->count; i++)
                if (fs->entries[i].marked && fs->entries[i].is_image) marked_cnt++;
            if (marked_cnt > 0) {
                for (int i = 0; i < fs->count; i++) {
                    if (fs->entries[i].marked && fs->entries[i].is_image) {
                        if (xmp_write_rating(fs->entries[i].path, r)) {
                            fs->entries[i].rating = r;
                            applied++;
                        }
                    }
                }
            } else if (fs->cursor >= 0 && fs->cursor < fs->count && fs->entries[fs->cursor].is_image) {
                if (xmp_write_rating(fs->entries[fs->cursor].path, r)) {
                    fs->entries[fs->cursor].rating = r;
                    applied = 1;
                }
            }
            if (applied > 0) {
                wchar_t stars[8];
                xmp_format_stars(r, stars, 8);
                _snwprintf(fs->status_msg, 127, L"XMP %ls: %ls (%d/5) [%d]",
                           L_(L"\u30EC\u30FC\u30C6\u30A3\u30F3\u30B0", L"Rating"), stars, r, applied);
                fs->status_msg[127] = L'\0';
                return FILER_ACT_REDRAW;
            }
            break;
        }
        break;
    case 'D':
    case VK_DELETE:
        if (!ctrl) {
            filer_do_delete(fs, hwnd);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'R':
        if (ctrl) {
            filer_refresh(fs);
            filer_query_partner_dir(fs, hwnd);
            return FILER_ACT_REDRAW;
        }
        filer_do_rename(fs, hwnd);
        return FILER_ACT_REDRAW;
    case 'K':
        if (!ctrl) {
            filer_do_mkdir(fs, hwnd);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'L':
        if (!ctrl) {
            filer_open_logdisk(fs);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'A':
        if (ctrl) {
            int any_unmarked = 0;
            for (int i = 0; i < fs->count; i++)
                if (!fs->entries[i].is_parent && !fs->entries[i].marked) { any_unmarked = 1; break; }
            for (int i = 0; i < fs->count; i++)
                if (!fs->entries[i].is_parent) fs->entries[i].marked = any_unmarked;
            return FILER_ACT_REDRAW;
        }
        filer_open_attrib(fs);
        return FILER_ACT_REDRAW;
    case 'F':
        if (ctrl) {
            fs->isearch_active = 1;
            fs->isearch_query[0] = L'\0';
            filer_isearch_recompute(fs, 0);
            return FILER_ACT_REDRAW;
        }
        filer_do_filter(fs, hwnd);
        return FILER_ACT_REDRAW;
    case VK_OEM_2: /* '/' -> Migemo incremental search */
        if (!ctrl) {
            fs->isearch_active = 1;
            fs->isearch_query[0] = L'\0';
            filer_isearch_recompute(fs, 0);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'T':
        if (!ctrl) {
            if (fs->right_pane_mode != 0) {
                fs->right_pane_mode = 0;
            } else {
                fs->thumb_layout_mode = !fs->thumb_layout_mode;
            }
            fs->thumb_follow_cursor = 1;
            wcsncpy(fs->status_msg,
                    fs->thumb_layout_mode ? L"\u8868\u793A: \u30AE\u30E3\u30E9\u30EA\u30FC" : L"\u8868\u793A: \u30BF\u30A4\u30EB",
                    255);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'V':
        if (!ctrl) {
            fs->right_pane_mode = !fs->right_pane_mode;
            fs->thumb_follow_cursor = 1;
            if (fs->right_pane_mode == 1) filer_update_preview(fs);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'S':
        if (!ctrl) {
            if (shift) fs->sort_desc = !fs->sort_desc;
            else fs->sort_mode = (fs->sort_mode + 1) % 4;
            filer_refresh(fs);
            return FILER_ACT_REDRAW;
        }
        break;
    case 'N':
        if (shift) {
            filer_spawn_partner_window(fs, hwnd);
            return FILER_ACT_REDRAW;
        }
        if (!ctrl)
            return FILER_ACT_TOGGLE_TREE;
        break;
    default:
        break;
    }
    return FILER_ACT_NONE;
}

int filer_on_char(FilerState *fs, HWND hwnd, wchar_t ch)
{
    (void)hwnd;
    if (!fs->isearch_active) return FILER_ACT_NONE;
    if (ch < 0x20 || ch == 0x7F) return FILER_ACT_NONE;
    /* Ignore initial '/' character that opened incremental search */
    if (ch == L'/' && fs->isearch_query[0] == L'\0') return FILER_ACT_NONE;
    {
        size_t len = wcslen(fs->isearch_query);
        if (len + 1 < 128) {
            fs->isearch_query[len] = ch;
            fs->isearch_query[len + 1] = L'\0';
            filer_isearch_recompute(fs, 1);
            return FILER_ACT_REDRAW;
        }
    }
    return FILER_ACT_NONE;
}

static int filer_thumb_hit_test(const FilerState *fs, int x, int y)
{
    int rx, ry;
    if (fs->right_pane_mode != 0 || !fs->thumb_rects || fs->thumb_rect_cnt <= 0)
        return -1;
    if (x < fs->rc_preview.left || x >= fs->rc_preview.right ||
        y < fs->rc_preview.top  || y >= fs->rc_preview.bottom)
        return -1;
    rx = x - fs->rc_preview.left;
    ry = y - fs->rc_preview.top + fs->thumb_scroll_y;
    for (int k = 0; k < fs->thumb_rect_cnt; k++) {
        const FilerThumbRect *tr = &fs->thumb_rects[k];
        if (rx >= tr->x && rx < tr->x + tr->w &&
            ry >= tr->y && ry < tr->y + tr->h) {
            return tr->entry_idx;
        }
    }
    return -1;
}

int filer_on_lbuttondown(FilerState *fs, HWND hwnd, int x, int y, int left_x, int top_y, int cw, int ch,
                         wchar_t *out_path, size_t out_cap)
{
    POINT pt = { x, y };
    (void)left_x; (void)top_y; (void)cw; (void)ch;

    fs->status_msg[0] = L'\0';

    if (fs->overlay == FILER_OVL_LOGDISK) {
        for (int i = 0; i < fs->drive_cnt; i++) {
            if (PtInRect(&fs->drive_rects[i], pt)) {
                wchar_t root[4];
                wcscpy(root, fs->drives[i].root);
                fs->overlay = FILER_OVL_NONE;
                filer_set_dir(fs, root, NULL);
                return FILER_ACT_REDRAW;
            }
        }
        fs->overlay = FILER_OVL_NONE;
        return FILER_ACT_REDRAW;
    }

    if (fs->overlay == FILER_OVL_DEST) {
        if (PtInRect(&fs->dest_btns[0], pt)) {
            wchar_t target[MAX_PATH * 2];
            int sel = (fs->dest_sel >= 0 && fs->dest_sel < fs->dest_cnt && fs->dest_kinds[fs->dest_sel] != 1)
                    ? fs->dest_sel : 0;
            wcsncpy(target, fs->dest_paths[sel], MAX_PATH * 2 - 1);
            target[MAX_PATH * 2 - 1] = L'\0';
            fs->overlay = FILER_OVL_NONE;
            filer_copy_or_move_to_dir(fs, hwnd, target, fs->dest_is_move);
            return FILER_ACT_REDRAW;
        }
        if (PtInRect(&fs->dest_btns[1], pt)) {
            if (fs->dest_sel >= 0 && fs->dest_sel < fs->dest_cnt && fs->dest_kinds[fs->dest_sel] != 0) {
                wchar_t nxt[MAX_PATH * 2];
                wcsncpy(nxt, fs->dest_paths[fs->dest_sel], MAX_PATH * 2 - 1);
                nxt[MAX_PATH * 2 - 1] = L'\0';
                filer_dest_populate(fs, nxt);
                return FILER_ACT_REDRAW;
            }
            return FILER_ACT_NONE;
        }
        if (PtInRect(&fs->dest_btns[2], pt))
            return filer_on_keydown(fs, hwnd, 'K', out_path, out_cap);
        if (PtInRect(&fs->dest_btns[3], pt)) {
            fs->overlay = FILER_OVL_NONE;
            return FILER_ACT_REDRAW;
        }
        if (PtInRect(&fs->dest_list_rc, pt)) {
            int cols = (fs->dest_cols > 0) ? fs->dest_cols : 1;
            int vrows = (fs->dest_vis_rows > 0) ? fs->dest_vis_rows : 1;
            int col_w = (fs->dest_list_rc.right - fs->dest_list_rc.left - 4) / cols;
            int c = (col_w > 0) ? ((x - fs->dest_list_rc.left - 2) / col_w) : 0;
            int r = (y - fs->dest_list_rc.top - 2) / 22;
            int idx;
            if (c < 0) c = 0;
            if (c >= cols) c = cols - 1;
            if (r < 0) r = 0;
            if (r >= vrows) r = vrows - 1;
            idx = fs->dest_scroll + c * vrows + r;
            if (idx >= 0 && idx < fs->dest_cnt) {
                fs->dest_sel = idx;
                return FILER_ACT_REDRAW;
            }
        }
        return FILER_ACT_NONE;
    }

    if (fs->overlay == FILER_OVL_ATTRIB) {
        static const DWORD bits[4] = {
            FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_HIDDEN,
            FILE_ATTRIBUTE_SYSTEM, FILE_ATTRIBUTE_ARCHIVE
        };
        for (int i = 0; i < 4; i++) {
            if (PtInRect(&fs->attrib_rects[i], pt)) {
                fs->attrib_mask ^= bits[i];
                return FILER_ACT_REDRAW;
            }
        }
        if (PtInRect(&fs->attrib_rects[4], pt)) {
            filer_apply_attrib(fs);
            return FILER_ACT_REDRAW;
        }
        if (PtInRect(&fs->attrib_rects[5], pt)) {
            fs->overlay = FILER_OVL_NONE;
            return FILER_ACT_REDRAW;
        }
        return FILER_ACT_NONE;
    }

    if (PtInRect(&fs->rc_tree_btn, pt))
        return FILER_ACT_TOGGLE_TREE;

    if (PtInRect(&fs->rc_rate_filter_btn, pt)) {
        fs->min_rating = (fs->min_rating + 1) % 6;
        filer_refresh(fs);
        if (fs->min_rating > 0)
            _snwprintf(fs->status_msg, 127, L"%ls: \u2605%d+",
                       L_(L"\u2605\u30D5\u30A3\u30EB\u30BF", L"Rating Filter"), fs->min_rating);
        else
            wcsncpy(fs->status_msg, L_(L"\u2605\u30D5\u30A3\u30EB\u30BF: \u89E3\u9664", L"Rating Filter: All"), 127);
        fs->status_msg[127] = L'\0';
        return FILER_ACT_REDRAW;
    }

    if (PtInRect(&fs->rc_thumb_style_btn, pt)) {
        if (fs->right_pane_mode != 0) {
            fs->right_pane_mode = 0;
        } else {
            fs->thumb_layout_mode = !fs->thumb_layout_mode;
        }
        fs->thumb_follow_cursor = 1;
        wcsncpy(fs->status_msg,
                fs->thumb_layout_mode ? L"\u8868\u793A: \u30AE\u30E3\u30E9\u30EA\u30FC" : L"\u8868\u793A: \u30BF\u30A4\u30EB",
                255);
        return FILER_ACT_REDRAW;
    }

    if (PtInRect(&fs->rc_right_mode_btn, pt)) {
        fs->right_pane_mode = !fs->right_pane_mode;
        fs->thumb_follow_cursor = 1;
        if (fs->right_pane_mode == 1) filer_update_preview(fs);
        return FILER_ACT_REDRAW;
    }

    if (PtInRect(&fs->rc_pair_btn, pt)) {
        filer_spawn_partner_window(fs, hwnd);
        return FILER_ACT_REDRAW;
    }

    /* Horizontal splitter drag (between Top File List and Bottom Thumbnails) */
    if (y >= fs->rc_list.bottom - 2 && y <= fs->rc_preview.top + 2 &&
        x >= fs->rc_list.left && x <= fs->rc_list.right) {
        fs->dragging_split = 1;
        SetCapture(hwnd);
        return FILER_ACT_REDRAW;
    }

    /* Bottom FD command bar clicks */
    for (int i = 0; i < fs->cmd_btn_cnt; i++) {
        if (PtInRect(&fs->rc_cmd_btns[i], pt)) {
            static const WPARAM vks[11] = {
                VK_SPACE, 'C', 'M', 'D', 'R', 'K', 'L', 'A', 'F', 'S', VK_TAB
            };
            return filer_on_keydown(fs, hwnd, vks[i], out_path, out_cap);
        }
    }

    /* File list row selection */
    if (PtInRect(&fs->rc_list, pt)) {
        int row = fs->scroll + (y - fs->rc_list.top) / FILER_ROW_H;
        if (row >= 0 && row < fs->count) {
            fs->cursor = row;
            fs->thumb_follow_cursor = 1;
            if (x < fs->rc_list.left + 20 && !fs->entries[row].is_parent)
                fs->entries[row].marked = !fs->entries[row].marked;
            if (fs->right_pane_mode == 1) filer_update_preview(fs);
            return FILER_ACT_REDRAW;
        }
    }

    /* Right thumbnail grid click */
    {
        int tidx = filer_thumb_hit_test(fs, x, y);
        if (tidx >= 0) {
            fs->cursor = tidx;
            fs->scroll_follow_cursor = 1;
            return FILER_ACT_REDRAW;
        }
    }
    return FILER_ACT_NONE;
}

int filer_is_item_at(const FilerState *fs, int x, int y)
{
    POINT pt = { x, y };
    if (!fs || fs->overlay != FILER_OVL_NONE) return 0;
    if (PtInRect(&fs->rc_list, pt)) {
        int row = fs->scroll + (y - fs->rc_list.top) / FILER_ROW_H;
        if (row >= 0 && row < fs->count && !fs->entries[row].is_parent) return 1;
    }
    if (filer_thumb_hit_test(fs, x, y) >= 0) return 1;
    return 0;
}

int filer_select_at(FilerState *fs, int x, int y)
{
    POINT pt = { x, y };
    int idx = -1;
    if (!fs || fs->overlay != FILER_OVL_NONE) return 0;
    if (PtInRect(&fs->rc_list, pt)) {
        int row = fs->scroll + (y - fs->rc_list.top) / FILER_ROW_H;
        if (row >= 0 && row < fs->count) idx = row;
    } else {
        idx = filer_thumb_hit_test(fs, x, y);
    }
    if (idx >= 0 && idx < fs->count) {
        if (fs->cursor != idx) {
            fs->cursor = idx;
            fs->scroll_follow_cursor = 0;
            fs->thumb_follow_cursor = 0;
        }
        return 1;
    }
    return 0;
}

int filer_on_lbuttondblclk(FilerState *fs, HWND hwnd, int x, int y, int left_x, int top_y, int cw, int ch,
                           wchar_t *out_path, size_t out_cap)
{
    POINT pt = { x, y };
    (void)left_x; (void)top_y; (void)cw; (void)ch;
    if (fs->overlay == FILER_OVL_DEST) {
        if (PtInRect(&fs->dest_list_rc, pt)) {
            int cols = (fs->dest_cols > 0) ? fs->dest_cols : 1;
            int vrows = (fs->dest_vis_rows > 0) ? fs->dest_vis_rows : 1;
            int col_w = (fs->dest_list_rc.right - fs->dest_list_rc.left - 4) / cols;
            int c = (col_w > 0) ? ((x - fs->dest_list_rc.left - 2) / col_w) : 0;
            int r = (y - fs->dest_list_rc.top - 2) / 22;
            int idx;
            if (c < 0) c = 0;
            if (c >= cols) c = cols - 1;
            if (r < 0) r = 0;
            if (r >= vrows) r = vrows - 1;
            idx = fs->dest_scroll + c * vrows + r;
            if (idx >= 0 && idx < fs->dest_cnt) {
                fs->dest_sel = idx;
                if (fs->dest_kinds[idx] == 0) {
                    wchar_t target[MAX_PATH * 2];
                    wcsncpy(target, fs->dest_paths[0], MAX_PATH * 2 - 1);
                    target[MAX_PATH * 2 - 1] = L'\0';
                    fs->overlay = FILER_OVL_NONE;
                    filer_copy_or_move_to_dir(fs, hwnd, target, fs->dest_is_move);
                } else {
                    wchar_t nxt[MAX_PATH * 2];
                    wcsncpy(nxt, fs->dest_paths[idx], MAX_PATH * 2 - 1);
                    nxt[MAX_PATH * 2 - 1] = L'\0';
                    filer_dest_populate(fs, nxt);
                }
                return FILER_ACT_REDRAW;
            }
        }
        return FILER_ACT_NONE;
    }
    if (fs->overlay != FILER_OVL_NONE) return FILER_ACT_NONE;
    if (PtInRect(&fs->rc_list, pt)) {
        int row = fs->scroll + (y - fs->rc_list.top) / FILER_ROW_H;
        if (row >= 0 && row < fs->count) {
            fs->cursor = row;
            return filer_enter_current(fs, hwnd, out_path, out_cap);
        }
    }
    {
        int tidx = filer_thumb_hit_test(fs, x, y);
        if (tidx >= 0) {
            fs->cursor = tidx;
            return filer_enter_current(fs, hwnd, out_path, out_cap);
        }
    }
    return FILER_ACT_NONE;
}

int filer_on_mousemove(FilerState *fs, HWND hwnd, int x, int y, int left_x, int cw)
{
    (void)hwnd; (void)left_x; (void)cw;
    if (fs->dragging_split) {
        int ctop = fs->rc_list.top - FILER_COLHDR_H;
        int cbot = fs->rc_preview.bottom;
        int avail_h = cbot - ctop;
        if (avail_h > 200) {
            double r = (double)(y - ctop) / (double)avail_h;
            if (r < 0.22) r = 0.22;
            if (r > 0.78) r = 0.78;
            fs->split_ratio = r;
            SetCursor(LoadCursorW(NULL, IDC_SIZENS));
            return 1;
        }
    }
    if (y >= fs->rc_list.bottom - 2 && y <= fs->rc_preview.top + 2 &&
        x >= fs->rc_list.left && x <= fs->rc_list.right) {
        SetCursor(LoadCursorW(NULL, IDC_SIZENS));
    }
    return 0;
}

void filer_on_lbuttonup(FilerState *fs)
{
    if (fs->dragging_split) {
        fs->dragging_split = 0;
        ReleaseCapture();
    }
}

int filer_on_mousewheel(FilerState *fs, int x, int y, int delta, int top_y, int ch)
{
    POINT pt = { x, y };
    if (fs->overlay == FILER_OVL_DEST) {
        int vrows = (fs->dest_vis_rows > 0) ? fs->dest_vis_rows : 1;
        int cols = (fs->dest_cols > 0) ? fs->dest_cols : 1;
        int page = vrows * cols;
        fs->dest_scroll += (delta > 0) ? -vrows : vrows;
        if (fs->dest_scroll > fs->dest_cnt - page) fs->dest_scroll = fs->dest_cnt - page;
        if (fs->dest_scroll < 0) fs->dest_scroll = 0;
        return 1;
    }
    if (fs->right_pane_mode == 0 && PtInRect(&fs->rc_preview, pt)) {
        if (GetKeyState(VK_CONTROL) & 0x8000) {
            fs->thumb_tile_w += (delta > 0) ? 20 : -20;
            if (fs->thumb_tile_w < 56) fs->thumb_tile_w = 56;
            if (fs->thumb_tile_w > 260) fs->thumb_tile_w = 260;
            fs->thumb_follow_cursor = 1;
            return 1;
        }
        {
            int step = (delta > 0) ? -96 : 96;
            fs->thumb_follow_cursor = 0;
            fs->thumb_scroll_y += step;
            if (fs->thumb_scroll_y < 0) fs->thumb_scroll_y = 0;
        }
        return 1;
    }
    {
        int list_h = fs->rc_list.bottom - fs->rc_list.top;
        int vis;
        int step = (delta > 0) ? -3 : 3;
        (void)top_y; (void)ch;
        if (list_h < FILER_ROW_H) list_h = FILER_ROW_H;
        vis = list_h / FILER_ROW_H;
        if (vis < 1) vis = 1;
        fs->scroll_follow_cursor = 0;
        fs->scroll += step;
        if (fs->scroll < 0) fs->scroll = 0;
        if (fs->scroll > fs->count - vis) {
            fs->scroll = fs->count - vis;
            if (fs->scroll < 0) fs->scroll = 0;
        }
    }
    return 1;
}
