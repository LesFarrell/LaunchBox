#include "launch_preparation.h"

#include "../script_io.h"
#include "../script_store.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

wchar_t *launch_preparation_build_powershell_arguments(
    const Entry *entry, const wchar_t *script_path) {
    const wchar_t *no_exit;
    size_t needed;
    wchar_t *arguments;
    if (!entry || !script_path) return NULL;
    no_exit = (!entry->run_hidden && entry->keep_open) ? L"-NoExit " : L"";
    needed = wcslen(no_exit) +
             wcslen(L"-ExecutionPolicy Bypass -File \"\"") +
             wcslen(script_path) + 1;
    arguments = (wchar_t *)calloc(needed, sizeof(wchar_t));
    if (!arguments) return NULL;
    swprintf(arguments, needed, L"%ls-ExecutionPolicy Bypass -File \"%ls\"",
             no_exit, script_path);
    return arguments;
}

/* Python scripts run through the py.exe launcher; .pyw scripts use the
 * windowless pythonw.exe instead (matching how Windows opens .pyw files).
 * With keep_open (and a visible window) the script is wrapped in
 * "cmd.exe /k" so its console stays open after the program exits, mirroring
 * PowerShell's -NoExit — only meaningful for console py.exe runs. */
wchar_t *launch_preparation_build_python_command_line(
    const Entry *entry, const wchar_t *script_path) {
    static const wchar_t keep_open_prefix[] = L"cmd.exe /k ";
    const wchar_t *dot;
    const wchar_t *interpreter;
    const wchar_t *prefix;
    bool windowless;
    size_t needed;
    wchar_t *command;
    if (!entry || !script_path) return NULL;
    {
        const wchar_t *separator = wcsrchr(script_path, L'\\');
        dot = wcsrchr(separator ? separator + 1 : script_path, L'.');
    }
    windowless = dot != NULL && _wcsicmp(dot, L".pyw") == 0;
    interpreter = windowless ? L"pythonw.exe" : L"py.exe";
    prefix = (!entry->run_hidden && entry->keep_open && !windowless)
        ? keep_open_prefix : L"";
    needed = wcslen(prefix) + wcslen(interpreter) + 4 + wcslen(script_path);
    command = (wchar_t *)calloc(needed, sizeof(wchar_t));
    if (!command) return NULL;
    swprintf(command, needed, L"%ls%ls \"%ls\"", prefix, interpreter, script_path);
    return command;
}

wchar_t *launch_preparation_join_script_lines(wchar_t *const *lines, int count) {
    size_t total = 1;
    size_t offset = 0;
    wchar_t *text;
    int index;
    if (count < 0 || (count > 0 && !lines)) return NULL;
    for (index = 0; index < count; ++index) {
        size_t length;
        if (!lines[index]) return NULL;
        length = wcslen(lines[index]);
        if (length > SIZE_MAX - total - 2) return NULL;
        total += length + 2;
    }
    text = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!text) return NULL;
    for (index = 0; index < count; ++index) {
        size_t length = wcslen(lines[index]);
        memcpy(text + offset, lines[index], length * sizeof(wchar_t));
        offset += length;
        text[offset++] = L'\r';
        text[offset++] = L'\n';
    }
    return text;
}

wchar_t *launch_preparation_load_script_text(
    const Entry *entry, const wchar_t *scripts_directory) {
    wchar_t **loaded_lines = NULL;
    int loaded_count = 0;
    wchar_t *text;
    if (!entry) return NULL;
    if (entry->script_count > 0) {
        return launch_preparation_join_script_lines(entry->script_lines,
                                                    entry->script_count);
    }
    if (!entry->script_file || !entry->script_file[0] || !scripts_directory) {
        return NULL;
    }
    {
        wchar_t full_path[MAX_PATH];
        if (!script_store_resolve_path(scripts_directory, entry->script_file,
                                       full_path, ARRAY_COUNT(full_path)) ||
            !read_script_file_lines(full_path, &loaded_lines, &loaded_count)) {
            return NULL;
        }
    }
    text = launch_preparation_join_script_lines(loaded_lines, loaded_count);
    free_script_lines(loaded_lines, loaded_count);
    return text;
}

wchar_t *launch_preparation_build_command_line(const Entry *entry) {
    size_t length;
    wchar_t *command_line;
    const wchar_t *command;
    const wchar_t *arguments;
    if (!entry) return NULL;
    command = entry->command ? entry->command : L"";
    arguments = entry->arguments ? entry->arguments : L"";
    length = wcslen(command) + 3;
    if (arguments[0]) length += 1 + wcslen(arguments);
    command_line = (wchar_t *)calloc(length, sizeof(wchar_t));
    if (!command_line) return NULL;
    swprintf(command_line, length, L"\"%ls\"%ls%ls", command,
             arguments[0] ? L" " : L"", arguments);
    return command_line;
}

bool launch_preparation_resolve_working_directory(
    const Entry *entry, const wchar_t *config_path,
    wchar_t *out_path, size_t out_count) {
    wchar_t config_directory[MAX_PATH];
    DWORD attributes;
    if (!entry || !entry->working_directory || !entry->working_directory[0] ||
        !config_path || !out_path || out_count == 0) {
        return false;
    }
    if (!PathIsRelativeW(entry->working_directory)) {
        if (wcscpy_s(out_path, out_count, entry->working_directory) != 0) {
            return false;
        }
    } else {
        if (wcscpy_s(config_directory, ARRAY_COUNT(config_directory),
                     config_path) != 0) {
            return false;
        }
        PathRemoveFileSpecW(config_directory);
        if (!config_directory[0]) {
            wcscpy_s(config_directory, ARRAY_COUNT(config_directory), L".");
        }
        if (!PathCombineW(out_path, config_directory,
                          entry->working_directory)) {
            return false;
        }
    }
    attributes = GetFileAttributesW(out_path);
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}
