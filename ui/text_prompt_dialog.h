#ifndef LAUNCHER_TEXT_PROMPT_DIALOG_H
#define LAUNCHER_TEXT_PROMPT_DIALOG_H

#include <windows.h>

#include "../palette.h"

/* Returns a heap string owned by the caller, or NULL when cancelled. */
wchar_t *prompt_text_dialog(HWND owner, const Palette *colors,
                            const wchar_t *title, const wchar_t *label,
                            const wchar_t *initial_text);

#endif
