#include "input_template.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static int failures = 0;

static void expect_expansion(const wchar_t *source, const wchar_t *input,
                             const wchar_t *expected, const char *name) {
    wchar_t *actual = input_template_expand(source, input);
    if (!actual || wcscmp(actual, expected) != 0) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
    free(actual);
}

int main(void) {
    expect_expansion(L"before {input} after", L"value",
                     L"before value after", "single token");
    expect_expansion(L"{input}/{input}", L"x", L"x/x", "multiple tokens");
    expect_expansion(L"plain", L"ignored", L"plain", "no token");
    expect_expansion(NULL, L"value", L"", "null source");
    expect_expansion(L"{input}", NULL, L"", "null input");
    expect_expansion(L"x{input}y", L"", L"xy", "empty input");

    if (failures) return 1;
    puts("input_template_tests: all tests passed");
    return 0;
}
