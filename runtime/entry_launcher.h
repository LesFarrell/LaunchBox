#ifndef LAUNCHER_RUNTIME_ENTRY_LAUNCHER_H
#define LAUNCHER_RUNTIME_ENTRY_LAUNCHER_H

#include <stdbool.h>
#include <windows.h>

#include "../entry.h"

typedef enum {
    ENTRY_LAUNCH_STARTED,
    ENTRY_LAUNCH_FAILED,
    ENTRY_LAUNCH_ENDED
} EntryLaunchEvent;

typedef void (*EntryLaunchEventCallback)(void *context,
                                         EntryLaunchEvent event,
                                         const Entry *entry);

typedef struct {
    HWND owner;
    const wchar_t *config_path;
    const wchar_t *scripts_directory;
    bool sounds_muted;
    EntryLaunchEventCallback event_callback;
    void *event_context;
} EntryLauncherOptions;

/* Deep-copies the entry and starts it on a background thread. */
bool entry_launcher_start(const EntryLauncherOptions *options,
                          const Entry *entry);

#endif
