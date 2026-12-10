#include "script_store.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static wchar_t *duplicate_text(const wchar_t *text) {
    size_t length = wcslen(text);
    wchar_t *copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, text, (length + 1) * sizeof(wchar_t));
    return copy;
}

bool script_store_ensure_directory(const wchar_t *scripts_directory) {
    DWORD attributes;
    if (!scripts_directory || !scripts_directory[0]) return false;
    if (CreateDirectoryW(scripts_directory, NULL)) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
    attributes = GetFileAttributesW(scripts_directory);
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool script_store_resolve_path(const wchar_t *scripts_directory,
                               const wchar_t *script_file,
                               wchar_t *out_path, size_t out_count) {
    int written;
    if (!scripts_directory || !scripts_directory[0] || !script_file ||
        !script_file[0] || !out_path || out_count == 0) return false;
    written = swprintf_s(out_path, out_count, L"%ls\\%ls",
                         scripts_directory, script_file);
    return written >= 0 && (size_t)written < out_count;
}

wchar_t *script_store_unique_filename(const wchar_t *scripts_directory,
                                      const wchar_t *base_name) {
    wchar_t name[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    int suffix;
    if (!scripts_directory || !scripts_directory[0] || !base_name || !base_name[0]) {
        return NULL;
    }
    for (suffix = 0; suffix < 1000; ++suffix) {
        int written;
        if (suffix == 0) {
            written = swprintf_s(name, ARRAY_COUNT(name), L"%ls.ps1", base_name);
        } else {
            written = swprintf_s(name, ARRAY_COUNT(name), L"%ls (%d).ps1",
                                 base_name, suffix + 1);
        }
        if (written < 0 ||
            !script_store_resolve_path(scripts_directory, name, full_path,
                                       ARRAY_COUNT(full_path))) return NULL;
        if (GetFileAttributesW(full_path) == INVALID_FILE_ATTRIBUTES) {
            return duplicate_text(name);
        }
    }
    return NULL;
}
