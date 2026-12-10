#include "elevated_script_pipe.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static int failures = 0;

static void expect_contains(const wchar_t *text, const wchar_t *fragment,
                            const char *name) {
    if (!text || !wcsstr(text, fragment)) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

int main(void) {
    Entry entry = {0};
    wchar_t *arguments;

    entry.keep_open = true;
    arguments = elevated_script_pipe_build_arguments(&entry, L"test-pipe");
    expect_contains(arguments, L"-NoExit", "keep-open argument");
    expect_contains(arguments, L"'test-pipe'", "pipe name");
    free(arguments);

    entry.run_hidden = true;
    arguments = elevated_script_pipe_build_arguments(&entry, L"hidden-pipe");
    if (!arguments || wcsstr(arguments, L"-NoExit")) {
        fprintf(stderr, "FAIL: hidden script should not use NoExit\n");
        failures++;
    }
    expect_contains(arguments, L"'hidden-pipe'", "hidden pipe name");
    free(arguments);

    if (failures) return 1;
    puts("elevated_script_pipe_tests: all tests passed");
    return 0;
}
