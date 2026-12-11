#include "footer_button.h"

#include "text_rendering.h"

void footer_button_layout(FooterButton *button, int left, int top,
                          int width, int height, const wchar_t *label) {
    if (!button) return;
    SetRect(&button->rect, left, top, left + width, top + height);
    button->label = label;
}

bool footer_button_contains(const FooterButton *button, int x, int y) {
    if (!button) return false;
    return x >= button->rect.left && x < button->rect.right &&
           y >= button->rect.top && y < button->rect.bottom;
}

void footer_button_draw(HDC hdc, const FooterButton *button,
                        const Palette *colors, HFONT font) {
    HBRUSH brush;
    HPEN pen;
    HGDIOBJ old_brush;
    HGDIOBJ old_pen;
    RECT text_rect;

    if (!hdc || !button || !colors) return;
    brush = CreateSolidBrush(button->hovered ? colors->card_hover_background
                                             : colors->card_background);
    pen = CreatePen(PS_SOLID, 1, colors->interface_border);
    old_brush = SelectObject(hdc, brush);
    old_pen = SelectObject(hdc, pen);
    Rectangle(hdc, button->rect.left, button->rect.top,
              button->rect.right, button->rect.bottom);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);

    text_rect = button->rect;
    if (button->pressed) OffsetRect(&text_rect, 1, 1);
    draw_text_line(hdc, button->label, text_rect, font,
                   button->hovered ? colors->primary_text : colors->muted_text,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
