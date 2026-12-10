#ifndef LAUNCHER_ENTRY_EDITOR_VALUES_H
#define LAUNCHER_ENTRY_EDITOR_VALUES_H

#include <stdbool.h>
#include <wchar.h>

#include "../entry.h"

enum {
    ENTRY_EDITOR_TITLE_FIELD = 0,
    ENTRY_EDITOR_DESCRIPTION_FIELD = 1,
    ENTRY_EDITOR_COMMAND_FIELD = 2,
    ENTRY_EDITOR_ARGUMENTS_FIELD = 3,
    ENTRY_EDITOR_WORKING_DIRECTORY_FIELD = 4,
    ENTRY_EDITOR_RSS_URL_FIELD = 5,
    ENTRY_EDITOR_CARD_TYPE_FIELD = 6,
    ENTRY_EDITOR_PROMPT_LABEL_FIELD = 7,
    ENTRY_EDITOR_PROMPT_DEFAULT_FIELD = 8,
    ENTRY_EDITOR_PRIMARY_LABEL_FIELD = 9,
    ENTRY_EDITOR_SECONDARY_LABEL_FIELD = 10,
    ENTRY_EDITOR_SECONDARY_COMMAND_FIELD = 11,
    ENTRY_EDITOR_SECONDARY_ARGUMENTS_FIELD = 12,
    ENTRY_EDITOR_SOUND_FIELD = 13,
    ENTRY_EDITOR_SUCCESS_SOUND_FIELD = 14,
    ENTRY_EDITOR_FAILURE_SOUND_FIELD = 15,
    ENTRY_EDITOR_CATEGORY_FIELD = 16,
    ENTRY_EDITOR_FIELD_COUNT = 17,
    ENTRY_EDITOR_CHECK_COUNT = 4,
    ENTRY_EDITOR_FIELD_CAPACITY = 512
};

typedef struct {
    wchar_t fields[ENTRY_EDITOR_FIELD_COUNT][ENTRY_EDITOR_FIELD_CAPACITY];
    wchar_t *script;
    bool checks[ENTRY_EDITOR_CHECK_COUNT];
} EntryEditorValues;

/* Creates editable values from an entry. Call cleanup after a successful init. */
bool entry_editor_values_init(EntryEditorValues *values, const Entry *entry);
void entry_editor_values_cleanup(EntryEditorValues *values);

/* Atomically replaces entry with the edited values. */
bool entry_editor_values_apply(const EntryEditorValues *values, Entry *entry);

#endif
