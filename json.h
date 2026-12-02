#ifndef LAUNCHER_JSON_H
#define LAUNCHER_JSON_H

#include <stdbool.h>
#include <windows.h>
#include "palette.h"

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

typedef enum {
    JSON_LOAD_OK = 0,
    JSON_LOAD_READ_ERROR,
    JSON_LOAD_PARSE_ERROR,
    JSON_LOAD_EMPTY
} JsonLoadStatus;

void free_entry(Entry *entry);
void free_entries(EntryList *list);
JsonLoadStatus load_config_from_file(const wchar_t *config_path, EntryList *out_entries,
                                     Palette *colors, bool *out_needs_save);
bool save_config_to_file(const wchar_t *config_path, const EntryList *entries,
                         const Palette *colors);

#endif
