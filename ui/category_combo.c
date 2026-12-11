#include "category_combo.h"

#include <commctrl.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static wchar_t *get_item_text(HWND combo, int item) {
    LRESULT length;
    wchar_t *text;

    if (item == CB_ERR) return NULL;
    length = SendMessageW(combo, CB_GETLBTEXTLEN, item, 0);
    if (length == CB_ERR) return NULL;

    text = (wchar_t *)calloc((size_t)length + 1, sizeof(wchar_t));
    if (text) SendMessageW(combo, CB_GETLBTEXT, item, (LPARAM)text);
    return text;
}

static void draw_control(HWND hwnd, HDC hdc, const CategoryCombo *combo) {
    RECT rect;
    RECT text_rect;
    RECT button_rect;
    int selection;
    wchar_t *text_value;
    bool active;
    HBRUSH arrow_brush;
    HPEN arrow_pen;
    HGDIOBJ old_brush;
    HGDIOBJ old_pen;
    HGDIOBJ old_font;
    POINT arrow[3];
    int arrow_x;
    int arrow_y;

    GetClientRect(hwnd, &rect);
    active = GetFocus() == hwnd || SendMessageW(hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0;
    FillRect(hdc, &rect, combo->background_brush);
    FrameRect(hdc, &rect, active ? combo->accent_brush : combo->border_brush);

    button_rect = rect;
    button_rect.left = max(rect.left, rect.right - combo->button_width);
    FillRect(hdc, &button_rect, active ? combo->hover_brush : combo->background_brush);
    {
        HPEN divider = CreatePen(PS_SOLID, 1, combo->border_color);
        HGDIOBJ old_divider = SelectObject(hdc, divider);
        MoveToEx(hdc, button_rect.left, button_rect.top + 4, NULL);
        LineTo(hdc, button_rect.left, button_rect.bottom - 4);
        SelectObject(hdc, old_divider);
        DeleteObject(divider);
    }

    selection = (int)SendMessageW(hwnd, CB_GETCURSEL, 0, 0);
    text_value = get_item_text(hwnd, selection);
    if (text_value) {
        text_rect = rect;
        text_rect.left += 9;
        text_rect.right = button_rect.left - 5;
        old_font = SelectObject(hdc, combo->font);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, selection == 0 ? combo->muted_text_color : combo->primary_text_color);
        DrawTextW(hdc, text_value, -1, &text_rect,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, old_font);
        free(text_value);
    }

    arrow_x = (button_rect.left + button_rect.right) / 2;
    arrow_y = (button_rect.top + button_rect.bottom) / 2 + 1;
    arrow[0].x = arrow_x - 4;
    arrow[0].y = arrow_y - 2;
    arrow[1].x = arrow_x + 4;
    arrow[1].y = arrow_y - 2;
    arrow[2].x = arrow_x;
    arrow[2].y = arrow_y + 3;
    arrow_brush = CreateSolidBrush(combo->muted_text_color);
    arrow_pen = CreatePen(PS_SOLID, 1, combo->muted_text_color);
    old_brush = SelectObject(hdc, arrow_brush);
    old_pen = SelectObject(hdc, arrow_pen);
    Polygon(hdc, arrow, ARRAY_COUNT(arrow));
    SelectObject(hdc, old_pen);
    SelectObject(hdc, old_brush);
    DeleteObject(arrow_pen);
    DeleteObject(arrow_brush);
}

static void paint_buffered(HWND hwnd, HDC hdc, const CategoryCombo *combo) {
    RECT rect;
    HDC memdc;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL;

    GetClientRect(hwnd, &rect);
    memdc = CreateCompatibleDC(hdc);
    if (memdc) bitmap = CreateCompatibleBitmap(hdc, rect.right, rect.bottom);
    if (bitmap) old_bitmap = SelectObject(memdc, bitmap);

    if (memdc && bitmap && old_bitmap) {
        draw_control(hwnd, memdc, combo);
        BitBlt(hdc, 0, 0, rect.right, rect.bottom, memdc, 0, 0, SRCCOPY);
        SelectObject(memdc, old_bitmap);
    } else {
        draw_control(hwnd, hdc, combo);
    }

    if (bitmap) DeleteObject(bitmap);
    if (memdc) DeleteDC(memdc);
}

static LRESULT CALLBACK combo_subclass(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param,
                                       UINT_PTR subclass_id, DWORD_PTR ref_data) {
    CategoryCombo *combo = (CategoryCombo *)ref_data;

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_buffered(hwnd, hdc, combo);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            draw_control(hwnd, (HDC)w_param, combo);
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case CB_SHOWDROPDOWN: {
            LRESULT result = DefSubclassProc(hwnd, msg, w_param, l_param);
            InvalidateRect(hwnd, NULL, FALSE);
            return result;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, combo_subclass, subclass_id);
            combo->hwnd = NULL;
            break;
    }
    return DefSubclassProc(hwnd, msg, w_param, l_param);
}

static LRESULT CALLBACK list_subclass(HWND hwnd, UINT msg, WPARAM w_param, LPARAM l_param,
                                      UINT_PTR subclass_id, DWORD_PTR ref_data) {
    CategoryCombo *combo = (CategoryCombo *)ref_data;
    if (msg == WM_ERASEBKGND) {
        RECT rect;
        GetClientRect(hwnd, &rect);
        FillRect((HDC)w_param, &rect, combo->background_brush);
        return 1;
    }
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, list_subclass, subclass_id);
    }
    return DefSubclassProc(hwnd, msg, w_param, l_param);
}

static void paint_item(HDC hdc, const RECT *rect, const CategoryCombo *combo,
                       const wchar_t *text, UINT item_id, UINT state) {
    RECT text_rect = *rect;
    HBRUSH background = (state & ODS_SELECTED) ? combo->hover_brush : combo->background_brush;
    COLORREF text_color = item_id == 0 ? combo->muted_text_color : combo->primary_text_color;
    HGDIOBJ old_font;

    FillRect(hdc, rect, background);
    old_font = SelectObject(hdc, combo->font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text_color);
    text_rect.left += 8;
    text_rect.right -= 6;
    DrawTextW(hdc, text, -1, &text_rect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, old_font);
}

bool category_combo_create(CategoryCombo *combo, HWND owner, HINSTANCE instance,
                           int control_id, int list_subclass_id,
                           int width, int height, int item_height, int button_width,
                           HFONT font, HBRUSH background_brush, HBRUSH hover_brush,
                           HBRUSH border_brush, HBRUSH accent_brush,
                           COLORREF border_color, COLORREF muted_text_color,
                           COLORREF primary_text_color) {
    COMBOBOXINFO combo_info;
    HWND hwnd;

    if (!combo || !owner) return false;
    memset(combo, 0, sizeof(*combo));
    combo->control_id = control_id;
    combo->button_width = button_width;
    combo->font = font;
    combo->background_brush = background_brush;
    combo->hover_brush = hover_brush;
    combo->border_brush = border_brush;
    combo->accent_brush = accent_brush;
    combo->border_color = border_color;
    combo->muted_text_color = muted_text_color;
    combo->primary_text_color = primary_text_color;

    hwnd = CreateWindowExW(0, WC_COMBOBOXW, L"",
                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST |
                           CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
                           0, 0, width, height, owner,
                           (HMENU)(INT_PTR)control_id, instance, NULL);
    if (!hwnd) return false;
    combo->hwnd = hwnd;

    if (!SetWindowSubclass(hwnd, combo_subclass, (UINT_PTR)control_id, (DWORD_PTR)combo)) {
        DestroyWindow(hwnd);
        return false;
    }

    memset(&combo_info, 0, sizeof(combo_info));
    combo_info.cbSize = sizeof(combo_info);
    if (GetComboBoxInfo(hwnd, &combo_info) && combo_info.hwndList) {
        SetWindowSubclass(combo_info.hwndList, list_subclass,
                          (UINT_PTR)list_subclass_id, (DWORD_PTR)combo);
    }

    SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(hwnd, CB_SETITEMHEIGHT, (WPARAM)-1, item_height);
    return true;
}

HWND category_combo_handle(const CategoryCombo *combo) {
    return combo ? combo->hwnd : NULL;
}

void category_combo_begin_update(CategoryCombo *combo) {
    if (!combo || !combo->hwnd) return;
    SendMessageW(combo->hwnd, WM_SETREDRAW, FALSE, 0);
    SendMessageW(combo->hwnd, CB_RESETCONTENT, 0, 0);
}

bool category_combo_add_item(CategoryCombo *combo, const wchar_t *text) {
    if (!combo || !combo->hwnd || !text) return false;
    return SendMessageW(combo->hwnd, CB_ADDSTRING, 0, (LPARAM)text) != CB_ERR;
}

void category_combo_end_update(CategoryCombo *combo) {
    if (!combo || !combo->hwnd) return;
    category_combo_reset_selection(combo);
    SendMessageW(combo->hwnd, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(combo->hwnd, NULL, FALSE);
}

void category_combo_position(CategoryCombo *combo, int left, int top, int width, int height) {
    if (!combo || !combo->hwnd) return;
    SetWindowPos(combo->hwnd, NULL, left, top, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
    InvalidateRect(combo->hwnd, NULL, FALSE);
}

void category_combo_show(CategoryCombo *combo, bool visible) {
    if (combo && combo->hwnd) ShowWindow(combo->hwnd, visible ? SW_SHOW : SW_HIDE);
}

int category_combo_selected_item(const CategoryCombo *combo) {
    if (!combo || !combo->hwnd) return CB_ERR;
    return (int)SendMessageW(combo->hwnd, CB_GETCURSEL, 0, 0);
}

int category_combo_item_to_category_index(int item) {
    return item > 0 ? item - 1 : -1;
}

void category_combo_reset_selection(CategoryCombo *combo) {
    if (combo && combo->hwnd) SendMessageW(combo->hwnd, CB_SETCURSEL, 0, 0);
}

bool category_combo_draw_item(CategoryCombo *combo, const DRAWITEMSTRUCT *draw) {
    wchar_t *text;
    RECT paint_rect;
    HDC paint_dc;
    HDC memdc = NULL;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL;
    int width;
    int height;

    if (!combo || !draw || draw->CtlID != (UINT)combo->control_id ||
        draw->itemID == (UINT)-1) return false;
    paint_rect = draw->rcItem;
    paint_dc = draw->hDC;

    text = get_item_text(draw->hwndItem, (int)draw->itemID);
    if (!text) return true;

    width = draw->rcItem.right - draw->rcItem.left;
    height = draw->rcItem.bottom - draw->rcItem.top;
    if (width > 0 && height > 0) {
        memdc = CreateCompatibleDC(draw->hDC);
        if (memdc) bitmap = CreateCompatibleBitmap(draw->hDC, width, height);
        if (bitmap) old_bitmap = SelectObject(memdc, bitmap);
        if (memdc && bitmap && old_bitmap) {
            paint_dc = memdc;
            SetRect(&paint_rect, 0, 0, width, height);
        }
    }

    paint_item(paint_dc, &paint_rect, combo, text, draw->itemID, draw->itemState);
    if (paint_dc == memdc) {
        BitBlt(draw->hDC, draw->rcItem.left, draw->rcItem.top, width, height,
               memdc, 0, 0, SRCCOPY);
        SelectObject(memdc, old_bitmap);
    }

    if (bitmap) DeleteObject(bitmap);
    if (memdc) DeleteDC(memdc);
    free(text);
    return true;
}
