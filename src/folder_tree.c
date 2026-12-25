#include "folder_tree.h"
#include "lang.h"
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

struct FolderTreeNode {
    wchar_t          *name;
    wchar_t          *path;
    int               expanded;
    int               loaded;
    int               has_children;
    int               is_drive;
    FolderTreeNode  **children;
    int               child_cnt;
    int               child_cap;
};

static int ft_natural_cmp_w(const wchar_t *a, const wchar_t *b)
{
    while (*a && *b) {
        if (iswdigit(*a) && iswdigit(*b)) {
            const wchar_t *az = a, *bz = b;
            while (*a == L'0') a++;
            while (*b == L'0') b++;
            const wchar_t *as = a, *bs = b;
            while (iswdigit(*a)) a++;
            while (iswdigit(*b)) b++;
            size_t alen = (size_t)(a - as);
            size_t blen = (size_t)(b - bs);
            if (alen != blen)
                return (alen < blen) ? -1 : 1;
            int cmp = wcsncmp(as, bs, alen);
            if (cmp != 0)
                return cmp;
            if ((a - az) != (b - bz))
                return ((a - az) < (b - bz)) ? -1 : 1;
        } else {
            wint_t ca = towlower(*a);
            wint_t cb = towlower(*b);
            if (ca != cb)
                return (ca < cb) ? -1 : 1;
            a++;
            b++;
        }
    }
    return (*a == *b) ? 0 : (*a ? 1 : -1);
}

static int cmp_node_ptr(const void *pa, const void *pb)
{
    const FolderTreeNode *a = *(const FolderTreeNode *const *)pa;
    const FolderTreeNode *b = *(const FolderTreeNode *const *)pb;
    return ft_natural_cmp_w(a->name ? a->name : L"", b->name ? b->name : L"");
}

static FolderTreeNode *node_create(const wchar_t *name, const wchar_t *path, int is_drive)
{
    FolderTreeNode *n = (FolderTreeNode *)calloc(1, sizeof(FolderTreeNode));
    if (!n) return NULL;
    n->name = _wcsdup(name ? name : L"");
    n->path = _wcsdup(path ? path : L"");
    n->has_children = 1; /* Assume expandable until scanned */
    n->is_drive = is_drive;
    if (!n->name || !n->path) {
        free(n->name);
        free(n->path);
        free(n);
        return NULL;
    }
    return n;
}

static void node_free(FolderTreeNode *n)
{
    int i;
    if (!n) return;
    for (i = 0; i < n->child_cnt; i++)
        node_free(n->children[i]);
    free(n->children);
    free(n->name);
    free(n->path);
    free(n);
}

static void node_add_child(FolderTreeNode *parent, FolderTreeNode *child)
{
    if (!parent || !child) return;
    if (parent->child_cnt >= parent->child_cap) {
        int ncap = parent->child_cap ? parent->child_cap * 2 : 16;
        FolderTreeNode **nc = (FolderTreeNode **)realloc(parent->children, (size_t)ncap * sizeof(FolderTreeNode *));
        if (!nc) {
            node_free(child);
            return;
        }
        parent->children = nc;
        parent->child_cap = ncap;
    }
    parent->children[parent->child_cnt++] = child;
}

static void node_load_children(FolderTreeNode *n)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;
    size_t plen;

    if (!n || n->loaded || !n->path || !n->path[0])
        return;

    n->loaded = 1;
    plen = wcslen(n->path);
    if (plen >= MAX_PATH * 2 - 4) {
        n->has_children = 0;
        return;
    }

    if (n->path[plen - 1] == L'\\' || n->path[plen - 1] == L'/')
        _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*", n->path);
    else
        _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls\\*", n->path);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        n->has_children = 0;
        return;
    }

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;
        if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
            continue;
        {
            wchar_t full[MAX_PATH * 2];
            if (n->path[plen - 1] == L'\\' || n->path[plen - 1] == L'/')
                _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", n->path, fd.cFileName);
            else
                _snwprintf(full, MAX_PATH * 2 - 1, L"%ls\\%ls", n->path, fd.cFileName);
            full[MAX_PATH * 2 - 1] = L'\0';
            node_add_child(n, node_create(fd.cFileName, full, 0));
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    if (n->child_cnt > 1)
        qsort(n->children, (size_t)n->child_cnt, sizeof(FolderTreeNode *), cmp_node_ptr);

    n->has_children = (n->child_cnt > 0) ? 1 : 0;
}

static void rows_push(FolderTree *ft, FolderTreeNode *n, int depth)
{
    FolderTreeRow *r;
    if (ft->row_cnt >= ft->row_cap) {
        int ncap = ft->row_cap ? ft->row_cap * 2 : 64;
        FolderTreeRow *nr = (FolderTreeRow *)realloc(ft->rows, (size_t)ncap * sizeof(FolderTreeRow));
        if (!nr) return;
        ft->rows = nr;
        ft->row_cap = ncap;
    }
    r = &ft->rows[ft->row_cnt++];
    r->node = n;
    r->name = n->name;
    r->path = n->path;
    r->depth = depth;
    r->expanded = n->expanded;
    r->has_children = n->has_children;
    r->is_drive = n->is_drive;
}

static void rebuild_rows_rec(FolderTree *ft, FolderTreeNode *n, int depth)
{
    int i;
    if (!n) return;
    rows_push(ft, n, depth);
    if (n->expanded) {
        for (i = 0; i < n->child_cnt; i++)
            rebuild_rows_rec(ft, n->children[i], depth + 1);
    }
}

static void rebuild_rows(FolderTree *ft)
{
    int i;
    ft->row_cnt = 0;
    for (i = 0; i < ft->root_cnt; i++)
        rebuild_rows_rec(ft, ft->roots[i], 0);
}

static void add_root(FolderTree *ft, const wchar_t *name, const wchar_t *path, int is_drive)
{
    FolderTreeNode *n;
    if (!path || !path[0]) return;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return;
    n = node_create(name, path, is_drive);
    if (!n) return;
    if (ft->root_cnt >= ft->root_cap) {
        int ncap = ft->root_cap ? ft->root_cap * 2 : 16;
        FolderTreeNode **nr = (FolderTreeNode **)realloc(ft->roots, (size_t)ncap * sizeof(FolderTreeNode *));
        if (!nr) {
            node_free(n);
            return;
        }
        ft->roots = nr;
        ft->root_cap = ncap;
    }
    ft->roots[ft->root_cnt++] = n;
}

void folder_tree_init(FolderTree *ft)
{
    wchar_t spath[MAX_PATH];
    DWORD drives;
    int i;

    if (!ft) return;
    memset(ft, 0, sizeof(*ft));

    /* Quick-access user folders */
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, SHGFP_TYPE_CURRENT, spath)))
        add_root(ft, L_(L"\u30C7\u30B9\u30AF\u30C8\u30C3\u30D7", L"Desktop"), spath, 0);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_MYPICTURES, NULL, SHGFP_TYPE_CURRENT, spath)))
        add_root(ft, L_(L"\u30D4\u30AF\u30C1\u30E3", L"Pictures"), spath, 0);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, SHGFP_TYPE_CURRENT, spath)))
        add_root(ft, L_(L"\u30C9\u30AD\u30E5\u30E1\u30F3\u30C8", L"Documents"), spath, 0);
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, SHGFP_TYPE_CURRENT, spath))) {
        wchar_t dl[MAX_PATH * 2];
        _snwprintf(dl, MAX_PATH * 2 - 1, L"%ls\\Downloads", spath);
        dl[MAX_PATH * 2 - 1] = L'\0';
        add_root(ft, L_(L"\u30C0\u30A6\u30F3\u30ED\u30FC\u30C9", L"Downloads"), dl, 0);
    }

    /* Logical drives (C:\, D:\, Z:\ etc.) */
    drives = GetLogicalDrives();
    for (i = 0; i < 26; i++) {
        if (drives & (1u << i)) {
            wchar_t droot[8];
            wchar_t dlabel[64];
            wchar_t vol[48] = L"";
            droot[0] = (wchar_t)(L'A' + i);
            droot[1] = L':';
            droot[2] = L'\\';
            droot[3] = L'\0';
            if (GetVolumeInformationW(droot, vol, 47, NULL, NULL, NULL, NULL, 0) && vol[0]) {
                _snwprintf(dlabel, 63, L"%ls (%lc:)", vol, (wchar_t)(L'A' + i));
            } else {
                _snwprintf(dlabel, 63, L_(L"\u30ED\u30FC\u30AB\u30EB \u30C7\u30A3\u30B9\u30AF (%lc:)", L"Local Disk (%lc:)"), (wchar_t)(L'A' + i));
            }
            dlabel[63] = L'\0';
            add_root(ft, dlabel, droot, 1);
        }
    }

    rebuild_rows(ft);
}

void folder_tree_free(FolderTree *ft)
{
    int i;
    if (!ft) return;
    for (i = 0; i < ft->root_cnt; i++)
        node_free(ft->roots[i]);
    free(ft->roots);
    free(ft->rows);
    memset(ft, 0, sizeof(*ft));
}

int folder_tree_row_count(const FolderTree *ft)
{
    return ft ? ft->row_cnt : 0;
}

const FolderTreeRow *folder_tree_get_row(const FolderTree *ft, int idx)
{
    if (!ft || idx < 0 || idx >= ft->row_cnt)
        return NULL;
    return &ft->rows[idx];
}

int folder_tree_toggle(FolderTree *ft, int row_idx)
{
    FolderTreeNode *n;
    if (!ft || row_idx < 0 || row_idx >= ft->row_cnt)
        return 0;
    n = ft->rows[row_idx].node;
    if (!n) return 0;
    if (!n->expanded) {
        node_load_children(n);
        if (n->child_cnt > 0)
            n->expanded = 1;
    } else {
        n->expanded = 0;
    }
    rebuild_rows(ft);
    return 1;
}

int folder_tree_expand(FolderTree *ft, int row_idx)
{
    FolderTreeNode *n;
    if (!ft || row_idx < 0 || row_idx >= ft->row_cnt)
        return 0;
    n = ft->rows[row_idx].node;
    if (!n) return 0;
    if (!n->expanded) {
        node_load_children(n);
        if (n->child_cnt > 0)
            n->expanded = 1;
        rebuild_rows(ft);
        return 1;
    }
    return 0;
}

static int path_is_prefix_w(const wchar_t *prefix, const wchar_t *full)
{
    size_t plen = wcslen(prefix);
    size_t flen = wcslen(full);
    while (plen > 0 && (prefix[plen - 1] == L'\\' || prefix[plen - 1] == L'/')) {
        if (plen == 3 && prefix[1] == L':') break;
        plen--;
    }
    if (flen < plen) return 0;
    if (_wcsnicmp(prefix, full, plen) != 0) return 0;
    if (flen == plen) return 1;
    if (plen > 0 && (prefix[plen - 1] == L'\\' || prefix[plen - 1] == L'/')) return 1;
    return (full[plen] == L'\\' || full[plen] == L'/');
}

static int path_equal_norm_w(const wchar_t *a, const wchar_t *b)
{
    size_t al = wcslen(a), bl = wcslen(b);
    while (al > 0 && (a[al - 1] == L'\\' || a[al - 1] == L'/')) {
        if (al == 3 && a[1] == L':') break;
        al--;
    }
    while (bl > 0 && (b[bl - 1] == L'\\' || b[bl - 1] == L'/')) {
        if (bl == 3 && b[1] == L':') break;
        bl--;
    }
    return (al == bl && _wcsnicmp(a, b, al) == 0);
}

int folder_tree_expand_to_path(FolderTree *ft, const wchar_t *file_or_dir_path)
{
    wchar_t dir[MAX_PATH * 2];
    DWORD attr;
    FolderTreeNode *cur = NULL;
    int i, best_len = -1;

    if (!ft || !file_or_dir_path || !file_or_dir_path[0])
        return -1;

    wcsncpy(dir, file_or_dir_path, MAX_PATH * 2 - 1);
    dir[MAX_PATH * 2 - 1] = L'\0';
    attr = GetFileAttributesW(dir);
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        wchar_t *sl = wcsrchr(dir, L'\\');
        wchar_t *sl2 = wcsrchr(dir, L'/');
        if (sl2 && (!sl || sl2 > sl)) sl = sl2;
        if (sl) {
            if (sl == dir + 2 && dir[1] == L':') sl[1] = L'\0';
            else *sl = L'\0';
        }
    }

    /* Pick the root with the longest matching prefix (prefer drive root if tie) */
    for (i = 0; i < ft->root_cnt; i++) {
        FolderTreeNode *r = ft->roots[i];
        if (path_is_prefix_w(r->path, dir)) {
            int rlen = (int)wcslen(r->path);
            if (rlen > best_len || (rlen == best_len && r->is_drive)) {
                best_len = rlen;
                cur = r;
            }
        }
    }
    if (!cur)
        return -1;

    /* Walk down expanding matching children */
    while (cur && !path_equal_norm_w(cur->path, dir)) {
        FolderTreeNode *next = NULL;
        node_load_children(cur);
        if (cur->child_cnt > 0)
            cur->expanded = 1;
        for (i = 0; i < cur->child_cnt; i++) {
            if (path_is_prefix_w(cur->children[i]->path, dir)) {
                next = cur->children[i];
                break;
            }
        }
        if (!next) break;
        cur = next;
    }

    rebuild_rows(ft);
    for (i = 0; i < ft->row_cnt; i++) {
        if (ft->rows[i].node == cur)
            return i;
    }
    return -1;
}
