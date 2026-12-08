#ifndef LAUNCHER_PROCESS_MATCH_H
#define LAUNCHER_PROCESS_MATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>
#include <tlhelp32.h>

void normalize_process_target(const wchar_t *target, wchar_t *normalized,
                              size_t normalized_count);
bool process_target_requires_path_query(const wchar_t *normalized_target);
bool process_matches_target(const PROCESSENTRY32W *process, HANDLE handle,
                            const wchar_t *normalized_target);

#endif
