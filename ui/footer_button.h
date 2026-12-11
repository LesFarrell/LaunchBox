#ifndef LAUNCHER_FOOTER_BUTTON_H
#define LAUNCHER_FOOTER_BUTTON_H

#include <stdbool.h>
#include <windows.h>

#include "../palette.h"

typedef struct FooterButton {
    RECT rect;
    const wchar_t *label;
    bool hovered;
    bool pressed;
} FooterButton;

void footer_button_layout(FooterButton *button, int left, int top,
                          int width, int height, const wchar_t *label);
bool footer_button_contains(const FooterButton *button, int x, int y);
void footer_button_draw(HDC hdc, const FooterButton *button,
                        const Palette *colors, HFONT font);

#endif
