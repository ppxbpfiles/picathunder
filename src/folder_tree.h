#ifndef PICATHUNDER_FOLDER_TREE_H
#define PICATHUNDER_FOLDER_TREE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef struct FolderTreeNode FolderTreeNode;

typedef struct FolderTreeRow {
    FolderTreeNode *node;
    const wchar_t  *name;
    const wchar_t  *path;
    int             depth;
    int             expanded;
    int             has_children; /* 1=has or unknown, 0=confirmed empty */
    int             is_drive;
} FolderTreeRow;

typedef struct FolderTree {
    FolderTreeNode **roots;
    int              root_cnt;
    int              root_cap;

    FolderTreeRow   *rows;
    int              row_cnt;
    int              row_cap;
} FolderTree;

void folder_tree_init(FolderTree *ft);
void folder_tree_free(FolderTree *ft);
int  folder_tree_row_count(const FolderTree *ft);
const FolderTreeRow *folder_tree_get_row(const FolderTree *ft, int idx);

/* Expands or collapses the node at row index. Returns 1 if changed. */
int  folder_tree_toggle(FolderTree *ft, int row_idx);

/* Ensures the node at row index is expanded. Returns 1 if expanded/changed. */
int  folder_tree_expand(FolderTree *ft, int row_idx);

/* Expands tree nodes along file_or_dir_path and returns matching row index (or -1). */
int  folder_tree_expand_to_path(FolderTree *ft, const wchar_t *file_or_dir_path);

/* ViX-style depth-first (DFS) folder navigation: dir_step > 0 = next, < 0 = prev.
 * If has_media_fn is non-NULL, skips folders without media (up to 256 steps). */
int  folder_tree_step_dfs(const wchar_t *cur_dir, int dir_step,
                          int (*has_media_fn)(const wchar_t *dir),
                          wchar_t *out_dir, size_t out_cap);

#endif /* PICATHUNDER_FOLDER_TREE_H */
