#ifndef PICATHUNDER_SHELL_MENU_H
#define PICATHUNDER_SHELL_MENU_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/*
 * Show the native Windows Explorer Shell context menu (IContextMenu / 2 / 3)
 * for one or more filesystem paths at screen coordinates (sx, sy).
 *
 * When multiple paths are passed, items sharing the same parent folder as
 * paths[0] are included together in the multi-item shell menu.
 *
 * Returns:
 *   1 if a shell menu command was invoked
 *   0 if the menu was cancelled or no valid filesystem path was provided
 */
int shell_menu_show(HWND hwnd, const wchar_t * const *paths, int count, int sx, int sy);

#endif /* PICATHUNDER_SHELL_MENU_H */
