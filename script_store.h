#ifndef LAUNCHER_SCRIPT_STORE_H
#define LAUNCHER_SCRIPT_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

bool script_store_ensure_directory(const wchar_t *scripts_directory);
bool script_store_resolve_path(const wchar_t *scripts_directory,
                               const wchar_t *script_file,
                               wchar_t *out_path, size_t out_count);

/* Returns an available .ps1 filename without a directory. The caller owns it. */
wchar_t *script_store_unique_filename(const wchar_t *scripts_directory,
                                      const wchar_t *base_name);

/* Fills "<scripts_directory>\python". */
bool script_store_python_directory(const wchar_t *scripts_directory,
                                   wchar_t *out_path, size_t out_count);

/* Returns an available .py filename (leaf only, for the python subfolder).
 * The caller owns it. */
wchar_t *script_store_unique_python_filename(const wchar_t *scripts_directory,
                                             const wchar_t *base_name);

#endif
