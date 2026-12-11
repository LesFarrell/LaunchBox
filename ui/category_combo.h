#ifndef LAUNCHER_CATEGORY_COMBO_H
#define LAUNCHER_CATEGORY_COMBO_H

#include <stdbool.h>
#include <windows.h>

typedef struct CategoryCombo {
    HWND hwnd;
    int control_id;
    int button_width;
    HFONT font;
    HBRUSH background_brush;
    HBRUSH hover_brush;
    HBRUSH border_brush;
    HBRUSH accent_brush;
    COLORREF border_color;
    COLORREF muted_text_color;
    COLORREF primary_text_color;
} CategoryCombo;

bool category_combo_create(CategoryCombo *combo, HWND owner, HINSTANCE instance,
                           int control_id, int list_subclass_id,
                           int width, int height, int item_height, int button_width,
                           HFONT font, HBRUSH background_brush, HBRUSH hover_brush,
                           HBRUSH border_brush, HBRUSH accent_brush,
                           COLORREF border_color, COLORREF muted_text_color,
                           COLORREF primary_text_color);
HWND category_combo_handle(const CategoryCombo *combo);
void category_combo_begin_update(CategoryCombo *combo);
bool category_combo_add_item(CategoryCombo *combo, const wchar_t *text);
void category_combo_end_update(CategoryCombo *combo);
void category_combo_position(CategoryCombo *combo, int left, int top, int width, int height);
void category_combo_show(CategoryCombo *combo, bool visible);
int category_combo_selected_item(const CategoryCombo *combo);
int category_combo_item_to_category_index(int item);
void category_combo_reset_selection(CategoryCombo *combo);
bool category_combo_draw_item(CategoryCombo *combo, const DRAWITEMSTRUCT *draw);

#endif
