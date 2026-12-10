#include "script_io.h"

#include <windows.h>
#include <objbase.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "ole32.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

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

static bool write_all(HANDLE file, const void *data, size_t size) {
    const unsigned char *cursor = (const unsigned char *)data;
    while (size > 0) {
        DWORD chunk = size > MAXDWORD ? MAXDWORD : (DWORD)size;
        DWORD written = 0;
        if (!WriteFile(file, cursor, chunk, &written, NULL) || written == 0) return false;
        cursor += written;
        size -= written;
    }
    return true;
}

static bool write_lines_to_handle(HANDLE file, wchar_t *const *lines, int count) {
    static const unsigned char utf8_bom[3] = {0xEF, 0xBB, 0xBF};
    int index;
    if (count < 0 || (count > 0 && !lines)) return false;
    if (!write_all(file, utf8_bom, sizeof(utf8_bom))) return false;
    for (index = 0; index < count; ++index) {
        const wchar_t *line = lines[index];
        int wide_length;
        int utf8_length;
        char *utf8_line;
        if (!line) return false;
        wide_length = (int)wcslen(line);
        utf8_length = wide_length > 0
            ? WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line, wide_length,
                                  NULL, 0, NULL, NULL)
            : 0;
        if (wide_length > 0 && utf8_length <= 0) return false;
        utf8_line = (char *)malloc((size_t)utf8_length + 2);
        if (!utf8_line) return false;
        if (wide_length > 0 &&
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, line, wide_length,
                                utf8_line, utf8_length, NULL, NULL) != utf8_length) {
            free(utf8_line);
            return false;
        }
        utf8_line[utf8_length] = '\r';
        utf8_line[utf8_length + 1] = '\n';
        if (!write_all(file, utf8_line, (size_t)utf8_length + 2)) {
            free(utf8_line);
            return false;
        }
        free(utf8_line);
    }
    return FlushFileBuffers(file) != FALSE;
}

static bool parent_directory(const wchar_t *path, wchar_t *directory, size_t count) {
    wchar_t *slash;
    if (wcscpy_s(directory, count, path) != 0) return false;
    slash = wcsrchr(directory, L'\\');
    if (!slash) slash = wcsrchr(directory, L'/');
    if (slash) {
        *slash = L'\0';
        if (!directory[0]) wcscpy_s(directory, count, L"\\");
    } else {
        wcscpy_s(directory, count, L".");
    }
    return true;
}

bool write_script_file_lines(const wchar_t *path, wchar_t *const *lines, int count) {
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    HANDLE file;
    bool ok;
    if (!path || !parent_directory(path, directory, ARRAY_COUNT(directory)) ||
        !GetTempFileNameW(directory, L"lbx", 0, temp_path)) return false;
    file = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        return false;
    }
    ok = write_lines_to_handle(file, lines, count);
    if (!CloseHandle(file)) ok = false;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);
    return ok;
}

wchar_t *write_script_temp_file_lines(wchar_t *const *lines, int count) {
    wchar_t temp_directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    wchar_t guid_text[40];
    wchar_t *result;
    HANDLE file;
    bool ok;
    GUID guid;
    size_t length;

    if (!GetTempPathW(ARRAY_COUNT(temp_directory), temp_directory) ||
        CoCreateGuid(&guid) != S_OK ||
        StringFromGUID2(&guid, guid_text, ARRAY_COUNT(guid_text)) <= 0 ||
        swprintf_s(temp_path, ARRAY_COUNT(temp_path), L"%lslbx-%ls.ps1",
                   temp_directory, guid_text) < 0) return NULL;
    file = CreateFileW(temp_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                       NULL, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    ok = write_lines_to_handle(file, lines, count);
    if (!CloseHandle(file)) ok = false;
    if (!ok) {
        DeleteFileW(temp_path);
        return NULL;
    }
    length = wcslen(temp_path);
    result = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (result) memcpy(result, temp_path, (length + 1) * sizeof(wchar_t));
    if (!result) DeleteFileW(temp_path);
    return result;
}
