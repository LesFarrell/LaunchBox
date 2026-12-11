#include "card_search.h"

#include <string.h>
#include <wctype.h>

static bool contains_case_insensitive(const wchar_t *text, const wchar_t *needle) {
    const wchar_t *start;
    if (!text || !needle || !needle[0]) return false;
    for (start = text; *start; ++start) {
        const wchar_t *left = start;
        const wchar_t *right = needle;
        while (*left && *right && towlower(*left) == towlower(*right)) {
            ++left;
            ++right;
        }
        if (!*right) return true;
    }
    return false;
}

static void reset(CardSearch *search, bool active) {
    if (!search) return;
    search->active = active;
    search->text[0] = L'\0';
    search->match_index = -1;
}

void card_search_initialize(CardSearch *search) {
    reset(search, false);
}

void card_search_begin(CardSearch *search) {
    reset(search, true);
}

void card_search_end(CardSearch *search) {
    reset(search, false);
}

bool card_search_append(CardSearch *search, wchar_t character) {
    size_t length;
    if (!search || character < L' ') return false;
    length = wcslen(search->text);
    if (length + 1 >= CARD_SEARCH_TEXT_CAPACITY) return false;
    search->text[length] = character;
    search->text[length + 1] = L'\0';
    return true;
}

bool card_search_backspace(CardSearch *search) {
    size_t length;
    if (!search) return false;
    length = wcslen(search->text);
    if (length == 0) return false;
    search->text[length - 1] = L'\0';
    return true;
}

int card_search_update_match(CardSearch *search, const EntryList *entries) {
    int index;
    if (!search) return -1;
    search->match_index = -1;
    if (!entries || !search->text[0]) return -1;
    for (index = 0; index < entries->count; ++index) {
        if (contains_case_insensitive(entries->items[index].title, search->text)) {
            search->match_index = index;
            break;
        }
    }
    return search->match_index;
}
