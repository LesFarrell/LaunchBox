#include "entry_category.h"
#include "../text/wide_string.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

const wchar_t *entry_category_name(const Entry *entry) {
    if (!entry || !entry->category || !entry->category[0]) {
        return ENTRY_DEFAULT_CATEGORY;
    }
    return entry->category;
}

bool entry_category_assign(Entry *entry, const wchar_t *category_name) {
    wchar_t *replacement;
    if (!entry || !category_name || !category_name[0]) return false;
    replacement = wide_string_duplicate(category_name);
    if (!replacement) return false;
    free(entry->category);
    entry->category = replacement;
    return true;
}

bool entry_category_reassign_all(EntryList *entries, const wchar_t *from_name,
                                 const wchar_t *to_name) {
    wchar_t **replacements;
    int index;
    if (!entries || !from_name || !to_name || !to_name[0]) return false;
    if (entries->count <= 0) return true;

    replacements = (wchar_t **)calloc((size_t)entries->count, sizeof(wchar_t *));
    if (!replacements) return false;
    for (index = 0; index < entries->count; ++index) {
        if (wcscmp(entry_category_name(&entries->items[index]), from_name) != 0) continue;
        replacements[index] = wide_string_duplicate(to_name);
        if (!replacements[index]) {
            int cleanup_index;
            for (cleanup_index = 0; cleanup_index < entries->count; ++cleanup_index) {
                free(replacements[cleanup_index]);
            }
            free(replacements);
            return false;
        }
    }
    for (index = 0; index < entries->count; ++index) {
        if (!replacements[index]) continue;
        free(entries->items[index].category);
        entries->items[index].category = replacements[index];
    }
    free(replacements);
    return true;
}

bool entry_category_build_default(const wchar_t *category_name, Entry *out_entry) {
    Entry defaults = {0};
    if (!category_name || !category_name[0] || !out_entry) return false;
    defaults.sort_order = -1;
    defaults.category = wide_string_duplicate(category_name);
    defaults.title = wide_string_duplicate(L"New Command");
    defaults.description = wide_string_duplicate(L"");
    defaults.command = wide_string_duplicate(L"");
    defaults.arguments = wide_string_duplicate(L"");
    defaults.working_directory = wide_string_duplicate(L"");
    defaults.keep_open = true;
    if (!defaults.category || !defaults.title || !defaults.description ||
        !defaults.command || !defaults.arguments || !defaults.working_directory) {
        free_entry(&defaults);
        return false;
    }
    *out_entry = defaults;
    return true;
}
