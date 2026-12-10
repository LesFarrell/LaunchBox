#include "message_dialog.h"
#include "modal_message_loop.h"

#include <windowsx.h>
#include <stdbool.h>
#include <string.h>

enum {
    MSG_W = 320,
    MSG_PAD = 16,
    MSG_BTN_W = 80,
    MSG_BTN_H = 24,
    MSG_BTN_GAP = 12,
    MSG_MAX_BUTTONS = 2,
};

typedef struct {
    const Palette *colors;
    const wchar_t *message;
    RECT text_rect;
    HWND buttons[MSG_MAX_BUTTONS];
    const wchar_t *button_labels[MSG_MAX_BUTTONS];
    bool button_hovered[MSG_MAX_BUTTONS];
    int button_count;
    int result;
    bool done;
    HFONT font_text;
    HFONT font_button;
    HBRUSH brush_bg_dark;
    HBRUSH brush_bg_card;
    HBRUSH brush_bg_card_hov;
} MessageState;

static void message_create_fonts(MessageState *ms) {
    ms->font_text = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH, L"Segoe UI");
    ms->font_button = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
}

static void message_create_brushes(MessageState *ms) {
    ms->brush_bg_dark = CreateSolidBrush(ms->colors->application_background);
    ms->brush_bg_card = CreateSolidBrush(ms->colors->card_background);
    ms->brush_bg_card_hov = CreateSolidBrush(ms->colors->card_hover_background);
}

static void message_destroy_gdi(MessageState *ms) {
    if (ms->font_text) DeleteObject(ms->font_text);
    if (ms->font_button) DeleteObject(ms->font_button);
    if (ms->brush_bg_dark) DeleteObject(ms->brush_bg_dark);
    if (ms->brush_bg_card) DeleteObject(ms->brush_bg_card);
    if (ms->brush_bg_card_hov) DeleteObject(ms->brush_bg_card_hov);
}

static int message_measure_text_height(MessageState *ms, int width) {
    HDC hdc = GetDC(NULL);
    RECT calc = {0, 0, width, 0};
    HGDIOBJ old_font = SelectObject(hdc, ms->font_text);
    DrawTextW(hdc, ms->message, -1, &calc, DT_LEFT | DT_WORDBREAK | DT_CALCRECT);
    SelectObject(hdc, old_font);
    ReleaseDC(NULL, hdc);
    return calc.bottom - calc.top;
}

static void message_create_controls(HWND hwnd, MessageState *ms, int window_content_w, int buttons_top) {
    int i;
    int total_w = ms->button_count * MSG_BTN_W + (ms->button_count - 1) * MSG_BTN_GAP;
    int left = (window_content_w - total_w) / 2;

    for (i = 0; i < ms->button_count; ++i) {
        int id = 600 + i;
        DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW |
                      (i == 0 ? BS_DEFPUSHBUTTON : 0);
        ms->buttons[i] = CreateWindowExW(0, L"BUTTON", ms->button_labels[i], style,
                                          left + i * (MSG_BTN_W + MSG_BTN_GAP), buttons_top,
                                          MSG_BTN_W, MSG_BTN_H, hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    }
}

static int message_button_index_from_id(int id) {
    return id - 600;
}

static void message_draw_button(MessageState *ms, const DRAWITEMSTRUCT *dis, bool hovered) {
    wchar_t text[32];
    HBRUSH brush = hovered ? ms->brush_bg_card_hov : ms->brush_bg_card;
    HPEN pen = CreatePen(PS_SOLID, 1, (dis->itemState & ODS_FOCUS) ? ms->colors->primary_accent : ms->colors->interface_border);
    HGDIOBJ old_brush = SelectObject(dis->hDC, brush);
    HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
    RECT r = dis->rcItem;

    Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, hovered ? ms->colors->primary_text : ms->colors->muted_text);
    SelectObject(dis->hDC, ms->font_button);
    DrawTextW(dis->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static LRESULT message_handle_drawitem(MessageState *ms, LPARAM lParam) {
    const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
    int index = message_button_index_from_id((int)dis->CtlID);
    if (index < 0 || index >= ms->button_count) return FALSE;
    message_draw_button(ms, dis, ms->button_hovered[index]);
    return TRUE;
}

static void message_update_button_hover(HWND hwnd, MessageState *ms, int x, int y) {
    POINT pt = { x, y };
    int i;
    ClientToScreen(hwnd, &pt);
    for (i = 0; i < ms->button_count; ++i) {
        RECT r;
        bool over;
        GetWindowRect(ms->buttons[i], &r);
        over = PtInRect(&r, pt) != FALSE;
        if (over != ms->button_hovered[i]) {
            ms->button_hovered[i] = over;
            InvalidateRect(ms->buttons[i], NULL, FALSE);
        }
    }
}

static LRESULT message_handle_command(HWND hwnd, MessageState *ms, WPARAM wParam) {
    int index = message_button_index_from_id(LOWORD(wParam));
    if (index < 0 || index >= ms->button_count) return 0;
    ms->result = index;
    ms->done = true;
    DestroyWindow(hwnd);
    return 0;
}

static void message_paint(HWND hwnd, MessageState *ms) {
    PAINTSTRUCT ps_paint;
    RECT client;
    RECT text_rect = ms->text_rect;
    HDC hdc = BeginPaint(hwnd, &ps_paint);
    GetClientRect(hwnd, &client);

    FillRect(hdc, &client, ms->brush_bg_dark);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, ms->colors->primary_text);
    SelectObject(hdc, ms->font_text);
    DrawTextW(hdc, ms->message, -1, &text_rect, DT_LEFT | DT_WORDBREAK);

    EndPaint(hwnd, &ps_paint);
}

static LRESULT CALLBACK message_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MessageState *ms = (MessageState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ms = (MessageState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ms);
        } return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            message_paint(hwnd, ms);
            return 0;
        case WM_DRAWITEM:
            return message_handle_drawitem(ms, lParam);
        case WM_MOUSEMOVE:
            message_update_button_hover(hwnd, ms, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_COMMAND:
            return message_handle_command(hwnd, ms, wParam);
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                ms->result = ms->button_count - 1;
                ms->done = true;
                DestroyWindow(hwnd);
            }
            return 0;
        case WM_CLOSE:
            ms->result = ms->button_count - 1;
            ms->done = true;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            message_destroy_gdi(ms);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void message_register_class(void) {
    static bool registered = false;
    WNDCLASSEXW wc;
    if (registered) return;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = message_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"LaunchBoxMessageDialog";
    RegisterClassExW(&wc);
    registered = true;
}

static void message_center_rect(HWND owner, int window_w, int window_h, int *x, int *y) {
    RECT owner_rect;
    if (owner && GetWindowRect(owner, &owner_rect)) {
        *x = owner_rect.left + ((owner_rect.right - owner_rect.left) - window_w) / 2;
        *y = owner_rect.top + ((owner_rect.bottom - owner_rect.top) - window_h) / 2;
        return;
    }
    *x = (GetSystemMetrics(SM_CXSCREEN) - window_w) / 2;
    *y = (GetSystemMetrics(SM_CYSCREEN) - window_h) / 2;
}

static int run_message_window(HWND owner, const Palette *colors, const wchar_t *title,
                               const wchar_t *message, const wchar_t *const *button_labels,
                               int button_count) {
    MessageState ms;
    HWND hwnd;
    MSG msg;
    RECT window_rect;
    int text_w = MSG_W - 2 * MSG_PAD;
    int text_h;
    int content_h;
    int buttons_top;
    int window_w, window_h;
    int x, y;
    int i;

    memset(&ms, 0, sizeof(ms));
    ms.colors = colors;
    ms.message = message;
    ms.button_count = button_count;
    for (i = 0; i < button_count; ++i) ms.button_labels[i] = button_labels[i];

    message_register_class();

    message_create_fonts(&ms);
    text_h = message_measure_text_height(&ms, text_w);

    ms.text_rect.left = MSG_PAD;
    ms.text_rect.top = MSG_PAD;
    ms.text_rect.right = MSG_PAD + text_w;
    ms.text_rect.bottom = MSG_PAD + text_h;

    buttons_top = MSG_PAD + text_h + MSG_PAD;
    content_h = buttons_top + MSG_BTN_H + MSG_PAD;

    window_rect.left = 0; window_rect.top = 0;
    window_rect.right = MSG_W; window_rect.bottom = content_h;
    AdjustWindowRectEx(&window_rect, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    window_w = window_rect.right - window_rect.left;
    window_h = window_rect.bottom - window_rect.top;
    message_center_rect(owner, window_w, window_h, &x, &y);

    hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"LaunchBoxMessageDialog", title,
                            WS_POPUP | WS_CAPTION | WS_SYSMENU,
                            x, y, window_w, window_h, owner, NULL, GetModuleHandleW(NULL), &ms);
    if (!hwnd) {
        message_destroy_gdi(&ms);
        return button_count - 1;
    }

    message_create_brushes(&ms);
    message_create_controls(hwnd, &ms, MSG_W, buttons_top);
    for (i = 0; i < button_count; ++i) {
        SendMessageW(ms.buttons[i], WM_SETFONT, (WPARAM)ms.font_button, TRUE);
    }

    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);

    while (!ms.done && modal_message_get(&msg) > 0) {
        if (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd)) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(600, BN_CLICKED), 0);
                continue;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(600 + button_count - 1, BN_CLICKED), 0);
                continue;
            }
            if (IsDialogMessageW(hwnd, &msg)) continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (owner) {
        EnableWindow(owner, TRUE);
        SetActiveWindow(owner);
    }
    return ms.result;
}

void show_message_dialog(HWND owner, const Palette *colors,
                          const wchar_t *title, const wchar_t *message) {
    const wchar_t *labels[1] = { L"OK" };
    run_message_window(owner, colors, title, message, labels, 1);
}

bool show_confirm_dialog(HWND owner, const Palette *colors,
                          const wchar_t *title, const wchar_t *message) {
    const wchar_t *labels[2] = { L"Yes", L"No" };
    return run_message_window(owner, colors, title, message, labels, 2) == 0;
}
