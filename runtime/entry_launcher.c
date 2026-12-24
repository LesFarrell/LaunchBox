#include "entry_launcher.h"

#include "card_sound.h"
#include "elevated_script_pipe.h"
#include "launch_preparation.h"
#include "../script_io.h"
#include "../script_store.h"
#include "../text/wide_string.h"

#include <shellapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef struct {
    Entry entry;
    HWND owner;
    wchar_t config_path[MAX_PATH];
    wchar_t scripts_directory[MAX_PATH];
    bool sounds_muted;
    EntryLaunchEventCallback event_callback;
    void *event_context;
} EntryLaunchJob;

static void entry_launch_job_free(EntryLaunchJob *job) {
    if (!job) return;
    free_entry(&job->entry);
    free(job);
}

static void entry_launch_job_notify(EntryLaunchJob *job,
                                    EntryLaunchEvent event) {
    if (job->event_callback) {
        job->event_callback(job->event_context, event, &job->entry);
    }
}

static BOOL entry_launcher_shell_execute(EntryLaunchJob *job,
                                         const wchar_t *file,
                                         const wchar_t *parameters,
                                         const wchar_t *working_directory,
                                         PROCESS_INFORMATION *process_info,
                                         bool *launch_cancelled) {
    SHELLEXECUTEINFOW execute_info;
    memset(&execute_info, 0, sizeof(execute_info));
    execute_info.cbSize = sizeof(execute_info);
    execute_info.fMask = SEE_MASK_NOCLOSEPROCESS;
    execute_info.hwnd = job->owner;
    execute_info.lpVerb = job->entry.elevated ? L"runas" : L"open";
    execute_info.lpFile = file;
    execute_info.lpParameters = parameters;
    execute_info.lpDirectory = working_directory;
    execute_info.nShow = job->entry.run_hidden ? SW_HIDE : SW_SHOWNORMAL;
    if (!ShellExecuteExW(&execute_info)) {
        if (launch_cancelled) {
            *launch_cancelled = GetLastError() == ERROR_CANCELLED;
        }
        return FALSE;
    }
    if (process_info) process_info->hProcess = execute_info.hProcess;
    return TRUE;
}

/* Extension of the script's file name only — dots earlier in the relative
 * path (e.g. "tools\v1.0\run") must not be mistaken for the extension. */
static const wchar_t *entry_script_extension(const Entry *entry) {
    const wchar_t *separator;
    const wchar_t *dot;
    if (!entry || !entry->script_file || !entry->script_file[0]) return NULL;
    separator = wcsrchr(entry->script_file, L'\\');
    dot = wcsrchr(separator ? separator + 1 : entry->script_file, L'.');
    return dot;
}

static bool entry_script_is_python(const Entry *entry) {
    const wchar_t *ext = entry_script_extension(entry);
    return ext != NULL &&
        (_wcsicmp(ext, L".py") == 0 || _wcsicmp(ext, L".pyw") == 0);
}

/* .pyw scripts run windowless through pythonw.exe, the way Windows opens
 * them on double-click. */
static bool entry_script_is_pythonw(const Entry *entry) {
    const wchar_t *ext = entry_script_extension(entry);
    return ext != NULL && _wcsicmp(ext, L".pyw") == 0;
}

static DWORD WINAPI entry_launcher_thread_proc(LPVOID parameter) {
    EntryLaunchJob *job = (EntryLaunchJob *)parameter;
    Entry *entry = &job->entry;
    STARTUPINFOW startup_info;
    PROCESS_INFORMATION process_info;
    wchar_t *command_line = NULL;
    wchar_t *script_path = NULL;
    wchar_t *script_text = NULL;
    wchar_t *powershell_arguments = NULL;
    HANDLE script_pipe = INVALID_HANDLE_VALUE;
    wchar_t pipe_name[64];
    DWORD creation_flags = entry->run_hidden
        ? CREATE_NO_WINDOW | DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP
        : CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP;
    BOOL succeeded = FALSE;
    bool launch_cancelled = false;
    bool script_is_temporary = false;
    bool has_script = entry->script_count > 0 ||
                      (entry->script_file && entry->script_file[0]);
    bool python_script = has_script && entry_script_is_python(entry);
    wchar_t working_directory_buffer[MAX_PATH];
    const wchar_t *working_directory =
        launch_preparation_resolve_working_directory(
            entry, job->config_path, working_directory_buffer,
            ARRAYSIZE(working_directory_buffer))
        ? working_directory_buffer : NULL;

    memset(&startup_info, 0, sizeof(startup_info));
    memset(&process_info, 0, sizeof(process_info));
    startup_info.cb = sizeof(startup_info);
    entry_launch_job_notify(job, ENTRY_LAUNCH_STARTED);

    if (has_script && !python_script) {
        if (entry->elevated) {
            script_text = launch_preparation_load_script_text(
                entry, job->scripts_directory);
            if (!script_text) goto cleanup;
            script_pipe = elevated_script_pipe_create(
                pipe_name, ARRAYSIZE(pipe_name));
            if (script_pipe == INVALID_HANDLE_VALUE) goto cleanup;
            powershell_arguments = elevated_script_pipe_build_arguments(
                entry, pipe_name);
        } else {
            if (entry->script_count > 0) {
                script_path = write_script_temp_file_lines(
                    entry->script_lines, entry->script_count);
                script_is_temporary = true;
            } else {
                wchar_t full_path[MAX_PATH];
                if (script_store_resolve_path(
                        job->scripts_directory, entry->script_file,
                        full_path, ARRAYSIZE(full_path))) {
                    script_path = wide_string_duplicate(full_path);
                }
            }
            if (!script_path) goto cleanup;
            powershell_arguments = launch_preparation_build_powershell_arguments(
                entry, script_path);
        }
        if (!powershell_arguments) goto cleanup;
    }

    if (entry->elevated && python_script) {
        /* Elevation goes through ShellExecute's runas verb. The python
         * invocation is passed straight through; no script pipe is needed
         * because the script file already lives in the scripts folder. */
        wchar_t full_path[MAX_PATH];
        wchar_t parameters[MAX_PATH + 32];
        bool windowless = entry_script_is_pythonw(entry);
        const wchar_t *interpreter = windowless ? L"pythonw.exe" : L"py.exe";
        if (!script_store_resolve_path(job->scripts_directory, entry->script_file,
                                       full_path, ARRAYSIZE(full_path))) goto cleanup;
        if (!windowless && !entry->run_hidden && entry->keep_open) {
            swprintf(parameters, ARRAYSIZE(parameters), L"/k py.exe \"%ls\"",
                     full_path);
            succeeded = entry_launcher_shell_execute(
                job, L"cmd.exe", parameters, working_directory,
                &process_info, &launch_cancelled);
        } else {
            swprintf(parameters, ARRAYSIZE(parameters), L"\"%ls\"", full_path);
            succeeded = entry_launcher_shell_execute(
                job, interpreter, parameters, working_directory,
                &process_info, &launch_cancelled);
        }
    } else if (entry->elevated) {
        const wchar_t *file = has_script
            ? L"powershell.exe" : (entry->command ? entry->command : L"");
        const wchar_t *parameters = has_script
            ? powershell_arguments
            : ((entry->arguments && entry->arguments[0])
                ? entry->arguments : NULL);
        succeeded = entry_launcher_shell_execute(
            job, file, parameters, working_directory,
            &process_info, &launch_cancelled);
        if (succeeded && has_script &&
            !elevated_script_pipe_send(script_pipe, process_info.hProcess,
                                       script_text)) {
            succeeded = FALSE;
        }
    } else if (has_script && python_script) {
        wchar_t full_path[MAX_PATH];
        wchar_t *python_command;
        if (!script_store_resolve_path(job->scripts_directory, entry->script_file,
                                       full_path, ARRAYSIZE(full_path))) goto cleanup;
        python_command = launch_preparation_build_python_command_line(
            entry, full_path);
        if (!python_command) goto cleanup;
        succeeded = CreateProcessW(
            NULL, python_command, NULL, NULL, FALSE, creation_flags,
            NULL, working_directory, &startup_info, &process_info);
        free(python_command);
    } else if (has_script) {
        size_t needed = wcslen(L"powershell.exe ") +
                        wcslen(powershell_arguments) + 4;
        wchar_t *powershell_command =
            (wchar_t *)calloc(needed, sizeof(wchar_t));
        if (!powershell_command) goto cleanup;
        swprintf(powershell_command, needed, L"powershell.exe %ls",
                 powershell_arguments);
        succeeded = CreateProcessW(
            NULL, powershell_command, NULL, NULL, FALSE, creation_flags,
            NULL, working_directory, &startup_info, &process_info);
        free(powershell_command);
    } else {
        command_line = launch_preparation_build_command_line(entry);
        if (!command_line) goto cleanup;
        succeeded = CreateProcessW(
            NULL, command_line, NULL, NULL, FALSE, creation_flags,
            NULL, working_directory, &startup_info, &process_info);
        if (!succeeded) {
            const wchar_t *file = entry->command ? entry->command : L"";
            const wchar_t *parameters =
                entry->arguments && entry->arguments[0]
                ? entry->arguments : NULL;
            succeeded = entry_launcher_shell_execute(
                job, file, parameters, working_directory,
                &process_info, &launch_cancelled);
        }
    }

cleanup:
    if (succeeded) {
        card_sound_play_result(job->config_path, job->sounds_muted,
                               entry, true);
    } else if (!launch_cancelled) {
        card_sound_play_result(job->config_path, job->sounds_muted,
                               entry, false);
        entry_launch_job_notify(job, ENTRY_LAUNCH_FAILED);
    }
    if (process_info.hProcess) {
        WaitForSingleObject(process_info.hProcess, INFINITE);
    }
    if (script_pipe != INVALID_HANDLE_VALUE) CloseHandle(script_pipe);
    if (script_path && script_is_temporary) DeleteFileW(script_path);
    if (process_info.hProcess) CloseHandle(process_info.hProcess);
    if (process_info.hThread) CloseHandle(process_info.hThread);
    entry_launch_job_notify(job, ENTRY_LAUNCH_ENDED);
    free(command_line);
    free(script_path);
    free(script_text);
    free(powershell_arguments);
    entry_launch_job_free(job);
    return 0;
}

bool entry_launcher_start(const EntryLauncherOptions *options,
                          const Entry *entry) {
    EntryLaunchJob *job;
    HANDLE thread;
    if (!options || !entry) return false;
    job = (EntryLaunchJob *)calloc(1, sizeof(*job));
    if (!job) return false;
    if (!entry_clone(&job->entry, entry) ||
        wcscpy_s(job->config_path, ARRAYSIZE(job->config_path),
                 options->config_path ? options->config_path : L"") != 0 ||
        wcscpy_s(job->scripts_directory, ARRAYSIZE(job->scripts_directory),
                 options->scripts_directory
                    ? options->scripts_directory : L"") != 0) {
        entry_launch_job_free(job);
        return false;
    }
    job->owner = options->owner;
    job->sounds_muted = options->sounds_muted;
    job->event_callback = options->event_callback;
    job->event_context = options->event_context;
    thread = CreateThread(NULL, 0, entry_launcher_thread_proc, job, 0, NULL);
    if (!thread) {
        entry_launch_job_free(job);
        return false;
    }
    CloseHandle(thread);
    return true;
}
