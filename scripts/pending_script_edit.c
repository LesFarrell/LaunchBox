#include "pending_script_edit.h"

#include "../script_io.h"

#include <string.h>

void pending_script_edit_cleanup(PendingScriptEdit *edit) {
    if (!edit) return;
    free_script_lines(edit->original_lines, edit->original_count);
    free_script_lines(edit->updated_lines, edit->updated_count);
    memset(edit, 0, sizeof(*edit));
}
