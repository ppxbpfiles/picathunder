#include "settings_dlg.h"
#include "img_cache.h"
#include <commdlg.h>
#include <shlobj.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

enum {
    IDC_CHK_WINDOWED   = 1101,
    IDC_CHK_BACKDROP   = 1102,
    IDC_CHK_FILMSTRIP  = 1103,
    IDC_CHK_HUD_PIN    = 1104,
    IDC_CHK_INFO       = 1105,
    IDC_CHK_COLOR_MGMT = 1106,

    IDC_CHK_SPREAD     = 1110,
    IDC_CHK_RTL        = 1111,
    IDC_CHK_FLIP_FX    = 1112,
    IDC_EDIT_FLIP_MS   = 1113,
    IDC_CHK_FLIP_SPRD  = 1114,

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
    IDC_EDIT_SUSIE_PRI = 1141,
    IDC_EDIT_SUSIE_EXC = 1142,
    IDC_CHK_DISK_CACHE = 1143,
    IDC_BTN_CLR_CACHE  = 1144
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
        static const wchar_t *const color_lbls[5] = {
            L"16\u8272", L"32\u8272", L"64\u8272", L"\u767D\u9ED22\u5024", L"4\u968E\u8ABF\u30B0\u30EC\u30FC"
        };
        static const wchar_t *const dec_lbls[6] = {
            L"\u5185\u8535JPEG \u2192 WIC \u2192 Susie (\u6A19\u6E96)",
            L"WIC \u2192 Susie (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)",
            L"Susie \u2192 \u5185\u8535JPEG \u2192 WIC (Susie\u512A\u5148)",
            L"Susie \u2192 WIC (\u5185\u8535JPEG\u4E0D\u4F7F\u7528)",
            L"WIC \u306E\u307F",
            L"Susie \u306E\u307F"
        };
        HWND hCol, hSpd, hDec;
        wchar_t num[32];
        int i, col_sel = 1, spd_sel = 2, dec_sel;

        s = (PicaSettings *)lParam;
        SetWindowLongPtrW(hDlg, GWLP_USERDATA, (LONG_PTR)s);

        CheckDlgButton(hDlg, IDC_CHK_WINDOWED,   s->windowed_mode     ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_BACKDROP,   s->backdrop_mode     ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_FILMSTRIP,  s->filmstrip_enabled ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_HUD_PIN,    s->hud_pinned        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_INFO,       s->info_overlay      ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_COLOR_MGMT, s->color_mgmt        ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(hDlg, IDC_CHK_DISK_CACHE, s->disk_thumb_cache  ? BST_CHECKED : BST_UNCHECKED);

        CheckDlgButton(hDlg, IDC_CHK_SPREAD,     s->spread_mode           ? BST_CHECKED : BST_UNCHECKED);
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
        for (i = 0; i < 6; i++)
            SendMessageW(hDec, CB_ADDSTRING, 0, (LPARAM)dec_lbls[i]);
        dec_sel = s->decoder_order;
        if (dec_sel < 0 || dec_sel >= 6) dec_sel = 0;
        SendMessageW(hDec, CB_SETCURSEL, (WPARAM)dec_sel, 0);
        SetDlgItemTextW(hDlg, IDC_EDIT_SUSIE_PRI, s->susie_priority);
        SetDlgItemTextW(hDlg, IDC_EDIT_SUSIE_EXC, s->susie_exclude);
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_SELECT: {
            wchar_t dir[MAX_PATH];
            if (browse_folder_dialog(hDlg, L"\u9078\u5B9A\u79FB\u52D5\u5148\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E", dir, MAX_PATH))
                SetDlgItemTextW(hDlg, IDC_EDIT_SELECT, dir);
            return TRUE;
        }
        case IDC_BTN_SUSIE: {
            wchar_t dir[MAX_PATH];
            if (browse_folder_dialog(hDlg, L"Susie \u30D7\u30E9\u30B0\u30A4\u30F3\u30D5\u30A9\u30EB\u30C0\u3092\u9078\u629E", dir, MAX_PATH))
                SetDlgItemTextW(hDlg, IDC_EDIT_SUSIE, dir);
            return TRUE;
        }
        case IDC_BTN_EXT1:
        case IDC_BTN_EXT2:
        case IDC_BTN_EXT3: {
            int edit_id = (LOWORD(wParam) == IDC_BTN_EXT1) ? IDC_EDIT_EXT1
                        : (LOWORD(wParam) == IDC_BTN_EXT2) ? IDC_EDIT_EXT2 : IDC_EDIT_EXT3;
            wchar_t exe[MAX_PATH];
            if (browse_exe_dialog(hDlg, exe, MAX_PATH))
                SetDlgItemTextW(hDlg, edit_id, exe);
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

                s->windowed_mode     = (IsDlgButtonChecked(hDlg, IDC_CHK_WINDOWED)   == BST_CHECKED) ? 1 : 0;
                s->backdrop_mode     = (IsDlgButtonChecked(hDlg, IDC_CHK_BACKDROP)   == BST_CHECKED) ? 1 : 0;
                s->filmstrip_enabled = (IsDlgButtonChecked(hDlg, IDC_CHK_FILMSTRIP)  == BST_CHECKED) ? 1 : 0;
                s->hud_pinned        = (IsDlgButtonChecked(hDlg, IDC_CHK_HUD_PIN)    == BST_CHECKED) ? 1 : 0;
                s->info_overlay      = (IsDlgButtonChecked(hDlg, IDC_CHK_INFO)       == BST_CHECKED) ? 1 : 0;
                s->color_mgmt        = (IsDlgButtonChecked(hDlg, IDC_CHK_COLOR_MGMT) == BST_CHECKED) ? 1 : 0;
                s->disk_thumb_cache  = (IsDlgButtonChecked(hDlg, IDC_CHK_DISK_CACHE) == BST_CHECKED) ? 1 : 0;

                s->spread_mode           = (IsDlgButtonChecked(hDlg, IDC_CHK_SPREAD)    == BST_CHECKED) ? 1 : 0;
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
                if (sel >= 0 && sel < 6) s->decoder_order = sel;
                GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE_PRI, s->susie_priority, 512);
                GetDlgItemTextW(hDlg, IDC_EDIT_SUSIE_EXC, s->susie_exclude,  512);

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
    dt.cy = 216;

    db_write(&b, &dt, sizeof(dt));
    db_word(&b, 0); /* menu */
    db_word(&b, 0); /* class */
    db_wstr(&b, L"PICathunder \u8A2D\u5B9A");
    db_word(&b, 9);
    db_wstr(&b, L"Meiryo UI");

    /* Left Column (x=8, w=250): Display, Manga/Flip, Effects */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 56, 0xFFFF, ATOM_BUTTON, L"\u8868\u793A\u30FBUI"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_WINDOWED,   ATOM_BUTTON, L"\u901A\u5E38\u30A6\u30A3\u30F3\u30C9\u30A6\u67A0 (F)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_BACKDROP,   ATOM_BUTTON, L"\u900F\u904E\u98A8\u80CC\u666F (T)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 26, 116, 12, IDC_CHK_FILMSTRIP,  ATOM_BUTTON, L"\u30D5\u30A3\u30EB\u30E0\u30B9\u30C8\u30EA\u30C3\u30D7 (B)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 26, 116, 12, IDC_CHK_HUD_PIN,    ATOM_BUTTON, L"\u30B7\u30FC\u30AF\u30D0\u30FC\u5E38\u6642\u56FA\u5B9A"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 40, 116, 12, IDC_CHK_INFO,       ATOM_BUTTON, L"\u753B\u50CF\u60C5\u5831\u8868\u793A (I)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 40, 116, 12, IDC_CHK_COLOR_MGMT, ATOM_BUTTON, L"\u30AB\u30E9\u30FC\u7BA1\u7406 (ICC)"); item_count++;

    y = 68;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 56, 0xFFFF, ATOM_BUTTON, L"\u6F2B\u753B\u30FB\u30DA\u30FC\u30B8\u3081\u304F\u308A"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_SPREAD,    ATOM_BUTTON, L"\u898B\u958B\u304D2\u30DA\u30FC\u30B8 (W)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_RTL,       ATOM_BUTTON, L"\u53F3\u7DB4\u3058 (\u6F2B\u753B\u9806) (M)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 26, 116, 12, IDC_CHK_FLIP_FX,   ATOM_BUTTON, L"\u3081\u304F\u308A\u6F14\u51FA (A)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 26, 116, 12, IDC_CHK_FLIP_SPRD, ATOM_BUTTON, L"2\u753B\u9762\u6642\u306E\u307F\u6F14\u51FA"); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 41, 76, 10, 0xFFFF, ATOM_STATIC, L"\u3081\u304F\u308A\u6642\u9593 (ms):"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | ES_NUMBER | WS_BORDER | WS_TABSTOP, 94, y + 39, 44, 13, IDC_EDIT_FLIP_MS, ATOM_EDIT, L""); item_count++;

    y = 128;
    db_add_item(&b, BS_GROUPBOX, 8, y, 250, 44, 0xFFFF, ATOM_BUTTON, L"\u30A8\u30D5\u30A7\u30AF\u30C8"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 16,  y + 12, 116, 12, IDC_CHK_THUNDER, ATOM_BUTTON, L"\u7A32\u59BB\u5E38\u6642ON (E)"); item_count++;
    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 136, y + 12, 116, 12, IDC_CHK_PSEUDO4, ATOM_BUTTON, L"\u7591\u4F3C4\u8272\u5857\u308A (G)"); item_count++;
    db_add_item(&b, SS_LEFT, 16, y + 28, 34, 10, 0xFFFF, ATOM_STATIC, L"\u6E1B\u8272\u6570:"); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 52, y + 26, 74, 80, IDC_CMB_COLORS, ATOM_COMBO, L""); item_count++;
    db_add_item(&b, SS_LEFT, 136, y + 28, 42, 10, 0xFFFF, ATOM_STATIC, L"\u7A32\u59BB\u901F\u5EA6:"); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 180, y + 26, 44, 80, IDC_CMB_SPEED, ATOM_COMBO, L""); item_count++;

    /* Right Column (x=266, w=250): Decoder & Cache, Folders & External Apps */
    y = 8;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 84, 0xFFFF, ATOM_BUTTON, L"\u30C7\u30B3\u30FC\u30C0\u30FC\u30FB\u30AD\u30E3\u30C3\u30B7\u30E5"); item_count++;
    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L"\u30C7\u30B3\u30FC\u30C0\u30FC\u9806:"); item_count++;
    db_add_item(&b, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 334, y + 12, 174, 96, IDC_CMB_DECODER, ATOM_COMBO, L""); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 32, 58, 10, 0xFFFF, ATOM_STATIC, L"\u512A\u5148Susie:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 30, 174, 13, IDC_EDIT_SUSIE_PRI, ATOM_EDIT, L""); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 49, 58, 10, 0xFFFF, ATOM_STATIC, L"\u9664\u5916Susie:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 47, 174, 13, IDC_EDIT_SUSIE_EXC, ATOM_EDIT, L""); item_count++;

    db_add_item(&b, BS_AUTOCHECKBOX | WS_TABSTOP, 274, y + 66, 152, 12, IDC_CHK_DISK_CACHE, ATOM_BUTTON, L"\u81EA\u524D\u30AD\u30E3\u30C3\u30B7\u30E5DB (SQLite)"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 434, y + 65, 74, 13, IDC_BTN_CLR_CACHE, ATOM_BUTTON, L"\u30AD\u30E3\u30C3\u30B7\u30E5\u524A\u9664"); item_count++;

    y = 96;
    db_add_item(&b, BS_GROUPBOX, 266, y, 250, 92, 0xFFFF, ATOM_BUTTON, L"\u30D5\u30A9\u30EB\u30C0\u30FB\u5916\u90E8\u9023\u643A"); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 14, 58, 10, 0xFFFF, ATOM_STATIC, L"\u9078\u5B9A\u79FB\u52D5\u5148:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 12, 138, 13, IDC_EDIT_SELECT, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 12, 32, 13, IDC_BTN_SELECT, ATOM_BUTTON, L"\u53C2\u7167"); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 30, 58, 10, 0xFFFF, ATOM_STATIC, L"Susie\u30D5\u30A9\u30EB\u30C0:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 28, 138, 13, IDC_EDIT_SUSIE, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 28, 32, 13, IDC_BTN_SUSIE, ATOM_BUTTON, L"\u53C2\u7167"); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 46, 58, 10, 0xFFFF, ATOM_STATIC, L"\u5916\u90E8\u30BD\u30D5\u30C81:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 44, 138, 13, IDC_EDIT_EXT1, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 44, 32, 13, IDC_BTN_EXT1, ATOM_BUTTON, L"\u53C2\u7167"); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 62, 58, 10, 0xFFFF, ATOM_STATIC, L"\u5916\u90E8\u30BD\u30D5\u30C82:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 60, 138, 13, IDC_EDIT_EXT2, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 60, 32, 13, IDC_BTN_EXT2, ATOM_BUTTON, L"\u53C2\u7167"); item_count++;

    db_add_item(&b, SS_LEFT, 274, y + 78, 58, 10, 0xFFFF, ATOM_STATIC, L"\u5916\u90E8\u30BD\u30D5\u30C83:"); item_count++;
    db_add_item(&b, ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP, 334, y + 76, 138, 13, IDC_EDIT_EXT3, ATOM_EDIT, L""); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP, 476, y + 76, 32, 13, IDC_BTN_EXT3, ATOM_BUTTON, L"\u53C2\u7167"); item_count++;

    /* OK / Cancel */
    db_add_item(&b, BS_DEFPUSHBUTTON | WS_TABSTOP, 398, 194, 56, 15, IDOK,     ATOM_BUTTON, L"OK"); item_count++;
    db_add_item(&b, BS_PUSHBUTTON | WS_TABSTOP,    460, 194, 56, 15, IDCANCEL, ATOM_BUTTON, L"\u30AD\u30E3\u30F3\u30BB\u30EB"); item_count++;

    ((DLGTEMPLATE *)b.data)->cdit = item_count;
    ret = DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)b.data, parent, settings_dlg_proc, (LPARAM)s);
    free(b.data);
    return (ret == IDOK) ? 1 : 0;
}
