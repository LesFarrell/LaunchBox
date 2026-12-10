#ifndef LAUNCHER_ENTRIES_ENTRY_CATEGORY_H
#define LAUNCHER_ENTRIES_ENTRY_CATEGORY_H

#include "../entry.h"

#include <stdbool.h>

#define ENTRY_DEFAULT_CATEGORY L"General"

const wchar_t *entry_category_name(const Entry *entry);
bool entry_category_assign(Entry *entry, const wchar_t *category_name);
bool entry_category_reassign_all(EntryList *entries, const wchar_t *from_name,
                                 const wchar_t *to_name);
bool entry_category_build_default(const wchar_t *category_name, Entry *out_entry);

#endif
