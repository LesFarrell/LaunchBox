#ifndef LAUNCHER_JSON_H
#define LAUNCHER_JSON_H

#include <stdbool.h>
#include <windows.h>
#include "entry.h"
#include "palette.h"

typedef enum {
    JSON_LOAD_OK = 0,
    JSON_LOAD_READ_ERROR,
    JSON_LOAD_PARSE_ERROR,
    JSON_LOAD_EMPTY
} JsonLoadStatus;

JsonLoadStatus load_config_from_file(const wchar_t *config_path, EntryList *out_entries,
                                     Palette *colors, bool *out_needs_save);
bool save_config_to_file(const wchar_t *config_path, const EntryList *entries,
                         const Palette *colors);

#endif
