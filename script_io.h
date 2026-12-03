#ifndef LAUNCHER_SCRIPT_IO_H
#define LAUNCHER_SCRIPT_IO_H

#include <stdbool.h>
#include <wchar.h>

/* Reads a UTF-8 (with optional BOM) or UTF-16LE script up to 4 MiB.
   The caller owns the returned line array and each line. */
bool read_script_file_lines(const wchar_t *path, wchar_t ***out_lines, int *out_count);
void free_script_lines(wchar_t **lines, int count);

#endif
