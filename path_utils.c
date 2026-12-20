#include "path_utils.h"

#include <windows.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static void build_sibling_path(wchar_t *path, size_t count, const wchar_t *source_path,
                               const wchar_t *leaf_name) {
    wchar_t directory[MAX_PATH];
    if (wcscpy_s(directory, ARRAY_COUNT(directory), source_path ? source_path : L"") != 0) {
        path[0] = L'\0';
        return;
    }
    PathRemoveFileSpecW(directory);
    if (directory[0] == L'\0') {
        swprintf_s(path, count, L"%ls", leaf_name);
    } else {
        swprintf_s(path, count, L"%ls\\%ls", directory, leaf_name);
    }
}

void build_default_config_path(wchar_t *path, size_t count, const wchar_t *exe_path) {
    build_sibling_path(path, count, exe_path, L"launchbox.json");
}

void build_window_state_path(wchar_t *path, size_t count, const wchar_t *exe_path) {
    build_sibling_path(path, count, exe_path, L"launchbox_window.ini");
}

void build_scripts_dir_path(wchar_t *path, size_t count, const wchar_t *config_path) {
    build_sibling_path(path, count, config_path, L"scripts");
}
