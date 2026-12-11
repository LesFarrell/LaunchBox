#include "pending_script_edit.h"

#include "../text/wide_string.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    PendingScriptEdit edit = {0};

    edit.active = true;
    edit.original_lines = (wchar_t **)calloc(1, sizeof(wchar_t *));
    edit.updated_lines = (wchar_t **)calloc(1, sizeof(wchar_t *));
    assert(edit.original_lines && edit.updated_lines);
    edit.original_lines[0] = wide_string_duplicate(L"before");
    edit.updated_lines[0] = wide_string_duplicate(L"after");
    assert(edit.original_lines[0] && edit.updated_lines[0]);
    edit.original_count = 1;
    edit.updated_count = 1;

    pending_script_edit_cleanup(&edit);
    assert(!edit.active);
    assert(!edit.original_lines && edit.original_count == 0);
    assert(!edit.updated_lines && edit.updated_count == 0);
    assert(edit.path[0] == L'\0');

    puts("pending_script_edit_tests: all tests passed");
    return 0;
}
