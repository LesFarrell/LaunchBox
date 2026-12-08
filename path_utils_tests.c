#include "path_utils.h"

#include <stdio.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    wchar_t path[260];
    build_default_config_path(path, ARRAY_COUNT(path), L"C:\\Apps\\Launcher\\launchbox.exe");
    if (wcscmp(path, L"C:\\Apps\\Launcher\\launchbox.json") != 0) return 1;
    build_window_state_path(path, ARRAY_COUNT(path), L"C:\\Apps\\Launcher\\launchbox.exe");
    if (wcscmp(path, L"C:\\Apps\\Launcher\\launchbox_window.ini") != 0) return 1;
    build_scripts_dir_path(path, ARRAY_COUNT(path), L"D:\\Config\\launchbox.json");
    if (wcscmp(path, L"D:\\Config\\scripts") != 0) return 1;
    puts("Path utility tests passed");
    return 0;
}
