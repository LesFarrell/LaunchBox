#ifndef LAUNCHER_RUNTIME_CARD_SOUND_H
#define LAUNCHER_RUNTIME_CARD_SOUND_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

#include "../entry.h"

bool card_sound_resolve_path(const wchar_t *config_path,
                             const wchar_t *sound_path,
                             wchar_t *out_path, size_t out_count);
void card_sound_play(const wchar_t *config_path, bool muted,
                     const wchar_t *sound_path);
void card_sound_play_result(const wchar_t *config_path, bool muted,
                            const Entry *entry, bool succeeded);

#endif
