#ifndef LAUNCHER_ENTRY_KIND_H
#define LAUNCHER_ENTRY_KIND_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>
#include "entry.h"

typedef enum {
    CARD_KIND_UNKNOWN = -1,
    CARD_KIND_NORMAL = 0,
    CARD_KIND_CPU,
    CARD_KIND_MEMORY,
    CARD_KIND_DISK,
    CARD_KIND_NETWORK,
    CARD_KIND_ETHERNET,
    CARD_KIND_WIFI_ACTIVITY,
    CARD_KIND_WEBSITE,
    CARD_KIND_PROCESS,
    CARD_KIND_STATUS,
    CARD_KIND_PING,
    CARD_KIND_GPU,
    CARD_KIND_BATTERY,
    CARD_KIND_WIFI,
    CARD_KIND_STORAGE,
    CARD_KIND_PROMPT,
    CARD_KIND_SPLIT,
    CARD_KIND_TOGGLE_PROCESS,
    CARD_KIND_SOUND
} CardKind;

typedef struct {
    CardKind kind;
    const wchar_t *label;
    const wchar_t *value;
} CardTypeDescriptor;

size_t card_type_count(void);
const CardTypeDescriptor *card_type_at(size_t index);
CardKind card_kind_from_value(const wchar_t *card_type);
bool card_type_is_known_special(const wchar_t *card_type);

bool card_type_is_live(const wchar_t *card_type);
bool entry_is_monitor(const Entry *entry);
bool entry_is_website(const Entry *entry);
bool entry_is_process(const Entry *entry);
bool entry_is_live_card(const Entry *entry);
bool entry_is_prompt(const Entry *entry);
bool entry_is_split(const Entry *entry);
bool entry_is_toggle_process(const Entry *entry);
bool entry_is_sound(const Entry *entry);

#endif
