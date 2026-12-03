#include "script_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static void free_lines(wchar_t **lines, int count) {
    int i;
    for (i = 0; i < count; ++i) free(lines[i]);
    free(lines);
}

static bool write_bytes(const wchar_t *path, const void *bytes, size_t length) {
    FILE *file = NULL;
    bool ok;
    if (_wfopen_s(&file, path, L"wb") != 0 || !file) return false;
    ok = fwrite(bytes, 1, length, file) == length;
    if (fclose(file) != 0) ok = false;
    return ok;
}

int main(void) {
    const wchar_t *utf8_path = L"script_io_utf8.tmp";
    const wchar_t *utf16_path = L"script_io_utf16.tmp";
    const unsigned char utf8[] = {0xEF, 0xBB, 0xBF, 'o', 'n', 'e', '\r', '\n',
                                  't', 'w', 'o', '\n', '\n'};
    const unsigned char utf16[] = {0xFF, 0xFE, 'a', 0, '\r', 0, '\n', 0,
                                   'b', 0, '\n', 0};
    wchar_t **lines = NULL;
    int count = 0;
    int passed = 0;

    if (!write_bytes(utf8_path, utf8, sizeof(utf8))) goto done;
    if (!read_script_file_lines(utf8_path, &lines, &count) || count != 2 ||
        wcscmp(lines[0], L"one") != 0 || wcscmp(lines[1], L"two") != 0) goto done;
    free_lines(lines, count);
    lines = NULL;
    count = 0;

    if (!write_bytes(utf16_path, utf16, sizeof(utf16))) goto done;
    if (!read_script_file_lines(utf16_path, &lines, &count) || count != 2 ||
        wcscmp(lines[0], L"a") != 0 || wcscmp(lines[1], L"b") != 0) goto done;
    passed = 1;

done:
    free_lines(lines, count);
    _wremove(utf8_path);
    _wremove(utf16_path);
    if (!passed) {
        fprintf(stderr, "Script I/O tests failed\n");
        return 1;
    }
    printf("Script I/O tests passed\n");
    return 0;
}
