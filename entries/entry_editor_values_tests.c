#include "entry_editor_values.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failures = 0;

static void expect(bool condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static wchar_t *duplicate(const wchar_t *text) {
    return _wcsdup(text);
}

int main(void) {
    Entry entry;
    EntryEditorValues values;
    memset(&entry, 0, sizeof(entry));
    entry.title = duplicate(L"Original");
    entry.rss_url = duplicate(L"https://example.com/feed");
    entry.card_type = duplicate(L"");
    entry.script_lines = (wchar_t **)calloc(2, sizeof(wchar_t *));
    entry.script_count = 2;
    entry.script_lines[0] = duplicate(L"first");
    entry.script_lines[1] = duplicate(L"second");

    expect(entry_editor_values_init(&values, &entry), "initialize values");
    expect(wcscmp(values.fields[ENTRY_EDITOR_TITLE_FIELD], L"Original") == 0,
           "copy title");
    expect(values.script && wcscmp(values.script, L"first\r\nsecond") == 0,
           "join script lines");

    wcscpy_s(values.fields[ENTRY_EDITOR_TITLE_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, L"Updated");
    wcscpy_s(values.fields[ENTRY_EDITOR_CARD_TYPE_FIELD], ENTRY_EDITOR_FIELD_CAPACITY, L"process");
    free(values.script);
    values.script = duplicate(L"one\r\ntwo\nthree");
    values.checks[0] = true;
    values.checks[2] = true;
    expect(entry_editor_values_apply(&values, &entry), "apply values");
    expect(wcscmp(entry.title, L"Updated") == 0, "updated title");
    expect(wcscmp(entry.rss_url, L"") == 0, "special card clears RSS URL");
    expect(entry.script_count == 3, "split script count");
    expect(entry.script_count == 3 && wcscmp(entry.script_lines[1], L"two") == 0,
           "split mixed line endings");
    expect(entry.run_hidden && entry.elevated, "updated flags");

    entry_editor_values_cleanup(&values);
    free_entry(&entry);
    if (failures) return 1;
    puts("entry_editor_values_tests: all tests passed");
    return 0;
}
