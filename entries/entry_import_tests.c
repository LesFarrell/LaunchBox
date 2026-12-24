#include "entry_import.h"

#include "../script_io.h"
#include "../script_store.h"

#include <assert.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void ignore_conversion_error(const wchar_t *title, const wchar_t *message) {
    (void)title;
    (void)message;
}

int main(void) {
    wchar_t temp_directory[MAX_PATH];
    wchar_t root[MAX_PATH];
    wchar_t scripts_directory[MAX_PATH];
    wchar_t powershell_source[MAX_PATH];
    wchar_t batch_source[MAX_PATH];
    wchar_t python_source[MAX_PATH];
    wchar_t pythonw_source[MAX_PATH];
    wchar_t stored_powershell[MAX_PATH];
    wchar_t stored_batch[MAX_PATH];
    wchar_t stored_python[MAX_PATH];
    wchar_t stored_pythonw[MAX_PATH];
    wchar_t python_directory[MAX_PATH];
    wchar_t *powershell_lines[2] = {L"Write-Host 'caf\x00E9'", L"Get-Date"};
    wchar_t *batch_lines[2] = {L"@echo off", L"echo Hello"};
    wchar_t *python_lines[2] = {L"print('caf\x00E9')", L"# done"};
    wchar_t **loaded_lines = NULL;
    int loaded_count = 0;
    EntryList existing = {0};
    Entry entry = {0};
    Entry duplicate = {0};
    EntryImportContext context = {&existing, scripts_directory,
                                  ignore_conversion_error};

    assert(GetTempPathW(ARRAY_COUNT(temp_directory), temp_directory) > 0);
    assert(GetTempFileNameW(temp_directory, L"lbx", 0, root) != 0);
    assert(DeleteFileW(root));
    assert(CreateDirectoryW(root, NULL));
    assert(swprintf_s(scripts_directory, ARRAY_COUNT(scripts_directory),
                      L"%ls\\scripts", root) >= 0);
    assert(swprintf_s(powershell_source, ARRAY_COUNT(powershell_source),
                      L"%ls\\sample.ps1", root) >= 0);
    assert(swprintf_s(batch_source, ARRAY_COUNT(batch_source),
                      L"%ls\\convert.cmd", root) >= 0);
    assert(swprintf_s(python_source, ARRAY_COUNT(python_source),
                      L"%ls\\hello.py", root) >= 0);
    assert(write_script_file_lines(powershell_source, powershell_lines, 2));
    assert(write_script_file_lines(batch_source, batch_lines, 2));
    assert(write_script_file_lines(python_source, python_lines, 2));

    assert(entry_import_build(&context, L"C:\\Tools\\Thing.exe", &entry) ==
           ENTRY_IMPORT_OK);
    assert(wcscmp(entry.title, L"Thing") == 0);
    assert(wcscmp(entry.command, L"C:\\Tools\\Thing.exe") == 0);
    assert(entry_list_append(&existing, &entry));
    assert(entry_import_build(&context, L"c:\\tools\\thing.exe", &duplicate) ==
           ENTRY_IMPORT_DUPLICATE);

    assert(entry_import_build(&context, powershell_source, &entry) == ENTRY_IMPORT_OK);
    assert(wcscmp(entry.title, L"sample") == 0 && entry.script_file[0]);
    assert(script_store_resolve_path(scripts_directory, entry.script_file,
                                     stored_powershell, ARRAY_COUNT(stored_powershell)));
    assert(read_script_file_lines(stored_powershell, &loaded_lines, &loaded_count));
    assert(loaded_count == 2 && wcscmp(loaded_lines[0], powershell_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);
    loaded_lines = NULL;
    loaded_count = 0;
    assert(entry_list_append(&existing, &entry));
    powershell_lines[0] = L"Write-Host 'updated'";
    assert(write_script_file_lines(powershell_source, powershell_lines, 2));
    assert(entry_import_build(&context, powershell_source, &entry) == ENTRY_IMPORT_UPDATED);
    assert(read_script_file_lines(stored_powershell, &loaded_lines, &loaded_count));
    assert(wcscmp(loaded_lines[0], powershell_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);

    assert(entry_import_build(&context, batch_source, &entry) == ENTRY_IMPORT_OK);
    assert(wcscmp(entry.description, L"Converted from batch file") == 0);
    assert(script_store_resolve_path(scripts_directory, entry.script_file,
                                     stored_batch, ARRAY_COUNT(stored_batch)));
    assert(read_script_file_lines(stored_batch, &loaded_lines, &loaded_count));
    assert(loaded_count == 1 && wcscmp(loaded_lines[0], L"Write-Host \"Hello\"") == 0);
    free_script_lines(loaded_lines, loaded_count);
    loaded_lines = NULL;
    loaded_count = 0;
    assert(entry_list_append(&existing, &entry));
    batch_lines[1] = L"echo Updated";
    assert(write_script_file_lines(batch_source, batch_lines, 2));
    assert(entry_import_build(&context, batch_source, &entry) == ENTRY_IMPORT_UPDATED);
    assert(read_script_file_lines(stored_batch, &loaded_lines, &loaded_count));
    assert(loaded_count == 1 && wcscmp(loaded_lines[0], L"Write-Host \"Updated\"") == 0);
    free_script_lines(loaded_lines, loaded_count);

    assert(DeleteFileW(batch_source));
    assert(swprintf_s(batch_source, ARRAY_COUNT(batch_source),
                      L"%ls\\convert.bat", root) >= 0);
    batch_lines[1] = L"echo Batch";
    assert(write_script_file_lines(batch_source, batch_lines, 2));
    assert(entry_import_build(&context, batch_source, &entry) == ENTRY_IMPORT_UPDATED);
    assert(read_script_file_lines(stored_batch, &loaded_lines, &loaded_count));
    assert(loaded_count == 1 && wcscmp(loaded_lines[0], L"Write-Host \"Batch\"") == 0);
    free_script_lines(loaded_lines, loaded_count);

    assert(entry_import_build(&context, python_source, &entry) == ENTRY_IMPORT_OK);
    assert(wcscmp(entry.title, L"hello") == 0);
    assert(wcscmp(entry.script_file, L"python\\hello.py") == 0);
    assert(script_store_resolve_path(scripts_directory, entry.script_file,
                                     stored_python, ARRAY_COUNT(stored_python)));
    assert(read_script_file_lines(stored_python, &loaded_lines, &loaded_count));
    assert(loaded_count == 2 && wcscmp(loaded_lines[0], python_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);
    loaded_lines = NULL;
    loaded_count = 0;
    assert(entry_list_append(&existing, &entry));
    python_lines[0] = L"print('updated')";
    assert(write_script_file_lines(python_source, python_lines, 2));
    assert(entry_import_build(&context, python_source, &entry) == ENTRY_IMPORT_UPDATED);
    assert(read_script_file_lines(stored_python, &loaded_lines, &loaded_count));
    assert(loaded_count == 2 && wcscmp(loaded_lines[0], python_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);

    assert(swprintf_s(pythonw_source, ARRAY_COUNT(pythonw_source),
                      L"%ls\\gui_app.pyw", root) >= 0);
    assert(write_script_file_lines(pythonw_source, python_lines, 2));
    assert(entry_import_build(&context, pythonw_source, &entry) == ENTRY_IMPORT_OK);
    assert(wcscmp(entry.title, L"gui_app") == 0);
    assert(wcscmp(entry.script_file, L"python\\gui_app.pyw") == 0);
    assert(script_store_resolve_path(scripts_directory, entry.script_file,
                                     stored_pythonw, ARRAY_COUNT(stored_pythonw)));
    assert(read_script_file_lines(stored_pythonw, &loaded_lines, &loaded_count));
    assert(loaded_count == 2 && wcscmp(loaded_lines[0], python_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);
    loaded_lines = NULL;
    loaded_count = 0;
    assert(entry_list_append(&existing, &entry));
    python_lines[0] = L"print('pyw updated')";
    assert(write_script_file_lines(pythonw_source, python_lines, 2));
    assert(entry_import_build(&context, pythonw_source, &entry) == ENTRY_IMPORT_UPDATED);
    assert(read_script_file_lines(stored_pythonw, &loaded_lines, &loaded_count));
    assert(loaded_count == 2 && wcscmp(loaded_lines[0], python_lines[0]) == 0);
    free_script_lines(loaded_lines, loaded_count);

    assert(entry_import_build(&context, L"ignored.txt", &entry) ==
           ENTRY_IMPORT_UNSUPPORTED);

    free_entry(&entry);
    free_entry(&duplicate);
    free_entries(&existing);
    assert(DeleteFileW(stored_powershell));
    assert(DeleteFileW(stored_batch));
    assert(DeleteFileW(stored_python));
    assert(DeleteFileW(stored_pythonw));
    assert(DeleteFileW(powershell_source));
    assert(DeleteFileW(batch_source));
    assert(DeleteFileW(python_source));
    assert(DeleteFileW(pythonw_source));
    assert(script_store_python_directory(scripts_directory, python_directory,
                                         ARRAY_COUNT(python_directory)));
    assert(RemoveDirectoryW(python_directory));
    assert(RemoveDirectoryW(scripts_directory));
    assert(RemoveDirectoryW(root));
    return 0;
}
