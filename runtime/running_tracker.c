#include "running_tracker.h"
#include <stdlib.h>
#include <string.h>

struct RunningMark {
    wchar_t *title;
    wchar_t *category;
    int instances;
};

static wchar_t *duplicate_text(const wchar_t *source) {
    size_t length = wcslen(source);
    wchar_t *copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, source, (length + 1) * sizeof(wchar_t));
    return copy;
}

static int find_mark(const RunningTracker *tracker, const wchar_t *title,
                     const wchar_t *category) {
    int index;
    for (index = 0; index < tracker->count; ++index) {
        if (_wcsicmp(tracker->items[index].title, title) == 0 &&
            _wcsicmp(tracker->items[index].category, category) == 0) {
            return index;
        }
    }
    return -1;
}

bool running_tracker_add(RunningTracker *tracker, const wchar_t *title,
                         const wchar_t *category) {
    int existing = find_mark(tracker, title, category);
    RunningMark *mark;

    if (existing >= 0) {
        ++tracker->items[existing].instances;
        return true;
    }

    if (tracker->count == tracker->capacity) {
        int capacity = tracker->capacity == 0 ? 8 : tracker->capacity * 2;
        RunningMark *items = (RunningMark *)realloc(
            tracker->items, (size_t)capacity * sizeof(RunningMark));
        if (!items) return false;
        tracker->items = items;
        tracker->capacity = capacity;
    }

    mark = &tracker->items[tracker->count];
    memset(mark, 0, sizeof(*mark));
    mark->title = duplicate_text(title);
    mark->category = duplicate_text(category);
    if (!mark->title || !mark->category) {
        free(mark->title);
        free(mark->category);
        memset(mark, 0, sizeof(*mark));
        return false;
    }

    mark->instances = 1;
    ++tracker->count;
    return true;
}

void running_tracker_remove(RunningTracker *tracker, const wchar_t *title,
                            const wchar_t *category) {
    int index = find_mark(tracker, title, category);
    if (index < 0) return;

    if (tracker->items[index].instances > 1) {
        --tracker->items[index].instances;
        return;
    }

    free(tracker->items[index].title);
    free(tracker->items[index].category);
    tracker->items[index] = tracker->items[tracker->count - 1];
    --tracker->count;
}

bool running_tracker_contains(const RunningTracker *tracker, const wchar_t *title,
                              const wchar_t *category) {
    return find_mark(tracker, title, category) >= 0;
}

void running_tracker_cleanup(RunningTracker *tracker) {
    int index;
    for (index = 0; index < tracker->count; ++index) {
        free(tracker->items[index].title);
        free(tracker->items[index].category);
    }
    free(tracker->items);
    memset(tracker, 0, sizeof(*tracker));
}
