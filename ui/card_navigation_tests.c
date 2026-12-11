#include "card_navigation.h"

#include <assert.h>
#include <stdio.h>

static CardVisual card(int left, int top, int right, int bottom) {
    CardVisual value = {0};
    value.rect.left = left;
    value.rect.top = top;
    value.rect.right = right;
    value.rect.bottom = bottom;
    return value;
}

int main(void) {
    CardVisual cards[5];
    CardNavigation navigation;

    cards[0] = card(10, 10, 110, 90);
    cards[1] = card(120, 10, 220, 90);
    cards[2] = card(10, 100, 110, 180);
    cards[3] = card(120, 100, 220, 180);
    cards[4] = card(0, 0, 0, 0);

    card_navigation_initialize(&navigation);
    assert(navigation.selected_index == -1);
    assert(card_navigation_move(&navigation, cards, 5, 1, 0) == 0);
    assert(card_navigation_move(&navigation, cards, 5, 1, 0) == 1);
    assert(card_navigation_move(&navigation, cards, 5, 0, 1) == 3);
    assert(card_navigation_move(&navigation, cards, 5, -1, 0) == 2);
    assert(card_navigation_move(&navigation, cards, 5, 0, -1) == 0);
    assert(card_navigation_move(&navigation, cards, 5, -1, 0) == 0);
    assert(card_navigation_current(&navigation, cards, 5) == 0);

    card_navigation_clear(&navigation);
    assert(navigation.selected_index == -1);
    assert(card_navigation_current(&navigation, cards, 5) == -1);
    cards[0].rect = (RECT){0, 0, 0, 0};
    assert(card_navigation_move(&navigation, cards, 5, 0, 1) == 1);

    puts("card_navigation_tests: all tests passed");
    return 0;
}
