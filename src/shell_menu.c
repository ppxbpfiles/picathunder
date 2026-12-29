#include "shell_menu.h"
#include <objbase.h>
#include <ole2.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* Temporary subclass state while TrackPopupMenuEx is active */
static IContextMenu2 *g_scm2 = NULL;
static IContextMenu3 *g_scm3 = NULL;
static WNDPROC        g_scm_orig_proc = NULL;

static LRESULT CALLBACK shell_menu_sub_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (g_scm3) {
        if (msg == WM_INITMENUPOPUP || msg == WM_DRAWITEM ||
            msg == WM_MEASUREITEM   || msg == WM_MENUCHAR) {
            LRESULT lres = 0;
            if (SUCCEEDED(g_scm3->lpVtbl->HandleMenuMsg2(g_scm3, msg, wParam, lParam, &lres)))
                return lres;
        }
    } else if (g_scm2) {
        if (msg == WM_INITMENUPOPUP || msg == WM_DRAWITEM || msg == WM_MEASUREITEM) {
            if (SUCCEEDED(g_scm2->lpVtbl->HandleMenuMsg(g_scm2, msg, wParam, lParam)))
                return 0;
        }
    }
    if (g_scm_orig_proc)
        return CallWindowProcW(g_scm_orig_proc, hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void get_parent_dir(const wchar_t *path, wchar_t *out, size_t cap)
{
    const wchar_t *last = NULL, *p;
    size_t len;
    if (!out || cap == 0) return;
    out[0] = L'\0';
    if (!path || !path[0]) return;
    for (p = path; *p; p++) {
        if (*p == L'\\' || *p == L'/') last = p;
    }
    if (!last) return;
    len = (size_t)(last - path);
    if (len >= cap) len = cap - 1;
    memcpy(out, path, len * sizeof(wchar_t));
    out[len] = L'\0';
}

int shell_menu_show(HWND hwnd, const wchar_t * const *paths, int count, int sx, int sy)
{
    HRESULT hr_ole;
    int did_ole = 0;
    LPITEMIDLIST *pidls = NULL;
    LPCITEMIDLIST *children = NULL;
    int valid_cnt = 0;
    int i;
    wchar_t base_dir[MAX_PATH * 2];
    IShellFolder *psf = NULL;
    IContextMenu *pcm = NULL;
    IContextMenu2 *pcm2 = NULL;
    IContextMenu3 *pcm3 = NULL;
    HMENU hMenu = NULL;
    UINT qflags;
    UINT cmd = 0;
    int invoked = 0;

    if (!hwnd || !paths || count <= 0)
        return 0;

    /* Shell context menu handlers require STA OLE initialization */
    hr_ole = OleInitialize(NULL);
    if (hr_ole == S_OK || hr_ole == S_FALSE)
        did_ole = 1;

    pidls = (LPITEMIDLIST *)calloc((size_t)count, sizeof(LPITEMIDLIST));
    children = (LPCITEMIDLIST *)calloc((size_t)count, sizeof(LPCITEMIDLIST));
    if (!pidls || !children)
        goto cleanup;

    base_dir[0] = L'\0';
    for (i = 0; i < count; i++) {
        wchar_t full[MAX_PATH * 2];
        wchar_t dir[MAX_PATH * 2];
        LPITEMIDLIST pidl = NULL;
        DWORD n;

        if (!paths[i] || !paths[i][0]) continue;
        if (wcsncmp(paths[i], L"zip://", 6) == 0) continue;

        n = GetFullPathNameW(paths[i], MAX_PATH * 2, full, NULL);
        if (n == 0 || n >= MAX_PATH * 2) continue;

        /* Strip trailing backslash unless drive root like "C:\" */
        while (n > 3 && (full[n - 1] == L'\\' || full[n - 1] == L'/')) {
            full[--n] = L'\0';
        }

        if (valid_cnt == 0) {
            get_parent_dir(full, base_dir, MAX_PATH * 2);
        } else {
            get_parent_dir(full, dir, MAX_PATH * 2);
            if (_wcsicmp(base_dir, dir) != 0)
                continue; /* Multi-select shell menu requires a common parent IShellFolder */
        }

        if (FAILED(SHParseDisplayName(full, NULL, &pidl, 0, NULL)) || !pidl)
            continue;

        if (valid_cnt == 0) {
            LPCITEMIDLIST child = NULL;
            if (FAILED(SHBindToParent(pidl, &IID_IShellFolder, (void **)&psf, &child)) || !psf || !child) {
                CoTaskMemFree(pidl);
                if (psf) { psf->lpVtbl->Release(psf); psf = NULL; }
                continue;
            }
            pidls[valid_cnt] = pidl;
            children[valid_cnt] = child;
            valid_cnt++;
        } else {
            LPCITEMIDLIST child = ILFindLastID(pidl);
            if (!child) {
                CoTaskMemFree(pidl);
                continue;
            }
            pidls[valid_cnt] = pidl;
            children[valid_cnt] = child;
            valid_cnt++;
        }
    }

    if (valid_cnt == 0 || !psf)
        goto cleanup;

    if (FAILED(psf->lpVtbl->GetUIObjectOf(psf, hwnd, (UINT)valid_cnt, children,
                                          &IID_IContextMenu, NULL, (void **)&pcm)) || !pcm)
        goto cleanup;

    hMenu = CreatePopupMenu();
    if (!hMenu)
        goto cleanup;

    qflags = CMF_NORMAL | CMF_EXPLORE;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        qflags |= CMF_EXTENDEDVERBS;

    if (FAILED(pcm->lpVtbl->QueryContextMenu(pcm, hMenu, 0, 1, 0x7FFF, qflags)))
        goto cleanup;

    pcm->lpVtbl->QueryInterface(pcm, &IID_IContextMenu3, (void **)&pcm3);
    if (!pcm3)
        pcm->lpVtbl->QueryInterface(pcm, &IID_IContextMenu2, (void **)&pcm2);

    /* Subclass owner window during TrackPopupMenuEx so Send To / Open With / shell submenus work */
    g_scm3 = pcm3;
    g_scm2 = pcm2;
    g_scm_orig_proc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)shell_menu_sub_proc);

    SetForegroundWindow(hwnd);
    cmd = (UINT)TrackPopupMenuEx(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON, sx, sy, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0);

    if (g_scm_orig_proc) {
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)g_scm_orig_proc);
        g_scm_orig_proc = NULL;
    }
    g_scm3 = NULL;
    g_scm2 = NULL;

    if (cmd >= 1 && cmd <= 0x7FFF) {
        CMINVOKECOMMANDINFOEX cmi;
        memset(&cmi, 0, sizeof(cmi));
        cmi.cbSize = sizeof(cmi);
        cmi.fMask  = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
        if (GetKeyState(VK_CONTROL) & 0x8000) cmi.fMask |= CMIC_MASK_CONTROL_DOWN;
        if (GetKeyState(VK_SHIFT)   & 0x8000) cmi.fMask |= CMIC_MASK_SHIFT_DOWN;
        cmi.hwnd     = hwnd;
        cmi.lpVerb   = MAKEINTRESOURCEA(cmd - 1);
        cmi.lpVerbW  = MAKEINTRESOURCEW(cmd - 1);
        cmi.nShow    = SW_SHOWNORMAL;
        cmi.ptInvoke.x = sx;
        cmi.ptInvoke.y = sy;

        if (SUCCEEDED(pcm->lpVtbl->InvokeCommand(pcm, (LPCMINVOKECOMMANDINFO)&cmi)))
            invoked = 1;
    }

cleanup:
    if (hMenu) DestroyMenu(hMenu);
    if (pcm3)  pcm3->lpVtbl->Release(pcm3);
    if (pcm2)  pcm2->lpVtbl->Release(pcm2);
    if (pcm)   pcm->lpVtbl->Release(pcm);
    if (psf)   psf->lpVtbl->Release(psf);
    if (pidls) {
        for (i = 0; i < valid_cnt; i++) {
            if (pidls[i]) CoTaskMemFree(pidls[i]);
        }
        free(pidls);
    }
    free(children);
    if (did_ole)
        OleUninitialize();
    return invoked;
}
