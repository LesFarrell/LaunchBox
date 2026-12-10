#ifndef LAUNCHER_ELEVATED_SCRIPT_PIPE_H
#define LAUNCHER_ELEVATED_SCRIPT_PIPE_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

#include "../entry.h"

HANDLE elevated_script_pipe_create(wchar_t *pipe_name, size_t pipe_name_count);
wchar_t *elevated_script_pipe_build_arguments(const Entry *entry,
                                               const wchar_t *pipe_name);
bool elevated_script_pipe_send(HANDLE pipe, HANDLE process, const wchar_t *script);

#endif
