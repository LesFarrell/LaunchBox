#include "layout.h"

#include <stdint.h>
#include <stdlib.h>

static int clamp_int(int value, int minimum, int maximum) {
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

static bool point_in_rect(RECT rect, int x, int y) {
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

static bool rect_is_empty(RECT rect) {
    return rect.right <= rect.left || rect.bottom <= rect.top;
}

int layout_compute_columns(int count, int client_width, int margin, int gap,
                           int preferred_card_width, int minimum_card_width) {
    int usable_width;
    int maximum_fit;
    int preferred;
    if (count < 1) return 1;
    if (minimum_card_width < 1 || preferred_card_width < 1 || gap < 0 || margin < 0) return 1;
    usable_width = client_width - margin * 2;
    if (usable_width <= minimum_card_width) return 1;
    maximum_fit = (usable_width + gap) / (minimum_card_width + gap);
    maximum_fit = clamp_int(maximum_fit, 1, count);
    preferred = (usable_width + gap) / (preferred_card_width + gap);
    return clamp_int(preferred, 1, maximum_fit);
}

bool layout_get_scroll_thumb_rect(RECT track, int viewport_height,
                                  int content_height, int maximum_scroll,
                                  int scroll_y, int minimum_thumb_height,
                                  RECT *thumb_rect) {
    int track_height;
    int thumb_height;
    int travel;
    int thumb_top;
    if (!thumb_rect || maximum_scroll <= 0 || track.bottom <= track.top) return false;
    track_height = track.bottom - track.top;
    if (content_height < 1) content_height = 1;
    thumb_height = (int)(((int64_t)viewport_height * track_height) / content_height);
    thumb_height = clamp_int(thumb_height, minimum_thumb_height, track_height);
    travel = track_height - thumb_height;
    thumb_top = track.top;
    if (travel > 0) {
        scroll_y = clamp_int(scroll_y, 0, maximum_scroll);
        thumb_top += (int)(((int64_t)scroll_y * travel) / maximum_scroll);
    }
    thumb_rect->left = track.left;
    thumb_rect->top = thumb_top;
    thumb_rect->right = track.right;
    thumb_rect->bottom = thumb_top + thumb_height;
    return true;
}

int layout_scroll_y_from_thumb_top(RECT track, int thumb_height,
                                   int maximum_scroll, int thumb_top) {
    int travel = (track.bottom - track.top) - thumb_height;
    int clamped_top;
    if (travel <= 0 || maximum_scroll <= 0) return 0;
    clamped_top = clamp_int(thumb_top, track.top, track.bottom - thumb_height);
    return (int)(((int64_t)(clamped_top - track.top) * maximum_scroll) / travel);
}

int layout_hit_test_cards(const CardVisual *cards, int count,
                          int viewport_top, int viewport_height, int scroll_y,
                          int x, int y) {
    int i;
    if (!cards || y < viewport_top || y >= viewport_top + viewport_height) return -1;
    y = y - viewport_top + scroll_y;
    for (i = 0; i < count; ++i) {
        if (point_in_rect(cards[i].rect, x, y)) return cards[i].entry_index;
    }
    return -1;
}

int layout_hit_test_categories(const CategoryVisual *categories, int count,
                               int viewport_top, int viewport_height, int scroll_y,
                               int x, int y) {
    int i;
    if (!categories || y < viewport_top || y >= viewport_top + viewport_height) return -1;
    y = y - viewport_top + scroll_y;
    for (i = 0; i < count; ++i) {
        if (point_in_rect(categories[i].rect, x, y)) return i;
    }
    return -1;
}

int layout_hit_test_category_zone(const CategoryVisual *categories, int count,
                                  int content_height, int viewport_top,
                                  int viewport_height, int scroll_y, int y) {
    int i;
    if (!categories || y < viewport_top || y >= viewport_top + viewport_height) return -1;
    y = y - viewport_top + scroll_y;
    for (i = 0; i < count; ++i) {
        int bottom = (i + 1 < count) ? categories[i + 1].rect.top : content_height;
        if (y >= categories[i].rect.top && y < bottom) return i;
    }
    return -1;
}

int layout_find_nearest_card(const CardVisual *cards, int count,
                             int category_index, int excluded_entry_index,
                             int content_x, int content_y,
                             bool *insert_after) {
    int i;
    int best = -1;
    long best_distance = -1;
    if (insert_after) *insert_after = false;
    if (!cards) return -1;
    for (i = 0; i < count; ++i) {
        RECT rect = cards[i].rect;
        int center_x;
        int center_y;
        int card_height;
        long dx;
        long dy;
        long distance;
        if (cards[i].entry_index == excluded_entry_index ||
            cards[i].category_index != category_index || rect_is_empty(rect)) continue;
        center_x = (rect.left + rect.right) / 2;
        center_y = (rect.top + rect.bottom) / 2;
        dx = content_x - center_x;
        dy = content_y - center_y;
        distance = dx * dx + dy * dy;
        if (best >= 0 && distance >= best_distance) continue;
        best = cards[i].entry_index;
        best_distance = distance;
        card_height = rect.bottom - rect.top;
        if (insert_after) {
            *insert_after = (labs(dy) > card_height / 2) ? (dy > 0) : (dx > 0);
        }
    }
    return best;
}
