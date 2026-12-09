#ifndef LAUNCHER_PROCESS_RUNTIME_H
#define LAUNCHER_PROCESS_RUNTIME_H

#include <stdbool.h>

#include "monitor_state.h"
#include "entry.h"

typedef struct {
    wchar_t *target;
    bool running;
    bool cpu_ready;
    DWORD pid;
    DWORD process_count;
    ULONGLONG working_set;
    ULONGLONG previous_process_time;
    ULONGLONG previous_sample_tick;
    double cpu_percent;
    double cpu_history[MONITOR_HISTORY];
    double memory_history[MONITOR_HISTORY];
    int history_count;
} ProcessState;

typedef struct {
    ProcessState *items;
    int count;
    int capacity;
} ProcessRuntime;

ProcessState *process_runtime_find(ProcessRuntime *runtime, const wchar_t *target,
                                   bool create);
void process_runtime_sample_one(ProcessRuntime *runtime, ProcessState *state,
                                DWORD logical_processors);
void process_runtime_sample_all(ProcessRuntime *runtime, const EntryList *entries,
                                DWORD logical_processors);
void process_runtime_cleanup(ProcessRuntime *runtime);

#endif
