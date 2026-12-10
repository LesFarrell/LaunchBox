#include "entry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

int main(void) {
    Entry source = {0};
    Entry clone = {0};
    EntryList list = {0};
    EntryList list_clone = {0};
    Entry second = {0};
    int passed = 0;

    source.category = _wcsdup(L"Tools");
    source.title = _wcsdup(L"Original");
    source.sound = _wcsdup(L"activate.wav");
    source.success_sound = _wcsdup(L"success.wav");
    source.failure_sound = _wcsdup(L"failure.wav");
    source.script_lines = (wchar_t **)calloc(2, sizeof(wchar_t *));
    if (!source.category || !source.title || !source.sound || !source.success_sound ||
        !source.failure_sound || !source.script_lines) goto done;
    source.script_lines[0] = _wcsdup(L"first");
    source.script_lines[1] = _wcsdup(L"second");
    if (!source.script_lines[0] || !source.script_lines[1]) goto done;
    source.script_count = 2;
    source.run_hidden = true;
    source.confirm_before_launch = true;
    source.sort_order = 40;

    if (!entry_clone(&clone, &source)) goto done;
    if (clone.title == source.title || clone.script_lines == source.script_lines ||
        clone.script_lines[0] == source.script_lines[0]) goto done;
    if (wcscmp(clone.title, L"Original") != 0 ||
        wcscmp(clone.script_lines[1], L"second") != 0 ||
        wcscmp(clone.success_sound, L"success.wav") != 0 ||
        !clone.run_hidden || !clone.confirm_before_launch || clone.sort_order != 40) goto done;
    if (!clone.command || clone.command[0] != L'\0') goto done;

    source.title[0] = L'X';
    source.script_lines[0][0] = L'X';
    if (wcscmp(clone.title, L"Original") != 0 ||
        wcscmp(clone.script_lines[0], L"first") != 0) goto done;

    if (!entry_list_append(&list, &clone) || list.count != 1 || clone.title != NULL ||
        wcscmp(list.items[0].failure_sound, L"failure.wav") != 0) goto done;
    if (!entry_list_clone(&list_clone, &list) || list_clone.count != 1 ||
        list_clone.items == list.items || list_clone.items[0].title == list.items[0].title ||
        wcscmp(list_clone.items[0].title, L"Original") != 0) goto done;
    if (!entry_clone(&second, &list.items[0]) || !entry_list_append(&list, &second) ||
        list.count != 2) goto done;
    if (!entry_list_remove_at(&list, 0) || list.count != 1 ||
        wcscmp(list.items[0].title, L"Original") != 0) goto done;
    if (entry_list_remove_at(&list, -1) || entry_list_remove_at(&list, 1)) goto done;
    passed = 1;

done:
    free_entry(&source);
    free_entry(&clone);
    free_entry(&second);
    free_entries(&list);
    free_entries(&list_clone);
    if (!passed) {
        fprintf(stderr, "Entry model tests failed\n");
        return 1;
    }
    printf("Entry model tests passed\n");
    return 0;
}
