#ifndef LAUNCHER_PATH_UTILS_H
#define LAUNCHER_PATH_UTILS_H

#include <stddef.h>
#include <wchar.h>

void build_default_config_path(wchar_t *path, size_t count, const wchar_t *exe_path);
void build_window_state_path(wchar_t *path, size_t count, const wchar_t *exe_path);
void build_scripts_dir_path(wchar_t *path, size_t count, const wchar_t *config_path);

#endif
