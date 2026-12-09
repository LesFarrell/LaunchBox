#include "entry_kind.h"

#include <wchar.h>

enum {
    CARD_FLAG_MONITOR = 1,
    CARD_FLAG_LIVE = 2
};

typedef struct {
    CardTypeDescriptor descriptor;
    unsigned flags;
} CardTypeRecord;

static const CardTypeRecord card_types[] = {
    { { CARD_KIND_NORMAL, L"Normal", L"" }, 0 },
    { { CARD_KIND_CPU, L"CPU Monitor", L"cpu" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_MEMORY, L"Memory Monitor", L"memory" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_DISK, L"Disk Monitor", L"disk" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_NETWORK, L"Network Monitor", L"network" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_ETHERNET, L"Ethernet Activity", L"ethernet" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_WIFI_ACTIVITY, L"Wi-Fi Activity", L"wifi-activity" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_WEBSITE, L"Website Monitor (30s)", L"website" }, 0 },
    { { CARD_KIND_PROCESS, L"Application Monitor", L"process" }, 0 },
    { { CARD_KIND_STATUS, L"General Status", L"status" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_PING, L"Ping Monitor (30s)", L"ping" }, CARD_FLAG_LIVE },
    { { CARD_KIND_GPU, L"GPU Monitor", L"gpu" }, CARD_FLAG_MONITOR },
    { { CARD_KIND_BATTERY, L"Battery Status", L"battery" }, CARD_FLAG_LIVE },
    { { CARD_KIND_WIFI, L"Wi-Fi Status", L"wifi" }, CARD_FLAG_LIVE },
    { { CARD_KIND_STORAGE, L"Storage Free", L"storage" }, CARD_FLAG_LIVE },
    { { CARD_KIND_PROMPT, L"Prompt Action", L"prompt" }, 0 },
    { { CARD_KIND_SPLIT, L"Split Action", L"split" }, 0 },
    { { CARD_KIND_TOGGLE_PROCESS, L"Application Toggle", L"toggle-process" }, 0 },
    { { CARD_KIND_SOUND, L"Sound Only", L"sound" }, 0 }
};

size_t card_type_count(void) {
    return sizeof(card_types) / sizeof(card_types[0]);
}

const CardTypeDescriptor *card_type_at(size_t index) {
    if (index >= card_type_count()) return NULL;
    return &card_types[index].descriptor;
}

static const CardTypeRecord *find_card_type(const wchar_t *card_type) {
    size_t i;
    const wchar_t *value = card_type ? card_type : L"";
    for (i = 0; i < card_type_count(); ++i) {
        if (_wcsicmp(value, card_types[i].descriptor.value) == 0) return &card_types[i];
    }
    return NULL;
}

CardKind card_kind_from_value(const wchar_t *card_type) {
    const CardTypeRecord *record = find_card_type(card_type);
    return record ? record->descriptor.kind : CARD_KIND_UNKNOWN;
}

bool card_type_is_known_special(const wchar_t *card_type) {
    CardKind kind = card_kind_from_value(card_type);
    return kind != CARD_KIND_UNKNOWN && kind != CARD_KIND_NORMAL;
}

static CardKind entry_kind(const Entry *entry) {
    return entry ? card_kind_from_value(entry->card_type) : CARD_KIND_UNKNOWN;
}

bool card_type_is_live(const wchar_t *card_type) {
    const CardTypeRecord *record = find_card_type(card_type);
    return record && (record->flags & CARD_FLAG_LIVE) != 0;
}

bool entry_is_monitor(const Entry *entry) {
    const CardTypeRecord *record = entry ? find_card_type(entry->card_type) : NULL;
    return record && (record->flags & CARD_FLAG_MONITOR) != 0;
}

bool entry_is_website(const Entry *entry) { return entry_kind(entry) == CARD_KIND_WEBSITE; }
bool entry_is_process(const Entry *entry) { return entry_kind(entry) == CARD_KIND_PROCESS; }
bool entry_is_live_card(const Entry *entry) {
    return entry && card_type_is_live(entry->card_type);
}
bool entry_is_prompt(const Entry *entry) { return entry_kind(entry) == CARD_KIND_PROMPT; }
bool entry_is_split(const Entry *entry) { return entry_kind(entry) == CARD_KIND_SPLIT; }
bool entry_is_toggle_process(const Entry *entry) {
    return entry_kind(entry) == CARD_KIND_TOGGLE_PROCESS;
}
bool entry_is_sound(const Entry *entry) { return entry_kind(entry) == CARD_KIND_SOUND; }
