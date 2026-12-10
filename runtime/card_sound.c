#include "card_sound.h"

#include <windows.h>
#include <mmsystem.h>
#include <shlwapi.h>

static bool card_sound_copy_path(wchar_t *destination, size_t destination_count,
                                 const wchar_t *source) {
    if (!destination || destination_count == 0 || !source ||
        wcslen(source) >= destination_count) {
        return false;
    }
    return wcscpy_s(destination, destination_count, source) == 0;
}

bool card_sound_resolve_path(const wchar_t *config_path,
                             const wchar_t *sound_path,
                             wchar_t *out_path, size_t out_count) {
    wchar_t config_directory[MAX_PATH];
    wchar_t resolved[MAX_PATH];
    if (!sound_path || !sound_path[0] || !out_path || out_count == 0) {
        return false;
    }
    if (!PathIsRelativeW(sound_path)) {
        return card_sound_copy_path(out_path, out_count, sound_path);
    }
    if (!config_path || !config_path[0] ||
        wcscpy_s(config_directory, ARRAYSIZE(config_directory), config_path) != 0) {
        return false;
    }
    PathRemoveFileSpecW(config_directory);
    if (!PathCombineW(resolved, config_directory, sound_path)) return false;
    return card_sound_copy_path(out_path, out_count, resolved);
}

void card_sound_play(const wchar_t *config_path, bool muted,
                     const wchar_t *sound_path) {
    wchar_t resolved[MAX_PATH];
    if (muted || !card_sound_resolve_path(config_path, sound_path,
                                          resolved, ARRAYSIZE(resolved))) {
        return;
    }
    PlaySoundW(resolved, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

void card_sound_play_result(const wchar_t *config_path, bool muted,
                            const Entry *entry, bool succeeded) {
    if (!entry) return;
    card_sound_play(config_path, muted,
                    succeeded ? entry->success_sound : entry->failure_sound);
}
