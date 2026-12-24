#include "launch_preparation.h"

#include <assert.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    Entry entry = {0};
    wchar_t *lines[2] = {L"Write-Host test", L"Get-Date"};
    wchar_t *text;
    wchar_t *arguments;
    wchar_t *command_line;
    wchar_t temp_path[MAX_PATH];
    wchar_t config_path[MAX_PATH];
    wchar_t resolved_path[MAX_PATH];

    entry.keep_open = true;
    arguments = launch_preparation_build_powershell_arguments(
        &entry, L"C:\\Temp\\test.ps1");
    assert(arguments);
    assert(wcscmp(arguments,
                  L"-NoExit -ExecutionPolicy Bypass -File \"C:\\Temp\\test.ps1\"") == 0);
    free(arguments);

    entry.run_hidden = true;
    arguments = launch_preparation_build_powershell_arguments(&entry, L"test.ps1");
    assert(arguments && wcsncmp(arguments, L"-ExecutionPolicy", 16) == 0);
    free(arguments);

    entry.run_hidden = false;
    entry.keep_open = true;
    command_line = launch_preparation_build_python_command_line(
        &entry, L"C:\\Temp\\test.py");
    assert(command_line);
    assert(wcscmp(command_line,
                  L"cmd.exe /k py.exe \"C:\\Temp\\test.py\"") == 0);
    free(command_line);

    entry.run_hidden = true;
    command_line = launch_preparation_build_python_command_line(&entry, L"test.py");
    assert(command_line && wcscmp(command_line, L"py.exe \"test.py\"") == 0);
    free(command_line);

    /* .pyw scripts run windowless: pythonw.exe, never wrapped in cmd.exe. */
    entry.run_hidden = false;
    entry.keep_open = true;
    command_line = launch_preparation_build_python_command_line(
        &entry, L"C:\\Temp\\gui_app.pyw");
    assert(command_line && wcscmp(command_line,
                                  L"pythonw.exe \"C:\\Temp\\gui_app.pyw\"") == 0);
    free(command_line);
    entry.keep_open = false;

    text = launch_preparation_join_script_lines(lines, 2);
    assert(text && wcscmp(text, L"Write-Host test\r\nGet-Date\r\n") == 0);
    free(text);

    entry.script_lines = lines;
    entry.script_count = 2;
    text = launch_preparation_load_script_text(&entry, NULL);
    assert(text && wcscmp(text, L"Write-Host test\r\nGet-Date\r\n") == 0);
    free(text);

    entry.command = L"C:\\Program Files\\Tool\\tool.exe";
    entry.arguments = L"--mode test";
    command_line = launch_preparation_build_command_line(&entry);
    assert(command_line);
    assert(wcscmp(command_line,
                  L"\"C:\\Program Files\\Tool\\tool.exe\" --mode test") == 0);
    free(command_line);

    assert(GetTempPathW(ARRAY_COUNT(temp_path), temp_path) > 0);
    assert(wcscpy_s(config_path, ARRAY_COUNT(config_path), temp_path) == 0);
    assert(wcscat_s(config_path, ARRAY_COUNT(config_path), L"launchbox.json") == 0);
    entry.working_directory = L".";
    assert(launch_preparation_resolve_working_directory(
        &entry, config_path, resolved_path, ARRAY_COUNT(resolved_path)));
    assert(GetFileAttributesW(resolved_path) != INVALID_FILE_ATTRIBUTES);
    return 0;
}
