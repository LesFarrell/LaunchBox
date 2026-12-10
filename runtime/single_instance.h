#ifndef LAUNCHER_RUNTIME_SINGLE_INSTANCE_H
#define LAUNCHER_RUNTIME_SINGLE_INSTANCE_H

#include <windows.h>

typedef struct {
    HANDLE mutex;
} SingleInstance;

typedef enum {
    SINGLE_INSTANCE_ACQUIRED,
    SINGLE_INSTANCE_ALREADY_RUNNING,
    SINGLE_INSTANCE_UNAVAILABLE
} SingleInstanceStatus;

SingleInstanceStatus single_instance_acquire(
    SingleInstance *instance, const wchar_t *identity_path,
    const wchar_t *window_class, const wchar_t *window_title);
void single_instance_release(SingleInstance *instance);

#endif
