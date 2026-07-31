#include "dialogs.h"
#include <windowsx.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define IDC_PROMPT_EDIT 501
#define IDC_PROMPT_OK 502
#define IDC_PROMPT_CANCEL 503

enum {
    PROMPT_W = 260,
    PROMPT_H = 106,
    PROMPT_BTN_W = 80,
    PROMPT_BTN_H = 24,
};

typedef struct {
    const Palette *colors;
    HWND edit;
    HWND btn_ok;
    HWND btn_cancel;
    HFONT font_label;
    HFONT font_button;
    HBRUSH brush_bg_dark;
    HBRUSH brush_bg_card;
    HBRUSH brush_bg_card_hov;
    const wchar_t *label_text;
    wchar_t result_text[256];
    bool ok_hovered;
    bool cancel_hovered;
    bool confirmed;
    bool done;
} PromptState;

static WNDPROC g_edit_orig_proc;

static LRESULT CALLBACK prompt_edit_subclass_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        PostMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(IDC_PROMPT_OK, BN_CLICKED), 0);
        return 0;
    }
    if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        PostMessageW(GetParent(hwnd), WM_COMMAND, MAKEWPARAM(IDC_PROMPT_CANCEL, BN_CLICKED), 0);
        return 0;
    }
    return CallWindowProcW(g_edit_orig_proc, hwnd, msg, wParam, lParam);
}

static void prompt_create_fonts(PromptState *ps) {
    ps->font_label = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Segoe UI");
    ps->font_button = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
}

static void prompt_create_brushes(PromptState *ps) {
    ps->brush_bg_dark = CreateSolidBrush(ps->colors->bg_dark);
    ps->brush_bg_card = CreateSolidBrush(ps->colors->bg_card);
    ps->brush_bg_card_hov = CreateSolidBrush(ps->colors->bg_card_hov);
}

static void prompt_destroy_gdi(PromptState *ps) {
    if (ps->font_label) DeleteObject(ps->font_label);
    if (ps->font_button) DeleteObject(ps->font_button);
    if (ps->brush_bg_dark) DeleteObject(ps->brush_bg_dark);
    if (ps->brush_bg_card) DeleteObject(ps->brush_bg_card);
    if (ps->brush_bg_card_hov) DeleteObject(ps->brush_bg_card_hov);
}

static void prompt_create_controls(HWND hwnd, PromptState *ps) {
    ps->edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                16, 34, PROMPT_W - 32, 24, hwnd, (HMENU)(INT_PTR)IDC_PROMPT_EDIT,
                                NULL, NULL);
    SendMessageW(ps->edit, WM_SETFONT, (WPARAM)ps->font_label, TRUE);
    g_edit_orig_proc = (WNDPROC)SetWindowLongPtrW(ps->edit, GWLP_WNDPROC, (LONG_PTR)prompt_edit_subclass_proc);

    ps->btn_ok = CreateWindowExW(0, L"BUTTON", L"OK",
                                  WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  PROMPT_W - 2 * (PROMPT_BTN_W + 12), 70, PROMPT_BTN_W, PROMPT_BTN_H,
                                  hwnd, (HMENU)(INT_PTR)IDC_PROMPT_OK, NULL, NULL);
    ps->btn_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel",
                                      WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                      PROMPT_W - (PROMPT_BTN_W + 12), 70, PROMPT_BTN_W, PROMPT_BTN_H,
                                      hwnd, (HMENU)(INT_PTR)IDC_PROMPT_CANCEL, NULL, NULL);
}

static void prompt_draw_button(PromptState *ps, const DRAWITEMSTRUCT *dis, bool hovered) {
    wchar_t text[32];
    HBRUSH brush = hovered ? ps->brush_bg_card_hov : ps->brush_bg_card;
    HPEN pen = CreatePen(PS_SOLID, 1, ps->colors->border);
    HGDIOBJ old_brush = SelectObject(dis->hDC, brush);
    HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
    RECT r = dis->rcItem;

    Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, hovered ? ps->colors->text_prim : ps->colors->text_muted);
    SelectObject(dis->hDC, ps->font_button);
    DrawTextW(dis->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static LRESULT prompt_handle_drawitem(PromptState *ps, LPARAM lParam) {
    const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
    if (dis->CtlID == IDC_PROMPT_OK) {
        prompt_draw_button(ps, dis, ps->ok_hovered);
        return TRUE;
    }
    if (dis->CtlID == IDC_PROMPT_CANCEL) {
        prompt_draw_button(ps, dis, ps->cancel_hovered);
        return TRUE;
    }
    return FALSE;
}

static void prompt_update_button_hover(HWND hwnd, PromptState *ps, int x, int y) {
    POINT pt = { x, y };
    RECT ok_rect, cancel_rect;
    bool over_ok, over_cancel;
    GetWindowRect(ps->btn_ok, &ok_rect);
    GetWindowRect(ps->btn_cancel, &cancel_rect);
    MapWindowPoints(HWND_DESKTOP, hwnd, (POINT *)&ok_rect, 2);
    MapWindowPoints(HWND_DESKTOP, hwnd, (POINT *)&cancel_rect, 2);
    ClientToScreen(hwnd, &pt);
    ScreenToClient(hwnd, &pt);

    over_ok = PtInRect(&ok_rect, pt) != FALSE;
    over_cancel = PtInRect(&cancel_rect, pt) != FALSE;
    if (over_ok != ps->ok_hovered) {
        ps->ok_hovered = over_ok;
        InvalidateRect(ps->btn_ok, NULL, FALSE);
    }
    if (over_cancel != ps->cancel_hovered) {
        ps->cancel_hovered = over_cancel;
        InvalidateRect(ps->btn_cancel, NULL, FALSE);
    }
}

static LRESULT prompt_handle_command(HWND hwnd, PromptState *ps, WPARAM wParam) {
    int id = LOWORD(wParam);
    if (id == IDC_PROMPT_OK) {
        GetWindowTextW(ps->edit, ps->result_text, (int)ARRAYSIZE(ps->result_text));
        ps->confirmed = true;
        ps->done = true;
        DestroyWindow(hwnd);
    } else if (id == IDC_PROMPT_CANCEL) {
        ps->confirmed = false;
        ps->done = true;
        DestroyWindow(hwnd);
    }
    return 0;
}

static void prompt_paint(HWND hwnd, PromptState *ps) {
    PAINTSTRUCT ps_paint;
    RECT client;
    RECT label_rect;
    HDC hdc = BeginPaint(hwnd, &ps_paint);
    GetClientRect(hwnd, &client);

    FillRect(hdc, &client, ps->brush_bg_dark);

    label_rect.left = 16;
    label_rect.top = 12;
    label_rect.right = client.right - 16;
    label_rect.bottom = 30;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, ps->colors->text_prim);
    SelectObject(hdc, ps->font_label);
    DrawTextW(hdc, ps->label_text, -1, &label_rect, DT_LEFT | DT_SINGLELINE);

    EndPaint(hwnd, &ps_paint);
}

static LRESULT CALLBACK prompt_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PromptState *ps = (PromptState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ps = (PromptState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ps);
            prompt_create_fonts(ps);
            prompt_create_brushes(ps);
            prompt_create_controls(hwnd, ps);
        } return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            prompt_paint(hwnd, ps);
            return 0;
        case WM_CTLCOLOREDIT:
            SetTextColor((HDC)wParam, ps->colors->text_prim);
            SetBkColor((HDC)wParam, ps->colors->bg_card);
            return (LRESULT)ps->brush_bg_card;
        case WM_DRAWITEM:
            return prompt_handle_drawitem(ps, lParam);
        case WM_MOUSEMOVE:
            prompt_update_button_hover(hwnd, ps, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_COMMAND:
            return prompt_handle_command(hwnd, ps, wParam);
        case WM_CLOSE:
            ps->confirmed = false;
            ps->done = true;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            prompt_destroy_gdi(ps);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void prompt_register_class(void) {
    static bool registered = false;
    WNDCLASSEXW wc;
    if (registered) return;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = prompt_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"LaunchBoxPromptDialog";
    RegisterClassExW(&wc);
    registered = true;
}

static const DWORD PROMPT_STYLE = WS_POPUP | WS_CAPTION | WS_SYSMENU;
static const DWORD PROMPT_EX_STYLE = WS_EX_DLGMODALFRAME;

static HWND prompt_create_window(HWND owner, const wchar_t *title, PromptState *ps) {
    RECT owner_rect;
    RECT window_rect = {0, 0, PROMPT_W, PROMPT_H};
    int window_w, window_h;
    int x, y;

    AdjustWindowRectEx(&window_rect, PROMPT_STYLE, FALSE, PROMPT_EX_STYLE);
    window_w = window_rect.right - window_rect.left;
    window_h = window_rect.bottom - window_rect.top;

    GetWindowRect(owner, &owner_rect);
    x = owner_rect.left + ((owner_rect.right - owner_rect.left) - window_w) / 2;
    y = owner_rect.top + ((owner_rect.bottom - owner_rect.top) - window_h) / 2;

    return CreateWindowExW(PROMPT_EX_STYLE, L"LaunchBoxPromptDialog", title, PROMPT_STYLE,
                            x, y, window_w, window_h, owner, NULL, GetModuleHandleW(NULL), ps);
}

static void prompt_run_modal_loop(HWND owner, HWND hwnd, PromptState *ps) {
    MSG msg;
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(ps->edit);
    SendMessageW(ps->edit, EM_SETSEL, 0, -1);

    while (!ps->done && GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd)) {
            if (IsDialogMessageW(hwnd, &msg)) continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
}

wchar_t *prompt_text_dialog(HWND owner, const Palette *colors,
                             const wchar_t *title, const wchar_t *label,
                             const wchar_t *initial_text) {
    PromptState ps;
    HWND hwnd;
    wchar_t *result = NULL;

    memset(&ps, 0, sizeof(ps));
    ps.colors = colors;
    ps.label_text = label;

    prompt_register_class();
    hwnd = prompt_create_window(owner, title, &ps);
    if (!hwnd) return NULL;

    if (initial_text && initial_text[0]) {
        SetWindowTextW(ps.edit, initial_text);
    }

    prompt_run_modal_loop(owner, hwnd, &ps);

    if (ps.confirmed) {
        result = _wcsdup(ps.result_text);
    }
    return result;
}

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
    ms->brush_bg_dark = CreateSolidBrush(ms->colors->bg_dark);
    ms->brush_bg_card = CreateSolidBrush(ms->colors->bg_card);
    ms->brush_bg_card_hov = CreateSolidBrush(ms->colors->bg_card_hov);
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
        ms->buttons[i] = CreateWindowExW(0, L"BUTTON", ms->button_labels[i],
                                          WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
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
    HPEN pen = CreatePen(PS_SOLID, 1, ms->colors->border);
    HGDIOBJ old_brush = SelectObject(dis->hDC, brush);
    HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
    RECT r = dis->rcItem;

    Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, hovered ? ms->colors->text_prim : ms->colors->text_muted);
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
    SetTextColor(hdc, ms->colors->text_prim);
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

    while (!ms.done && GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd)) {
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

static void menu_create_gdi(MenuState *ms) {
    ms->font_item = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH, L"Segoe UI");
    ms->brush_bg_card = CreateSolidBrush(ms->colors->bg_card);
    ms->brush_bg_card_hov = CreateSolidBrush(ms->colors->bg_card_hov);
    ms->pen_border = CreatePen(PS_SOLID, 1, ms->colors->border);
}

static void menu_destroy_gdi(MenuState *ms) {
    if (ms->font_item) DeleteObject(ms->font_item);
    if (ms->brush_bg_card) DeleteObject(ms->brush_bg_card);
    if (ms->brush_bg_card_hov) DeleteObject(ms->brush_bg_card_hov);
    if (ms->pen_border) DeleteObject(ms->pen_border);
}

static int menu_measure_width(MenuState *ms) {
    HDC hdc = GetDC(NULL);
    HGDIOBJ old_font = SelectObject(hdc, ms->font_item);
    int widest = MENU_MIN_W;
    int i;
    for (i = 0; i < ms->item_count; ++i) {
        RECT calc = {0, 0, 0, 0};
        int w;
        DrawTextW(hdc, ms->items[i], -1, &calc, DT_LEFT | DT_SINGLELINE | DT_CALCRECT);
        w = (calc.right - calc.left) + 2 * MENU_PAD_X;
        if (w > widest) widest = w;
    }
    SelectObject(hdc, old_font);
    ReleaseDC(NULL, hdc);
    return widest;
}

static int menu_hit_test_row(HWND hwnd, MenuState *ms, int screen_x, int screen_y) {
    POINT pt = { screen_x, screen_y };
    RECT client;
    int row;
    ScreenToClient(hwnd, &pt);
    GetClientRect(hwnd, &client);
    if (!PtInRect(&client, pt)) return -1;
    row = pt.y / MENU_ROW_H;
    if (row < 0 || row >= ms->item_count) return -1;
    return row;
}

static void menu_paint(HWND hwnd, MenuState *ms) {
    PAINTSTRUCT ps_paint;
    RECT client;
    int i;
    HDC hdc = BeginPaint(hwnd, &ps_paint);
    GetClientRect(hwnd, &client);

    for (i = 0; i < ms->item_count; ++i) {
        RECT row = { client.left, i * MENU_ROW_H, client.right, (i + 1) * MENU_ROW_H };
        RECT text_rect = row;
        bool hovered = (i == ms->hover_index);
        HBRUSH brush = hovered ? ms->brush_bg_card_hov : ms->brush_bg_card;
        FillRect(hdc, &row, brush);
        text_rect.left += MENU_PAD_X;
        text_rect.right -= MENU_PAD_X;
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, ms->colors->text_prim);
        SelectObject(hdc, ms->font_item);
        DrawTextW(hdc, ms->items[i], -1, &text_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }

    {
        HGDIOBJ old_pen = SelectObject(hdc, ms->pen_border);
        HGDIOBJ old_brush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, client.left, client.top, client.right, client.bottom);
        SelectObject(hdc, old_pen);
        SelectObject(hdc, old_brush);
    }

    EndPaint(hwnd, &ps_paint);
}

static void menu_update_hover(HWND hwnd, MenuState *ms, int x, int y) {
    POINT pt = { x, y };
    int new_hover;
    ClientToScreen(hwnd, &pt);
    new_hover = menu_hit_test_row(hwnd, ms, pt.x, pt.y);
    if (new_hover != ms->hover_index) {
        ms->hover_index = new_hover;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void menu_finish(HWND hwnd, MenuState *ms, int result) {
    HWND owner = ms->owner;
    ms->result = result;
    ms->done = true;
    ReleaseCapture();
    DestroyWindow(hwnd);
    if (owner) SetForegroundWindow(owner);
}

static void menu_handle_lbuttonup(HWND hwnd, MenuState *ms, int x, int y) {
    POINT pt = { x, y };
    ClientToScreen(hwnd, &pt);
    menu_finish(hwnd, ms, menu_hit_test_row(hwnd, ms, pt.x, pt.y));
}

static LRESULT CALLBACK menu_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MenuState *ms = (MenuState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ms = (MenuState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)ms);
        } return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            menu_paint(hwnd, ms);
            return 0;
        case WM_MOUSEMOVE:
            menu_update_hover(hwnd, ms, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            menu_handle_lbuttonup(hwnd, ms, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) menu_finish(hwnd, ms, -1);
            return 0;
        case WM_DESTROY:
            menu_destroy_gdi(ms);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void menu_register_class(void) {
    static bool registered = false;
    WNDCLASSEXW wc;
    if (registered) return;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    wc.lpfnWndProc = menu_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"LaunchBoxContextMenu";
    RegisterClassExW(&wc);
    registered = true;
}

static void menu_clamp_position(int *x, int *y, int width, int height) {
    int screen_w = GetSystemMetrics(SM_CXSCREEN);
    int screen_h = GetSystemMetrics(SM_CYSCREEN);
    if (*x + width > screen_w) *x = screen_w - width;
    if (*y + height > screen_h) *y = screen_h - height;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
}

int show_context_menu(HWND owner, const Palette *colors, int screen_x, int screen_y,
                       const wchar_t *const *items, int item_count) {
    MenuState ms;
    HWND hwnd;
    MSG msg;
    int width;
    int height;
    int x = screen_x;
    int y = screen_y;

    if (item_count <= 0) return -1;

    memset(&ms, 0, sizeof(ms));
    ms.owner = owner;
    ms.colors = colors;
    ms.items = items;
    ms.item_count = item_count;
    ms.hover_index = -1;
    ms.result = -1;

    menu_register_class();
    menu_create_gdi(&ms);
    width = menu_measure_width(&ms);
    height = item_count * MENU_ROW_H;
    menu_clamp_position(&x, &y, width, height);

    hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"LaunchBoxContextMenu", L"",
                            WS_POPUP, x, y, width, height, owner, NULL, GetModuleHandleW(NULL), &ms);
    if (!hwnd) {
        menu_destroy_gdi(&ms);
        return -1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetCapture(hwnd);

    while (!ms.done && GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_LBUTTONDOWN || msg.message == WM_RBUTTONDOWN) {
            POINT pt = msg.pt;
            RECT r;
            GetWindowRect(hwnd, &r);
            if (!PtInRect(&r, pt)) {
                menu_finish(hwnd, &ms, -1);
                break;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return ms.result;
}
