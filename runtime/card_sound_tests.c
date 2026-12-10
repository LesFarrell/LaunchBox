#include "card_sound.h"

#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <wchar.h>

int main(void) {
    wchar_t path[MAX_PATH];
    wchar_t short_path[4];

    assert(card_sound_resolve_path(L"C:\\Launcher\\launchbox.json",
                                   L"sounds\\done.wav", path, ARRAYSIZE(path)));
    assert(wcscmp(path, L"C:\\Launcher\\sounds\\done.wav") == 0);

    assert(card_sound_resolve_path(L"C:\\Launcher\\launchbox.json",
                                   L"D:\\Audio\\done.wav", path, ARRAYSIZE(path)));
    assert(wcscmp(path, L"D:\\Audio\\done.wav") == 0);

    assert(!card_sound_resolve_path(NULL, L"sounds\\done.wav",
                                    path, ARRAYSIZE(path)));
    assert(!card_sound_resolve_path(L"C:\\Launcher\\launchbox.json",
                                    L"", path, ARRAYSIZE(path)));
    assert(!card_sound_resolve_path(L"C:\\Launcher\\launchbox.json",
                                    L"sounds\\done.wav", short_path,
                                    ARRAYSIZE(short_path)));

    puts("card_sound_tests: all tests passed");
    return 0;
}
