#ifndef LAUNCHER_CARD_NAVIGATION_H
#define LAUNCHER_CARD_NAVIGATION_H

#include "../layout.h"

typedef struct CardNavigation {
    int selected_index;
} CardNavigation;

void card_navigation_initialize(CardNavigation *navigation);
void card_navigation_clear(CardNavigation *navigation);
int card_navigation_current(const CardNavigation *navigation,
                            const CardVisual *cards, int count);
int card_navigation_move(CardNavigation *navigation,
                         const CardVisual *cards, int count,
                         int horizontal_direction, int vertical_direction);

#endif
