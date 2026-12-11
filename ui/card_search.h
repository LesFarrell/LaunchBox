#ifndef LAUNCHER_CARD_SEARCH_H
#define LAUNCHER_CARD_SEARCH_H

#include <stdbool.h>
#include <wchar.h>

#include "../entry.h"

enum { CARD_SEARCH_TEXT_CAPACITY = 128 };

typedef struct CardSearch {
    bool active;
    wchar_t text[CARD_SEARCH_TEXT_CAPACITY];
    int match_index;
} CardSearch;

void card_search_initialize(CardSearch *search);
void card_search_begin(CardSearch *search);
void card_search_end(CardSearch *search);
bool card_search_append(CardSearch *search, wchar_t character);
bool card_search_backspace(CardSearch *search);
int card_search_update_match(CardSearch *search, const EntryList *entries);

#endif
