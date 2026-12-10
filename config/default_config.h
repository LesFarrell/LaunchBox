#ifndef LAUNCHER_CONFIG_DEFAULT_CONFIG_H
#define LAUNCHER_CONFIG_DEFAULT_CONFIG_H

#include <stdbool.h>
#include <wchar.h>

/* Creates a starter config without replacing an existing file. */
bool default_config_write_new(const wchar_t *path);

#endif
