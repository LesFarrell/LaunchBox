#ifndef LAUNCHER_PALETTE_H
#define LAUNCHER_PALETTE_H

#include <windows.h>

typedef struct {
    COLORREF bg_dark;
    COLORREF bg_card;
    COLORREF bg_card_hov;
    COLORREF accent;
    COLORREF accent_hov;
    COLORREF admin_bg;
    COLORREF admin_text;
    COLORREF admin_border;
    COLORREF text_prim;
    COLORREF text_muted;
    COLORREF text_mono;
    COLORREF border;
} Palette;

#endif
