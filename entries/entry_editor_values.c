#include "entry_editor_values.h"

#include "../entry_kind.h"

#include <stdlib.h>
#include <string.h>

static void copy_field(wchar_t *destination, size_t capacity, const wchar_t *source) {
    wcsncpy_s(destination, capacity, source ? source : L"", _TRUNCATE);
}

static wchar_t *join_script(const wchar_t *const *lines, int count) {
    size_t total = 1;
    wchar_t *joined;
    wchar_t *destination;
    int i;
    for (i = 0; i < count; ++i) total += wcslen(lines[i]) + 2;
    joined = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!joined) return NULL;
    destination = joined;
    for (i = 0; i < count; ++i) {
        size_t length = wcslen(lines[i]);
        memcpy(destination, lines[i], length * sizeof(wchar_t));
        destination += length;
        if (i + 1 < count) {
            *destination++ = L'\r';
            *destination++ = L'\n';
        }
    }
    *destination = L'\0';
    return joined;
}

bool entry_editor_values_init(EntryEditorValues *values, const Entry *entry) {
    if (!values || !entry) return false;
    memset(values, 0, sizeof(*values));
    copy_field(values->fields[ENTRY_EDITOR_TITLE_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->title);
    copy_field(values->fields[ENTRY_EDITOR_DESCRIPTION_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->description);
    copy_field(values->fields[ENTRY_EDITOR_COMMAND_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->command);
    copy_field(values->fields[ENTRY_EDITOR_ARGUMENTS_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->arguments);
    copy_field(values->fields[ENTRY_EDITOR_WORKING_DIRECTORY_FIELD], ENTRY_EDITOR_FIELD_CAPACITY,
               entry->working_directory);
    copy_field(values->fields[ENTRY_EDITOR_RSS_URL_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->rss_url);
    copy_field(values->fields[ENTRY_EDITOR_CARD_TYPE_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->card_type);
    copy_field(values->fields[ENTRY_EDITOR_PROMPT_LABEL_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->prompt_label);
    copy_field(values->fields[ENTRY_EDITOR_PROMPT_DEFAULT_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->prompt_default);
    copy_field(values->fields[ENTRY_EDITOR_PRIMARY_LABEL_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->primary_label);
    copy_field(values->fields[ENTRY_EDITOR_SECONDARY_LABEL_FIELD], ENTRY_EDITOR_FIELD_CAPACITY,
               entry->secondary_label);
    copy_field(values->fields[ENTRY_EDITOR_SECONDARY_COMMAND_FIELD], ENTRY_EDITOR_FIELD_CAPACITY,
               entry->secondary_command);
    copy_field(values->fields[ENTRY_EDITOR_SECONDARY_ARGUMENTS_FIELD], ENTRY_EDITOR_FIELD_CAPACITY,
               entry->secondary_arguments);
    copy_field(values->fields[ENTRY_EDITOR_SOUND_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->sound);
    copy_field(values->fields[ENTRY_EDITOR_SUCCESS_SOUND_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->success_sound);
    copy_field(values->fields[ENTRY_EDITOR_FAILURE_SOUND_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->failure_sound);
    copy_field(values->fields[ENTRY_EDITOR_CATEGORY_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, entry->category);
    values->script = join_script((const wchar_t *const *)entry->script_lines, entry->script_count);
    if (!values->script) return false;
    values->checks[0] = entry->run_hidden;
    values->checks[1] = entry->keep_open;
    values->checks[2] = entry->elevated;
    values->checks[3] = entry->confirm_before_launch;
    return true;
}

void entry_editor_values_cleanup(EntryEditorValues *values) {
    if (!values) return;
    free(values->script);
    values->script = NULL;
}

static bool split_script(const wchar_t *script, wchar_t ***out_lines, int *out_count) {
    wchar_t **lines = NULL;
    int count = 0;
    const wchar_t *cursor = script;
    while (cursor && *cursor) {
        const wchar_t *line_end = cursor;
        const wchar_t *next;
        wchar_t **grown;
        size_t line_length;
        while (*line_end && *line_end != L'\r' && *line_end != L'\n') line_end++;
        line_length = (size_t)(line_end - cursor);
        grown = (wchar_t **)realloc(lines, (size_t)(count + 1) * sizeof(wchar_t *));
        if (!grown) goto fail;
        lines = grown;
        lines[count] = (wchar_t *)calloc(line_length + 1, sizeof(wchar_t));
        if (!lines[count]) goto fail;
        memcpy(lines[count], cursor, line_length * sizeof(wchar_t));
        count++;
        next = line_end;
        if (*next == L'\r') next++;
        if (*next == L'\n') next++;
        cursor = next;
    }
    *out_lines = lines;
    *out_count = count;
    return true;

fail:
    while (count > 0) free(lines[--count]);
    free(lines);
    return false;
}

static bool replace_text(wchar_t **target, const wchar_t *value) {
    wchar_t *replacement = _wcsdup(value ? value : L"");
    if (!replacement) return false;
    free(*target);
    *target = replacement;
    return true;
}

bool entry_editor_values_apply(const EntryEditorValues *values, Entry *entry) {
    Entry updated;
    wchar_t **script_lines = NULL;
    int script_count = 0;
    int i;
    if (!values || !entry || !entry_clone(&updated, entry)) return false;
    if (!split_script(values->script, &script_lines, &script_count) ||
        !replace_text(&updated.title, values->fields[ENTRY_EDITOR_TITLE_FIELD]) ||
        !replace_text(&updated.description, values->fields[ENTRY_EDITOR_DESCRIPTION_FIELD]) ||
        !replace_text(&updated.command, values->fields[ENTRY_EDITOR_COMMAND_FIELD]) ||
        !replace_text(&updated.arguments, values->fields[ENTRY_EDITOR_ARGUMENTS_FIELD]) ||
        !replace_text(&updated.working_directory, values->fields[ENTRY_EDITOR_WORKING_DIRECTORY_FIELD]) ||
        !replace_text(&updated.rss_url, values->fields[ENTRY_EDITOR_RSS_URL_FIELD]) ||
        !replace_text(&updated.card_type, values->fields[ENTRY_EDITOR_CARD_TYPE_FIELD]) ||
        !replace_text(&updated.prompt_label, values->fields[ENTRY_EDITOR_PROMPT_LABEL_FIELD]) ||
        !replace_text(&updated.prompt_default, values->fields[ENTRY_EDITOR_PROMPT_DEFAULT_FIELD]) ||
        !replace_text(&updated.primary_label, values->fields[ENTRY_EDITOR_PRIMARY_LABEL_FIELD]) ||
        !replace_text(&updated.secondary_label, values->fields[ENTRY_EDITOR_SECONDARY_LABEL_FIELD]) ||
        !replace_text(&updated.secondary_command, values->fields[ENTRY_EDITOR_SECONDARY_COMMAND_FIELD]) ||
        !replace_text(&updated.secondary_arguments, values->fields[ENTRY_EDITOR_SECONDARY_ARGUMENTS_FIELD]) ||
        !replace_text(&updated.sound, values->fields[ENTRY_EDITOR_SOUND_FIELD]) ||
        !replace_text(&updated.success_sound, values->fields[ENTRY_EDITOR_SUCCESS_SOUND_FIELD]) ||
        !replace_text(&updated.failure_sound, values->fields[ENTRY_EDITOR_FAILURE_SOUND_FIELD]) ||
        !replace_text(&updated.category, values->fields[ENTRY_EDITOR_CATEGORY_FIELD]) ||
        (card_type_is_known_special(updated.card_type) && !replace_text(&updated.rss_url, L""))) {
        for (i = 0; i < script_count; ++i) free(script_lines[i]);
        free(script_lines);
        free_entry(&updated);
        return false;
    }
    for (i = 0; i < updated.script_count; ++i) free(updated.script_lines[i]);
    free(updated.script_lines);
    updated.script_lines = script_lines;
    updated.script_count = script_count;
    updated.run_hidden = values->checks[0];
    updated.keep_open = values->checks[1];
    updated.elevated = values->checks[2];
    updated.confirm_before_launch = values->checks[3];
    free_entry(entry);
    *entry = updated;
    return true;
}
