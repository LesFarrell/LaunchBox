#include "default_config.h"

#include "config_file_io.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

int main(void) {
    wchar_t temporary_directory[MAX_PATH];
    wchar_t path[MAX_PATH];
    char *contents = NULL;

    assert(GetTempPathW(ARRAYSIZE(temporary_directory), temporary_directory) > 0);
    assert(GetTempFileNameW(temporary_directory, L"lbc", 0, path) != 0);
    assert(DeleteFileW(path));

    assert(default_config_write_new(path));
    assert(config_file_io_read_utf8(path, &contents));
    assert(strstr(contents, "\"workingDirectory\": \"\"") != NULL);
    assert(strstr(contents, "\"requiresAdmin\": false") != NULL);
    free(contents);

    assert(!default_config_write_new(path));
    assert(DeleteFileW(path));

    puts("default_config_tests: all tests passed");
    return 0;
}
