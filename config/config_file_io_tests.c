#include "config_file_io.h"
#include <windows.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    wchar_t temp_directory[MAX_PATH];
    wchar_t path[MAX_PATH];
    const char utf8_with_bom[] = "\xEF\xBB\xBF{\"cards\":[]}";
    char *loaded = NULL;

    assert(GetTempPathW(ARRAY_COUNT(temp_directory), temp_directory) > 0);
    assert(GetTempFileNameW(temp_directory, L"lbx", 0, path) != 0);
    assert(config_file_io_write_utf8(path, utf8_with_bom, sizeof(utf8_with_bom) - 1));
    assert(config_file_io_read_utf8(path, &loaded));
    assert(strcmp(loaded, "{\"cards\":[]}") == 0);

    free(loaded);
    assert(DeleteFileW(path));
    return 0;
}
