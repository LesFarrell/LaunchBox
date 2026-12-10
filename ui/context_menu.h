#ifndef LAUNCHER_CONTEXT_MENU_H
#define LAUNCHER_CONTEXT_MENU_H

#include <windows.h>

#include "../palette.h"

/* Returns the zero-based selected item, or -1 when dismissed. */
int show_context_menu(HWND owner, const Palette *colors, int screen_x, int screen_y,
                      const wchar_t *const *items, int item_count);

#endif
