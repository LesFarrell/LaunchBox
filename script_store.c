#include "script_store.h"
#include "text/wide_string.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

bool script_store_ensure_directory(const wchar_t *scripts_directory) {
    DWORD attributes;
    if (!scripts_directory || !scripts_directory[0]) return false;
    if (CreateDirectoryW(scripts_directory, NULL)) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
    attributes = GetFileAttributesW(scripts_directory);
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static bool is_safe_leaf_name(const wchar_t *name) {
    if (!name || !name[0]) return false;
    if (name[0] == L'\\' || name[0] == L'/') return false;
    if (wcschr(name, L'\\') || wcschr(name, L'/') || wcsstr(name, L"..")) return false;
    return true;
}

/* Relative to the scripts directory: no leading separator, no drive/ADS
 * colon, no ".." segment — stays confined even with subfolders like
 * "python\tool.py". */
static bool is_safe_relative_name(const wchar_t *name) {
    if (!name || !name[0]) return false;
    if (name[0] == L'\\' || name[0] == L'/') return false;
    if (wcschr(name, L':') || wcsstr(name, L"..")) return false;
    return true;
}

bool script_store_resolve_path(const wchar_t *scripts_directory,
                               const wchar_t *script_file,
                               wchar_t *out_path, size_t out_count) {
    int written;
    if (!scripts_directory || !scripts_directory[0] || !script_file ||
        !is_safe_relative_name(script_file) || !out_path || out_count == 0) return false;
    written = swprintf_s(out_path, out_count, L"%ls\\%ls",
                         scripts_directory, script_file);
    return written >= 0 && (size_t)written < out_count;
}

wchar_t *script_store_unique_filename(const wchar_t *scripts_directory,
                                      const wchar_t *base_name) {
    wchar_t name[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    int suffix;
    if (!scripts_directory || !scripts_directory[0] || !is_safe_leaf_name(base_name)) {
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
            return wide_string_duplicate(name);
        }
    }
    return NULL;
}

bool script_store_python_directory(const wchar_t *scripts_directory,
                                   wchar_t *out_path, size_t out_count) {
    int written;
    if (!scripts_directory || !scripts_directory[0] || !out_path || out_count == 0) {
        return false;
    }
    written = swprintf_s(out_path, out_count, L"%ls\\python", scripts_directory);
    return written >= 0 && (size_t)written < out_count;
}

wchar_t *script_store_unique_python_filename(const wchar_t *scripts_directory,
                                             const wchar_t *base_name) {
    wchar_t directory[MAX_PATH];
    wchar_t name[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    int suffix;
    if (!scripts_directory || !scripts_directory[0] || !base_name || !base_name[0] ||
        !is_safe_leaf_name(base_name) ||
        !script_store_python_directory(scripts_directory, directory,
                                       ARRAY_COUNT(directory))) {
        return NULL;
    }
    for (suffix = 0; suffix < 1000; ++suffix) {
        int written;
        if (suffix == 0) {
            written = swprintf_s(name, ARRAY_COUNT(name), L"%ls.py", base_name);
        } else {
            written = swprintf_s(name, ARRAY_COUNT(name), L"%ls (%d).py",
                                 base_name, suffix + 1);
        }
        if (written < 0 ||
            swprintf_s(full_path, ARRAY_COUNT(full_path), L"%ls\\%ls",
                       directory, name) < 0) {
            return NULL;
        }
        if (GetFileAttributesW(full_path) == INVALID_FILE_ATTRIBUTES) {
            return wide_string_duplicate(name);
        }
    }
    return NULL;
}
