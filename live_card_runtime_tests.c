#include "live_card_runtime.h"

#include <stdio.h>

int main(void) {
    LiveCardRuntime runtime = {0};
    LiveCardState *first;
    LiveCardState *same;
    live_card_runtime_init(&runtime, (HWND)(INT_PTR)1, WM_APP + 10);
    first = live_card_runtime_find(&runtime, L"ping", L"example.test", true);
    if (!first || runtime.count != 1 || !first->type || !first->target) return 1;
    same = live_card_runtime_find(&runtime, L"PING", L"EXAMPLE.TEST", false);
    if (same != first) return 1;
    if (live_card_runtime_find(&runtime, L"events", L"", true) != NULL) return 1;
    live_card_runtime_cleanup(&runtime);
    if (runtime.items || runtime.count != 0 || runtime.capacity != 0) return 1;
    puts("Live card runtime tests passed");
    return 0;
}
