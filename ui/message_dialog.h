#ifndef LAUNCHER_MESSAGE_DIALOG_H
#define LAUNCHER_MESSAGE_DIALOG_H

#include <stdbool.h>
#include <windows.h>

#include "../palette.h"

void show_message_dialog(HWND owner, const Palette *colors,
                         const wchar_t *title, const wchar_t *message);
bool show_confirm_dialog(HWND owner, const Palette *colors,
                         const wchar_t *title, const wchar_t *message);

#endif
