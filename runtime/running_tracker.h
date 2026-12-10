#ifndef LAUNCHER_RUNTIME_RUNNING_TRACKER_H
#define LAUNCHER_RUNTIME_RUNNING_TRACKER_H

#include <stdbool.h>
#include <wchar.h>

typedef struct RunningMark RunningMark;

typedef struct {
    RunningMark *items;
    int count;
    int capacity;
} RunningTracker;

bool running_tracker_add(RunningTracker *tracker, const wchar_t *title,
                         const wchar_t *category);
void running_tracker_remove(RunningTracker *tracker, const wchar_t *title,
                            const wchar_t *category);
bool running_tracker_contains(const RunningTracker *tracker, const wchar_t *title,
                              const wchar_t *category);
void running_tracker_cleanup(RunningTracker *tracker);

#endif
