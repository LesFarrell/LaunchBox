#include "batch_convert.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static int failures;
static int reported_errors;

static void report_error(const wchar_t *title, const wchar_t *message) {
    (void)title;
    (void)message;
    reported_errors++;
}

static void free_lines(wchar_t **lines, int count) {
    int i;
    for (i = 0; i < count; ++i) free(lines[i]);
    free(lines);
}

static void expect_line(wchar_t **lines, int count, int index, const wchar_t *expected) {
    if (index >= count || wcscmp(lines[index], expected) != 0) {
        fwprintf(stderr, L"line %d: expected [%ls], got [%ls]\n", index, expected,
                 index < count ? lines[index] : L"<missing>");
        failures++;
    }
}

static void test_simple_statements(void) {
    const wchar_t *source[] = {
        L"@echo off", L"set NAME=World", L"echo Hello %NAME%", L"timeout /t 2"
    };
    wchar_t **lines = NULL;
    int count = 0;
    if (!convert_batch_to_powershell(source, 4, &lines, &count, report_error)) {
        fprintf(stderr, "simple conversion failed\n");
        failures++;
        return;
    }
    if (count != 3) {
        fprintf(stderr, "simple conversion produced %d lines, expected 3\n", count);
        failures++;
    }
    expect_line(lines, count, 0, L"$NAME = 'World'");
    expect_line(lines, count, 1, L"Write-Host \"Hello $NAME\"");
    expect_line(lines, count, 2, L"Start-Sleep -Seconds 2");
    free_lines(lines, count);
}

static void test_subroutine(void) {
    const wchar_t *source[] = {
        L"call :StopService spooler", L"goto :eof", L":StopService",
        L"sc stop %1", L"exit /b"
    };
    wchar_t **lines = NULL;
    int count = 0;
    if (!convert_batch_to_powershell(source, 5, &lines, &count, report_error)) {
        fprintf(stderr, "subroutine conversion failed\n");
        failures++;
        return;
    }
    expect_line(lines, count, 0, L"StopService spooler");
    expect_line(lines, count, 1, L"return");
    expect_line(lines, count, 2, L"function StopService {");
    expect_line(lines, count, 3, L"  param($p1, $p2, $p3, $p4, $p5, $p6, $p7, $p8, $p9)");
    expect_line(lines, count, 4, L"  & sc.exe stop $p1");
    expect_line(lines, count, 5, L"  return");
    expect_line(lines, count, 6, L"}");
    free_lines(lines, count);
}

static void test_unsupported_statement(void) {
    const wchar_t *source[] = { L"copy one.txt two.txt" };
    wchar_t **lines = NULL;
    int count = 0;
    int before = reported_errors;
    if (convert_batch_to_powershell(source, 1, &lines, &count, report_error)) {
        fprintf(stderr, "unsupported conversion unexpectedly succeeded\n");
        failures++;
        free_lines(lines, count);
    }
    if (reported_errors == before) {
        fprintf(stderr, "unsupported conversion did not report an error\n");
        failures++;
    }
}

int main(void) {
    test_simple_statements();
    test_subroutine();
    test_unsupported_statement();
    if (failures) return 1;
    puts("batch_convert_tests passed");
    return 0;
}
