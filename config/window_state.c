#include "window_state.h"

#include <stdlib.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum {
    WINDOW_STATE_MAX_BYTES = 1024 * 1024
};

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

static bool get_directory(const wchar_t *path, wchar_t *directory, size_t count) {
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

bool window_state_prepare_file(const wchar_t *path) {
    static const unsigned char utf16le_bom[2] = {0xFF, 0xFE};
    HANDLE input = INVALID_HANDLE_VALUE;
    HANDLE output = INVALID_HANDLE_VALUE;
    LARGE_INTEGER file_size;
    unsigned char *bytes = NULL;
    wchar_t *wide = NULL;
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    DWORD bytes_read = 0;
    size_t offset = 0;
    int wide_count = 0;
    bool use_utf8 = true;
    bool ok = false;

    input = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (input == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        output = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, NULL);
        if (output == INVALID_HANDLE_VALUE) return false;
        ok = write_all(output, utf16le_bom, sizeof(utf16le_bom)) && FlushFileBuffers(output);
        if (!CloseHandle(output)) ok = false;
        return ok;
    }

    if (!GetFileSizeEx(input, &file_size) || file_size.QuadPart < 0 ||
        file_size.QuadPart > WINDOW_STATE_MAX_BYTES) goto cleanup;
    bytes = (unsigned char *)malloc((size_t)file_size.QuadPart + 1);
    if (!bytes) goto cleanup;
    if (file_size.QuadPart > 0 &&
        (!ReadFile(input, bytes, (DWORD)file_size.QuadPart, &bytes_read, NULL) ||
         bytes_read != (DWORD)file_size.QuadPart)) goto cleanup;
    CloseHandle(input);
    input = INVALID_HANDLE_VALUE;

    if (bytes_read >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        ok = true;
        goto cleanup;
    }
    if (bytes_read >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        offset = 3;
    }
    if ((size_t)bytes_read > offset) {
        wide_count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                         (const char *)bytes + offset,
                                         (int)((size_t)bytes_read - offset), NULL, 0);
        if (wide_count <= 0) {
            wide_count = MultiByteToWideChar(CP_ACP, 0, (const char *)bytes,
                                             (int)bytes_read, NULL, 0);
            offset = 0;
            use_utf8 = false;
        }
        if (wide_count <= 0) goto cleanup;
        wide = (wchar_t *)malloc((size_t)wide_count * sizeof(wchar_t));
        if (!wide) goto cleanup;
        if (MultiByteToWideChar(use_utf8 ? CP_UTF8 : CP_ACP,
                                use_utf8 ? MB_ERR_INVALID_CHARS : 0,
                                (const char *)bytes + offset,
                                (int)((size_t)bytes_read - offset), wide,
                                wide_count) != wide_count) goto cleanup;
    }

    if (!get_directory(path, directory, ARRAY_COUNT(directory)) ||
        !GetTempFileNameW(directory, L"lbx", 0, temp_path)) goto cleanup;
    output = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        goto cleanup;
    }
    ok = write_all(output, utf16le_bom, sizeof(utf16le_bom)) &&
         (wide_count == 0 || write_all(output, wide, (size_t)wide_count * sizeof(wchar_t))) &&
         FlushFileBuffers(output);
    if (!CloseHandle(output)) ok = false;
    output = INVALID_HANDLE_VALUE;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);

cleanup:
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (output != INVALID_HANDLE_VALUE) CloseHandle(output);
    free(bytes);
    free(wide);
    return ok;
}

static int load_int(const wchar_t *path, const wchar_t *section, const wchar_t *name,
                    int default_value) {
    return (int)GetPrivateProfileIntW(section, name, default_value, path);
}

static void save_int(const wchar_t *path, const wchar_t *section, const wchar_t *name,
                     int value) {
    wchar_t text[16];
    swprintf(text, ARRAY_COUNT(text), L"%d", value);
    WritePrivateProfileStringW(section, name, text, path);
}

int window_state_load_window_width(const wchar_t *path, int default_value) {
    return load_int(path, L"window", L"width", default_value);
}

int window_state_load_window_height(const wchar_t *path, int default_value) {
    return load_int(path, L"window", L"height", default_value);
}

int window_state_load_category_font_height(const wchar_t *path, int default_value) {
    return load_int(path, L"fonts", L"category_height", default_value);
}

bool window_state_load_sounds_muted(const wchar_t *path) {
    return load_int(path, L"sound", L"muted", 0) != 0;
}

bool window_state_load_category_collapsed(const wchar_t *path, const wchar_t *name,
                                          bool default_value) {
    return load_int(path, L"categories", name, default_value ? 1 : 0) != 0;
}

int window_state_load_category_order(const wchar_t *path, const wchar_t *name) {
    return load_int(path, L"category_order", name, -1);
}

bool window_state_load_category_color(const wchar_t *path, const wchar_t *name,
                                      COLORREF *out_color) {
    wchar_t hex[16];
    wchar_t *end;
    unsigned long value;
    GetPrivateProfileStringW(L"category_colors", name, L"", hex, ARRAY_COUNT(hex), path);
    if (!hex[0]) return false;
    value = wcstoul(hex, &end, 16);
    if (*end != L'\0' || value > 0xFFFFFFUL) return false;
    if (out_color) {
        *out_color = RGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
    }
    return true;
}

void window_state_save_window_size(const wchar_t *path, int width, int height) {
    save_int(path, L"window", L"width", width);
    save_int(path, L"window", L"height", height);
}

void window_state_save_category_font_height(const wchar_t *path, int height) {
    save_int(path, L"fonts", L"category_height", height);
}

void window_state_save_sounds_muted(const wchar_t *path, bool muted) {
    save_int(path, L"sound", L"muted", muted ? 1 : 0);
}

void window_state_save_category_collapsed(const wchar_t *path, const wchar_t *name,
                                          bool collapsed) {
    save_int(path, L"categories", name, collapsed ? 1 : 0);
}

void window_state_save_category_order(const wchar_t *path, const wchar_t *name, int order) {
    save_int(path, L"category_order", name, order);
}

void window_state_save_category_color(const wchar_t *path, const wchar_t *name,
                                      bool has_color, COLORREF color) {
    if (has_color) {
        wchar_t hex[16];
        swprintf(hex, ARRAY_COUNT(hex), L"%02X%02X%02X",
                 GetRValue(color), GetGValue(color), GetBValue(color));
        WritePrivateProfileStringW(L"category_colors", name, hex, path);
    } else {
        WritePrivateProfileStringW(L"category_colors", name, NULL, path);
    }
}
