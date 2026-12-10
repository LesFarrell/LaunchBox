#ifndef LAUNCHER_ENTRY_H
#define LAUNCHER_ENTRY_H

#include <stdbool.h>
#include <wchar.h>

typedef struct {
    wchar_t *category;
    wchar_t *title;
    wchar_t *description;
    wchar_t *command;
    wchar_t *arguments;
    wchar_t *working_directory;
    wchar_t **script_lines;
    int script_count;
    wchar_t *script_file;
    wchar_t *rss_url;
    wchar_t *card_type;
    wchar_t *prompt_label;
    wchar_t *prompt_default;
    wchar_t *primary_label;
    wchar_t *secondary_label;
    wchar_t *secondary_command;
    wchar_t *secondary_arguments;
    wchar_t *sound;
    wchar_t *success_sound;
    wchar_t *failure_sound;
    bool run_hidden;
    bool keep_open;
    bool elevated;
    bool confirm_before_launch;
    int sort_order;
} Entry;

typedef struct {
    Entry *items;
    int count;
    int capacity;
} EntryList;

void free_entry(Entry *entry);
void free_entries(EntryList *list);

/* Deep-copies src into an empty destination. On failure, dst is left empty. */
bool entry_clone(Entry *dst, const Entry *src);

/* Deep-copies a complete list. On failure, dst is left empty. */
bool entry_list_clone(EntryList *dst, const EntryList *src);

/* Moves entry into the list and clears the source. Returns the stored entry,
   or NULL on failure with the source unchanged. */
Entry *entry_list_append(EntryList *list, Entry *entry);

/* Removes and frees one entry, preserving the order of the remaining items. */
bool entry_list_remove_at(EntryList *list, int index);

#endif
