#include "card_search.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    Entry items[3] = {0};
    EntryList entries = {items, 3, 3};
    CardSearch search;

    items[0].title = L"Calculator";
    items[1].title = L"Visual Studio Code";
    items[2].title = L"Network Status";

    card_search_initialize(&search);
    assert(!search.active && search.match_index == -1 && !search.text[0]);

    card_search_begin(&search);
    assert(search.active);
    assert(card_search_append(&search, L's'));
    assert(card_search_append(&search, L'T'));
    assert(card_search_update_match(&search, &entries) == 1);
    assert(card_search_backspace(&search));
    assert(card_search_update_match(&search, &entries) == 1);
    assert(card_search_backspace(&search));
    assert(!card_search_backspace(&search));
    assert(card_search_update_match(&search, &entries) == -1);

    assert(card_search_append(&search, L'n'));
    assert(card_search_append(&search, L'E'));
    assert(card_search_append(&search, L't'));
    assert(card_search_update_match(&search, &entries) == 2);

    card_search_end(&search);
    assert(!search.active && search.match_index == -1 && !search.text[0]);

    puts("card_search_tests: all tests passed");
    return 0;
}
