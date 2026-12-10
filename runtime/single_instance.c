#include "single_instance.h"

#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>
#include <wctype.h>

static uint32_t single_instance_hash_identity(const wchar_t *text) {
    uint32_t hash = 2166136261u;
    while (text && *text) {
        wchar_t character = towlower(*text++);
        hash ^= (uint32_t)character;
        hash *= 16777619u;
    }
    return hash;
}

static void single_instance_activate_window(const wchar_t *window_class,
                                            const wchar_t *window_title) {
    HWND existing;
    if (!window_class || !window_title) return;
    existing = FindWindowW(window_class, window_title);
    if (!existing) return;
    ShowWindow(existing, IsIconic(existing) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(existing);
}

SingleInstanceStatus single_instance_acquire(
    SingleInstance *instance, const wchar_t *identity_path,
    const wchar_t *window_class, const wchar_t *window_title) {
    wchar_t mutex_name[96];
    uint32_t hash;
    if (!instance || !identity_path || !identity_path[0]) {
        return SINGLE_INSTANCE_UNAVAILABLE;
    }
    if (instance->mutex) return SINGLE_INSTANCE_ACQUIRED;
    hash = single_instance_hash_identity(identity_path);
    if (swprintf_s(mutex_name, ARRAYSIZE(mutex_name),
                   L"Local\\LaunchBoxWin32_%08X", hash) < 0) {
        return SINGLE_INSTANCE_UNAVAILABLE;
    }
    instance->mutex = CreateMutexW(NULL, FALSE, mutex_name);
    if (!instance->mutex) return SINGLE_INSTANCE_UNAVAILABLE;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        single_instance_activate_window(window_class, window_title);
        single_instance_release(instance);
        return SINGLE_INSTANCE_ALREADY_RUNNING;
    }
    return SINGLE_INSTANCE_ACQUIRED;
}

void single_instance_release(SingleInstance *instance) {
    if (!instance || !instance->mutex) return;
    CloseHandle(instance->mutex);
    instance->mutex = NULL;
}
