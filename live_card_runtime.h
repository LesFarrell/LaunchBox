#ifndef LAUNCHER_LIVE_CARD_RUNTIME_H
#define LAUNCHER_LIVE_CARD_RUNTIME_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <stdbool.h>
#include <winsock2.h>
#include <windows.h>

#include "entry.h"

typedef struct {
    wchar_t *type;
    wchar_t *target;
    bool ready;
    bool ok;
    bool fetching;
    int cycles_since_refresh;
    ULONGLONG request_generation;
    wchar_t value[192];
    wchar_t detail[256];
} LiveCardState;

typedef struct {
    LiveCardState *items;
    int count;
    int capacity;
    ULONGLONG next_request_generation;
    HWND window;
    UINT update_message;
} LiveCardRuntime;

void live_card_runtime_init(LiveCardRuntime *runtime, HWND window,
                            UINT update_message);
LiveCardState *live_card_runtime_find(LiveCardRuntime *runtime,
                                      const wchar_t *type,
                                      const wchar_t *target, bool create);
void live_card_runtime_sample_all(LiveCardRuntime *runtime,
                                  const EntryList *entries);
void live_card_runtime_refresh(LiveCardRuntime *runtime,
                               LiveCardState *state);
void live_card_runtime_apply_update(LiveCardRuntime *runtime, void *update);
void live_card_runtime_cleanup(LiveCardRuntime *runtime);

#endif
