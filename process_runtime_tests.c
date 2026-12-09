#include "process_runtime.h"

#include <stdio.h>

int main(void) {
    ProcessRuntime runtime = {0};
    ProcessState *first = process_runtime_find(&runtime, L"\"C:\\Tools\\Agent.exe\" --quiet", true);
    ProcessState *same;
    if (!first || !first->target || runtime.count != 1) return 1;
    same = process_runtime_find(&runtime, L"c:\\tools\\agent.exe", false);
    if (same != first) return 1;
    if (process_runtime_find(&runtime, L"", true) != NULL) return 1;
    process_runtime_cleanup(&runtime);
    if (runtime.items || runtime.count != 0 || runtime.capacity != 0) return 1;
    puts("Process runtime tests passed");
    return 0;
}
