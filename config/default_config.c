#include "default_config.h"

#include <windows.h>

static const char DEFAULT_CONFIG_JSON[] =
    "[\r\n"
    "  {\r\n"
    "    \"title\": \"\",\r\n"
    "    \"description\": \"\",\r\n"
    "    \"category\": \"\",\r\n"
    "    \"command\": \"\",\r\n"
    "    \"arguments\": \"\",\r\n"
    "    \"script\": [],\r\n"
    "    \"workingDirectory\": \"\",\r\n"
    "    \"runHidden\": false,\r\n"
    "    \"keepOpen\": false,\r\n"
    "    \"requiresAdmin\": false\r\n"
    "  }\r\n"
    "]\r\n";

static bool default_config_write_all(HANDLE file, const char *data,
                                     DWORD data_length) {
    DWORD offset = 0;
    while (offset < data_length) {
        DWORD written = 0;
        if (!WriteFile(file, data + offset, data_length - offset,
                       &written, NULL) || written == 0) {
            return false;
        }
        offset += written;
    }
    return true;
}

bool default_config_write_new(const wchar_t *path) {
    HANDLE file;
    DWORD data_length = (DWORD)(sizeof(DEFAULT_CONFIG_JSON) - 1);
    bool succeeded;
    if (!path || !path[0]) return false;
    file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    succeeded = default_config_write_all(file, DEFAULT_CONFIG_JSON,
                                         data_length) &&
                FlushFileBuffers(file) != FALSE;
    if (!CloseHandle(file)) succeeded = false;
    if (!succeeded) DeleteFileW(path);
    return succeeded;
}
