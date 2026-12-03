#ifndef LAUNCHER_DIALOGS_H
#define LAUNCHER_DIALOGS_H

#include <windows.h>
#include <stdbool.h>
#include "palette.h"
#include "entry.h"

/* Shows a modal, palette-matched prompt for a single line of text.
   Returns a heap string (caller frees with free()) or NULL if cancelled/OOM. */
wchar_t *prompt_text_dialog(HWND owner, const Palette *colors,
                             const wchar_t *title, const wchar_t *label,
                             const wchar_t *initial_text);

/* Shows a modal, palette-matched message box with a single OK button. */
void show_message_dialog(HWND owner, const Palette *colors,
                          const wchar_t *title, const wchar_t *message);

/* Shows a modal, palette-matched Yes/No confirmation. Returns true if Yes was chosen. */
bool show_confirm_dialog(HWND owner, const Palette *colors,
                          const wchar_t *title, const wchar_t *message);

/* Shows a palette-matched popup menu at the given screen coordinates.
   items is an array of item_count labels. Returns the 0-based index clicked,
   or -1 if dismissed without a selection. */
int show_context_menu(HWND owner, const Palette *colors, int screen_x, int screen_y,
                       const wchar_t *const *items, int item_count);

/* Edits a copy of *entry in place via a modal form. Returns true if the user
   clicked Save (fields in *entry are updated), false if cancelled.
   category_names lists existing categories to offer in the Category combo box
   (the user can still type a brand-new name). */
bool prompt_entry_dialog(HWND owner, const Palette *colors, Entry *entry,
                          const wchar_t *const *category_names, int category_count,
                          const wchar_t *config_path);

#endif
