#include "process_match.h"

#include <shlwapi.h>
#include <wchar.h>
#include <wctype.h>

#pragma comment(lib, "shlwapi.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void process_target_name(const wchar_t *target, wchar_t *name, size_t name_count) {
    wchar_t path[MAX_PATH];
    const wchar_t *start = target ? target : L"";
    const wchar_t *end;
    const wchar_t *base;
    wchar_t *extension;
    size_t length;

    while (*start && iswspace(*start)) start++;
    if (*start == L'"') {
        start++;
        end = wcschr(start, L'"');
        if (!end) end = start + wcslen(start);
    } else {
        end = start + wcslen(start);
        while (end > start && iswspace(end[-1])) end--;
    }
    length = (size_t)(end - start);
    if (length >= ARRAY_COUNT(path)) length = ARRAY_COUNT(path) - 1;
    wmemcpy(path, start, length);
    path[length] = L'\0';

    base = PathFindFileNameW(path);
    wcscpy_s(name, name_count, base);
    extension = PathFindExtensionW(name);
    if (extension && _wcsicmp(extension, L".exe") == 0) *extension = L'\0';
}

static bool process_target_is_path(const wchar_t *target) {
    return target && !PathIsRelativeW(target) &&
           (wcschr(target, L'\\') != NULL || wcschr(target, L'/') != NULL);
}

bool process_target_requires_path_query(const wchar_t *normalized_target) {
    return process_target_is_path(normalized_target);
}

void normalize_process_target(const wchar_t *target, wchar_t *normalized,
                              size_t normalized_count) {
    wchar_t unquoted[MAX_PATH];
    const wchar_t *start = target ? target : L"";
    const wchar_t *end;
    size_t length;
    if (!normalized || normalized_count == 0) return;
    while (*start && iswspace(*start)) start++;
    if (*start == L'"') {
        start++;
        end = wcschr(start, L'"');
        if (!end) end = start + wcslen(start);
    } else {
        end = start + wcslen(start);
        while (end > start && iswspace(end[-1])) end--;
    }
    length = (size_t)(end - start);
    if (length >= ARRAY_COUNT(unquoted)) length = ARRAY_COUNT(unquoted) - 1;
    wmemcpy(unquoted, start, length);
    unquoted[length] = L'\0';
    if (process_target_is_path(unquoted)) {
        DWORD copied = GetFullPathNameW(unquoted, (DWORD)normalized_count, normalized, NULL);
        if (copied == 0 || copied >= normalized_count) {
            wcsncpy_s(normalized, normalized_count, unquoted, _TRUNCATE);
        }
    } else {
        process_target_name(unquoted, normalized, normalized_count);
    }
}

bool process_matches_target(const PROCESSENTRY32W *process, HANDLE handle,
                            const wchar_t *normalized_target) {
    if (!process || !normalized_target || !normalized_target[0]) return false;
    if (process_target_is_path(normalized_target)) {
        wchar_t image_path[MAX_PATH];
        DWORD image_count = ARRAY_COUNT(image_path);
        return handle && QueryFullProcessImageNameW(handle, 0, image_path, &image_count) &&
               _wcsicmp(image_path, normalized_target) == 0;
    }
    {
        wchar_t name[MAX_PATH];
        process_target_name(process->szExeFile, name, ARRAY_COUNT(name));
        return _wcsicmp(name, normalized_target) == 0;
    }
}
