#ifndef LAUNCHER_PALETTE_H
#define LAUNCHER_PALETTE_H

#include <windows.h>

typedef struct {
    COLORREF application_background;
    COLORREF card_background;
    COLORREF card_hover_background;
    COLORREF primary_accent;
    COLORREF hover_accent;
    COLORREF admin_badge_background;
    COLORREF admin_badge_text;
    COLORREF admin_badge_border;
    COLORREF primary_text;
    COLORREF muted_text;
    COLORREF monospace_text;
    COLORREF interface_border;
    COLORREF success_text;
    COLORREF failure_text;
    COLORREF graph_primary_line;
    COLORREF graph_secondary_line;
} Palette;

void palette_init(Palette *palette);

#endif
