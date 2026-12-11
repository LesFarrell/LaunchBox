#ifndef LAUNCHER_PENDING_SCRIPT_EDIT_H
#define LAUNCHER_PENDING_SCRIPT_EDIT_H

#include <stdbool.h>
#include <windows.h>

typedef struct PendingScriptEdit {
    bool active;
    wchar_t path[MAX_PATH];
    wchar_t **original_lines;
    int original_count;
    wchar_t **updated_lines;
    int updated_count;
} PendingScriptEdit;

void pending_script_edit_cleanup(PendingScriptEdit *edit);

#endif
