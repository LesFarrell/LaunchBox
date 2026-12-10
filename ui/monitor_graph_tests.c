#include "monitor_graph.h"

#include <math.h>
#include <stdio.h>
#include <wchar.h>

static int failures = 0;

static void expect(bool condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

int main(void) {
    double first[] = { 10.0, 20.0 };
    double second[] = { 5.0, 30.0 };
    wchar_t text[32];
    expect(fabs(monitor_graph_max(first, second, 2, 0.0) - 33.0) < 0.001,
           "dynamic graph maximum");
    expect(monitor_graph_max(first, second, 2, 100.0) == 100.0,
           "fixed graph maximum");
    expect(monitor_graph_max(NULL, NULL, 0, 0.0) == 1.0,
           "empty graph maximum");
    format_rate(512.0, text, 32);
    expect(wcscmp(text, L"512 B/s") == 0, "byte rate");
    format_rate(1536.0, text, 32);
    expect(wcscmp(text, L"1.5 KB/s") == 0, "kilobyte rate");
    format_rate(2.0 * 1024.0 * 1024.0, text, 32);
    expect(wcscmp(text, L"2.0 MB/s") == 0, "megabyte rate");
    if (failures) return 1;
    puts("monitor_graph_tests: all tests passed");
    return 0;
}
