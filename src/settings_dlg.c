#include "settings_dlg.h"
#include "lang.h"
#include "img_cache.h"
#include "img_loader.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "version_info.h"

#ifndef PICATHUNDER_VERSION
#define PICATHUNDER_VERSION "v0.1.6"
#endif
#ifndef PICATHUNDER_BUILD_DATE
#define PICATHUNDER_BUILD_DATE "unknown"
#endif
#define PIC_W2(x) L##x
#define PIC_W(x)  PIC_W2(x)

enum {
    IDC_CHK_WINDOWED   = 1101,
    IDC_CHK_FIT_WIN    = 1109,
    IDC_CMB_BACKDROP   = 1102,
    IDC_EDIT_BG_ALPHA  = 1107,
    IDC_CHK_FILMSTRIP  = 1103,
    IDC_CMB_STRIP_SZ   = 1126,
    IDC_CMB_MONITOR    = 1129,
    IDC_CHK_HUD_PIN    = 1104,
    IDC_CHK_INFO       = 1105,
    IDC_CHK_COLOR_MGMT = 1106,
    IDC_CHK_SINGLE_INST = 1108,
    IDC_CHK_SEEK_VIEW   = 1116,
    IDC_CMB_LANG        = 1117,
    IDC_CHK_MODE_BAR    = 1118,
    IDC_CHK_TOP_BAR     = 1119,
    IDC_CHK_D2D         = 1124,
    IDC_CHK_BUILTIN_PDF = 1156,

    IDC_CHK_SPREAD     = 1110,
    IDC_CHK_RTL        = 1111,
    IDC_CHK_FLIP_FX    = 1112,
    IDC_EDIT_FLIP_MS   = 1113,
    IDC_CHK_FLIP_SPRD  = 1114,
    IDC_CHK_AUTO_SPRD  = 1115,
    IDC_CHK_COVER_SNGL = 1125,
    IDC_CMB_FLIP_STYLE = 1153,

    IDC_CHK_THUNDER    = 1120,
    IDC_CMB_COLORS     = 1121,
    IDC_CMB_SPEED      = 1122,
    IDC_CHK_PSEUDO4    = 1123,
    IDC_EDIT_CURVE     = 1127,
    IDC_BTN_CURVE      = 1128,

    IDC_EDIT_SELECT    = 1130,
    IDC_BTN_SELECT     = 1131,
    IDC_EDIT_SUSIE     = 1132,
    IDC_BTN_SUSIE      = 1133,
    IDC_EDIT_EXTRA_DIR = 1155,
    IDC_BTN_EXTRA_DIR  = 1156,
    IDC_EDIT_EXT1      = 1134,
    IDC_BTN_EXT1       = 1135,
    IDC_EDIT_EXT2      = 1136,
    IDC_BTN_EXT2       = 1137,
    IDC_EDIT_EXT3      = 1138,
    IDC_BTN_EXT3       = 1139,
    IDC_EDIT_EXT1_NAME = 1150,
    IDC_EDIT_EXT2_NAME = 1151,
    IDC_EDIT_EXT3_NAME = 1152,
    IDC_EDIT_ON_EXIT   = 1147,
    IDC_CMB_ON_EXIT_COND = 1154,
    IDC_BTN_REG_APP    = 1148,
    IDC_BTN_UNREG_APP  = 1149,

    IDC_CMB_DECODER    = 1140,
    IDC_BTN_SUSIE_MGR  = 1141,
    IDC_LBL_SUSIE_STAT = 1142,
    IDC_CHK_DISK_CACHE = 1143,
    IDC_BTN_CLR_CACHE  = 1144,
    IDC_EDIT_RAM_MB    = 1145,
    IDC_EDIT_DISK_MB   = 1146,

    IDC_SM_LIST        = 1201,
    IDC_SM_UP          = 1202,
    IDC_SM_DOWN        = 1203,
    IDC_SM_ALL_ON      = 1204,
    IDC_SM_ALL_OFF     = 1205,
    IDC_SM_EXT_EDIT    = 1206,
    IDC_SM_EXT_APPLY   = 1207,
    IDC_SM_EXT_RESET   = 1208,
    IDC_SM_PREVIEW_ONLY = 1209
};

typedef struct DlgBuf {
    uint8_t *data;
    size_t   len;
    size_t   cap;
} DlgBuf;

static int db_reserve(DlgBuf *b, size_t extra)
{
    if (b->len + extra <= b->cap) return 1;
    {
        size_t nc = b->cap ? b->cap * 2 : 4096;
        uint8_t *nd;
        while (nc < b->len + extra) nc *= 2;
        nd = (uint8_t *)realloc(b->data, nc);
        if (!nd) return 0;
        b->data = nd;
        b->cap = nc;
    }
    return 1;
}

static void db_align4(DlgBuf *b)
{
    while (b->len & 3) {
        if (!db_reserve(b, 1)) return;
        b->data[b->len++] = 0;
    }
}

static void db_write(DlgBuf *b, const void *src, size_t n)
{
    if (!db_reserve(b, n)) return;
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

static void db_word(DlgBuf *b, WORD v)
{
    db_write(b, &v, sizeof(v));
}

static void db_wstr(DlgBuf *b, const wchar_t *s)
{
    db_write(b, s, (wcslen(s) + 1) * sizeof(wchar_t));
}

static void db_add_item(
    DlgBuf *b,
    DWORD style,
    short x, short y, short cx, short cy,
    WORD id,
    WORD atom_class,
    const wchar_t *text)
{
    DLGITEMTEMPLATE it;
    db_align4(b);
    memset(&it, 0, sizeof(it));
    it.style = style | WS_CHILD | WS_VISIBLE;
    it.x = x; it.y = y; it.cx = cx; it.cy = cy;
    it.id = id;
    db_write(b, &it, sizeof(it));
    db_word(b, 0xFFFF);
    db_word(b, atom_class);
    db_wstr(b, text ? text : L"");
    db_word(b, 0);
}

static void db_add_item_class(
    DlgBuf *b,
    DWORD style,
    short x, short y, short cx, short cy,
    WORD id,
    const wchar_t *class_name,
    const wchar_t *text)
{
    DLGITEMTEMPLATE it;
    db_align4(b);
    memset(&it, 0, sizeof(it));
    it.style = style | WS_CHILD | WS_VISIBLE;
    it.x = x; it.y = y; it.cx = cx; it.cy = cy;
    it.id = id;
    db_write(b, &it, sizeof(it));
    db_wstr(b, class_name ? class_name : L"STATIC");
    db_wstr(b, text ? text : L"");
    db_word(b, 0);
}

/* -------------------------------------------------------------------------
 * Susie Plugin Manager Sub-Dialog (checkboxes, priority order, per-ext rules)
 * ------------------------------------------------------------------------- */

typedef struct SusieMgrState {
    PicaSettings   *settings;
    SusiePluginDesc items[64];
    int             count;
    int             sel;
    int             updating_ui;
} SusieMgrState;

static void sm_format_ext_col(const SusiePluginDesc *d, wchar_t *buf, int cap)
{
    const wchar_t *po = d->preview_only ? L"[\u30D7\u30EC\u30D3\u30E5\u30FC\u5C02\u7528] " : L"";
    if (d->custom_exts[0]) {
        _snwprintf(buf, (size_t)(cap - 1), L"%ls%ls", po, d->custom_exts);
        buf[cap - 1] = L'\0';
    } else if (d->default_exts[0]) {
        _snwprintf(buf, (size_t)(cap - 1), L"%ls(\u6A19\u6E96) %ls", po, d->default_exts);
        buf[cap - 1] = L'\0';
    } else {
        _snwprintf(buf, (size_t)(cap - 1), L"%ls(\u6A19\u6E96)", po);
        buf[cap - 1] = L'\0';
    }
}

static void sm_populate_list(HWND hDlg, SusieMgrState *st)
{
    HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
    int i;
    st->updating_ui = 1;
    ListView_DeleteAllItems(hList);
    for (i = 0; i < st->count; i++) {
        LVITEMW lvi;
        wchar_t ext_col[200];
        memset(&lvi, 0, sizeof(lvi));
        lvi.mask = LVIF_TEXT;
        lvi.iItem = i;
        lvi.pszText = st->items[i].name;
        ListView_InsertItem(hList, &lvi);
        sm_format_ext_col(&st->items[i], ext_col, 200);
        ListView_SetItemText(hList, i, 1, ext_col);
        ListView_SetItemText(hList, i, 2, st->items[i].info);
        ListView_SetCheckState(hList, i, st->items[i].enabled ? TRUE : FALSE);
    }
    if (st->sel >= st->count) st->sel = st->count - 1;
    if (st->sel < 0 && st->count > 0) st->sel = 0;
    if (st->sel >= 0) {
        const wchar_t *shown = st->items[st->sel].custom_exts[0]
                             ? st->items[st->sel].custom_exts
                             : st->items[st->sel].default_exts;
        ListView_SetItemState(hList, st->sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(hList, st->sel, FALSE);
        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, shown);
        CheckDlgButton(hDlg, IDC_SM_PREVIEW_ONLY, st->items[st->sel].preview_only ? BST_CHECKED : BST_UNCHECKED);
    } else {
        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, L"");
        CheckDlgButton(hDlg, IDC_SM_PREVIEW_ONLY, BST_UNCHECKED);
    }
    st->updating_ui = 0;
}

static void sm_commit_cur_ext_edit(HWND hDlg, SusieMgrState *st)
{
    if (st->sel >= 0 && st->sel < st->count) {
        wchar_t buf[160];
        wchar_t ext_col[200];
        wchar_t *s, *e;
        HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
        GetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, buf, 160);
        s = buf;
        while (*s == L' ' || *s == L'\t') s++;
        e = s + wcslen(s);
        while (e > s && (e[-1] == L' ' || e[-1] == L'\t')) e--;
        *e = L'\0';
        if (!s[0] || (st->items[st->sel].default_exts[0] && _wcsicmp(s, st->items[st->sel].default_exts) == 0)) {
            st->items[st->sel].custom_exts[0] = L'\0';
        } else {
            wcsncpy(st->items[st->sel].custom_exts, s, 159);
            st->items[st->sel].custom_exts[159] = L'\0';
        }
        sm_format_ext_col(&st->items[st->sel], ext_col, 200);
        ListView_SetItemText(hList, st->sel, 1, ext_col);
    }
}

static void sm_sync_checks_from_list(HWND hDlg, SusieMgrState *st)
{
    HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
    int i;
    for (i = 0; i < st->count; i++)
        st->items[i].enabled = ListView_GetCheckState(hList, i) ? 1 : 0;
}

static INT_PTR CALLBACK susie_mgr_dlg_proc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    SusieMgrState *st = (SusieMgrState *)GetWindowLongPtrW(hDlg, GWLP_USERDATA);

    switch (msg) {
    case WM_INITDIALOG: {
        HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
        LVCOLUMNW col;
        st = (SusieMgrState *)lParam;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)st);

        ListView_SetExtendedListViewStyle(
            hList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        memset(&col, 0, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.cx = 135;
        col.pszText = L"\u30D7\u30E9\u30B0\u30A4\u30F3\u540D";
        ListView_InsertColumn(hList, 0, &col);

        col.cx = 155;
        col.pszText = L"\u5BFE\u8C61\u62E1\u5F35\u5B50";
        ListView_InsertColumn(hList, 1, &col);

        col.cx = 215;
        col.pszText = L"\u8AAC\u660E";
        ListView_InsertColumn(hList, 2, &col);

        st->sel = (st->count > 0) ? 0 : -1;
        sm_populate_list(hDlg, st);
        SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetForegroundWindow(hDlg);
        return TRUE;
    }

    case WM_NOTIFY:
        if (st && !st->updating_ui && ((LPNMHDR)lParam)->idFrom == IDC_SM_LIST) {
            LPNMLISTVIEW nm = (LPNMLISTVIEW)lParam;
            if (nm->hdr.code == LVN_ITEMCHANGED) {
                if ((nm->uNewState & LVIS_SELECTED) && !(nm->uOldState & LVIS_SELECTED)) {
                    sm_commit_cur_ext_edit(hDlg, st);
                    st->sel = nm->iItem;
                    if (st->sel >= 0 && st->sel < st->count) {
                        const wchar_t *shown = st->items[st->sel].custom_exts[0]
                                             ? st->items[st->sel].custom_exts
                                             : st->items[st->sel].default_exts;
                        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, shown);
                        CheckDlgButton(hDlg, IDC_SM_PREVIEW_ONLY,
                                       st->items[st->sel].preview_only ? BST_CHECKED : BST_UNCHECKED);
                    }
                }
                if ((nm->uChanged & LVIF_STATE) &&
                    ((nm->uNewState & LVIS_STATEIMAGEMASK) != (nm->uOldState & LVIS_STATEIMAGEMASK))) {
                    if (nm->iItem >= 0 && nm->iItem < st->count) {
                        st->items[nm->iItem].enabled =
                            (((nm->uNewState & LVIS_STATEIMAGEMASK) >> 12) == 2) ? 1 : 0;
                    }
                }
            }
        }
        break;

    case WM_COMMAND:
        if (!st) break;
        switch (LOWORD(wParam)) {
        case IDC_SM_UP:
            sm_commit_cur_ext_edit(hDlg, st);
            sm_sync_checks_from_list(hDlg, st);
            if (st->sel > 0 && st->sel < st->count) {
                SusiePluginDesc tmp = st->items[st->sel - 1];
                st->items[st->sel - 1] = st->items[st->sel];
                st->items[st->sel] = tmp;
                st->sel--;
                sm_populate_list(hDlg, st);
            }
            return TRUE;
        case IDC_SM_DOWN:
            sm_commit_cur_ext_edit(hDlg, st);
            sm_sync_checks_from_list(hDlg, st);
            if (st->sel >= 0 && st->sel + 1 < st->count) {
                SusiePluginDesc tmp = st->items[st->sel + 1];
                st->items[st->sel + 1] = st->items[st->sel];
                st->items[st->sel] = tmp;
                st->sel++;
                sm_populate_list(hDlg, st);
            }
            return TRUE;
        case IDC_SM_ALL_ON:
        case IDC_SM_ALL_OFF: {
            int val = (LOWORD(wParam) == IDC_SM_ALL_ON) ? 1 : 0;
            int i;
            HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
            st->updating_ui = 1;
            for (i = 0; i < st->count; i++) {
                st->items[i].enabled = val;
                ListView_SetCheckState(hList, i, val ? TRUE : FALSE);
            }
            st->updating_ui = 0;
            return TRUE;
        }
        case IDC_SM_PREVIEW_ONLY:
            if (st->sel >= 0 && st->sel < st->count) {
                wchar_t ext_col[200];
                HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
                st->items[st->sel].preview_only =
                    (IsDlgButtonChecked(hDlg, IDC_SM_PREVIEW_ONLY) == BST_CHECKED) ? 1 : 0;
                sm_format_ext_col(&st->items[st->sel], ext_col, 200);
                ListView_SetItemText(hList, st->sel, 1, ext_col);
            }
            return TRUE;
        case IDC_SM_EXT_APPLY:
            sm_commit_cur_ext_edit(hDlg, st);
            return TRUE;
        case IDC_SM_EXT_RESET:
            if (st->sel >= 0 && st->sel < st->count) {
                SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, st->items[st->sel].default_exts);
            } else {
                SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, L"");
            }
            sm_commit_cur_ext_edit(hDlg, st);
            return TRUE;
        case IDOK: {
            int i;
            PicaSettings *ps = st->settings;
            sm_commit_cur_ext_edit(hDlg, st);
            sm_sync_checks_from_list(hDlg, st);
            ps->susie_priority[0]     = L'\0';
            ps->susie_exclude[0]      = L'\0';
            ps->susie_ext_rules[0]    = L'\0';
            ps->susie_preview_only[0] = L'\0';
            for (i = 0; i < st->count; i++) {
                size_t len = wcslen(ps->susie_priority);
                if (len > 0 && len + 2 < 511) wcscat(ps->susie_priority, L",");
                if (wcslen(ps->susie_priority) + wcslen(st->items[i].name) + 1 < 511)
                    wcscat(ps->susie_priority, st->items[i].name);

                if (!st->items[i].enabled) {
                    len = wcslen(ps->susie_exclude);
                    if (len > 0 && len + 2 < 511) wcscat(ps->susie_exclude, L",");
                    if (wcslen(ps->susie_exclude) + wcslen(st->items[i].name) + 1 < 511)
                        wcscat(ps->susie_exclude, st->items[i].name);
                }

                if (st->items[i].preview_only) {
                    len = wcslen(ps->susie_preview_only);
                    if (len > 0 && len + 2 < 511) wcscat(ps->susie_preview_only, L",");
                    if (wcslen(ps->susie_preview_only) + wcslen(st->items[i].name) + 1 < 511)
                        wcscat(ps->susie_preview_only, st->items[i].name);
                }

                if (st->items[i].custom_exts[0]) {
                    wchar_t pair[300];
                    _snwprintf(pair, 299, L"%ls=%ls", st->items[i].name, st->items[i].custom_exts);
                    pair[299] = L'\0';
                    len = wcslen(ps->susie_ext_rules);
                    if (len > 0 && len + 2 < 2047) wcscat(ps->susie_ext_rules, L"|");
                    if (wcslen(ps->susie_ext_rules) + wcslen(pair) + 1 < 2047)
                        wcscat(ps->susie_ext_rules, pair);
                }
            }
            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static int susie_mgr_dlg_show(HWND parent, PicaSettings *s, const wchar_t *cur_susie_dir)
{
    SusieMgrState st;
    INITCOMMONCONTROLSEX icc;
    DlgBuf b;
    DLGTEMPLATE dt;
    WORD item_count = 0;
    INT_PTR ret;
    const WORD ATOM_BUTTON = 0x0080;
    const WORD ATOM_EDIT   = 0x0081;
    const WORD ATOM_STATIC = 0x0082;

    memset(&icc, 0, sizeof(icc));
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    /* Apply current folder & rules so newly selected folder/rules are reflected immediately */
    img_loader_set_susie_dir(cur_susie_dir ? cur_susie_dir : L"");
    img_loader_set_decoder_config(s->decoder_order, s->susie_priority, s->susie_exclude, s->susie_ext_rules);
    img_loader_set_susie_preview_only(s->susie_preview_only);

    memset(&st, 0, sizeof(st));
    st.settings = s;
    st.count = img_loader_list_susie_plugins(st.items, 64);

    if (st.count == 0) {
        MessageBoxW(parent,
            L"64bit Susie \u30D7\u30E9\u30B0\u30A4\u30F3 (*.sph) \u304C\u898B\u3064\u304B\u308A\u307E\u305B\u3093\u3067\u3057\u305F\u3002\n"
            L"\u5B9F\u884C\u30D5\u30A9\u30EB\u30C0 / spi\\ / plugins\\ \u307E\u305F\u306F Susie\u30D5\u30A9\u30EB\u30C0\u3092\u78BA\u8A8D\u3057\u3066\u304F\u3060\u3055\u3044\u3002",
            L"Susie \u30D7\u30E9\u30B0\u30A4\u30F3\u8A2D\u5B9A", MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    memset(&b, 0, sizeof(b));
    memset(&dt, 0, sizeof(dt));
    dt.style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dt.cx = 420;
    dt.cy = 228;

    db_write(&b, &dt, sizeof(dt));
    db_word(&b, 0);
    db_word(&b, 0);
    db_wstr(&b, L"Susie \u30D7\u30E9\u30B0\u30A4\u30F3\u8A2D\u5B9A (\u6709\u52B9 / \u512A\u5148\u9806 / \u62E1\u5F35\u5B50)");
    db_word(&b, 9);
    db_wstr(&b, L"Meiryo UI");

    db_add_item_class(&b,
        LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP,
        8, 8, 344, 132, IDC_SM_LIST, L"SysListView32", L""); item_count++;

    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 358,  8, 54, 16, IDC_SM_UP,      ATOM_BUTTON, L"\u25B2 \u4E0A\u3078"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 358, 28, 54, 16, IDC_SM_DOWN,    ATOM_BUTTON, L"\u25BC \u4E0B\u3078"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 358, 56, 54, 15, IDC_SM_ALL_ON,  ATOM_BUTTON, L"\u5168\u3066\u6709\u52B9"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 358, 75, 54, 15, IDC_SM_ALL_OFF, ATOM_BUTTON, L"\u5168\u3066\u7121\u52B9"); item_count++;

    db_add_item(&b, SS_LEFT, 8, 146, 344, 10, 0xFFFF, ATOM_STATIC,
        L"\u9078\u629E\u4E2D\u30D7\u30E9\u30B0\u30A4\u30F3\u306E\u5BFE\u8C61\u62E1\u5F35\u5B50 (\u7A7A\u6B04=\u6A19\u6E96 / \u4F8B: *.webp;*.avif):"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 8, 159, 290, 14, IDC_SM_EXT_EDIT, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 302, 159, 48, 14, IDC_SM_EXT_APPLY, ATOM_BUTTON, L"\u9069\u7528"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 354, 159, 58, 14, IDC_SM_EXT_RESET, ATOM_BUTTON, L"\u6A19\u6E96\u306B\u623B\u3059"); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 8, 178, 340, 12, IDC_SM_PREVIEW_ONLY, ATOM_BUTTON,
        L"\u30D7\u30EC\u30D3\u30E5\u30FC\u5C02\u7528\uFF08Enter/\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF\u3067\u95A2\u9023\u4ED8\u3051\u30A2\u30D7\u30EA\u3092\u8D77\u52D5 / Shift+Enter\u3067\u30D3\u30E5\u30FC\u30A2\u8868\u793A\uFF09"); item_count++;

    db_add_item(&b, BS_DEFPUSHBUTTON | WS_TABSTOP, 296, 204, 56, 15, IDOK,     ATOM_BUTTON, L"OK"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP,    356, 204, 56, 15, IDCANCEL, ATOM_BUTTON, L"\u30AD\u30E3\u30F3\u30BB\u30EB"); item_count++;

    ((DLGTEMPLATE *)b.data)->cdit = item_count;
    ret = DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)b.data, parent, susie_mgr_dlg_proc, (LPARAM)&st);
    free(b.data);
    return (ret == IDOK) ? 1 : 0;
}

static void update_susie_status_label(HWND hDlg, const PicaSettings *s)
{
    SusiePluginDesc list[64];
    wchar_t cur_dir[MAX_PATH];
    wchar_t msg[128];
    int n, i, en = 0;

    GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE, cur_dir, MAX_PATH);
    img_loader_set_susie_dir(cur_dir);
    img_loader_set_decoder_config(s->decoder_order, s->susie_priority, s->susie_exclude, s->susie_ext_rules);
    n = img_loader_list_susie_plugins(list, 64);
    for (i = 0; i < n; i++) {
        if (list[i].enabled) en++;
    }
    _snwprintf(msg, 127, L"\u691C\u51FA: %d\u500B (\u6709\u52B9: %d\u500B)", n, en);
    msg[127] = L'\0';
    SetDlgItemTextW(hDlg, IDC_LBL_SUSIE_STAT, msg);
}

static int browse_folder_dialog(HWND owner, const wchar_t *title, wchar_t *out_path, size_t cap)
{
    BROWSEINFOW bi;
    PIDLIST_ABSOLUTE pidl;
    wchar_t buf[MAX_PATH];
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = owner;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return 0;
    if (SHGetPathFromIDListW(pidl, buf)) {
        wcsncpy(out_path, buf, cap - 1);
        out_path[cap - 1] = L'\0';
        CoTaskMemFree(pidl);
        return 1;
    }
    CoTaskMemFree(pidl);
    return 0;
}

static int browse_exe_dialog(HWND owner, wchar_t *out_path, size_t cap)
{
    OPENFILENAMEW ofn;
    wchar_t buf[MAX_PATH] = L"";
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Executable (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        wcsncpy(out_path, buf, cap - 1);
        out_path[cap - 1] = L'\0';
        return 1;
    }
    return 0;
}

static int is_wine_env(void)
{
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    return (hNt && GetProcAddress(hNt, "wine_get_version") != NULL) ? 1 : 0;
}

static int is_wine_or_pre_win8(void)
{
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    if (hNt) {
        typedef LONG (WINAPI *PFN_RtlGetVersion)(OSVERSIONINFOW *);
        PFN_RtlGetVersion pRtlGetVersion;
        if (GetProcAddress(hNt, "wine_get_version") != NULL)
            return 1;
        pRtlGetVersion = (PFN_RtlGetVersion)(void *)GetProcAddress(hNt, "RtlGetVersion");
        if (pRtlGetVersion) {
            OSVERSIONINFOW vi;
            memset(&vi, 0, sizeof(vi));
            vi.dwOSVersionInfoSize = sizeof(vi);
            if (pRtlGetVersion(&vi) == 0) {
                if (vi.dwMajorVersion < 6 || (vi.dwMajorVersion == 6 && vi.dwMinorVersion <= 1))
                    return 1;
            }
        }
    }
    return 0;
}

static int reg_str_equals_root(HKEY root, const wchar_t *subkey, const wchar_t *name, const wchar_t *expected)
{
    HKEY hk = NULL;
    wchar_t buf[256];
    DWORD type = 0, bytes = sizeof(buf);
    int eq = 0;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hk) == ERROR_SUCCESS && hk) {
        if (RegQueryValueExW(hk, name, NULL, &type, (LPBYTE)buf, &bytes) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ)) {
            buf[255] = L'\0';
            if (_wcsicmp(buf, expected) == 0) eq = 1;
        }
        RegCloseKey(hk);
    }
    return eq;
}

static int reg_set_str_root(HKEY root, const wchar_t *subkey, const wchar_t *name, const wchar_t *val)
{
    HKEY hk = NULL;
    LONG rc;
    DWORD bytes;
    if (!subkey || !val) return 0;
    rc = RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL);
    if (rc != ERROR_SUCCESS || !hk) return 0;
    bytes = (DWORD)((wcslen(val) + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(hk, name, 0, REG_SZ, (const BYTE *)val, bytes);
    RegCloseKey(hk);
    return (rc == ERROR_SUCCESS) ? 1 : 0;
}

static void reg_delete_tree_root(HKEY root, const wchar_t *subkey)
{
    HKEY hk = NULL;
    if (!subkey || !subkey[0]) return;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | KEY_WRITE, &hk) == ERROR_SUCCESS && hk) {
        for (;;) {
            wchar_t child[256];
            DWORD cch = 256;
            wchar_t full[1024];
            if (RegEnumKeyExW(hk, 0, child, &cch, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            _snwprintf(full, 1023, L"%ls\\%ls", subkey, child);
            full[1023] = L'\0';
            reg_delete_tree_root(root, full);
        }
        RegCloseKey(hk);
    }
    RegDeleteKeyW(root, subkey);
}

static int reg_str_equals_hkcu(const wchar_t *subkey, const wchar_t *name, const wchar_t *expected)
{
    return reg_str_equals_root(HKEY_CURRENT_USER, subkey, name, expected);
}

static int reg_set_str_hkcu(const wchar_t *subkey, const wchar_t *name, const wchar_t *val)
{
    return reg_set_str_root(HKEY_CURRENT_USER, subkey, name, val);
}

static void reg_delete_tree_hkcu(const wchar_t *subkey)
{
    reg_delete_tree_root(HKEY_CURRENT_USER, subkey);
}

int settings_register_default_app(int do_register)
{
    static const wchar_t *const kExts[] = {
        L".jpg", L".jpeg", L".jpe", L".jfif",
        L".png", L".bmp", L".dib", L".gif",
        L".webp", L".tif", L".tiff", L".ico",
        L".avif", L".heic", L".heif", L".jxl",
        L".psd", L".dds", L".tga", L".qoi",
        L".ppm", L".pgm", L".pbm", L".pic"
    };
    const int n_exts = (int)(sizeof(kExts) / sizeof(kExts[0]));
    int wine_env = is_wine_env();
    int direct_assoc = is_wine_or_pre_win8();
    int i;

    if (!do_register) {
        HKEY hk = NULL;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\RegisteredApplications", 0, KEY_WRITE, &hk) == ERROR_SUCCESS && hk) {
            RegDeleteValueW(hk, L"PICathunder");
            RegCloseKey(hk);
        }
        if (direct_assoc) {
            for (i = 0; i < n_exts; i++) {
                wchar_t k_uc[256], k_cls[128];
                _snwprintf(k_uc, 255, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\%ls\\UserChoice", kExts[i]);
                k_uc[255] = L'\0';
                if (reg_str_equals_hkcu(k_uc, L"Progid", L"PICathunder.Image"))
                    reg_delete_tree_hkcu(k_uc);
                _snwprintf(k_cls, 127, L"Software\\Classes\\%ls", kExts[i]);
                k_cls[127] = L'\0';
                if (reg_str_equals_hkcu(k_cls, NULL, L"PICathunder.Image")) {
                    if (RegOpenKeyExW(HKEY_CURRENT_USER, k_cls, 0, KEY_WRITE, &hk) == ERROR_SUCCESS && hk) {
                        RegDeleteValueW(hk, NULL);
                        RegCloseKey(hk);
                    }
                }
                if (wine_env && reg_str_equals_root(HKEY_LOCAL_MACHINE, k_cls, NULL, L"PICathunder.Image")) {
                    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, k_cls, 0, KEY_WRITE, &hk) == ERROR_SUCCESS && hk) {
                        RegDeleteValueW(hk, NULL);
                        RegCloseKey(hk);
                    }
                }
            }
        }
        if (wine_env) {
            reg_delete_tree_root(HKEY_LOCAL_MACHINE, L"Software\\Classes\\PICathunder.Image");
        }
        reg_delete_tree_hkcu(L"Software\\PICathunder");
        reg_delete_tree_hkcu(L"Software\\Classes\\PICathunder.Image");
        reg_delete_tree_hkcu(L"Software\\Classes\\Applications\\picathunder.exe");
        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
        return 1;
    }

    {
        wchar_t exe[MAX_PATH * 2];
        wchar_t cmd[MAX_PATH * 2 + 16];
        wchar_t icon[MAX_PATH * 2 + 16];
        DWORD len = GetModuleFileNameW(NULL, exe, MAX_PATH * 2);
        if (len == 0 || len >= MAX_PATH * 2) return 0;
        exe[len] = L'\0';

        _snwprintf(cmd,  MAX_PATH * 2 + 15, L"\"%ls\" \"%%1\"", exe);
        cmd[MAX_PATH * 2 + 15] = L'\0';
        _snwprintf(icon, MAX_PATH * 2 + 15, L"\"%ls\",0", exe);
        icon[MAX_PATH * 2 + 15] = L'\0';

        if (!reg_set_str_hkcu(L"Software\\Classes\\PICathunder.Image", NULL, L"PICathunder Image")) return 0;
        if (!reg_set_str_hkcu(L"Software\\Classes\\PICathunder.Image\\DefaultIcon", NULL, icon)) return 0;
        if (!reg_set_str_hkcu(L"Software\\Classes\\PICathunder.Image\\shell\\open\\command", NULL, cmd)) return 0;

        if (wine_env) {
            /* Wine merges HKLM\Software\Classes into HKCR and prioritizes it when apps wrote to HKLM */
            reg_set_str_root(HKEY_LOCAL_MACHINE, L"Software\\Classes\\PICathunder.Image", NULL, L"PICathunder Image");
            reg_set_str_root(HKEY_LOCAL_MACHINE, L"Software\\Classes\\PICathunder.Image\\DefaultIcon", NULL, icon);
            reg_set_str_root(HKEY_LOCAL_MACHINE, L"Software\\Classes\\PICathunder.Image\\shell\\open\\command", NULL, cmd);
        }

        reg_set_str_hkcu(L"Software\\Classes\\Applications\\picathunder.exe", L"FriendlyAppName", L"PICathunder");
        reg_set_str_hkcu(L"Software\\Classes\\Applications\\picathunder.exe\\DefaultIcon", NULL, icon);
        reg_set_str_hkcu(L"Software\\Classes\\Applications\\picathunder.exe\\shell\\open\\command", NULL, cmd);

        if (!reg_set_str_hkcu(L"Software\\PICathunder\\Capabilities", L"ApplicationName", L"PICathunder")) return 0;
        if (!reg_set_str_hkcu(L"Software\\PICathunder\\Capabilities", L"ApplicationDescription", L"Lightweight Image Viewer")) return 0;

        for (i = 0; i < n_exts; i++) {
            reg_set_str_hkcu(L"Software\\PICathunder\\Capabilities\\FileAssociations", kExts[i], L"PICathunder.Image");
            reg_set_str_hkcu(L"Software\\Classes\\Applications\\picathunder.exe\\SupportedTypes", kExts[i], L"");
            if (direct_assoc) {
                wchar_t k_uc[256], k_cls[128];
                _snwprintf(k_uc, 255, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\%ls\\UserChoice", kExts[i]);
                k_uc[255] = L'\0';
                reg_delete_tree_hkcu(k_uc);
                reg_set_str_hkcu(k_uc, L"Progid", L"PICathunder.Image");
                _snwprintf(k_cls, 127, L"Software\\Classes\\%ls", kExts[i]);
                k_cls[127] = L'\0';
                reg_set_str_hkcu(k_cls, NULL, L"PICathunder.Image");
                if (wine_env)
                    reg_set_str_root(HKEY_LOCAL_MACHINE, k_cls, NULL, L"PICathunder.Image");
            }
        }

        if (!reg_set_str_hkcu(L"Software\\RegisteredApplications", L"PICathunder", L"Software\\PICathunder\\Capabilities"))
            return 0;

        SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
        return 1;
    }
}

static void add_dlg_tooltip(HWND hTT, HWND hDlg, int ctrl_id, const wchar_t *text)
{
    HWND hCtrl = GetDlgItem(hDlg, ctrl_id);
    TOOLINFOW ti;
    if (!hTT || !hCtrl || !text || !text[0]) return;
    memset(&ti, 0, sizeof(ti));
    /* Use V1 size first so ComCtl32 v5 (without v6 manifest) accepts TTM_ADDTOOLW on Windows */
    ti.cbSize = TTTOOLINFOW_V1_SIZE;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = hDlg;
    ti.uId = (UINT_PTR)hCtrl;
    ti.lpszText = (LPWSTR)text;
    if (!SendMessageW(hTT, TTM_ADDTOOLW, 0, (LPARAM)&ti)) {
        ti.cbSize = sizeof(ti);
        SendMessageW(hTT, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
}

typedef struct MonEnumCtx {
    MonitorEntry *out;
    int           max_count;
    int           count;
} MonEnumCtx;

static BOOL CALLBACK enum_mon_cb(HMONITOR hMon, HDC hdc, LPRECT lprc, LPARAM data)
{
    MonEnumCtx *ctx = (MonEnumCtx *)data;
    MONITORINFO mi;
    (void)hdc;
    (void)lprc;
    if (!ctx || ctx->count >= ctx->max_count)
        return FALSE;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        MonitorEntry *e = &ctx->out[ctx->count++];
        e->hmon = hMon;
        e->rc_mon = mi.rcMonitor;
        e->rc_work = mi.rcWork;
        e->is_primary = (mi.dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0;
    }
    return TRUE;
}

static int cmp_monitor_entry(const void *pa, const void *pb)
{
    const MonitorEntry *a = (const MonitorEntry *)pa;
    const MonitorEntry *b = (const MonitorEntry *)pb;
    if (a->rc_mon.left != b->rc_mon.left)
        return (a->rc_mon.left < b->rc_mon.left) ? -1 : 1;
    if (a->rc_mon.top != b->rc_mon.top)
        return (a->rc_mon.top < b->rc_mon.top) ? -1 : 1;
    return 0;
}

int settings_enum_monitors(MonitorEntry *out, int max_count)
{
    MonEnumCtx ctx;
    if (!out || max_count <= 0)
        return 0;
    ctx.out = out;
    ctx.max_count = max_count;
    ctx.count = 0;
    EnumDisplayMonitors(NULL, NULL, enum_mon_cb, (LPARAM)&ctx);
    if (ctx.count > 1)
        qsort(out, (size_t)ctx.count, sizeof(MonitorEntry), cmp_monitor_entry);
    return ctx.count;
}

static HWND g_settings_tt = NULL;

static HWND init_settings_tooltips(HWND hDlg)
{
    INITCOMMONCONTROLSEX icc;
    HWND hTT;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    hTT = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
                          WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                          CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                          hDlg, NULL, GetModuleHandleW(NULL), NULL);
    if (!hTT) return NULL;
    SetWindowPos(hTT, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SendMessageW(hTT, TTM_ACTIVATE, TRUE, 0);
    SendMessageW(hTT, TTM_SETMAXTIPWIDTH, 0, 460);
    SendMessageW(hTT, TTM_SETDELAYTIME, TTDT_INITIAL, 350);
    SendMessageW(hTT, TTM_SETDELAYTIME, TTDT_AUTOPOP, 15000);

    add_dlg_tooltip(hTT, hDlg, IDC_CHK_WINDOWED,
        L_(L"\u67A0\u306A\u3057\u5168\u753B\u9762\u3067\u306F\u306A\u304F\u3001\u901A\u5E38\u306E\u30BF\u30A4\u30C8\u30EB\u30D0\u30FC\u4ED8\u304D\u30A6\u30A3\u30F3\u30C9\u30A6\u3067\u8868\u793A\u3057\u307E\u3059\uFF08F\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Use a standard titled window instead of borderless fullscreen (toggle with F)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_FIT_WIN,
        L_(L"\u958B\u3044\u305F\u753B\u50CF\u306E\u5927\u304D\u3055\u306B\u5408\u308F\u305B\u3066\u30A6\u30A3\u30F3\u30C9\u30A6\u30B5\u30A4\u30BA\u3092\u81EA\u52D5\u8ABF\u6574\u3057\u307E\u3059\uFF08\u753B\u9762\u306E\u7D0485%\u304C\u4E0A\u9650\uFF09\u3002",
           L"Resize the window automatically to fit each opened image (capped at ~85% of screen)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_FILMSTRIP,
        L_(L"\u753B\u9762\u4E0B\u90E8\u306B\u524D\u5F8C\u306E\u753B\u50CF\u30B5\u30E0\u30CD\u30A4\u30EB\u5E2F\u3092\u8868\u793A\u3057\u307E\u3059\uFF08B\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Show a thumbnail filmstrip of nearby images at the bottom (toggle with B)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_STRIP_SZ,
        L_(L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7\u306E\u30B5\u30E0\u30CD\u30A4\u30EB\u30B5\u30A4\u30BA\u3092\u5C0F(42px)/\u4E2D(64px)/\u5927(96px)\u304B\u3089\u9078\u3073\u307E\u3059\u3002",
           L"Thumbnail size for the bottom filmstrip: Small (42px), Medium (64px), or Large (96px)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_HUD_PIN,
        L_(L"\u4E0B\u90E8\u306E\u30B7\u30FC\u30AF\u30D0\u30FC\u3068\u64CD\u4F5C\u30D0\u30FC\u3092\u81EA\u52D5\u3067\u96A0\u3055\u305A\u5E38\u306B\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Keep the bottom seek bar and controls always visible instead of auto-hiding."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_INFO,
        L_(L"\u5DE6\u4E0A\u306B\u753B\u50CF\u30B5\u30A4\u30BA\u30FBEXIF\u30FB\u30D2\u30B9\u30C8\u30B0\u30E9\u30E0\u306A\u3069\u306E\u60C5\u5831\u30AB\u30FC\u30C9\u3092\u8868\u793A\u3057\u307E\u3059\uFF08I\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Show image dimensions, EXIF metadata, and histogram overlay (toggle with I)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_COLOR_MGMT,
        L_(L"\u753B\u50CF\u306B\u57CB\u3081\u8FBC\u307E\u308C\u305FICC\u30D7\u30ED\u30D5\u30A1\u30A4\u30EB\u3092\u8AAD\u307F\u53D6\u308A\u3001\u753B\u9762\u5411\u3051\u306B\u8272\u88DC\u6B63\u3057\u307E\u3059\u3002",
           L"Apply embedded ICC color profiles for color-managed display."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_SINGLE_INST,
        L_(L"\u3059\u3067\u306B\u8D77\u52D5\u4E2D\u306E\u30A6\u30A3\u30F3\u30C9\u30A6\u304C\u3042\u308B\u5834\u5408\u3001\u65B0\u3057\u304F\u958B\u304B\u305A\u306B\u305D\u306E\u30A6\u30A3\u30F3\u30C9\u30A6\u3067\u753B\u50CF\u3092\u958B\u304D\u307E\u3059\u3002",
           L"Reuse an already-open window when launching another image."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_SEEK_VIEW,
        L_(L"\u66F8\u5EAB\u30FB\u8AAD\u66F8\u30E2\u30FC\u30C9\u3060\u3051\u3067\u306A\u304F\u3001\u901A\u5E38\u306E\u8868\u793A\u30E2\u30FC\u30C9\u3067\u3082\u30DA\u30FC\u30B8\u30B7\u30FC\u30AF\u30D0\u30FC\u3092\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Show the page seek bar in View mode as well as Book/Archive mode."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_MODE_BAR,
        L_(L"\u8868\u793A\u30FB\u8AAD\u66F8\u30E2\u30FC\u30C9\u3067\u3082\u753B\u9762\u4E0A\u90E8\u306E\u30E2\u30FC\u30C9\u5207\u66FF\u30D0\u30FC\u3092\u96A0\u3055\u305A\u5E38\u306B\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Always keep the top mode bar visible in View and Book modes."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_TOP_BAR,
        L_(L"\u8868\u793A\u30FB\u8AAD\u66F8\u30E2\u30FC\u30C9\u3067\u3082\u753B\u9762\u4E0A\u90E8\u306E\u30D5\u30A1\u30A4\u30EB\u540D\u30D0\u30FC\u3092\u96A0\u3055\u305A\u5E38\u306B\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Always keep the top filename bar visible in View and Book modes."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_BACKDROP,
        L_(L"\u753B\u50CF\u306E\u80CC\u5F8C\u306E\u80CC\u666F\u30B9\u30BF\u30A4\u30EB\u3092\u9078\u3073\u307E\u3059\uFF08T\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002\n\u4E0D\u900F\u660E(\u9ED2) / \u900F\u904E\u98A8(\u8D77\u52D5\u6642\u30AD\u30E3\u30D7\u30C1\u30E3) / \u534A\u900F\u660E(Picasa\u98A8) / \u30C1\u30A7\u30C3\u30AF\u67C4(\u30D6\u30EB\u30FC\u30FB\u30D4\u30F3\u30AF)",
           L"Backdrop style behind the image (cycle with T):\nOpaque Black / Capture Dim / Translucent (Picasa) / Checkerboard (Blue / Pink)."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_BG_ALPHA,
        L_(L"\u534A\u900F\u660E(Picasa\u98A8)\u80CC\u666F\u306E\u6697\u3055\uFF0810\u301C95%\uFF09\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002\u6570\u5024\u304C\u5927\u304D\u3044\u307B\u3069\u6697\u304F\u306A\u308A\u307E\u3059\u3002",
           L"Opacity (10-95%) for Translucent (Picasa) backdrop. Higher values are darker."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_MONITOR,
        L_(L"\u8D77\u52D5\u6642\u306B\u8868\u793A\u3059\u308B\u30E2\u30CB\u30BF\u30FC\u3092\u9078\u3073\u307E\u3059\u3002\n\u30AB\u30FC\u30BD\u30EB\u4F4D\u7F6E / \u30D7\u30E9\u30A4\u30DE\u30EA / \u56FA\u5B9A\u30E2\u30CB\u30BF\u30FC\uFF08--monitor N \u3067\u8D77\u52D5\u6642\u6307\u5B9A\u3001Shift+M \u3067\u8868\u793A\u4E2D\u306B\u79FB\u52D5\uFF09\u3002",
           L"Choose which monitor to launch on:\nMonitor with cursor / Primary / Fixed monitor (also --monitor N on CLI, Shift+M to move while running)."));

    add_dlg_tooltip(hTT, hDlg, IDC_CHK_SPREAD,
        L_(L"\u753B\u50CF\u30922\u679A\u4E26\u3079\u3066\u898B\u958B\u304D\u8868\u793A\u3057\u307E\u3059\uFF08W\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Display two pages side-by-side in spread view (toggle with W)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_RTL,
        L_(L"\u898B\u958B\u304D\u8868\u793A\u3084\u30DA\u30FC\u30B8\u9001\u308A\u306E\u5411\u304D\u3092\u53F3\u7DB4\u3058\uFF08\u65E5\u672C\u306E\u6F2B\u753B\u9806\uFF09\u306B\u3057\u307E\u3059\uFF08M\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Read pages right-to-left (Japanese manga order, toggle with M)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_AUTO_SPRD,
        L_(L"ZIP/RAR\u306A\u3069\u306E\u66F8\u5EAB\u30D5\u30A1\u30A4\u30EB\u3092\u958B\u3044\u305F\u3068\u304D\u3060\u3051\u81EA\u52D5\u3067\u898B\u958B\u304D2\u30DA\u30FC\u30B8\u8868\u793A\u306B\u3057\u307E\u3059\u3002",
           L"Automatically enable 2-page spread when opening an archive."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_COVER_SNGL,
        L_(L"\u898B\u958B\u304D\u8868\u793A\u6642\u306B1\u30DA\u30FC\u30B8\u76EE\uFF08\u8868\u7D19\uFF09\u3060\u3051\u3092\u5358\u72EC\u8868\u793A\u3057\u30012\u301C3\u30DA\u30FC\u30B8\u76EE\u304B\u3089\u898B\u958B\u304D\u306B\u3057\u307E\u3059\u3002",
           L"Show page 1 (cover) alone in spread mode so pages 2-3 pair together."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_FLIP_FX,
        L_(L"\u30DA\u30FC\u30B8\u5207\u308A\u66FF\u3048\u6642\u306B\u3081\u304F\u308A\u30A2\u30CB\u30E1\u30FC\u30B7\u30E7\u30F3\u3092\u8868\u793A\u3057\u307E\u3059\uFF08A\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Animate page turns when navigating pages (toggle with A)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_FLIP_SPRD,
        L_(L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8\u8868\u793A\u306E\u3068\u304D\u3060\u3051\u3081\u304F\u308A\u30A2\u30CB\u30E1\u30FC\u30B7\u30E7\u30F3\u3092\u884C\u3044\u307E\u3059\u3002",
           L"Only play page-flip animation while in 2-page spread mode."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_FLIP_MS,
        L_(L"\u30DA\u30FC\u30B8\u3081\u304F\u308A\u30A2\u30CB\u30E1\u30FC\u30B7\u30E7\u30F3\u306E\u518D\u751F\u6642\u9593\uFF08100\u301C2000\u30DF\u30EA\u79D2\uFF09\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Duration of the page-flip animation in milliseconds (100-2000)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_FLIP_STYLE,
        L_(L"\u30DA\u30FC\u30B8\u5207\u308A\u66FF\u3048\u6642\u306E\u6F14\u51FA\u30B9\u30BF\u30A4\u30EB\u3092\u9078\u3073\u307E\u3059\uFF08\u30DA\u30FC\u30B8\u3081\u304F\u308A / \u30AF\u30ED\u30B9\u30D5\u30A7\u30FC\u30C9 / \u30B9\u30E9\u30A4\u30C9 / \u30D6\u30E9\u30A4\u30F3\u30C9 / \u30BA\u30FC\u30E0 / \u30E9\u30F3\u30C0\u30E0\uFF09\u3002",
           L"Transition effect style (Book Flip / Crossfade / Slide / Blinds / Zoom / Random)."));

    add_dlg_tooltip(hTT, hDlg, IDC_CHK_THUNDER,
        L_(L"\u753B\u50CF\u3092\u5207\u308A\u66FF\u3048\u308B\u305F\u3073\u306B\u30EC\u30C8\u30ED\u98A8\uFF08PIC\u7A32\u59BB\uFF09\u63CF\u753B\u6F14\u51FA\u3092\u518D\u751F\u3057\u307E\u3059\uFF08E\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Play the retro PIC lightning reveal effect on every image switch (toggle with E)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_PSEUDO4,
        L_(L"\u30C8\u30FC\u30F3\u30AB\u30FC\u30D6\u3092\u4F7F\u3063\u305F\u7591\u4F3C4\u8272\u5857\u308A\u30D5\u30A3\u30EB\u30BF\u3092\u9069\u7528\u3057\u307E\u3059\uFF08G\u30AD\u30FC\u3067\u5207\u66FF\uFF09\u3002",
           L"Apply the pseudo 4-color tone-curve filter (toggle with G)."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_CURVE,
        L_(L"\u7591\u4F3C4\u8272\u5857\u308A(G)\u3067\u4F7F\u3046\u30C8\u30FC\u30F3\u30AB\u30FC\u30D6\u30D5\u30A1\u30A4\u30EB\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002\n\u5BFE\u5FDC\u5F62\u5F0F: GIMP / GiCoCu (.cur)\u3001Photoshop (.amp)\u3002\n\u7A7A\u6B04\u6642\u306F\u540C\u30D5\u30A9\u30EB\u30C0\u306E 4color4.cur \u3092\u81EA\u52D5\u691C\u51FA\u3057\u3001\u7121\u3051\u308C\u3070\u5185\u8535\u30AB\u30FC\u30D6\u3092\u4F7F\u7528\u3057\u307E\u3059\u3002",
           L"Tone curve file for Pseudo 4-Color (G).\nSupported formats: GIMP / GiCoCu (.cur), Photoshop (.amp).\nWhen empty, auto-detects 4color4.cur in the app folder or uses the built-in curve."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_COLORS,
        L_(L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u6642\u306E\u6E1B\u8272\u6570\u3092\u9078\u3073\u307E\u3059\u3002",
           L"Color quantization palette used during the lightning reveal effect."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_SPEED,
        L_(L"\u7A32\u59BB\u30A8\u30D5\u30A7\u30AF\u30C8\u306E\u63CF\u753B\u901F\u5EA6\uFF081: \u3086\u3063\u304F\u308A \u301C 5: \u9AD8\u901F\uFF09\u3092\u9078\u3073\u307E\u3059\u3002",
           L"Speed of the lightning reveal effect (1: slow to 5: fast)."));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_LANG,
        L_(L"\u753B\u9762\u306E\u8868\u793A\u8A00\u8A9E\u3092\u9078\u3073\u307E\u3059\uFF08Auto\u306FOS\u306E\u8A00\u8A9E\u306B\u81EA\u52D5\u8FFD\u5F93\uFF09\u3002",
           L"UI language (Auto follows the OS language)."));

    add_dlg_tooltip(hTT, hDlg, IDC_CMB_DECODER,
        L_(L"\u753B\u50CF\u3092\u8AAD\u307F\u8FBC\u3080\u30C7\u30B3\u30FC\u30C0\u30FC\u306E\u512A\u5148\u9806\u3092\u9078\u3073\u307E\u3059\u3002\u901A\u5E38\u306F\u300C\u5185\u8535JPEG \u2192 WIC \u2192 Susie\u300D\u304C\u9AD8\u901F\u3067\u3059\u3002",
           L"Priority order of image decoders. Default (Built-in JPEG -> WIC -> Susie) is fastest."));
    add_dlg_tooltip(hTT, hDlg, IDC_BTN_SUSIE_MGR,
        L_(L"\u8AAD\u307F\u8FBC\u3080Susie\u30D7\u30E9\u30B0\u30A4\u30F3(*.sph)\u306E\u6709\u52B9/\u7121\u52B9\u3001\u512A\u5148\u9806\u4F4D\u3001\u62C5\u5F53\u3059\u308B\u62E1\u5F35\u5B50\u3092\u4E00\u89A7\u3067\u8A2D\u5B9A\u3057\u307E\u3059\u3002",
           L"Configure Susie plugins (*.sph): enable/disable, priority order, and extension rules."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_DISK_CACHE,
        L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u3092\u72EC\u81EA\u30AD\u30E3\u30C3\u30B7\u30E5(thumbcache.dat/idx)\u306B\u4FDD\u5B58\u3057\u3001\u6B21\u56DE\u304B\u3089\u306E\u8868\u793A\u3092\u901F\u304F\u3057\u307E\u3059\u3002",
           L"Store thumbnails in a fast binary pack cache (thumbcache.dat/idx) for faster reloads."));
    add_dlg_tooltip(hTT, hDlg, IDC_BTN_CLR_CACHE,
        L_(L"\u4FDD\u5B58\u6E08\u307F\u306E\u30E1\u30E2\u30EA\u30AD\u30E3\u30C3\u30B7\u30E5\u3068\u30B5\u30E0\u30CD\u30A4\u30EBDB\u3092\u3059\u3079\u3066\u524A\u9664\u3057\u307E\u3059\u3002",
           L"Clear both in-memory image cache and disk thumbnail database."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_RAM_MB,
        L_(L"\u753B\u50CF\u306E\u5148\u8AAD\u307F\u7528\u30E1\u30E2\u30EA\u30AD\u30E3\u30C3\u30B7\u30E5\u306E\u4E0A\u9650\uFF0832\u301C2048 MB\uFF09\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Memory budget for preloaded full-resolution images (32-2048 MB)."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_DISK_MB,
        L_(L"\u30B5\u30E0\u30CD\u30A4\u30EB\u30AD\u30E3\u30C3\u30B7\u30E5(thumbcache.dat)\u306E\u6700\u5927\u30B5\u30A4\u30BA\uFF0832\u301C4096 MB\uFF09\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Maximum size of the disk thumbnail cache (32-4096 MB)."));

    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_SELECT,
        L_(L"K / F10\u30AD\u30FC\u3067\u9078\u5B9A\u3057\u305F\u753B\u50CF\u306E\u79FB\u52D5\u5148\u30D5\u30A9\u30EB\u30C0\u3067\u3059\u3002\u76F8\u5BFE\u540D\u306A\u3089\u5143\u753B\u50CF\u3068\u540C\u3058\u30D5\u30A9\u30EB\u30C0\u5185\u306B\u4F5C\u3089\u308C\u307E\u3059\u3002",
           L"Destination folder for K / F10 pick-move (relative to current folder or absolute path)."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_SUSIE,
        L_(L"\u8FFD\u52A0\u306ESusie\u30D7\u30E9\u30B0\u30A4\u30F3(*.sph)\u3092\u8AAD\u307F\u8FBC\u3080\u30D5\u30A9\u30EB\u30C0\u3092\u6307\u5B9A\u3057\u307E\u3059\uFF08\u7A7A\u6B04\u6642\u306F\u65E2\u5B9A\u30D5\u30A9\u30EB\u30C0\u306E\u307F\uFF09\u3002",
           L"Optional folder to load Susie plugins (*.sph)."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXTRA_DIR,
        L_(L"picathunder.exe\u306E\u30D5\u30A9\u30EB\u30C0\u30FBSusie\u30D5\u30A9\u30EB\u30C0\u3068\u306F\u5225\u306B\u30017z.dll / UnRAR64.dll / libraw.dll / migemo.dll\u30FBdict / 4color4.cur \u306A\u3069\u306E\u8FFD\u52A0\u30D5\u30A1\u30A4\u30EB\u3092\u8AAD\u307F\u8FBC\u3080\u30D5\u30A9\u30EB\u30C0\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Extra folder (separate from app folder and Susie folder) to load 7z.dll, UnRAR64.dll, libraw.dll, migemo.dll/dict, 4color4.cur, etc."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT1_NAME,
        L_(L"\u5916\u90E8\u30BD\u30D5\u30C81\u306E\u30E1\u30CB\u30E5\u30FC\u8868\u793A\u540D\u3002\u7A7A\u6B04\u306E\u3068\u304D\u306F\u5B9F\u884C\u30D5\u30A1\u30A4\u30EB\u540D\u3092\u81EA\u52D5\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Menu label for External App 1. Leave blank to auto-display the executable name."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT2_NAME,
        L_(L"\u5916\u90E8\u30BD\u30D5\u30C82\u306E\u30E1\u30CB\u30E5\u30FC\u8868\u793A\u540D\u3002\u7A7A\u6B04\u306E\u3068\u304D\u306F\u5B9F\u884C\u30D5\u30A1\u30A4\u30EB\u540D\u3092\u81EA\u52D5\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Menu label for External App 2. Leave blank to auto-display the executable name."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT3_NAME,
        L_(L"\u5916\u90E8\u30BD\u30D5\u30C83\u306E\u30E1\u30CB\u30E5\u30FC\u8868\u793A\u540D\u3002\u7A7A\u6B04\u306E\u3068\u304D\u306F\u5B9F\u884C\u30D5\u30A1\u30A4\u30EB\u540D\u3092\u81EA\u52D5\u8868\u793A\u3057\u307E\u3059\u3002",
           L"Menu label for External App 3. Leave blank to auto-display the executable name."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT1,
        L_(L"\u53F3\u30AF\u30EA\u30C3\u30AF\u30E1\u30CB\u30E5\u30FC\u304B\u3089\u73FE\u5728\u306E\u753B\u50CF\u3092\u6E21\u3057\u3066\u8D77\u52D5\u3059\u308B\u5916\u90E8\u30A2\u30D7\u30EA(.exe)\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"External application (.exe) launched with the current image from the context menu."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT2,
        L_(L"\u53F3\u30AF\u30EA\u30C3\u30AF\u30E1\u30CB\u30E5\u30FC\u304B\u3089\u73FE\u5728\u306E\u753B\u50CF\u3092\u6E21\u3057\u3066\u8D77\u52D5\u3059\u308B\u5916\u90E8\u30A2\u30D7\u30EA2\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Second external application launched from the context menu."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_EXT3,
        L_(L"\u53F3\u30AF\u30EA\u30C3\u30AF\u30E1\u30CB\u30E5\u30FC\u304B\u3089\u73FE\u5728\u306E\u753B\u50CF\u3092\u6E21\u3057\u3066\u8D77\u52D5\u3059\u308B\u5916\u90E8\u30A2\u30D7\u30EA3\u3092\u6307\u5B9A\u3057\u307E\u3059\u3002",
           L"Third external application launched from the context menu."));
    add_dlg_tooltip(hTT, hDlg, IDC_EDIT_ON_EXIT,
        L_(L"\u30D5\u30A1\u30A4\u30E9\u30FC\u304B\u3089\u753B\u50CF\u3092\u958B\u3044\u3066\u3081\u304F\u3063\u305F\u3042\u3068\u3001PICathunder\u3092\u9589\u3058\u305F\u30BF\u30A4\u30DF\u30F3\u30B0\u3067\n\u30D5\u30A1\u30A4\u30E9\u30FC\u5074\u306E\u30AB\u30FC\u30BD\u30EB\u3092\u300C\u6700\u5F8C\u306B\u898B\u3066\u3044\u305F\u753B\u50CF\u300D\u3078\u81EA\u52D5\u79FB\u52D5\u3059\u308B\u7B49\u306E\u9023\u643A\u306B\u4F7F\u3044\u307E\u3059\u3002\n%s \u304C\u6700\u5F8C\u306B\u898B\u3066\u3044\u305F\u30D5\u30A1\u30A4\u30EB\u306E\u30D5\u30EB\u30D1\u30B9\u306B\u7F6E\u304D\u63DB\u308F\u308A\u307E\u3059\u3002\n\n[\u8A2D\u5B9A\u4F8B]\n\u30FBPaper Plane xUI (PPx): ppcw.exe -r -k *jumppath \"%s\" -entry\n\u30FBDirectory Opus: dopusrt.exe /cmd Go \"%s\" NEWTAB=findexisting\n\u30FB\u3042\u3075w: AFXW.EXE -L\"%s\"\n\u30FBTablacus Explorer: TE64.exe \"%s\"\n\u30FBXYplorer: XYplorer.exe /select=\"%s\"\n\u30FBExplorer: explorer.exe /select,\"%s\"",
           L"Runs automatically when PICathunder closes (e.g. sync your file manager's cursor to the last viewed image).\n%s is replaced with the full path of the last viewed file.\n\n[Examples]\n- Paper Plane xUI (PPx): ppcw.exe -r -k *jumppath \"%s\" -entry\n- Directory Opus: dopusrt.exe /cmd Go \"%s\" NEWTAB=findexisting\n- afxw: AFXW.EXE -L\"%s\"\n- Tablacus Explorer: TE64.exe \"%s\"\n- XYplorer: XYplorer.exe /select=\"%s\"\n- Explorer: explorer.exe /select,\"%s\""));
    add_dlg_tooltip(hTT, hDlg, IDC_CMB_ON_EXIT_COND,
        L_(L"\u7D42\u4E86\u6642\u30B3\u30DE\u30F3\u30C9\u306E\u5148\u982D\u306B\u3042\u308B\u5B9F\u884C\u30D5\u30A1\u30A4\u30EB\u540D\uFF08ppcw.exe \u7B49\uFF09\u304C\u8D77\u52D5\u4E2D\u304B\u3069\u3046\u304B\u3067\u5B9F\u884C\u6761\u4EF6\u3092\u5207\u308A\u66FF\u3048\u307E\u3059\u3002",
           L"Controls when On Exit Command runs by checking whether the target executable (e.g. ppcw.exe) is currently running."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_D2D,
        L_(L"GPU\u3092\u4F7F\u3063\u305FDirect2D\u63CF\u753B\u306B\u5207\u308A\u66FF\u3048\u307E\u3059\u3002\n\u4E0D\u900F\u660E(\u9ED2)\u30FB\u900F\u904E\u98A8\u30FB\u30C1\u30A7\u30C3\u30AF\u67C4\u3067Direct2D\u304C\u52D5\u4F5C\u3057\u3001\u534A\u900F\u660E(Picasa\u98A8)\u306E\u3068\u304D\u306F\u81EA\u52D5\u3067GDI\u63CF\u753B\u306B\u306A\u308A\u307E\u3059\u3002",
           L"Use Direct2D GPU rendering instead of GDI.\nActive for Opaque Black, Capture Dim, and Checkerboard; Translucent (Picasa) automatically uses GDI."));
    add_dlg_tooltip(hTT, hDlg, IDC_CHK_BUILTIN_PDF,
        L_(L"ON: PDF\u3092\u5185\u8535PDF\u30D3\u30E5\u30FC\u30A2(\u66F8\u5EAB\u30E2\u30FC\u30C9)\u3067\u958B\u304D\u307E\u3059\u3002\nOFF: \u30B5\u30E0\u30CD/\u30D7\u30EC\u30D3\u30E5\u30FC\u306F\u8868\u793A\u3057\u3064\u3064\u3001Enter/\u30C0\u30D6\u30EB\u30AF\u30EA\u30C3\u30AF\u3067\u95A2\u9023\u4ED8\u3051PDF\u30A2\u30D7\u30EA\u3092\u8D77\u52D5\u3057\u307E\u3059\u3002",
           L"ON: Open PDFs in the built-in PDF viewer (Book/Archive mode).\nOFF: Show thumbnails/previews, but launch the associated PDF app on Enter/double-click."));
    add_dlg_tooltip(hTT, hDlg, IDC_BTN_REG_APP,
        L_(L"\u73FE\u5728\u306E\u30E6\u30FC\u30B6\u30FC(HKCU)\u306B\u767B\u9332\u3057\u3001Windows\u306E\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u3084\u300C\u30D7\u30ED\u30B0\u30E9\u30E0\u304B\u3089\u958B\u304F\u300D\u306B\u8868\u793A\u3055\u308C\u308B\u3088\u3046\u306B\u3057\u307E\u3059\uFF08\u7BA1\u7406\u8005\u6A29\u9650\u4E0D\u8981\uFF09\u3002",
           L"Register PICathunder in HKCU so it appears in Windows 'Default apps' and 'Open with' (no admin rights required)."));
    add_dlg_tooltip(hTT, hDlg, IDC_BTN_UNREG_APP,
        L_(L"Windows\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u306E\u767B\u9332\uFF08HKCU\u30EC\u30B8\u30B9\u30C8\u30EA\uFF09\u3092\u524A\u9664\u3057\u307E\u3059\u3002",
           L"Remove PICathunder's HKCU 'Default apps' registry entries."));
    return hTT;
}

static INT_PTR CALLBACK settings_dlg_proc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    PicaSettings *s = (PicaSettings *)GetWindowLongPtrW(hDlg, GWLP_USERDATA);

    switch (msg) {
    case WM_INITDIALOG: {
        static const int color_vals[5] = { 16, 32, 64, 2, 4 };
        const wchar_t *color_lbls[5] = {
            L_(L"16\u8272", L"16 Colors"),
            L_(L"32\u8272", L"32 Colors"),
            L_(L"64\u8272", L"64 Colors"),
            L_(L"\u767D\u9ED22\u5024", L"B&W 2-tone"),
            L_(L"4\u968E\u8ABF\u30B0\u30EC\u30FC", L"4-level Gray")
        };
        static const int dec_vals[7] = { 0, 6, 1, 2, 3, 4, 5 };
        const wchar_t *dec_lbls[7] = {
            L_(L"\u5185\u8535JPEG \u2192 WIC \u2192 Susie (\u6A19\u6E96)", L"Built-in JPEG -> WIC -> Susie (Default)"),
            L_(L"\u5185\u8535JPEG \u2192 Susie \u2192 WIC", L"Built-in JPEG -> Susie -> WIC"),
            L_(L"WIC \u2192 Susie (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)", L"WIC -> Susie (No built-in JPEG)"),
            L_(L"Susie \u2192 \u5185\u8535JPEG \u2192 WIC (Susie\u512A\u5148)", L"Susie -> Built-in JPEG -> WIC"),
            L_(L"Susie \u2192 WIC (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)", L"Susie -> WIC"),
            L_(L"WIC \u306E\u307F", L"WIC only"),
            L_(L"Susie \u306E\u307F", L"Susie only")
        };
        const wchar_t *bg_lbls[5] = {
            L_(L"\u4E0D\u900F\u660E (\u9ED2)", L"Opaque (Black)"),
            L_(L"\u900F\u904E\u98A8 (\u30AD\u30E3\u30D7\u30C1\u30E3)", L"Capture Dim"),
            L_(L"\u534A\u900F\u660E (Picasa\u98A8)", L"Translucent (Picasa)"),
            L_(L"\u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D6\u30EB\u30FC)", L"Checkerboard (Blue)"),
            L_(L"\u30C1\u30A7\u30C3\u30AF\u67C4 (\u30D4\u30F3\u30AF)", L"Checkerboard (Pink)")
        };
        static const wchar_t *const lang_lbls[3] = {
            L"Auto (OS)",
            L"\u65E5\u672C\u8A9E (Japanese)",
            L"English"
        };
        const wchar_t *strip_lbls[3] = {
            L_(L"\u5C0F (42px)", L"Small (42px)"),
            L_(L"\u4E2D (64px)", L"Medium (64px)"),
            L_(L"\u5927 (96px)", L"Large (96px)")
        };
        HWND hCol, hSpd, hDec, hBg, hLang, hStrip;
        wchar_t num[32];
        int i, col_sel = 1, spd_sel = 2, dec_sel, bg_sel, lang_sel, strip_sel;

        s = (PicaSettings *)lParam;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)s);

        hLang = GetDlgItem(hDlg, IDC_CMB_LANG);
        for (i = 0; i < 3; i++)
            SendMessageW(hLang, CB_ADDSTRING, 0, (LPARAM)lang_lbls[i]);
        lang_sel = s->lang_mode;
        if (lang_sel < 0 || lang_sel > 2) lang_sel = 0;
        SendMessageW(hLang, CB_SETCURSEL, (WPARAM)lang_sel, 0);

        CheckDlgButton(hDlg, IDC_CHK_WINDOWED,   s->windowed_mode     ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_FIT_WIN,    s->fit_window_to_image ? BST_CHECKED : BST_UNCHECKED);
        hBg = GetDlgItem(hDlg, IDC_CMB_BACKDROP);
        for (i = 0; i < 5; i++)
            SendMessageW(hBg, CB_ADDSTRING, 0, (LPARAM)bg_lbls[i]);
        bg_sel = s->backdrop_mode;
        if (bg_sel < 0 || bg_sel > 4) bg_sel = 2;
        SendMessageW(hBg, CB_SETCURSEL, (WPARAM)bg_sel, 0);
        {
            int pct = (s->backdrop_alpha * 100 + 127) / 255;
            if (pct < 10) pct = 10;
            if (pct > 95) pct = 95;
            _snwprintf(num, 31, L"%d", pct);
            num[31] = L'\0';
            SetDlgItemTextW(hDlg, IDC_EDIT_BG_ALPHA, num);
        }
        CheckDlgButton(hDlg, IDC_CHK_FILMSTRIP,  s->filmstrip_enabled ? BST_CHECKED : BST_UNCHECKED);
        hStrip = GetDlgItem(hDlg, IDC_CMB_STRIP_SZ);
        for (i = 0; i < 3; i++)
            SendMessageW(hStrip, CB_ADDSTRING, 0, (LPARAM)strip_lbls[i]);
        strip_sel = s->filmstrip_size;
        if (strip_sel < 0 || strip_sel > 2) strip_sel = 0;
        SendMessageW(hStrip, CB_SETCURSEL, (WPARAM)strip_sel, 0);
        {
            HWND hMon = GetDlgItem(hDlg, IDC_CMB_MONITOR);
            MonitorEntry mons[16];
            int mcnt = settings_enum_monitors(mons, 16);
            int cur_sel = 0;
            SendMessageW(hMon, CB_ADDSTRING, 0, (LPARAM)L_(L"\u30AB\u30FC\u30BD\u30EB\u4F4D\u7F6E\u306E\u30E2\u30CB\u30BF\u30FC (\u65E2\u5B9A)", L"Monitor with Cursor (Default)"));
            SendMessageW(hMon, CB_ADDSTRING, 0, (LPARAM)L_(L"\u30D7\u30E9\u30A4\u30DE\u30EA\u30E2\u30CB\u30BF\u30FC", L"Primary Monitor"));
            for (i = 0; i < mcnt; i++) {
                wchar_t mlbl[96];
                int mw = mons[i].rc_mon.right - mons[i].rc_mon.left;
                int mh = mons[i].rc_mon.bottom - mons[i].rc_mon.top;
                if (mons[i].is_primary)
                    _snwprintf(mlbl, 95, L_(L"\u30E2\u30CB\u30BF\u30FC %d (%dx%d \u30D7\u30E9\u30A4\u30DE\u30EA)", L"Monitor %d (%dx%d Primary)"), i + 1, mw, mh);
                else
                    _snwprintf(mlbl, 95, L_(L"\u30E2\u30CB\u30BF\u30FC %d (%dx%d)", L"Monitor %d (%dx%d)"), i + 1, mw, mh);
                mlbl[95] = L'\0';
                SendMessageW(hMon, CB_ADDSTRING, 0, (LPARAM)mlbl);
            }
            if (s->start_monitor == -1) cur_sel = 1;
            else if (s->start_monitor >= 1 && s->start_monitor <= mcnt) cur_sel = 1 + s->start_monitor;
            else cur_sel = 0;
            SendMessageW(hMon, CB_SETCURSEL, (WPARAM)cur_sel, 0);
        }
        CheckDlgButton(hDlg, IDC_CHK_HUD_PIN,    s->hud_pinned        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_INFO,       s->info_overlay      ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_COLOR_MGMT, s->color_mgmt        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_D2D,        s->use_d2d           ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_BUILTIN_PDF, s->use_builtin_pdf  ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_SINGLE_INST, s->single_instance  ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_SEEK_VIEW,   s->seekbar_in_view  ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_MODE_BAR,    s->mode_bar_always  ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_TOP_BAR,     s->top_bar_always   ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_DISK_CACHE, s->disk_thumb_cache  ? BST_CHECKED : BST_UNCHECKED);
        _snwprintf(num, 31, L"%d", s->ram_cache_mb > 0 ? s->ram_cache_mb : 192);
        num[31] = L'\0';
        SetDlgItemTextW(hDlg, IDC_EDIT_RAM_MB, num);
        _snwprintf(num, 31, L"%d", s->disk_cache_mb > 0 ? s->disk_cache_mb : 256);
        num[31] = L'\0';
        SetDlgItemTextW(hDlg, IDC_EDIT_DISK_MB, num);

        CheckDlgButton(hDlg, IDC_CHK_SPREAD,     s->spread_mode           ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_AUTO_SPRD,  s->auto_spread_archive   ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_COVER_SNGL, s->cover_single_page     ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_RTL,        s->manga_rtl             ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_FLIP_FX,    s->page_flip_fx          ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_FLIP_SPRD,  s->page_flip_spread_only ? BST_CHECKED : BST_UNCHECKED);
        _snwprintf(num, 31, L"%d", s->page_flip_dur_ms);
        num[31] = L'\0';
        SetDlgItemTextW(hDlg, IDC_EDIT_FLIP_MS, num);
        {
            static const wchar_t *kFlipJa[6] = {
                L"\u30DA\u30FC\u30B8\u3081\u304F\u308A",
                L"\u30AF\u30ED\u30B9\u30D5\u30A7\u30FC\u30C9",
                L"\u30B9\u30E9\u30A4\u30C9",
                L"\u30D6\u30E9\u30A4\u30F3\u30C9",
                L"\u30BA\u30FC\u30E0",
                L"\u30E9\u30F3\u30C0\u30E0"
            };
            static const wchar_t *kFlipEn[6] = {
                L"Book Flip", L"Crossfade", L"Slide", L"Blinds", L"Zoom", L"Random"
            };
            HWND hFs = GetDlgItem(hDlg, IDC_CMB_FLIP_STYLE);
            int fsel = s->page_flip_style;
            for (i = 0; i < 6; i++)
                SendMessageW(hFs, CB_ADDSTRING, 0, (LPARAM)L_(kFlipJa[i], kFlipEn[i]));
            if (fsel < 0 || fsel > 5) fsel = 0;
            SendMessageW(hFs, CB_SETCURSEL, (WPARAM)fsel, 0);
        }

        CheckDlgButton(hDlg, IDC_CHK_THUNDER,    s->thunder_enabled   ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_PSEUDO4,    s->pseudo4_enabled   ? BST_CHECKED : BST_UNCHECKED);

        hCol = GetDlgItem(hDlg, IDC_CMB_COLORS);
        for (i = 0; i < 5; i++) {
            SendMessageW(hCol, CB_ADDSTRING, 0, (LPARAM)color_lbls[i]);
            if (color_vals[i] == s->num_colors) col_sel = i;
        }
        SendMessageW(hCol, CB_SETCURSEL, (WPARAM)col_sel, 0);

        hSpd = GetDlgItem(hDlg, IDC_CMB_SPEED);
        for (i = 1; i <= 5; i++) {
            _snwprintf(num, 31, L"%d", i);
            SendMessageW(hSpd, CB_ADDSTRING, 0, (LPARAM)num);
            if (i == s->speed_level) spd_sel = i - 1;
        }
        SendMessageW(hSpd, CB_SETCURSEL, (WPARAM)spd_sel, 0);

        SetDlgItemTextW(hDlg, IDC_EDIT_SELECT, s->select_folder);
        SetDlgItemTextW(hDlg, IDC_EDIT_SUSIE,  s->susie_dir);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXTRA_DIR, s->extra_dir);
        SetDlgItemTextW(hDlg, IDC_EDIT_CURVE,  s->curve_file);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT1_NAME, s->ext_app_name[0]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT2_NAME, s->ext_app_name[1]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT3_NAME, s->ext_app_name[2]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT1,   s->ext_app[0]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT2,   s->ext_app[1]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT3,   s->ext_app[2]);
        SetDlgItemTextW(hDlg, IDC_EDIT_ON_EXIT, s->on_exit_cmd);
        {
            HWND hCond = GetDlgItem(hDlg, IDC_CMB_ON_EXIT_COND);
            int csel = (s->on_exit_condition >= 0 && s->on_exit_condition <= 2) ? s->on_exit_condition : 0;
            SendMessageW(hCond, CB_ADDSTRING, 0, (LPARAM)L_(L"\u5E38\u306B\u5B9F\u884C", L"Always run"));
            SendMessageW(hCond, CB_ADDSTRING, 0, (LPARAM)L_(L"\u5BFE\u8C61\u30D7\u30ED\u30BB\u30B9\u304C\u8D77\u52D5\u4E2D\u306E\u3068\u304D\u306E\u307F", L"Only when target is running"));
            SendMessageW(hCond, CB_ADDSTRING, 0, (LPARAM)L_(L"\u5BFE\u8C61\u30D7\u30ED\u30BB\u30B9\u304C\u672A\u8D77\u52D5\u306E\u3068\u304D\u306E\u307F", L"Only when target is NOT running"));
            SendMessageW(hCond, CB_SETCURSEL, (WPARAM)csel, 0);
        }

        hDec = GetDlgItem(hDlg, IDC_CMB_DECODER);
        dec_sel = 0;
        for (i = 0; i < 7; i++) {
            SendMessageW(hDec, CB_ADDSTRING, 0, (LPARAM)dec_lbls[i]);
            if (dec_vals[i] == s->decoder_order) dec_sel = i;
        }
        SendMessageW(hDec, CB_SETCURSEL, (WPARAM)dec_sel, 0);
        update_susie_status_label(hDlg, s);
        SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetForegroundWindow(hDlg);
        g_settings_tt = init_settings_tooltips(hDlg);
        return TRUE;
    }

    case WM_NOTIFY: {
        NMHDR *hdr = (NMHDR *)lParam;
        if (hdr && hdr->code == TTN_SHOW && hdr->hwndFrom) {
            SetWindowPos(hdr->hwndFrom, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        break;
    }

    case WM_DESTROY:
        g_settings_tt = NULL;
        break;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_SELECT: {
            wchar_t dir[MAX_PATH];
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (browse_folder_dialog(hDlg, L"\u9078\u5B9A\u79FB\u52D5\u5148\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E", dir, MAX_PATH))
                SetDlgItemTextW(hDlg, IDC_EDIT_SELECT, dir);
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        }
        case IDC_BTN_SUSIE: {
            wchar_t dir[MAX_PATH];
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (browse_folder_dialog(hDlg, L"Susie \u30D7\u30E9\u30B0\u30A4\u30F3\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E", dir, MAX_PATH)) {
                SetDlgItemTextW(hDlg, IDC_EDIT_SUSIE, dir);
                if (s) update_susie_status_label(hDlg, s);
            }
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        }
        case IDC_BTN_EXTRA_DIR: {
            wchar_t dir[MAX_PATH];
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (browse_folder_dialog(hDlg, L"\u8FFD\u52A0\u30D5\u30A1\u30A4\u30EB\u8AAD\u307F\u8FBC\u307F\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E", dir, MAX_PATH))
                SetDlgItemTextW(hDlg, IDC_EDIT_EXTRA_DIR, dir);
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        }
        case IDC_BTN_SUSIE_MGR:
            if (s) {
                wchar_t cur_dir[MAX_PATH];
                GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE, cur_dir, MAX_PATH);
                SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                if (susie_mgr_dlg_show(hDlg, s, cur_dir))
                    update_susie_status_label(hDlg, s);
                SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            }
            return TRUE;
        case IDC_BTN_EXT1:
        case IDC_BTN_EXT2:
        case IDC_BTN_EXT3: {
            int edit_id = (LOWORD(wParam) == IDC_BTN_EXT1) ? IDC_EDIT_EXT1
                        : (LOWORD(wParam) == IDC_BTN_EXT2) ? IDC_EDIT_EXT2 : IDC_EDIT_EXT3;
            wchar_t exe[MAX_PATH];
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (browse_exe_dialog(hDlg, exe, MAX_PATH))
                SetDlgItemTextW(hDlg, edit_id, exe);
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        }
        case IDC_BTN_CURVE: {
            OPENFILENAMEW ofn;
            wchar_t buf[MAX_PATH];
            buf[0] = L'\0';
            GetDlgItemTextW(hDlg, IDC_EDIT_CURVE, buf, MAX_PATH);
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hDlg;
            ofn.lpstrFile = buf;
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrFilter = L"Curve Files (*.cur;*.amp)\0*.cur;*.amp\0All Files (*.*)\0*.*\0";
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (GetOpenFileNameW(&ofn))
                SetDlgItemTextW(hDlg, IDC_EDIT_CURVE, buf);
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        }
        case IDC_BTN_CLR_CACHE: {
            int n = img_cache_clear_disk_cache();
            wchar_t msg[128];
            _snwprintf(msg, 127, L"\u30C7\u30A3\u30B9\u30AF\u30AD\u30E3\u30C3\u30B7\u30E5\u3092 %d \u4EF6\u524A\u9664\u3057\u307E\u3057\u305F\u3002", n);
            msg[127] = L'\0';
            MessageBoxW(hDlg, msg, L"PICathunder", MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }
        case IDC_BTN_REG_APP:
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (settings_register_default_app(1)) {
                if (is_wine_or_pre_win8()) {
                    MessageBoxW(hDlg,
                        L_(L"\u753B\u50CF\u30D5\u30A1\u30A4\u30EB\u306E\u95A2\u9023\u4ED8\u3051\u3092 PICathunder \u306B\u767B\u9332\u3057\u307E\u3057\u305F\u3002",
                           L"Associated supported image files with PICathunder."),
                        L"PICathunder", MB_OK | MB_ICONINFORMATION);
                } else {
                    int r = MessageBoxW(hDlg,
                        L_(L"Windows\u306E\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u4E00\u89A7\u3078\u767B\u9332\u3057\u307E\u3057\u305F\u3002\n\u305D\u306E\u307E\u307EWindows\u306E\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u8A2D\u5B9A\u753B\u9762\u3092\u958B\u304D\u307E\u3059\u304B\uFF1F",
                           L"Registered PICathunder for Windows 'Default apps'.\nOpen Windows Default Apps settings now?"),
                        L"PICathunder", MB_YESNO | MB_ICONINFORMATION);
                    if (r == IDYES) {
                        ShellExecuteW(hDlg, L"open", L"ms-settings:defaultapps", NULL, NULL, SW_SHOWNORMAL);
                    }
                }
            } else {
                MessageBoxW(hDlg,
                    L_(L"\u30EC\u30B8\u30B9\u30C8\u30EA\u3078\u306E\u767B\u9332\u306B\u5931\u6557\u3057\u307E\u3057\u305F\u3002",
                       L"Failed to register in Windows registry."),
                    L"PICathunder", MB_OK | MB_ICONERROR);
            }
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        case IDC_BTN_UNREG_APP:
            SetWindowPos(hDlg, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            settings_register_default_app(0);
            MessageBoxW(hDlg,
                L_(L"Windows\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u306E\u767B\u9332\u3092\u89E3\u9664\u3057\u307E\u3057\u305F\u3002",
                   L"Unregistered PICathunder from Windows 'Default apps'."),
                L"PICathunder", MB_OK | MB_ICONINFORMATION);
            SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return TRUE;
        case IDOK:
            if (s) {
                static const int color_vals[5] = { 16, 32, 64, 2, 4 };
                wchar_t num[32];
                int d, sel;

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_LANG, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel <= 2) s->lang_mode = sel;
                s->windowed_mode     = (IsDlgButtonChecked(hDlg, IDC_CHK_WINDOWED)   == BST_CHECKED) ? 1 : 0;
                s->fit_window_to_image = (IsDlgButtonChecked(hDlg, IDC_CHK_FIT_WIN)  == BST_CHECKED) ? 1 : 0;
                if (s->fit_window_to_image) s->windowed_mode = 1;
                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_BACKDROP, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel <= 4) s->backdrop_mode = sel;
                GetDlgItemTextW(hDlg, IDC_EDIT_BG_ALPHA, num, 31);
                d = _wtoi(num);
                if (d < 10) d = 10;
                if (d > 95) d = 95;
                s->backdrop_alpha    = (d * 255 + 50) / 100;
                s->filmstrip_enabled = (IsDlgButtonChecked(hDlg, IDC_CHK_FILMSTRIP)  == BST_CHECKED) ? 1 : 0;
                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_STRIP_SZ, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel <= 2) s->filmstrip_size = sel;
                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_MONITOR, CB_GETCURSEL, 0, 0);
                if (sel == 1) s->start_monitor = -1;
                else if (sel >= 2) s->start_monitor = sel - 1;
                else s->start_monitor = 0;
                s->hud_pinned        = (IsDlgButtonChecked(hDlg, IDC_CHK_HUD_PIN)    == BST_CHECKED) ? 1 : 0;
                s->info_overlay      = (IsDlgButtonChecked(hDlg, IDC_CHK_INFO)       == BST_CHECKED) ? 1 : 0;
                s->color_mgmt        = (IsDlgButtonChecked(hDlg, IDC_CHK_COLOR_MGMT) == BST_CHECKED) ? 1 : 0;
                s->use_d2d           = (IsDlgButtonChecked(hDlg, IDC_CHK_D2D)        == BST_CHECKED) ? 1 : 0;
                s->use_builtin_pdf   = (IsDlgButtonChecked(hDlg, IDC_CHK_BUILTIN_PDF) == BST_CHECKED) ? 1 : 0;
                s->single_instance   = (IsDlgButtonChecked(hDlg, IDC_CHK_SINGLE_INST) == BST_CHECKED) ? 1 : 0;
                s->seekbar_in_view   = (IsDlgButtonChecked(hDlg, IDC_CHK_SEEK_VIEW)   == BST_CHECKED) ? 1 : 0;
                s->mode_bar_always   = (IsDlgButtonChecked(hDlg, IDC_CHK_MODE_BAR)    == BST_CHECKED) ? 1 : 0;
                s->top_bar_always    = (IsDlgButtonChecked(hDlg, IDC_CHK_TOP_BAR)     == BST_CHECKED) ? 1 : 0;
                s->disk_thumb_cache  = (IsDlgButtonChecked(hDlg, IDC_CHK_DISK_CACHE) == BST_CHECKED) ? 1 : 0;
                GetDlgItemTextW(hDlg, IDC_EDIT_RAM_MB, num, 31);
                d = _wtoi(num);
                if (d < 32) d = 32;
                if (d > 2048) d = 2048;
                s->ram_cache_mb = d;
                GetDlgItemTextW(hDlg, IDC_EDIT_DISK_MB, num, 31);
                d = _wtoi(num);
                if (d < 32) d = 32;
                if (d > 4096) d = 4096;
                s->disk_cache_mb = d;

                s->spread_mode           = (IsDlgButtonChecked(hDlg, IDC_CHK_SPREAD)     == BST_CHECKED) ? 1 : 0;
                s->auto_spread_archive   = (IsDlgButtonChecked(hDlg, IDC_CHK_AUTO_SPRD)  == BST_CHECKED) ? 1 : 0;
                s->cover_single_page     = (IsDlgButtonChecked(hDlg, IDC_CHK_COVER_SNGL) == BST_CHECKED) ? 1 : 0;
                s->manga_rtl             = (IsDlgButtonChecked(hDlg, IDC_CHK_RTL)       == BST_CHECKED) ? 1 : 0;
                s->page_flip_fx          = (IsDlgButtonChecked(hDlg, IDC_CHK_FLIP_FX)   == BST_CHECKED) ? 1 : 0;
                s->page_flip_spread_only = (IsDlgButtonChecked(hDlg, IDC_CHK_FLIP_SPRD) == BST_CHECKED) ? 1 : 0;
                GetDlgItemTextW(hDlg, IDC_EDIT_FLIP_MS, num, 31);
                d = _wtoi(num);
                if (d < 100) d = 100;
                if (d > 2000) d = 2000;
                s->page_flip_dur_ms = d;
                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_FLIP_STYLE, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel <= 5) s->page_flip_style = sel;

                s->thunder_enabled   = (IsDlgButtonChecked(hDlg, IDC_CHK_THUNDER)    == BST_CHECKED) ? 1 : 0;
                s->pseudo4_enabled   = (IsDlgButtonChecked(hDlg, IDC_CHK_PSEUDO4)    == BST_CHECKED) ? 1 : 0;

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_COLORS, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 5) s->num_colors = color_vals[sel];

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_SPEED, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 5) s->speed_level = sel + 1;

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_DECODER, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 7) {
                    static const int dec_vals[7] = { 0, 6, 1, 2, 3, 4, 5 };
                    s->decoder_order = dec_vals[sel];
                }

                GetDlgItemTextW(hDlg, IDC_EDIT_SELECT, s->select_folder, MAX_PATH);
                if (!s->select_folder[0]) wcscpy(s->select_folder, L"_selected");
                GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE,  s->susie_dir, MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXTRA_DIR, s->extra_dir, MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_CURVE,  s->curve_file, MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT1_NAME, s->ext_app_name[0], 64);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT2_NAME, s->ext_app_name[1], 64);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT3_NAME, s->ext_app_name[2], 64);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT1,   s->ext_app[0], MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT2,   s->ext_app[1], MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT3,   s->ext_app[2], MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_ON_EXIT, s->on_exit_cmd, MAX_PATH * 4);
                {
                    int csel = (int)SendMessageW(GetDlgItem(hDlg, IDC_CMB_ON_EXIT_COND), CB_GETCURSEL, 0, 0);
                    s->on_exit_condition = (csel >= 0 && csel <= 2) ? csel : 0;
                }
            }
            EndDialog(hDlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

int settings_dlg_show(HWND parent, PicaSettings *s)
{
    DlgBuf b;
    DLGTEMPLATE dt;
    WORD item_count = 0;
    INT_PTR ret;
    const WORD ATOM_BUTTON = 0x0080;
    const WORD ATOM_EDIT   = 0x0081;
    const WORD ATOM_STATIC = 0x0082;
    const WORD ATOM_COMBO  = 0x0085;
    short y;

    if (!s) return 0;
    memset(&b, 0, sizeof(b));
    memset(&dt, 0, sizeof(dt));
    dt.style = DS_MODALFRAME | DS_CENTER | DS_SETFONT | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dt.cdit = 0;
    dt.cx = 524;
    dt.cy = 326;

    db_write(&b, &dt, sizeof(dt));
    db_word(&b, 0); /* menu */
    db_word(&b, 0); /* class */
    {
        wchar_t dlg_title[128];
        _snwprintf(dlg_title, 127, L"%ls - %ls (%ls)",
                   L_(L"PICathunder \u8A2D\u5B9A", L"PICathunder Settings"),
                   PIC_W(PICATHUNDER_VERSION), PIC_W(PICATHUNDER_BUILD_DATE));
        dlg_title[127] = L'\0';
        db_wstr(&b, dlg_title);
    }
    db_word(&b, 9);
    db_wstr(&b, L"Meiryo UI");

    /* Left Column (x=8, w=250): Display, Manga/Flip, Effects */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 130, 0xFFFF, ATOM_BUTTON, L_(L"\u8868\u793A\u30FBUI", L"Display & UI")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_WINDOWED,   ATOM_BUTTON, L_(L"\u901A\u5E38\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0 (F)", L"Windowed Mode (F)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_FIT_WIN,    ATOM_BUTTON, L_(L"\u753B\u50CF\u306B\u7A93\u30B5\u30A4\u30BA\u3092\u5408\u308F\u305B\u308B", L"Fit Window to Image")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 26, 116, 12, IDC_CHK_FILMSTRIP,  ATOM_BUTTON, L_(L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7 (B)", L"Filmstrip (B)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 26, 116, 12, IDC_CHK_HUD_PIN,    ATOM_BUTTON, L_(L"\u30B7\u30FC\u30AF\u30D0\u30FC\u5E38\u6642\u56FA\u5B9A", L"Pin Seek Bar")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 40, 116, 12, IDC_CHK_INFO,       ATOM_BUTTON, L_(L"\u753B\u50CF\u60C5\u5831\u8868\u793A (I)", L"Image Info (I)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 40, 116, 12, IDC_CHK_COLOR_MGMT, ATOM_BUTTON, L_(L"\u30AB\u30E9\u30FC\u7BA1\u7406 (ICC)", L"Color Mgmt (ICC)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 54, 116, 12, IDC_CHK_SINGLE_INST, ATOM_BUTTON, L_(L"\u4E8C\u91CD\u8D77\u52D5\u3092\u9632\u6B62", L"Single Instance")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 54, 118, 12, IDC_CHK_SEEK_VIEW,   ATOM_BUTTON, L_(L"\u8868\u793A\u3067\u3082\u30B7\u30FC\u30AF\u30D0\u30FC", L"Seek Bar in View")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 68, 116, 12, IDC_CHK_MODE_BAR,    ATOM_BUTTON, L_(L"\u30E2\u30FC\u30C9\u30D0\u30FC\u5E38\u6642\u8868\u793A", L"Always Show Mode Bar")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 68, 118, 12, IDC_CHK_TOP_BAR,     ATOM_BUTTON, L_(L"\u30D5\u30A1\u30A4\u30EB\u540D\u30D0\u30FC\u5E38\u6642\u8868\u793A", L"Always Show Title Bar")); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 84, 36, 10, 0xFFFF, ATOM_STATIC, L_(L"\u80CC\u666F (T):", L"BG (T):")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 52, y + 82, 104, 88, IDC_CMB_BACKDROP, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 162, y + 84, 52, 10, 0xFFFF, ATOM_STATIC, L_(L"\u4E0D\u900F\u660E\u5EA6(%):", L"Opacity(%):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 216, y + 82, 34, 13, IDC_EDIT_BG_ALPHA, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 100, 76, 10, 0xFFFF, ATOM_STATIC, L_(L"\u30B9\u30C8\u30EA\u30C3\u30D7\u30B5\u30A4\u30BA:", L"Strip Size:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 94, y + 98, 76, 72, IDC_CMB_STRIP_SZ, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 116, 56, 10, 0xFFFF, ATOM_STATIC, L_(L"\u8D77\u52D5\u30E2\u30CB\u30BF\u30FC:", L"Start Monitor:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 74, y + 114, 176, 96, IDC_CMB_MONITOR, ATOM_COMBO, L""); item_count++;

    y = 142;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 70, 0xFFFF, ATOM_BUTTON, L_(L"\u6F2B\u753B\u30FB\u30DA\u30FC\u30B8\u3081\u304F\u308A", L"Manga & Page Flip")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_SPREAD,    ATOM_BUTTON, L_(L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8 (W)", L"2-Page Spread (W)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_RTL,       ATOM_BUTTON, L_(L"\u53F3\u7DB4\u3058 (\u6F2B\u753B\u9806) (M)", L"Right-to-Left (M)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 26, 116, 12, IDC_CHK_AUTO_SPRD,  ATOM_BUTTON, L_(L"\u66F8\u5EAB\u306F\u81EA\u52D5\u3067\u898B\u958B\u304D", L"Auto Spread Archive")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 26, 116, 12, IDC_CHK_COVER_SNGL, ATOM_BUTTON, L_(L"\u8868\u7D19(1\u679A\u76EE)\u3092\u5358\u72EC\u8868\u793A", L"Single-Page Cover")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 40, 116, 12, IDC_CHK_FLIP_FX,   ATOM_BUTTON, L_(L"\u3081\u304F\u308A\u6F14\u51FA (A)", L"Page Flip FX (A)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 40, 116, 12, IDC_CHK_FLIP_SPRD, ATOM_BUTTON, L_(L"2\u753B\u9762\u6642\u306E\u307F\u6F14\u51FA", L"Spread Mode Only")); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 55, 64, 10, 0xFFFF, ATOM_STATIC, L_(L"\u6642\u9593 (ms):", L"Duration(ms):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 82, y + 53, 40, 13, IDC_EDIT_FLIP_MS, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, SS_LEFT, 128, y + 55, 24, 10, 0xFFFF, ATOM_STATIC, L_(L"\u6F14\u51FA:", L"Style:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 154, y + 53, 96, 96, IDC_CMB_FLIP_STYLE, ATOM_COMBO, L""); item_count++;

    y = 216;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 60, 0xFFFF, ATOM_BUTTON, L_(L"\u30A8\u30D5\u30A7\u30AF\u30C8", L"Effects")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_THUNDER, ATOM_BUTTON, L_(L"\u7A32\u59BB\u5E38\u6642ON (E)", L"Thunder Always ON (E)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_PSEUDO4, ATOM_BUTTON, L_(L"\u7591\u4F3C4\u8272\u5857\u308A (G)", L"Pseudo 4-Color (G)")); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 28, 34, 10, 0xFFFF, ATOM_STATIC, L_(L"\u6E1B\u8272\u6570:", L"Colors:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 52, y + 26, 74, 80, IDC_CMB_COLORS, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 136, y + 28, 42, 10, 0xFFFF, ATOM_STATIC, L_(L"\u7A32\u59BB\u901F\u5EA6:", L"Speed:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 180, y + 26, 44, 80, IDC_CMB_SPEED, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 44, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u30AB\u30FC\u30D6 (.cur):", L"Curve (.cur):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 76, y + 42, 140, 13, IDC_EDIT_CURVE, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 220, y + 42, 32, 13, IDC_BTN_CURVE, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    /* Language selector (bottom-left) */
    db_add_item(&b, SS_LEFT, 12, 302, 74, 10, 0xFFFF, ATOM_STATIC, L"\u8A00\u8A9E / Language:"); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 88, 300, 120, 72, IDC_CMB_LANG, ATOM_COMBO, L""); item_count++;

    /* Right Column (x=266, w=250): Decoder & Cache, Folders & External Apps */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 100, 0xFFFF, ATOM_BUTTON, L_(L"\u30C7\u30B3\u30FC\u30C0\u30FC\u30FB\u30AD\u30E3\u30C3\u30B7\u30E5", L"Decoder & Cache")); item_count++;
    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u30C7\u30B3\u30FC\u30C0\u30FC\u9806:", L"Decoder Order:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 334, y + 12, 174, 96, IDC_CMB_DECODER, ATOM_COMBO, L""); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 32, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"Susie\u30D7\u30E9\u30B0\u30A4\u30F3:", L"Susie Plugins:")); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 334, y + 30, 174, 15, IDC_BTN_SUSIE_MGR, ATOM_BUTTON, L_(L"\u30D7\u30E9\u30B0\u30A4\u30F3\u7BA1\u7406 (\u6709\u52B9/\u9806\u5E8F/\u62E1\u5F35\u5B50)...", L"Plugin Manager (Enable/Order/Ext)...")); item_count++;
    db_add_item(&b, SS_LEFT, 334, y + 48, 174, 10, IDC_LBL_SUSIE_STAT, ATOM_STATIC, L""); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 274, y + 64, 152, 12, IDC_CHK_DISK_CACHE, ATOM_BUTTON, L_(L"\u81EA\u524D\u30AD\u30E3\u30C3\u30B7\u30E5 (\u72EC\u81EA\u9AD8\u901F)", L"Disk Thumb Cache (Fast Pack)")); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 434, y + 63, 74, 13, IDC_BTN_CLR_CACHE, ATOM_BUTTON, L_(L"\u30AD\u30E3\u30C3\u30B7\u30E5\u524A\u9664", L"Clear Cache")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 83, 62, 10, 0xFFFF, ATOM_STATIC, L_(L"RAM\u4E0A\u9650(MB):", L"RAM Cap(MB):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 338, y + 81, 44, 13, IDC_EDIT_RAM_MB, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, SS_LEFT, 392, y + 83, 64, 10, 0xFFFF, ATOM_STATIC, L_(L"DB\u4E0A\u9650(MB):", L"DB Cap(MB):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 458, y + 81, 50, 13, IDC_EDIT_DISK_MB, ATOM_EDIT, L""); item_count++;

    y = 112;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 142, 0xFFFF, ATOM_BUTTON, L_(L"\u30D5\u30A9\u30EB\u30C0\u30FB\u5916\u90E8\u9023\u643A", L"Folders & External Apps")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u9078\u5B9A\u79FB\u52D5\u5148:", L"Select Folder:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 12, 138, 13, IDC_EDIT_SELECT, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 12, 32, 13, IDC_BTN_SELECT, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 30, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"Susie\u30D5\u30A9\u30EB\u30C0:", L"Susie Folder:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 28, 138, 13, IDC_EDIT_SUSIE, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 28, 32, 13, IDC_BTN_SUSIE, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 46, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u8FFD\u52A0\u30D5\u30A1\u30A4\u30EB:", L"Extra Files:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 44, 138, 13, IDC_EDIT_EXTRA_DIR, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 44, 32, 13, IDC_BTN_EXTRA_DIR, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 62, 36, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E81:", L"Ext 1:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 312, y + 60, 58, 13, IDC_EDIT_EXT1_NAME, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 373, y + 60, 99, 13, IDC_EDIT_EXT1, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 60, 32, 13, IDC_BTN_EXT1, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 78, 36, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E82:", L"Ext 2:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 312, y + 76, 58, 13, IDC_EDIT_EXT2_NAME, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 373, y + 76, 99, 13, IDC_EDIT_EXT2, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 76, 32, 13, IDC_BTN_EXT2, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 94, 36, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E83:", L"Ext 3:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 312, y + 92, 58, 13, IDC_EDIT_EXT3_NAME, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 373, y + 92, 99, 13, IDC_EDIT_EXT3, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 92, 32, 13, IDC_BTN_EXT3, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 110, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u7D42\u4E86\u6642\u30B3\u30DE\u30F3\u30C9:", L"On Exit Cmd:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 108, 174, 13, IDC_EDIT_ON_EXIT, ATOM_EDIT, L""); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 126, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5B9F\u884C\u6761\u4EF6:", L"Condition:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 334, y + 124, 174, 72, IDC_CMB_ON_EXIT_COND, ATOM_COMBO, L""); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 274, 260, 108, 12, IDC_CHK_D2D, ATOM_BUTTON, L_(L"Direct2D GPU\u63CF\u753B", L"Direct2D GPU")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 386, 260, 130, 12, IDC_CHK_BUILTIN_PDF, ATOM_BUTTON, L_(L"\u5185\u8535PDF\u30D3\u30E5\u30FC\u30A2\u3092\u4F7F\u3046", L"Use Built-in PDF Viewer")); item_count++;

    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 274, 277, 134, 15, IDC_BTN_REG_APP,   ATOM_BUTTON, L_(L"Windows\u300C\u65E2\u5B9A\u306E\u30A2\u30D7\u30EA\u300D\u306B\u767B\u9332", L"Register as Default App")); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 414, 277,  94, 15, IDC_BTN_UNREG_APP, ATOM_BUTTON, L_(L"\u767B\u9332\u89E3\u9664", L"Unregister")); item_count++;

    /* OK / Cancel */
    db_add_item(&b, BS_DEFPUSHBUTTON | WS_TABSTOP, 398, 302, 56, 15, IDOK,     ATOM_BUTTON, L"OK"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP,    460, 302, 56, 15, IDCANCEL, ATOM_BUTTON, L_(L"\u30AD\u30E3\u30F3\u30BB\u30EB", L"Cancel")); item_count++;

    ((DLGTEMPLATE *)b.data)->cdit = item_count;
    ret = DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)b.data, parent, settings_dlg_proc, (LPARAM)s);
    free(b.data);
    return (ret == IDOK) ? 1 : 0;
}
