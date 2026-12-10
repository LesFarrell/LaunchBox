#include "entry_import.h"

#include "../script_io.h"
#include "../script_store.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static wchar_t *duplicate_text(const wchar_t *text) {
    size_t length;
    wchar_t *copy;
    if (!text) text = L"";
    length = wcslen(text);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, text, (length + 1) * sizeof(wchar_t));
    return copy;
}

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

static bool has_title(const EntryList *entries, const wchar_t *title,
                      const wchar_t *category) {
    int index;
    if (!entries) return false;
    for (index = 0; index < entries->count; ++index) {
        const Entry *entry = &entries->items[index];
        if (entry->title && _wcsicmp(entry->title, title) == 0 &&
            _wcsicmp(entry_category_name(entry), category) == 0) return true;
    }
    return false;
}

static bool initialize_entry(Entry *entry, const wchar_t *title,
                             const wchar_t *description, const wchar_t *command,
                             const wchar_t *script_file) {
    memset(entry, 0, sizeof(*entry));
    entry->sort_order = -1;
    entry->category = duplicate_text(L"General");
    entry->title = duplicate_text(title);
    entry->description = duplicate_text(description);
    entry->command = duplicate_text(command);
    entry->arguments = duplicate_text(L"");
    entry->working_directory = duplicate_text(L"");
    entry->script_file = duplicate_text(script_file);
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
    if (has_title(context->existing_entries, title, L"General")) {
        return ENTRY_IMPORT_DUPLICATE;
    }
    if (!script_store_ensure_directory(context->scripts_directory)) {
        return ENTRY_IMPORT_FAILED;
    }
    filename = script_store_unique_filename(context->scripts_directory, title);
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
    if (!CopyFileW(path, full_path, FALSE) ||
        !initialize_entry(entry, title, L"", L"", filename)) {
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
    if (has_title(context->existing_entries, title, L"General")) {
        return ENTRY_IMPORT_DUPLICATE;
    }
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
    if (!write_script_file_lines(full_path, powershell_lines, powershell_count) ||
        !initialize_entry(entry, title, L"Converted from batch file", L"", filename)) {
        DeleteFileW(full_path);
        free(filename);
        free_script_lines(powershell_lines, powershell_count);
        return ENTRY_IMPORT_FAILED;
    }
    free(filename);
    free_script_lines(powershell_lines, powershell_count);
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
    return ENTRY_IMPORT_UNSUPPORTED;
}
