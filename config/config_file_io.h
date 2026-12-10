#ifndef LAUNCHER_CONFIG_CONFIG_FILE_IO_H
#define LAUNCHER_CONFIG_CONFIG_FILE_IO_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

bool config_file_io_read_utf8(const wchar_t *path, char **out_data);
bool config_file_io_write_utf8(const wchar_t *path, const char *data, size_t data_length);

#endif
