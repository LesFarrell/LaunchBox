#ifndef LAUNCHER_RUNTIME_LAUNCH_PREPARATION_H
#define LAUNCHER_RUNTIME_LAUNCH_PREPARATION_H

#include "../entry.h"

#include <stdbool.h>
#include <stddef.h>

wchar_t *launch_preparation_build_powershell_arguments(
    const Entry *entry, const wchar_t *script_path);
wchar_t *launch_preparation_build_python_command_line(
    const Entry *entry, const wchar_t *script_path);
wchar_t *launch_preparation_join_script_lines(wchar_t *const *lines, int count);
wchar_t *launch_preparation_load_script_text(
    const Entry *entry, const wchar_t *scripts_directory);
wchar_t *launch_preparation_build_command_line(const Entry *entry);
bool launch_preparation_resolve_working_directory(
    const Entry *entry, const wchar_t *config_path,
    wchar_t *out_path, size_t out_count);

#endif
