#include "entry.h"
#include "text/wide_string.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

void free_entry(Entry *entry) {
    int i;
    if (!entry) return;
    free(entry->category);
    free(entry->title);
    free(entry->description);
    free(entry->command);
    free(entry->arguments);
    free(entry->working_directory);
    for (i = 0; i < entry->script_count; ++i) free(entry->script_lines[i]);
    free(entry->script_lines);
    free(entry->script_file);
    free(entry->rss_url);
    free(entry->card_type);
    free(entry->prompt_label);
    free(entry->prompt_default);
    free(entry->primary_label);
    free(entry->secondary_label);
    free(entry->secondary_command);
    free(entry->secondary_arguments);
    free(entry->sound);
    free(entry->success_sound);
    free(entry->failure_sound);
    memset(entry, 0, sizeof(*entry));
}

void free_entries(EntryList *list) {
    int i;
    if (!list) return;
    for (i = 0; i < list->count; ++i) free_entry(&list->items[i]);
    free(list->items);
    memset(list, 0, sizeof(*list));
}

bool entry_clone(Entry *dst, const Entry *src) {
    int i;
    if (!dst || !src) return false;
    memset(dst, 0, sizeof(*dst));
    dst->category = wide_string_duplicate_or_empty(src->category);
    dst->title = wide_string_duplicate_or_empty(src->title);
    dst->description = wide_string_duplicate_or_empty(src->description);
    dst->command = wide_string_duplicate_or_empty(src->command);
    dst->arguments = wide_string_duplicate_or_empty(src->arguments);
    dst->working_directory = wide_string_duplicate_or_empty(src->working_directory);
    dst->script_file = wide_string_duplicate_or_empty(src->script_file);
    dst->rss_url = wide_string_duplicate_or_empty(src->rss_url);
    dst->card_type = wide_string_duplicate_or_empty(src->card_type);
    dst->prompt_label = wide_string_duplicate_or_empty(src->prompt_label);
    dst->prompt_default = wide_string_duplicate_or_empty(src->prompt_default);
    dst->primary_label = wide_string_duplicate_or_empty(src->primary_label);
    dst->secondary_label = wide_string_duplicate_or_empty(src->secondary_label);
    dst->secondary_command = wide_string_duplicate_or_empty(src->secondary_command);
    dst->secondary_arguments = wide_string_duplicate_or_empty(src->secondary_arguments);
    dst->sound = wide_string_duplicate_or_empty(src->sound);
    dst->success_sound = wide_string_duplicate_or_empty(src->success_sound);
    dst->failure_sound = wide_string_duplicate_or_empty(src->failure_sound);
    if (!dst->category || !dst->title || !dst->description || !dst->command ||
        !dst->arguments || !dst->working_directory || !dst->script_file ||
        !dst->rss_url || !dst->card_type || !dst->prompt_label ||
        !dst->prompt_default || !dst->primary_label || !dst->secondary_label ||
        !dst->secondary_command || !dst->secondary_arguments || !dst->sound ||
        !dst->success_sound || !dst->failure_sound) {
        free_entry(dst);
        return false;
    }
    if (src->script_count > 0) {
        dst->script_lines = (wchar_t **)calloc((size_t)src->script_count, sizeof(wchar_t *));
        if (!dst->script_lines) {
            free_entry(dst);
            return false;
        }
        for (i = 0; i < src->script_count; ++i) {
            dst->script_lines[i] = wide_string_duplicate_or_empty(src->script_lines[i]);
            if (!dst->script_lines[i]) {
                dst->script_count = i;
                free_entry(dst);
                return false;
            }
            dst->script_count++;
        }
    }
    dst->run_hidden = src->run_hidden;
    dst->keep_open = src->keep_open;
    dst->elevated = src->elevated;
    dst->confirm_before_launch = src->confirm_before_launch;
    dst->sort_order = src->sort_order;
    return true;
}

bool entry_list_clone(EntryList *dst, const EntryList *src) {
    int i;
    if (!dst || !src) return false;
    memset(dst, 0, sizeof(*dst));
    if (src->count <= 0) return true;
    dst->items = (Entry *)calloc((size_t)src->count, sizeof(Entry));
    if (!dst->items) return false;
    dst->capacity = src->count;
    for (i = 0; i < src->count; ++i) {
        if (!entry_clone(&dst->items[i], &src->items[i])) {
            dst->count = i;
            free_entries(dst);
            return false;
        }
        dst->count++;
    }
    return true;
}

/* Takes ownership of entry's fields: on success the source is zeroed and
 * must not be freed or used again by the caller. */
Entry *entry_list_append(EntryList *list, Entry *entry) {
    Entry *appended;
    if (!list || !entry) return NULL;
    if (list->count == list->capacity) {
        int new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        Entry *items = (Entry *)realloc(list->items, (size_t)new_capacity * sizeof(Entry));
        if (!items) return NULL;
        list->items = items;
        list->capacity = new_capacity;
    }
    appended = &list->items[list->count++];
    *appended = *entry;
    memset(entry, 0, sizeof(*entry));
    return appended;
}

bool entry_list_remove_at(EntryList *list, int index) {
    if (!list || index < 0 || index >= list->count) return false;
    free_entry(&list->items[index]);
    memmove(&list->items[index], &list->items[index + 1],
            (size_t)(list->count - index - 1) * sizeof(Entry));
    --list->count;
    memset(&list->items[list->count], 0, sizeof(Entry));
    return true;
}
