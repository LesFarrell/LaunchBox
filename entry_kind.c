#include "entry_kind.h"

#include <wchar.h>

static bool card_type_equals(const Entry *entry, const wchar_t *expected) {
    return entry && entry->card_type && _wcsicmp(entry->card_type, expected) == 0;
}

bool card_type_is_live(const wchar_t *card_type) {
    return card_type && (_wcsicmp(card_type, L"ping") == 0 ||
                         _wcsicmp(card_type, L"battery") == 0 ||
                         _wcsicmp(card_type, L"wifi") == 0 ||
                         _wcsicmp(card_type, L"storage") == 0);
}

bool entry_is_monitor(const Entry *entry) {
    if (!entry || !entry->card_type || !entry->card_type[0]) return false;
    return _wcsicmp(entry->card_type, L"cpu") == 0 ||
           _wcsicmp(entry->card_type, L"memory") == 0 ||
           _wcsicmp(entry->card_type, L"disk") == 0 ||
           _wcsicmp(entry->card_type, L"network") == 0 ||
           _wcsicmp(entry->card_type, L"ethernet") == 0 ||
           _wcsicmp(entry->card_type, L"wifi-activity") == 0 ||
           _wcsicmp(entry->card_type, L"gpu") == 0 ||
           _wcsicmp(entry->card_type, L"status") == 0;
}

bool entry_is_website(const Entry *entry) { return card_type_equals(entry, L"website"); }
bool entry_is_process(const Entry *entry) { return card_type_equals(entry, L"process"); }
bool entry_is_live_card(const Entry *entry) {
    return entry && card_type_is_live(entry->card_type);
}
bool entry_is_prompt(const Entry *entry) { return card_type_equals(entry, L"prompt"); }
bool entry_is_split(const Entry *entry) { return card_type_equals(entry, L"split"); }
bool entry_is_toggle_process(const Entry *entry) {
    return card_type_equals(entry, L"toggle-process");
}
bool entry_is_sound(const Entry *entry) { return card_type_equals(entry, L"sound"); }
