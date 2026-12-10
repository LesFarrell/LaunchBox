#include "config_file_io.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum {
    CONFIG_FILE_MAX_BYTES = 64 * 1024 * 1024
};

static bool write_all(HANDLE file, const void *data, size_t data_length) {
    const unsigned char *cursor = (const unsigned char *)data;
    while (data_length > 0) {
        DWORD chunk = data_length > MAXDWORD ? MAXDWORD : (DWORD)data_length;
        DWORD written = 0;
        if (!WriteFile(file, cursor, chunk, &written, NULL) || written == 0) return false;
        cursor += written;
        data_length -= written;
    }
    return true;
}

bool config_file_io_read_utf8(const wchar_t *path, char **out_data) {
    HANDLE file = INVALID_HANDLE_VALUE;
    LARGE_INTEGER size = {0};
    DWORD read_bytes = 0;
    char *data = NULL;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
        size.QuadPart > CONFIG_FILE_MAX_BYTES) {
        CloseHandle(file);
        return false;
    }

    data = (char *)calloc((size_t)size.QuadPart + 1, 1);
    if (!data) {
        CloseHandle(file);
        return false;
    }
    if (!ReadFile(file, data, (DWORD)size.QuadPart, &read_bytes, NULL)) {
        free(data);
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);

    data[read_bytes] = '\0';
    if (read_bytes >= 3 &&
        (unsigned char)data[0] == 0xEF &&
        (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        memmove(data, data + 3, read_bytes - 2);
    }
    *out_data = data;
    return true;
}

bool config_file_io_write_utf8(const wchar_t *path, const char *data, size_t data_length) {
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    wchar_t *slash;
    HANDLE file;
    bool ok;

    if (wcscpy_s(directory, ARRAY_COUNT(directory), path) != 0) return false;
    slash = wcsrchr(directory, L'\\');
    if (!slash) slash = wcsrchr(directory, L'/');
    if (slash) {
        *slash = L'\0';
        if (!directory[0]) wcscpy_s(directory, ARRAY_COUNT(directory), L"\\");
    } else {
        wcscpy_s(directory, ARRAY_COUNT(directory), L".");
    }
    if (!GetTempFileNameW(directory, L"lbx", 0, temp_path)) return false;

    file = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        return false;
    }

    ok = write_all(file, data, data_length) && FlushFileBuffers(file);
    if (!CloseHandle(file)) ok = false;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);
    return ok;
}
