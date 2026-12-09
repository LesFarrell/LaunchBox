#include "process_runtime.h"

#include "process_match.h"
#include "entry_kind.h"

#include <psapi.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    ULONGLONG process_time;
    ULONGLONG working_set;
    DWORD count;
    DWORD pid;
} ProcessSample;

static wchar_t *process_wcsdup(const wchar_t *source) {
    size_t length;
    wchar_t *copy;
    if (!source) return NULL;
    length = wcslen(source);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) wcscpy_s(copy, length + 1, source);
    return copy;
}

static ULONGLONG process_filetime_value(FILETIME value) {
    ULARGE_INTEGER combined;
    combined.LowPart = value.dwLowDateTime;
    combined.HighPart = value.dwHighDateTime;
    return combined.QuadPart;
}

ProcessState *process_runtime_find(ProcessRuntime *runtime, const wchar_t *target, bool create) {
    int i;
    wchar_t normalized[MAX_PATH];
    ProcessState *state;
    normalize_process_target(target, normalized, ARRAY_COUNT(normalized));
    if (!runtime || !normalized[0]) return NULL;
    for (i = 0; i < runtime->count; ++i) {
        if (runtime->items[i].target && _wcsicmp(runtime->items[i].target, normalized) == 0) {
            return &runtime->items[i];
        }
    }
    if (!create) return NULL;
    if (runtime->count == runtime->capacity) {
        int capacity = runtime->capacity == 0 ? 4 : runtime->capacity * 2;
        ProcessState *states = (ProcessState *)realloc(runtime->items,
                                                       (size_t)capacity * sizeof(ProcessState));
        if (!states) return NULL;
        runtime->items = states;
        runtime->capacity = capacity;
    }
    state = &runtime->items[runtime->count];
    memset(state, 0, sizeof(*state));
    state->target = process_wcsdup(normalized);
    if (!state->target) return NULL;
    runtime->count++;
    return state;
}

static void collect_process_samples(ProcessState *states, int state_count,
                                    ProcessSample *samples) {
    HANDLE snapshot;
    PROCESSENTRY32W process;
    bool has_path_target = false;
    int state_index;
    if (!states || state_count <= 0 || !samples) return;
    for (state_index = 0; state_index < state_count; ++state_index) {
        if (process_target_requires_path_query(states[state_index].target)) {
            has_path_target = true;
            break;
        }
    }
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        memset(&process, 0, sizeof(process));
        process.dwSize = sizeof(process);
        if (Process32FirstW(snapshot, &process)) {
            do {
                FILETIME created, exited, kernel, user;
                PROCESS_MEMORY_COUNTERS memory;
                ULONGLONG process_time = 0;
                ULONGLONG working_set = 0;
                int i;
                bool basename_match = false;
                HANDLE handle;
                if (!has_path_target) {
                    for (i = 0; i < state_count; ++i) {
                        if (process_matches_target(&process, NULL, states[i].target)) {
                            basename_match = true;
                            break;
                        }
                    }
                    if (!basename_match) continue;
                }
                handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
                                     FALSE, process.th32ProcessID);
                if (!handle) {
                    handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                         FALSE, process.th32ProcessID);
                }
                if (handle && GetProcessTimes(handle, &created, &exited, &kernel, &user)) {
                    process_time = process_filetime_value(kernel) + process_filetime_value(user);
                }
                memset(&memory, 0, sizeof(memory));
                if (handle && GetProcessMemoryInfo(handle, &memory, sizeof(memory))) {
                    working_set = memory.WorkingSetSize;
                }
                for (i = 0; i < state_count; ++i) {
                    if (states[i].target &&
                        process_matches_target(&process, handle, states[i].target)) {
                        if (samples[i].pid == 0) samples[i].pid = process.th32ProcessID;
                        samples[i].count++;
                        samples[i].process_time += process_time;
                        samples[i].working_set += working_set;
                    }
                }
                if (handle) CloseHandle(handle);
            } while (Process32NextW(snapshot, &process));
        }
        CloseHandle(snapshot);
    }
}

static void update_process_state(ProcessState *state, const ProcessSample *sample,
                                 ULONGLONG now, DWORD logical_processors) {
    if (sample->count > 0 && state->cpu_ready && now > state->previous_sample_tick &&
        sample->process_time >= state->previous_process_time && logical_processors > 0) {
        double elapsed_100ns = (double)(now - state->previous_sample_tick) * 10000.0;
        state->cpu_percent = 100.0 * (double)(sample->process_time - state->previous_process_time) /
                             (elapsed_100ns * logical_processors);
        if (state->cpu_percent > 100.0) state->cpu_percent = 100.0;
    } else {
        state->cpu_percent = 0.0;
    }
    state->running = sample->count > 0;
    state->pid = sample->pid;
    state->process_count = sample->count;
    state->working_set = sample->working_set;
    state->previous_process_time = sample->process_time;
    state->previous_sample_tick = now;
    state->cpu_ready = sample->count > 0;
    if (state->history_count == MONITOR_HISTORY) {
        memmove(state->cpu_history, state->cpu_history + 1,
                sizeof(state->cpu_history) - sizeof(state->cpu_history[0]));
        memmove(state->memory_history, state->memory_history + 1,
                sizeof(state->memory_history) - sizeof(state->memory_history[0]));
        state->cpu_history[MONITOR_HISTORY - 1] = state->cpu_percent;
        state->memory_history[MONITOR_HISTORY - 1] =
            (double)sample->working_set / (1024.0 * 1024.0);
    } else {
        state->cpu_history[state->history_count] = state->cpu_percent;
        state->memory_history[state->history_count] =
            (double)sample->working_set / (1024.0 * 1024.0);
        state->history_count++;
    }
}

void process_runtime_sample_one(ProcessRuntime *runtime, ProcessState *state,
                                DWORD logical_processors) {
    ProcessSample sample = {0};
    if (!runtime || !state || !state->target || !state->target[0]) return;
    collect_process_samples(state, 1, &sample);
    update_process_state(state, &sample, GetTickCount64(), logical_processors);
}

void process_runtime_sample_all(ProcessRuntime *runtime, const EntryList *entries,
                                DWORD logical_processors) {
    int i;
    ProcessSample *samples;
    ULONGLONG now;
    if (!runtime || !entries) return;
    {
        int state_index = 0;
        while (state_index < runtime->count) {
            bool referenced = false;
            int entry_index;
            for (entry_index = 0; entry_index < entries->count; ++entry_index) {
                const Entry *entry = &entries->items[entry_index];
                wchar_t normalized[MAX_PATH];
                if (!entry_is_process(entry) && !entry_is_toggle_process(entry)) continue;
                normalize_process_target(entry->command, normalized, ARRAY_COUNT(normalized));
                if (_wcsicmp(normalized, runtime->items[state_index].target) == 0) {
                    referenced = true;
                    break;
                }
            }
            if (referenced) {
                state_index++;
                continue;
            }
            free(runtime->items[state_index].target);
            runtime->count--;
            if (state_index < runtime->count) {
                memmove(&runtime->items[state_index], &runtime->items[state_index + 1],
                        (size_t)(runtime->count - state_index) * sizeof(ProcessState));
            }
            memset(&runtime->items[runtime->count], 0, sizeof(ProcessState));
        }
    }
    for (i = 0; i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        if (entry_is_process(entry) || entry_is_toggle_process(entry)) {
            process_runtime_find(runtime, entry->command, true);
        }
    }
    if (runtime->count == 0) return;
    samples = (ProcessSample *)calloc((size_t)runtime->count, sizeof(ProcessSample));
    if (!samples) return;
    collect_process_samples(runtime->items, runtime->count, samples);
    now = GetTickCount64();
    for (i = 0; i < runtime->count; ++i) {
        update_process_state(&runtime->items[i], &samples[i], now, logical_processors);
    }
    free(samples);
}

void process_runtime_cleanup(ProcessRuntime *runtime) {
    int i;
    if (!runtime) return;
    for (i = 0; i < runtime->count; ++i) free(runtime->items[i].target);
    free(runtime->items);
    runtime->items = NULL;
    runtime->count = 0;
    runtime->capacity = 0;
}


