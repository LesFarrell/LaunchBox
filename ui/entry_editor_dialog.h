#ifndef LAUNCHER_ENTRY_EDITOR_DIALOG_H
#define LAUNCHER_ENTRY_EDITOR_DIALOG_H

#include <stdbool.h>
#include <windows.h>

#include "../entry.h"
#include "../palette.h"

/* Edits entry in a modal form and applies changes only after Save. */
bool prompt_entry_dialog(HWND owner, const Palette *colors, Entry *entry,
                         const wchar_t *const *category_names, int category_count,
                         const wchar_t *config_path);

#endif
