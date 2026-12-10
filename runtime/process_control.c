#include "process_control.h"

#include "../process_match.h"

#include <tlhelp32.h>
#include <string.h>
#include <windows.h>

bool process_control_stop_entry(const Entry *entry) {
    HANDLE snapshot;
    PROCESSENTRY32W process;
    wchar_t target[MAX_PATH];
    bool found = false;
    bool stopped = true;
    normalize_process_target(entry->command, target, ARRAYSIZE(target));
    if (!target[0]) return false;
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    memset(&process, 0, sizeof(process));
    process.dwSize = sizeof(process);
    if (Process32FirstW(snapshot, &process)) {
        do {
            HANDLE query_handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                              FALSE, process.th32ProcessID);
            if (process_matches_target(&process, query_handle, target)) {
                HANDLE stop_handle;
                found = true;
                stop_handle = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE,
                                          FALSE, process.th32ProcessID);
                if (!stop_handle || !TerminateProcess(stop_handle, 0)) {
                    stopped = false;
                } else {
                    WaitForSingleObject(stop_handle, 5000);
                }
                if (stop_handle) CloseHandle(stop_handle);
            }
            if (query_handle) CloseHandle(query_handle);
        } while (Process32NextW(snapshot, &process));
    }
    CloseHandle(snapshot);
    return !found || stopped;
}
