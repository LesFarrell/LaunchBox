#include "layout.h"

#include <stdio.h>

static int failures;

#define EXPECT(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "layout test failed at line %d: %s\n", __LINE__, #condition); \
        failures++; \
    } \
} while (0)

static void test_columns(void) {
    EXPECT(layout_compute_columns(0, 1000, 16, 10, 280, 220) == 1);
    EXPECT(layout_compute_columns(8, 1000, 16, 10, 280, 220) == 3);
    EXPECT(layout_compute_columns(2, 1000, 16, 10, 280, 220) == 2);
    EXPECT(layout_compute_columns(8, 200, 16, 10, 280, 220) == 1);
}

static void test_scrollbar(void) {
    RECT track = { 500, 100, 512, 200 };
    RECT thumb;
    EXPECT(layout_get_scroll_thumb_rect(track, 50, 200, 150, 75, 20, &thumb));
    EXPECT(thumb.left == 500 && thumb.right == 512);
    EXPECT(thumb.top == 137 && thumb.bottom == 162);
    EXPECT(layout_scroll_y_from_thumb_top(track, 25, 150, 137) == 74);
    EXPECT(layout_scroll_y_from_thumb_top(track, 25, 150, 999) == 150);
}

static void test_hit_testing(void) {
    CardVisual cards[2] = {0};
    CategoryVisual categories[2] = {0};
    cards[0].entry_index = 4;
    cards[0].category_index = 0;
    cards[0].rect = (RECT){ 10, 30, 110, 80 };
    cards[1].entry_index = 7;
    cards[1].category_index = 1;
    cards[1].rect = (RECT){ 10, 130, 110, 180 };
    categories[0].rect = (RECT){ 10, 10, 300, 28 };
    categories[1].rect = (RECT){ 10, 110, 300, 128 };
    EXPECT(layout_hit_test_cards(cards, 2, 60, 100, 20, 20, 75) == 4);
    EXPECT(layout_hit_test_cards(cards, 2, 60, 100, 20, 20, 59) == -1);
    EXPECT(layout_hit_test_categories(categories, 2, 60, 100, 20, 20, 64) == 0);
    EXPECT(layout_hit_test_category_zone(categories, 2, 200, 60, 100, 20, 90) == 0);
    EXPECT(layout_hit_test_category_zone(categories, 2, 200, 60, 100, 20, 155) == 1);
}

static void test_nearest_card(void) {
    CardVisual cards[3] = {0};
    bool after = false;
    cards[0].entry_index = 3;
    cards[0].category_index = 2;
    cards[0].rect = (RECT){ 0, 0, 100, 50 };
    cards[1].entry_index = 8;
    cards[1].category_index = 2;
    cards[1].rect = (RECT){ 110, 0, 210, 50 };
    cards[2].entry_index = 9;
    cards[2].category_index = 1;
    cards[2].rect = (RECT){ 0, 60, 100, 110 };
    EXPECT(layout_find_nearest_card(cards, 3, 2, -1, 190, 25, &after) == 8);
    EXPECT(after);
    EXPECT(layout_find_nearest_card(cards, 3, 2, 8, 190, 25, &after) == 3);
    EXPECT(layout_find_nearest_card(cards, 3, 5, -1, 0, 0, &after) == -1);
}

int main(void) {
    test_columns();
    test_scrollbar();
    test_hit_testing();
    test_nearest_card();
    if (failures) return 1;
    puts("Layout tests passed");
    return 0;
}
