#include "window_state.h"

#include <assert.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    wchar_t temp_directory[MAX_PATH];
    wchar_t path[MAX_PATH];
    COLORREF color = 0;
    HANDLE file;
    unsigned char bom[2] = {0};
    DWORD bytes_read = 0;

    assert(GetTempPathW(ARRAY_COUNT(temp_directory), temp_directory) > 0);
    assert(GetTempFileNameW(temp_directory, L"lbx", 0, path) != 0);
    assert(window_state_prepare_file(path));

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    assert(file != INVALID_HANDLE_VALUE);
    assert(ReadFile(file, bom, sizeof(bom), &bytes_read, NULL));
    assert(CloseHandle(file));
    assert(bytes_read == 2 && bom[0] == 0xFF && bom[1] == 0xFE);

    window_state_save_window_size(path, 1280, 720);
    window_state_save_category_font_height(path, 17);
    window_state_save_sounds_muted(path, true);
    window_state_save_category_collapsed(path, L"Tools", true);
    window_state_save_category_order(path, L"Tools", 3);
    window_state_save_category_color(path, L"Tools", true, RGB(0x12, 0x34, 0x56));

    assert(window_state_load_window_width(path, 1) == 1280);
    assert(window_state_load_window_height(path, 1) == 720);
    assert(window_state_load_category_font_height(path, 1) == 17);
    assert(window_state_load_sounds_muted(path));
    assert(window_state_load_category_collapsed(path, L"Tools", false));
    assert(window_state_load_category_order(path, L"Tools") == 3);
    assert(window_state_load_category_color(path, L"Tools", &color));
    assert(color == RGB(0x12, 0x34, 0x56));

    window_state_save_category_color(path, L"Tools", false, 0);
    assert(!window_state_load_category_color(path, L"Tools", &color));
    assert(!window_state_load_category_collapsed(path, L"Missing", false));
    assert(window_state_load_category_order(path, L"Missing") == -1);

    assert(DeleteFileW(path));
    return 0;
}
