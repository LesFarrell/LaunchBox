#include "entry_import.h"
#include "entry_category.h"

#include "../script_io.h"
#include "../script_store.h"
#include "../text/wide_string.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static bool title_from_path(const wchar_t *path, wchar_t *title, size_t count) {
    const wchar_t *base;
    const wchar_t *slash;
    const wchar_t *dot;
    size_t length;
    if (!path || !path[0] || !title || count == 0) return false;
    base = wcsrchr(path, L'\\');
    slash = wcsrchr(path, L'/');
    if (!base || (slash && slash > base)) base = slash;
    base = base ? base + 1 : path;
    dot = wcsrchr(base, L'.');
    length = dot ? (size_t)(dot - base) : wcslen(base);
    if (length == 0 || length >= count) return false;
    wmemcpy(title, base, length);
    title[length] = L'\0';
    return true;
}

static bool has_command(const EntryList *entries, const wchar_t *command) {
    int index;
    if (!entries) return false;
    for (index = 0; index < entries->count; ++index) {
        const wchar_t *existing = entries->items[index].command;
        if (existing && _wcsicmp(existing, command) == 0) return true;
    }
    return false;
}

static bool has_script(const EntryList *entries, const wchar_t *name) {
    int i;
    for (i = 0; entries && i < entries->count; ++i) {
        const wchar_t *file = entries->items[i].script_file;
        if (file && !_wcsicmp(file, name)) return true;
    }
    return false;
}

static bool replace_script(const wchar_t *directory, const wchar_t *target,
                           const wchar_t *source, wchar_t **lines, int count) {
    wchar_t temp[MAX_PATH];
    if (!GetTempFileNameW(directory, L"lbx", 0, temp)) return false;
    if ((source ? CopyFileW(source, temp, FALSE) :
                  write_script_file_lines(temp, lines, count)) &&
        MoveFileExW(temp, target, MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(temp);
    return false;
}

static bool initialize_entry(Entry *entry, const wchar_t *title,
                             const wchar_t *description, const wchar_t *command,
                             const wchar_t *script_file) {
    memset(entry, 0, sizeof(*entry));
    entry->sort_order = -1;
    entry->category = wide_string_duplicate(L"General");
    entry->title = wide_string_duplicate_or_empty(title);
    entry->description = wide_string_duplicate_or_empty(description);
    entry->command = wide_string_duplicate_or_empty(command);
    entry->arguments = wide_string_duplicate(L"");
    entry->working_directory = wide_string_duplicate(L"");
    entry->script_file = wide_string_duplicate_or_empty(script_file);
    entry->keep_open = true;
    if (!entry->category || !entry->title || !entry->description ||
        !entry->command || !entry->arguments || !entry->working_directory ||
        !entry->script_file) {
        free_entry(entry);
        return false;
    }
    return true;
}

static EntryImportResult build_executable(const EntryImportContext *context,
                                          const wchar_t *path, Entry *entry) {
    wchar_t title[MAX_PATH];
    if (has_command(context->existing_entries, path)) return ENTRY_IMPORT_DUPLICATE;
    if (!title_from_path(path, title, ARRAY_COUNT(title)) ||
        !initialize_entry(entry, title, L"", path, L"")) return ENTRY_IMPORT_FAILED;
    return ENTRY_IMPORT_OK;
}

static EntryImportResult prepare_script_target(const EntryImportContext *context,
                                               const wchar_t *title,
                                               wchar_t **out_filename,
                                               wchar_t *out_path,
                                               size_t out_path_count) {
    wchar_t *filename;
    if (!script_store_ensure_directory(context->scripts_directory)) {
        return ENTRY_IMPORT_FAILED;
    }
    filename = script_store_filename(title);
    if (!filename || !script_store_resolve_path(context->scripts_directory, filename,
                                                out_path, out_path_count)) {
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    *out_filename = filename;
    return ENTRY_IMPORT_OK;
}

static EntryImportResult build_powershell(const EntryImportContext *context,
                                          const wchar_t *path, Entry *entry) {
    wchar_t title[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    wchar_t *filename = NULL;
    EntryImportResult result;
    if (!title_from_path(path, title, ARRAY_COUNT(title))) return ENTRY_IMPORT_FAILED;
    result = prepare_script_target(context, title, &filename, full_path,
                                   ARRAY_COUNT(full_path));
    if (result != ENTRY_IMPORT_OK) return result;
    if (!replace_script(context->scripts_directory, full_path,
                        path, NULL, 0)) {
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    if (has_script(context->existing_entries, filename)) {
        free(filename);
        return ENTRY_IMPORT_UPDATED;
    }
    if (!initialize_entry(entry, title, L"", L"", filename)) {
        DeleteFileW(full_path);
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    free(filename);
    return ENTRY_IMPORT_OK;
}

static EntryImportResult build_batch(const EntryImportContext *context,
                                     const wchar_t *path, Entry *entry) {
    wchar_t title[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    wchar_t *filename = NULL;
    wchar_t **source_lines = NULL;
    wchar_t **powershell_lines = NULL;
    int source_count = 0;
    int powershell_count = 0;
    EntryImportResult result;

    if (!title_from_path(path, title, ARRAY_COUNT(title))) return ENTRY_IMPORT_FAILED;
    if (!read_script_file_lines(path, &source_lines, &source_count)) {
        return ENTRY_IMPORT_FAILED;
    }
    if (!convert_batch_to_powershell((const wchar_t **)source_lines, source_count,
                                     &powershell_lines, &powershell_count,
                                     context->report_error)) {
        free_script_lines(source_lines, source_count);
        return ENTRY_IMPORT_FAILED;
    }
    free_script_lines(source_lines, source_count);

    result = prepare_script_target(context, title, &filename, full_path,
                                   ARRAY_COUNT(full_path));
    if (result != ENTRY_IMPORT_OK) {
        free_script_lines(powershell_lines, powershell_count);
        return result;
    }
    if (!replace_script(context->scripts_directory, full_path,
                        NULL, powershell_lines, powershell_count)) {
        free(filename);
        free_script_lines(powershell_lines, powershell_count);
        return ENTRY_IMPORT_FAILED;
    }
    free_script_lines(powershell_lines, powershell_count);
    if (has_script(context->existing_entries, filename)) {
        free(filename);
        return ENTRY_IMPORT_UPDATED;
    }
    if (!initialize_entry(entry, title, L"Converted from batch file", L"", filename)) {
        DeleteFileW(full_path);
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    free(filename);
    return ENTRY_IMPORT_OK;
}

/* Python scripts live in the "python" subfolder of the scripts directory and
 * are launched with py.exe (.pyw with the windowless pythonw.exe); the entry
 * stores the relative path "python\<name>.py[w]" so the whole LaunchBox folder
 * stays relocatable. */
static EntryImportResult build_python(const EntryImportContext *context,
                                      const wchar_t *path,
                                      const wchar_t *extension, Entry *entry) {
    wchar_t title[MAX_PATH];
    wchar_t directory[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    wchar_t stored_name[MAX_PATH];
    wchar_t *filename = NULL;
    if (!title_from_path(path, title, ARRAY_COUNT(title))) return ENTRY_IMPORT_FAILED;
    if (!script_store_python_directory(context->scripts_directory,
                                       directory, ARRAY_COUNT(directory)) ||
        !script_store_ensure_directory(directory)) {
        return ENTRY_IMPORT_FAILED;
    }
    filename = script_store_python_filename(title, extension);
    if (!filename) return ENTRY_IMPORT_FAILED;
    if (swprintf_s(stored_name, ARRAY_COUNT(stored_name), L"python\\%ls",
                   filename) < 0 ||
        swprintf_s(full_path, ARRAY_COUNT(full_path), L"%ls\\%ls",
                   directory, filename) < 0) {
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    if (!replace_script(context->scripts_directory, full_path,
                        path, NULL, 0)) {
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    if (has_script(context->existing_entries, stored_name)) {
        free(filename);
        return ENTRY_IMPORT_UPDATED;
    }
    if (!initialize_entry(entry, title, L"", L"", stored_name)) {
        DeleteFileW(full_path);
        free(filename);
        return ENTRY_IMPORT_FAILED;
    }
    free(filename);
    return ENTRY_IMPORT_OK;
}

EntryImportResult entry_import_build(const EntryImportContext *context,
                                     const wchar_t *source_path,
                                     Entry *out_entry) {
    const wchar_t *extension;
    if (!context || !context->scripts_directory || !source_path || !out_entry) {
        return ENTRY_IMPORT_FAILED;
    }
    memset(out_entry, 0, sizeof(*out_entry));
    extension = wcsrchr(source_path, L'.');
    if (!extension) return ENTRY_IMPORT_UNSUPPORTED;
    if (_wcsicmp(extension, L".exe") == 0) {
        return build_executable(context, source_path, out_entry);
    }
    if (_wcsicmp(extension, L".ps1") == 0) {
        return build_powershell(context, source_path, out_entry);
    }
    if (_wcsicmp(extension, L".bat") == 0 || _wcsicmp(extension, L".cmd") == 0) {
        return build_batch(context, source_path, out_entry);
    }
    if (_wcsicmp(extension, L".py") == 0 || _wcsicmp(extension, L".pyw") == 0) {
        return build_python(context, source_path, extension, out_entry);
    }
    return ENTRY_IMPORT_UNSUPPORTED;
}
