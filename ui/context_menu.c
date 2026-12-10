#include "context_menu.h"
#include "modal_message_loop.h"

#include <windowsx.h>
#include <stdbool.h>
#include <string.h>

enum {
    MENU_ROW_H = 28,
    MENU_PAD_X = 14,
    MENU_MIN_W = 120,
};

typedef struct {
    HWND owner;
    const Palette *colors;
    const wchar_t *const *items;
    int item_count;
    int hover_index;
    int result;
    bool done;
    HFONT font_item;
    HBRUSH brush_bg_card;
    HBRUSH brush_bg_card_hov;
    HPEN pen_border;
} MenuState;

static void menu_create_gdi(MenuState *state) {
    state->font_item = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
    state->brush_bg_card = CreateSolidBrush(state->colors->card_background);
    state->brush_bg_card_hov = CreateSolidBrush(state->colors->card_hover_background);
    state->pen_border = CreatePen(PS_SOLID, 1, state->colors->interface_border);
}

static void menu_destroy_gdi(MenuState *state) {
    if (state->font_item) DeleteObject(state->font_item);
    if (state->brush_bg_card) DeleteObject(state->brush_bg_card);
    if (state->brush_bg_card_hov) DeleteObject(state->brush_bg_card_hov);
    if (state->pen_border) DeleteObject(state->pen_border);
}

static int menu_measure_width(MenuState *state) {
    HDC hdc = GetDC(NULL);
    HGDIOBJ old_font = SelectObject(hdc, state->font_item);
    int widest = MENU_MIN_W;
    int i;
    for (i = 0; i < state->item_count; ++i) {
        RECT calculated = {0, 0, 0, 0};
        int width;
        DrawTextW(hdc, state->items[i], -1, &calculated, DT_LEFT | DT_SINGLELINE | DT_CALCRECT);
        width = (calculated.right - calculated.left) + 2 * MENU_PAD_X;
        if (width > widest) widest = width;
    }
    SelectObject(hdc, old_font);
    ReleaseDC(NULL, hdc);
    return widest;
}

static int menu_hit_test_row(HWND hwnd, MenuState *state, int screen_x, int screen_y) {
    POINT point = { screen_x, screen_y };
    RECT client;
    int row;
    ScreenToClient(hwnd, &point);
    GetClientRect(hwnd, &client);
    if (!PtInRect(&client, point)) return -1;
    row = point.y / MENU_ROW_H;
    if (row < 0 || row >= state->item_count) return -1;
    return row;
}

static void menu_paint(HWND hwnd, MenuState *state) {
    PAINTSTRUCT paint;
    RECT client;
    int i;
    HDC hdc = BeginPaint(hwnd, &paint);
    GetClientRect(hwnd, &client);
    for (i = 0; i < state->item_count; ++i) {
        RECT row = { client.left, i * MENU_ROW_H, client.right, (i + 1) * MENU_ROW_H };
        RECT text_rect = row;
        bool hovered = i == state->hover_index;
        HBRUSH brush = hovered ? state->brush_bg_card_hov : state->brush_bg_card;
        FillRect(hdc, &row, brush);
        text_rect.left += MENU_PAD_X;
        text_rect.right -= MENU_PAD_X;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, state->colors->primary_text);
        SelectObject(hdc, state->font_item);
        DrawTextW(hdc, state->items[i], -1, &text_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    {
        HGDIOBJ old_pen = SelectObject(hdc, state->pen_border);
        HGDIOBJ old_brush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, client.left, client.top, client.right, client.bottom);
        SelectObject(hdc, old_pen);
        SelectObject(hdc, old_brush);
    }
    EndPaint(hwnd, &paint);
}

static void menu_update_hover(HWND hwnd, MenuState *state, int x, int y) {
    POINT point = { x, y };
    int new_hover;
    ClientToScreen(hwnd, &point);
    new_hover = menu_hit_test_row(hwnd, state, point.x, point.y);
    if (new_hover != state->hover_index) {
        state->hover_index = new_hover;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void menu_finish(HWND hwnd, MenuState *state, int result) {
    HWND owner = state->owner;
    state->result = result;
    state->done = true;
    ReleaseCapture();
    DestroyWindow(hwnd);
    if (owner) SetForegroundWindow(owner);
}

static LRESULT CALLBACK menu_wndproc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    MenuState *state = (MenuState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (message) {
        case WM_CREATE: {
            CREATESTRUCTW *create = (CREATESTRUCTW *)lparam;
            state = (MenuState *)create->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)state);
        } return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            menu_paint(hwnd, state);
            return 0;
        case WM_MOUSEMOVE:
            menu_update_hover(hwnd, state, GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            return 0;
        case WM_LBUTTONUP: {
            POINT point = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            ClientToScreen(hwnd, &point);
            menu_finish(hwnd, state, menu_hit_test_row(hwnd, state, point.x, point.y));
        } return 0;
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) menu_finish(hwnd, state, -1);
            return 0;
        case WM_DESTROY:
            menu_destroy_gdi(state);
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}

static void menu_register_class(void) {
    static bool registered = false;
    WNDCLASSEXW window_class;
    if (registered) return;
    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    window_class.lpfnWndProc = menu_wndproc;
    window_class.hInstance = GetModuleHandleW(NULL);
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.lpszClassName = L"LaunchBoxContextMenu";
    RegisterClassExW(&window_class);
    registered = true;
}

static void menu_clamp_position(int *x, int *y, int width, int height) {
    POINT point = { *x, *y };
    HMONITOR monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info;
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    if (*x + width > info.rcWork.right) *x = info.rcWork.right - width;
    if (*y + height > info.rcWork.bottom) *y = info.rcWork.bottom - height;
    if (*x < info.rcWork.left) *x = info.rcWork.left;
    if (*y < info.rcWork.top) *y = info.rcWork.top;
}

int show_context_menu(HWND owner, const Palette *colors, int screen_x, int screen_y,
                      const wchar_t *const *items, int item_count) {
    MenuState state;
    HWND hwnd;
    MSG message;
    int width;
    int height;
    int x = screen_x;
    int y = screen_y;
    if (item_count <= 0) return -1;
    memset(&state, 0, sizeof(state));
    state.owner = owner;
    state.colors = colors;
    state.items = items;
    state.item_count = item_count;
    state.hover_index = -1;
    state.result = -1;
    menu_register_class();
    menu_create_gdi(&state);
    width = menu_measure_width(&state);
    height = item_count * MENU_ROW_H;
    menu_clamp_position(&x, &y, width, height);
    hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"LaunchBoxContextMenu", L"",
                           WS_POPUP, x, y, width, height, owner, NULL,
                           GetModuleHandleW(NULL), &state);
    if (!hwnd) {
        menu_destroy_gdi(&state);
        return -1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetCapture(hwnd);
    while (!state.done && modal_message_get(&message) > 0) {
        if (message.message == WM_LBUTTONDOWN || message.message == WM_RBUTTONDOWN) {
            RECT window_rect;
            GetWindowRect(hwnd, &window_rect);
            if (!PtInRect(&window_rect, message.pt)) {
                menu_finish(hwnd, &state, -1);
                break;
            }
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return state.result;
}
