#include "text_rendering.h"

#include <stdio.h>
#include <wchar.h>

static int failures = 0;

static void expect_text(const wchar_t *actual, const wchar_t *expected, const char *name) {
    if (wcscmp(actual, expected) != 0) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

int main(void) {
    wchar_t buffer[32];
    trim_display_text(buffer, 32, L"short", 8, false);
    expect_text(buffer, L"short", "unchanged short text");
    trim_display_text(buffer, 32, L"abcdefghij", 6, false);
    expect_text(buffer, L"abcde\x2026", "trim head");
    trim_display_text(buffer, 32, L"abcdefghij", 6, true);
    expect_text(buffer, L"\x2026" L"fghij", "trim tail");
    trim_display_text(buffer, 1, L"long", 2, true);
    expect_text(buffer, L"", "one-character destination");
    if (failures) return 1;
    puts("text_rendering_tests: all tests passed");
    return 0;
}
