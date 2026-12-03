#ifndef LAUNCHER_ENTRY_KIND_H
#define LAUNCHER_ENTRY_KIND_H

#include <stdbool.h>
#include <wchar.h>
#include "entry.h"

bool card_type_is_live(const wchar_t *card_type);
bool entry_is_monitor(const Entry *entry);
bool entry_is_website(const Entry *entry);
bool entry_is_process(const Entry *entry);
bool entry_is_live_card(const Entry *entry);
bool entry_is_prompt(const Entry *entry);
bool entry_is_split(const Entry *entry);
bool entry_is_toggle_process(const Entry *entry);
bool entry_is_sound(const Entry *entry);

#endif
