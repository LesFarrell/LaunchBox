#include "script_io.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

static wchar_t *duplicate_empty_text(void) {
    return (wchar_t *)calloc(1, sizeof(wchar_t));
}

void free_script_lines(wchar_t **lines, int count) {
    int i;
    for (i = 0; i < count; ++i) free(lines[i]);
    free(lines);
}

static wchar_t *decode_script_file_bytes(const unsigned char *data, DWORD size) {
    if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        size_t char_count = (size - 2) / sizeof(wchar_t);
        wchar_t *wide = (wchar_t *)calloc(char_count + 1, sizeof(wchar_t));
        if (!wide) return NULL;
        memcpy(wide, data + 2, char_count * sizeof(wchar_t));
        return wide;
    }
    if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        data += 3;
        size -= 3;
    }
    {
        int needed = MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)size, NULL, 0);
        wchar_t *wide;
        if (needed <= 0) return duplicate_empty_text();
        wide = (wchar_t *)calloc((size_t)needed + 1, sizeof(wchar_t));
        if (!wide) return NULL;
        MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)size, wide, needed);
        return wide;
    }
}

bool read_script_file_lines(const wchar_t *path, wchar_t ***out_lines, int *out_count) {
    HANDLE file;
    LARGE_INTEGER size = {0};
    unsigned char *raw = NULL;
    DWORD read_bytes = 0;
    wchar_t *text = NULL;
    wchar_t **lines = NULL;
    int count = 0;
    int capacity = 0;
    const wchar_t *cursor;
    bool ok = false;

    if (!path || !out_lines || !out_count) return false;
    *out_lines = NULL;
    *out_count = 0;
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 4 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    raw = (unsigned char *)calloc((size_t)size.QuadPart + 1, 1);
    if (!raw) {
        CloseHandle(file);
        return false;
    }
    if (!ReadFile(file, raw, (DWORD)size.QuadPart, &read_bytes, NULL)) {
        free(raw);
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);

    text = decode_script_file_bytes(raw, read_bytes);
    free(raw);
    if (!text) return false;

    cursor = text;
    while (*cursor) {
        const wchar_t *line_start = cursor;
        const wchar_t *line_end;
        wchar_t *line;
        size_t length;
        while (*cursor && *cursor != L'\n') cursor++;
        line_end = cursor;
        if (line_end > line_start && line_end[-1] == L'\r') line_end--;
        length = (size_t)(line_end - line_start);
        line = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
        if (!line) goto cleanup;
        if (length > 0) memcpy(line, line_start, length * sizeof(wchar_t));
        if (count == capacity) {
            int new_capacity = capacity == 0 ? 16 : capacity * 2;
            wchar_t **new_lines = (wchar_t **)realloc(lines,
                                                       (size_t)new_capacity * sizeof(wchar_t *));
            if (!new_lines) {
                free(line);
                goto cleanup;
            }
            lines = new_lines;
            capacity = new_capacity;
        }
        lines[count++] = line;
        if (*cursor == L'\n') cursor++;
    }
    while (count > 0 && lines[count - 1][0] == L'\0') free(lines[--count]);

    *out_lines = lines;
    *out_count = count;
    ok = true;

cleanup:
    free(text);
    if (!ok) {
        while (count > 0) free(lines[--count]);
        free(lines);
    }
    return ok;
}
