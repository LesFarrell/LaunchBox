#ifndef LAUNCHER_LAYOUT_H
#define LAUNCHER_LAYOUT_H

#include <stdbool.h>
#include <windows.h>

typedef struct {
    RECT rect;
    int entry_index;
    int category_index;
    bool hovered;
    bool pressed;
} CardVisual;

typedef struct {
    wchar_t *name;
    RECT rect;
    bool collapsed;
    bool has_color;
    COLORREF color;
} CategoryVisual;

int layout_compute_columns(int count, int client_width, int margin, int gap,
                           int preferred_card_width, int minimum_card_width);

bool layout_get_scroll_thumb_rect(RECT track, int viewport_height,
                                  int content_height, int maximum_scroll,
                                  int scroll_y, int minimum_thumb_height,
                                  RECT *thumb_rect);
int layout_scroll_y_from_thumb_top(RECT track, int thumb_height,
                                   int maximum_scroll, int thumb_top);

int layout_hit_test_cards(const CardVisual *cards, int count,
                          int viewport_top, int viewport_height, int scroll_y,
                          int x, int y);
int layout_hit_test_categories(const CategoryVisual *categories, int count,
                               int viewport_top, int viewport_height, int scroll_y,
                               int x, int y);
int layout_hit_test_category_zone(const CategoryVisual *categories, int count,
                                  int content_height, int viewport_top,
                                  int viewport_height, int scroll_y, int y);
int layout_find_nearest_card(const CardVisual *cards, int count,
                             int category_index, int excluded_entry_index,
                             int content_x, int content_y,
                             bool *insert_after);

#endif
