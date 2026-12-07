#include "entry_kind.h"

#include <stdio.h>

int main(void) {
    Entry entry = {0};
    entry.card_type = L"CPU";
    if (!entry_is_monitor(&entry) || entry_is_live_card(&entry)) return 1;
    entry.card_type = L"ethernet";
    if (!entry_is_monitor(&entry) || entry_is_live_card(&entry)) return 1;
    entry.card_type = L"wifi-activity";
    if (!entry_is_monitor(&entry) || entry_is_live_card(&entry)) return 1;
    entry.card_type = L"ping";
    if (!entry_is_live_card(&entry) || !card_type_is_live(L"PING")) return 1;
    entry.card_type = L"events";
    if (entry_is_live_card(&entry) || card_type_is_live(L"events")) return 1;
    entry.card_type = L"toggle-process";
    if (!entry_is_toggle_process(&entry) || entry_is_process(&entry)) return 1;
    entry.card_type = L"sound";
    if (!entry_is_sound(&entry) || entry_is_split(&entry)) return 1;
    entry.card_type = L"website";
    if (!entry_is_website(&entry) || entry_is_prompt(&entry)) return 1;
    entry.card_type = NULL;
    if (entry_is_monitor(&entry) || entry_is_live_card(&entry)) return 1;
    printf("Entry kind tests passed\n");
    return 0;
}
