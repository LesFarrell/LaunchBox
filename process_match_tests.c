#include "process_match.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    wchar_t normalized[MAX_PATH];
    PROCESSENTRY32W process;

    normalize_process_target(L"  notepad.exe  ", normalized, ARRAY_COUNT(normalized));
    if (wcscmp(normalized, L"notepad") != 0 ||
        process_target_requires_path_query(normalized)) return 1;
    normalize_process_target(L"bin\\worker.exe", normalized, ARRAY_COUNT(normalized));
    if (wcscmp(normalized, L"worker") != 0) return 1;
    normalize_process_target(L"\"C:\\Tools\\worker.exe\"", normalized, ARRAY_COUNT(normalized));
    if (_wcsicmp(normalized, L"C:\\Tools\\worker.exe") != 0 ||
        !process_target_requires_path_query(normalized)) return 1;

    memset(&process, 0, sizeof(process));
    process.dwSize = sizeof(process);
    wcscpy_s(process.szExeFile, ARRAY_COUNT(process.szExeFile), L"Worker.EXE");
    if (!process_matches_target(&process, NULL, L"worker")) return 1;
    if (process_matches_target(&process, NULL, L"other")) return 1;

    puts("Process matching tests passed");
    return 0;
}
