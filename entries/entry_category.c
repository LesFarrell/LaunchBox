#include "entry_category.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static wchar_t *duplicate_text(const wchar_t *text) {
    size_t length;
    wchar_t *copy;
    if (!text) return NULL;
    length = wcslen(text);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, text, (length + 1) * sizeof(wchar_t));
    return copy;
}

const wchar_t *entry_category_name(const Entry *entry) {
    if (!entry || !entry->category || !entry->category[0]) {
        return ENTRY_DEFAULT_CATEGORY;
    }
    return entry->category;
}

bool entry_category_assign(Entry *entry, const wchar_t *category_name) {
    wchar_t *replacement;
    if (!entry || !category_name || !category_name[0]) return false;
    replacement = duplicate_text(category_name);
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
        replacements[index] = duplicate_text(to_name);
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
    defaults.category = duplicate_text(category_name);
    defaults.title = duplicate_text(L"New Command");
    defaults.description = duplicate_text(L"");
    defaults.command = duplicate_text(L"");
    defaults.arguments = duplicate_text(L"");
    defaults.working_directory = duplicate_text(L"");
    defaults.keep_open = true;
    if (!defaults.category || !defaults.title || !defaults.description ||
        !defaults.command || !defaults.arguments || !defaults.working_directory) {
        free_entry(&defaults);
        return false;
    }
    *out_entry = defaults;
    return true;
}
