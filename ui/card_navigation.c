#include "card_navigation.h"

#include <limits.h>

static bool card_is_visible(const CardVisual *card) {
    return card && card->rect.right > card->rect.left &&
           card->rect.bottom > card->rect.top;
}

static int rect_center_x(RECT rect) {
    return rect.left + (rect.right - rect.left) / 2;
}

static int rect_center_y(RECT rect) {
    return rect.top + (rect.bottom - rect.top) / 2;
}

static int interval_gap(int first_start, int first_end,
                        int second_start, int second_end) {
    if (first_end < second_start) return second_start - first_end;
    if (second_end < first_start) return first_start - second_end;
    return 0;
}

static int first_visible_card(const CardVisual *cards, int count) {
    int index;
    int best = -1;
    for (index = 0; index < count; ++index) {
        if (!card_is_visible(&cards[index])) continue;
        if (best < 0 || cards[index].rect.top < cards[best].rect.top ||
            (cards[index].rect.top == cards[best].rect.top &&
             cards[index].rect.left < cards[best].rect.left)) {
            best = index;
        }
    }
    return best;
}

void card_navigation_initialize(CardNavigation *navigation) {
    if (navigation) navigation->selected_index = -1;
}

void card_navigation_clear(CardNavigation *navigation) {
    card_navigation_initialize(navigation);
}

int card_navigation_current(const CardNavigation *navigation,
                            const CardVisual *cards, int count) {
    int selected;
    if (!navigation || !cards) return -1;
    selected = navigation->selected_index;
    if (selected < 0 || selected >= count || !card_is_visible(&cards[selected])) return -1;
    return selected;
}

int card_navigation_move(CardNavigation *navigation,
                         const CardVisual *cards, int count,
                         int horizontal_direction, int vertical_direction) {
    const int alignment_weight = 4;
    int current;
    int current_x;
    int current_y;
    int best = -1;
    int best_score = INT_MAX;
    int index;

    if (!navigation || !cards || count <= 0 ||
        (horizontal_direction == 0 && vertical_direction == 0)) return -1;
    current = card_navigation_current(navigation, cards, count);
    if (current < 0) {
        navigation->selected_index = first_visible_card(cards, count);
        return navigation->selected_index;
    }

    current_x = rect_center_x(cards[current].rect);
    current_y = rect_center_y(cards[current].rect);
    for (index = 0; index < count; ++index) {
        int candidate_x;
        int candidate_y;
        int primary_distance;
        int perpendicular_gap;
        int score;
        if (index == current || !card_is_visible(&cards[index])) continue;
        candidate_x = rect_center_x(cards[index].rect);
        candidate_y = rect_center_y(cards[index].rect);

        if (horizontal_direction != 0) {
            primary_distance = (candidate_x - current_x) * horizontal_direction;
            if (primary_distance <= 0) continue;
            perpendicular_gap = interval_gap(
                cards[current].rect.top, cards[current].rect.bottom,
                cards[index].rect.top, cards[index].rect.bottom);
        } else {
            primary_distance = (candidate_y - current_y) * vertical_direction;
            if (primary_distance <= 0) continue;
            perpendicular_gap = interval_gap(
                cards[current].rect.left, cards[current].rect.right,
                cards[index].rect.left, cards[index].rect.right);
        }
        score = primary_distance + perpendicular_gap * alignment_weight;
        if (score < best_score || (score == best_score && index < best)) {
            best = index;
            best_score = score;
        }
    }

    if (best >= 0) navigation->selected_index = best;
    return navigation->selected_index;
}
