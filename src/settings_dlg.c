#include "settings_dlg.h"
#include "lang.h"
#include "img_cache.h"
#include "img_loader.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum {
    IDC_CHK_WINDOWED   = 1101,
    IDC_CHK_FIT_WIN    = 1109,
    IDC_CMB_BACKDROP   = 1102,
    IDC_EDIT_BG_ALPHA  = 1107,
    IDC_CHK_FILMSTRIP  = 1103,
    IDC_CHK_HUD_PIN    = 1104,
    IDC_CHK_INFO       = 1105,
    IDC_CHK_COLOR_MGMT = 1106,
    IDC_CHK_SINGLE_INST = 1108,
    IDC_CHK_SEEK_VIEW   = 1116,
    IDC_CMB_LANG        = 1117,
    IDC_CHK_MODE_BAR    = 1118,
    IDC_CHK_TOP_BAR     = 1119,
    IDC_CHK_D2D         = 1124,

    IDC_CHK_SPREAD     = 1110,
    IDC_CHK_RTL        = 1111,
    IDC_CHK_FLIP_FX    = 1112,
    IDC_EDIT_FLIP_MS   = 1113,
    IDC_CHK_FLIP_SPRD  = 1114,
    IDC_CHK_AUTO_SPRD  = 1115,
    IDC_CHK_COVER_SNGL = 1125,

    IDC_CHK_THUNDER    = 1120,
    IDC_CMB_COLORS     = 1121,
    IDC_CMB_SPEED      = 1122,
    IDC_CHK_PSEUDO4    = 1123,

    IDC_EDIT_SELECT    = 1130,
    IDC_BTN_SELECT     = 1131,
    IDC_EDIT_SUSIE     = 1132,
    IDC_BTN_SUSIE      = 1133,
    IDC_EDIT_EXT1      = 1134,
    IDC_BTN_EXT1       = 1135,
    IDC_EDIT_EXT2      = 1136,
    IDC_BTN_EXT2       = 1137,
    IDC_EDIT_EXT3      = 1138,
    IDC_BTN_EXT3       = 1139,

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
    IDC_SM_EXT_RESET   = 1208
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
    if (d->custom_exts[0]) {
        wcsncpy(buf, d->custom_exts, (size_t)(cap - 1));
        buf[cap - 1] = L'\0';
    } else if (d->default_exts[0]) {
        _snwprintf(buf, (size_t)(cap - 1), L"(\u6A19\u6E96) %ls", d->default_exts);
        buf[cap - 1] = L'\0';
    } else {
        wcsncpy(buf, L"(\u6A19\u6E96)", (size_t)(cap - 1));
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
        ListView_SetItemState(hList, st->sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(hList, st->sel, FALSE);
        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, st->items[st->sel].custom_exts);
    } else {
        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, L"");
    }
    st->updating_ui = 0;
}

static void sm_commit_cur_ext_edit(HWND hDlg, SusieMgrState *st)
{
    if (st->sel >= 0 && st->sel < st->count) {
        wchar_t buf[160];
        wchar_t ext_col[200];
        HWND hList = GetDlgItem(hDlg, IDC_SM_LIST);
        GetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, buf, 160);
        wcsncpy(st->items[st->sel].custom_exts, buf, 159);
        st->items[st->sel].custom_exts[159] = L'\0';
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
                    if (st->sel >= 0 && st->sel < st->count)
                        SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, st->items[st->sel].custom_exts);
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
        case IDC_SM_EXT_APPLY:
            sm_commit_cur_ext_edit(hDlg, st);
            return TRUE;
        case IDC_SM_EXT_RESET:
            SetDlgItemTextW(hDlg, IDC_SM_EXT_EDIT, L"");
            sm_commit_cur_ext_edit(hDlg, st);
            return TRUE;
        case IDOK: {
            int i;
            PicaSettings *ps = st->settings;
            sm_commit_cur_ext_edit(hDlg, st);
            sm_sync_checks_from_list(hDlg, st);
            ps->susie_priority[0]  = L'\0';
            ps->susie_exclude[0]   = L'\0';
            ps->susie_ext_rules[0] = L'\0';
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
    dt.cy = 210;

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

    db_add_item(&b, BS_DEFPUSHBUTTON | WS_TABSTOP, 296, 186, 56, 15, IDOK,     ATOM_BUTTON, L"OK"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP,    356, 186, 56, 15, IDCANCEL, ATOM_BUTTON, L"\u30AD\u30E3\u30F3\u30BB\u30EB"); item_count++;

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
        const wchar_t *dec_lbls[7] = {
            L_(L"\u5185\u8535JPEG \u2192 WIC \u2192 Susie (\u6A19\u6E96)", L"Built-in JPEG -> WIC -> Susie (Default)"),
            L_(L"WIC \u2192 Susie (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)", L"WIC -> Susie (No built-in JPEG)"),
            L_(L"Susie \u2192 \u5185\u8535JPEG \u2192 WIC (Susie\u512A\u5148)", L"Susie -> Built-in JPEG -> WIC"),
            L_(L"Susie \u2192 WIC (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)", L"Susie -> WIC"),
            L_(L"WIC \u306E\u307F", L"WIC only"),
            L_(L"Susie \u306E\u307F", L"Susie only"),
            L_(L"\u5185\u8535JPEG \u2192 Susie \u2192 WIC", L"Built-in JPEG -> Susie -> WIC")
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
        HWND hCol, hSpd, hDec, hBg, hLang;
        wchar_t num[32];
        int i, col_sel = 1, spd_sel = 2, dec_sel, bg_sel, lang_sel;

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
        CheckDlgButton(hDlg, IDC_CHK_HUD_PIN,    s->hud_pinned        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_INFO,       s->info_overlay      ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_COLOR_MGMT, s->color_mgmt        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_D2D,        s->use_d2d           ? BST_CHECKED : BST_UNCHECKED);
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
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT1,   s->ext_app[0]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT2,   s->ext_app[1]);
        SetDlgItemTextW(hDlg, IDC_EDIT_EXT3,   s->ext_app[2]);

        hDec = GetDlgItem(hDlg, IDC_CMB_DECODER);
        for (i = 0; i < 7; i++)
            SendMessageW(hDec, CB_ADDSTRING, 0, (LPARAM)dec_lbls[i]);
        dec_sel = s->decoder_order;
        if (dec_sel < 0 || dec_sel >= 7) dec_sel = 0;
        SendMessageW(hDec, CB_SETCURSEL, (WPARAM)dec_sel, 0);
        update_susie_status_label(hDlg, s);
        SetWindowPos(hDlg, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetForegroundWindow(hDlg);
        return TRUE;
    }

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
        case IDC_BTN_CLR_CACHE: {
            int n = img_cache_clear_disk_cache();
            wchar_t msg[128];
            _snwprintf(msg, 127, L"\u30C7\u30A3\u30B9\u30AF\u30AD\u30E3\u30C3\u30B7\u30E5\u3092 %d \u4EF6\u524A\u9664\u3057\u307E\u3057\u305F\u3002", n);
            msg[127] = L'\0';
            MessageBoxW(hDlg, msg, L"PICathunder", MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }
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
                s->hud_pinned        = (IsDlgButtonChecked(hDlg, IDC_CHK_HUD_PIN)    == BST_CHECKED) ? 1 : 0;
                s->info_overlay      = (IsDlgButtonChecked(hDlg, IDC_CHK_INFO)       == BST_CHECKED) ? 1 : 0;
                s->color_mgmt        = (IsDlgButtonChecked(hDlg, IDC_CHK_COLOR_MGMT) == BST_CHECKED) ? 1 : 0;
                s->use_d2d           = (IsDlgButtonChecked(hDlg, IDC_CHK_D2D)        == BST_CHECKED) ? 1 : 0;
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

                s->thunder_enabled   = (IsDlgButtonChecked(hDlg, IDC_CHK_THUNDER)    == BST_CHECKED) ? 1 : 0;
                s->pseudo4_enabled   = (IsDlgButtonChecked(hDlg, IDC_CHK_PSEUDO4)    == BST_CHECKED) ? 1 : 0;

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_COLORS, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 5) s->num_colors = color_vals[sel];

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_SPEED, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 5) s->speed_level = sel + 1;

                sel = (int)SendDlgItemMessageW(hDlg, IDC_CMB_DECODER, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < 7) s->decoder_order = sel;

                GetDlgItemTextW(hDlg, IDC_EDIT_SELECT, s->select_folder, MAX_PATH);
                if (!s->select_folder[0]) wcscpy(s->select_folder, L"_selected");
                GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE,  s->susie_dir, MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT1,   s->ext_app[0], MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT2,   s->ext_app[1], MAX_PATH);
                GetDlgItemTextW(hDlg, IDC_EDIT_EXT3,   s->ext_app[2], MAX_PATH);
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
    dt.cy = 270;

    db_write(&b, &dt, sizeof(dt));
    db_word(&b, 0); /* menu */
    db_word(&b, 0); /* class */
    db_wstr(&b, L_(L"PICathunder \u8A2D\u5B9A", L"PICathunder Settings"));
    db_word(&b, 9);
    db_wstr(&b, L"Meiryo UI");

    /* Left Column (x=8, w=250): Display, Manga/Flip, Effects */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 100, 0xFFFF, ATOM_BUTTON, L_(L"\u8868\u793A\u30FBUI", L"Display & UI")); item_count++;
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

    y = 112;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 70, 0xFFFF, ATOM_BUTTON, L_(L"\u6F2B\u753B\u30FB\u30DA\u30FC\u30B8\u3081\u304F\u308A", L"Manga & Page Flip")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_SPREAD,    ATOM_BUTTON, L_(L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8 (W)", L"2-Page Spread (W)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_RTL,       ATOM_BUTTON, L_(L"\u53F3\u7DB4\u3058 (\u6F2B\u753B\u9806) (M)", L"Right-to-Left (M)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 26, 116, 12, IDC_CHK_AUTO_SPRD,  ATOM_BUTTON, L_(L"\u66F8\u5EAB\u306F\u81EA\u52D5\u3067\u898B\u958B\u304D", L"Auto Spread Archive")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 26, 116, 12, IDC_CHK_COVER_SNGL, ATOM_BUTTON, L_(L"\u8868\u7D19(1\u679A\u76EE)\u3092\u5358\u72EC\u8868\u793A", L"Single-Page Cover")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 40, 116, 12, IDC_CHK_FLIP_FX,   ATOM_BUTTON, L_(L"\u3081\u304F\u308A\u6F14\u51FA (A)", L"Page Flip FX (A)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 40, 116, 12, IDC_CHK_FLIP_SPRD, ATOM_BUTTON, L_(L"2\u753B\u9762\u6642\u306E\u307F\u6F14\u51FA", L"Spread Mode Only")); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 55, 76, 10, 0xFFFF, ATOM_STATIC, L_(L"\u3081\u304F\u308A\u6642\u9593 (ms):", L"Flip Duration (ms):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 94, y + 53, 44, 13, IDC_EDIT_FLIP_MS, ATOM_EDIT, L""); item_count++;

    y = 186;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 44, 0xFFFF, ATOM_BUTTON, L_(L"\u30A8\u30D5\u30A7\u30AF\u30C8", L"Effects")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_THUNDER, ATOM_BUTTON, L_(L"\u7A32\u59BB\u5E38\u6642ON (E)", L"Thunder Always ON (E)")); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_PSEUDO4, ATOM_BUTTON, L_(L"\u7591\u4F3C4\u8272\u5857\u308A (G)", L"Pseudo 4-Color (G)")); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 28, 34, 10, 0xFFFF, ATOM_STATIC, L_(L"\u6E1B\u8272\u6570:", L"Colors:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 52, y + 26, 74, 80, IDC_CMB_COLORS, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 136, y + 28, 42, 10, 0xFFFF, ATOM_STATIC, L_(L"\u7A32\u59BB\u901F\u5EA6:", L"Speed:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 180, y + 26, 44, 80, IDC_CMB_SPEED, ATOM_COMBO, L""); item_count++;

    /* Language selector (bottom-left) */
    db_add_item(&b, SS_LEFT, 12, 248, 74, 10, 0xFFFF, ATOM_STATIC, L"\u8A00\u8A9E / Language:"); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 88, 246, 120, 72, IDC_CMB_LANG, ATOM_COMBO, L""); item_count++;

    /* Right Column (x=266, w=250): Decoder & Cache, Folders & External Apps */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 100, 0xFFFF, ATOM_BUTTON, L_(L"\u30C7\u30B3\u30FC\u30C0\u30FC\u30FB\u30AD\u30E3\u30C3\u30B7\u30E5", L"Decoder & Cache")); item_count++;
    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u30C7\u30B3\u30FC\u30C0\u30FC\u9806:", L"Decoder Order:")); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 334, y + 12, 174, 96, IDC_CMB_DECODER, ATOM_COMBO, L""); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 32, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"Susie\u30D7\u30E9\u30B0\u30A4\u30F3:", L"Susie Plugins:")); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 334, y + 30, 174, 15, IDC_BTN_SUSIE_MGR, ATOM_BUTTON, L_(L"\u30D7\u30E9\u30B0\u30A4\u30F3\u7BA1\u7406 (\u6709\u52B9/\u9806\u5E8F/\u62E1\u5F35\u5B50)...", L"Plugin Manager (Enable/Order/Ext)...")); item_count++;
    db_add_item(&b, SS_LEFT, 334, y + 48, 174, 10, IDC_LBL_SUSIE_STAT, ATOM_STATIC, L""); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 274, y + 64, 152, 12, IDC_CHK_DISK_CACHE, ATOM_BUTTON, L_(L"\u81EA\u524D\u30AD\u30E3\u30C3\u30B7\u30E5DB (SQLite)", L"Disk Thumb Cache (SQLite)")); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 434, y + 63, 74, 13, IDC_BTN_CLR_CACHE, ATOM_BUTTON, L_(L"\u30AD\u30E3\u30C3\u30B7\u30E5\u524A\u9664", L"Clear Cache")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 83, 62, 10, 0xFFFF, ATOM_STATIC, L_(L"RAM\u4E0A\u9650(MB):", L"RAM Cap(MB):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 338, y + 81, 44, 13, IDC_EDIT_RAM_MB, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, SS_LEFT, 392, y + 83, 64, 10, 0xFFFF, ATOM_STATIC, L_(L"DB\u4E0A\u9650(MB):", L"DB Cap(MB):")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 458, y + 81, 50, 13, IDC_EDIT_DISK_MB, ATOM_EDIT, L""); item_count++;

    y = 112;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 92, 0xFFFF, ATOM_BUTTON, L_(L"\u30D5\u30A9\u30EB\u30C0\u30FB\u5916\u90E8\u9023\u643A", L"Folders & External Apps")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u9078\u5B9A\u79FB\u52D5\u5148:", L"Select Folder:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 12, 138, 13, IDC_EDIT_SELECT, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 12, 32, 13, IDC_BTN_SELECT, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 30, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"Susie\u30D5\u30A9\u30EB\u30C0:", L"Susie Folder:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 28, 138, 13, IDC_EDIT_SUSIE, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 28, 32, 13, IDC_BTN_SUSIE, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 46, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E8\u30BD\u30D5\u30C81:", L"Ext App 1:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 44, 138, 13, IDC_EDIT_EXT1, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 44, 32, 13, IDC_BTN_EXT1, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 62, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E8\u30BD\u30D5\u30C82:", L"Ext App 2:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 60, 138, 13, IDC_EDIT_EXT2, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 60, 32, 13, IDC_BTN_EXT2, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 78, 58, 10, 0xFFFF, ATOM_STATIC, L_(L"\u5916\u90E8\u30BD\u30D5\u30C83:", L"Ext App 3:")); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 76, 138, 13, IDC_EDIT_EXT3, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 76, 32, 13, IDC_BTN_EXT3, ATOM_BUTTON, L_(L"\u53C2\u7167", L"...")); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 274, 214, 240, 12, IDC_CHK_D2D, ATOM_BUTTON, L_(L"Direct2D GPU\u63CF\u753B (\u65E2\u5B9AOFF\u30FBWin\u5B9F\u6A5F\u5411\u3051)", L"Direct2D GPU Render (Default OFF, Windows)")); item_count++;

    /* OK / Cancel */
    db_add_item(&b, BS_DEFPUSHBUTTON | WS_TABSTOP, 398, 246, 56, 15, IDOK,     ATOM_BUTTON, L"OK"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP,    460, 246, 56, 15, IDCANCEL, ATOM_BUTTON, L_(L"\u30AD\u30E3\u30F3\u30BB\u30EB", L"Cancel")); item_count++;

    ((DLGTEMPLATE *)b.data)->cdit = item_count;
    ret = DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)b.data, parent, settings_dlg_proc, (LPARAM)s);
    free(b.data);
    return (ret == IDOK) ? 1 : 0;
}
