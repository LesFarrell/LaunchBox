#include "running_tracker.h"
#include <assert.h>

int main(void) {
    RunningTracker tracker = {0};

    assert(running_tracker_add(&tracker, L"App", L"Tools"));
    assert(running_tracker_contains(&tracker, L"app", L"tools"));
    assert(running_tracker_add(&tracker, L"App", L"Tools"));

    running_tracker_remove(&tracker, L"APP", L"TOOLS");
    assert(running_tracker_contains(&tracker, L"App", L"Tools"));
    running_tracker_remove(&tracker, L"App", L"Tools");
    assert(!running_tracker_contains(&tracker, L"App", L"Tools"));

    running_tracker_cleanup(&tracker);
    assert(tracker.items == NULL);
    assert(tracker.count == 0);
    assert(tracker.capacity == 0);
    return 0;
}
