#include "dialogs.h"
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shlwapi.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int get_modal_message(MSG *msg) {
    int result = GetMessageW(msg, NULL, 0, 0);
    if (result == 0) PostQuitMessage((int)msg->wParam);
    return result;
}

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shlwapi.lib")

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

static void prompt_create_fonts(PromptState *ps) {
    ps->font_label = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Segoe UI");
    ps->font_button = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
}

static void prompt_create_brushes(PromptState *ps) {
    ps->brush_bg_dark = CreateSolidBrush(ps->colors->application_background);
    ps->brush_bg_card = CreateSolidBrush(ps->colors->card_background);
    ps->brush_bg_card_hov = CreateSolidBrush(ps->colors->card_hover_background);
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
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                16, 34, PROMPT_W - 32, 24, hwnd, (HMENU)(INT_PTR)IDC_PROMPT_EDIT,
                                NULL, NULL);
    SendMessageW(ps->edit, WM_SETFONT, (WPARAM)ps->font_label, TRUE);

    ps->btn_ok = CreateWindowExW(0, L"BUTTON", L"OK",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
                                  PROMPT_W - 2 * (PROMPT_BTN_W + 12), 70, PROMPT_BTN_W, PROMPT_BTN_H,
                                  hwnd, (HMENU)(INT_PTR)IDC_PROMPT_OK, NULL, NULL);
    ps->btn_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                      PROMPT_W - (PROMPT_BTN_W + 12), 70, PROMPT_BTN_W, PROMPT_BTN_H,
                                      hwnd, (HMENU)(INT_PTR)IDC_PROMPT_CANCEL, NULL, NULL);
}

static void prompt_draw_button(PromptState *ps, const DRAWITEMSTRUCT *dis, bool hovered) {
    wchar_t text[32];
    HBRUSH brush = hovered ? ps->brush_bg_card_hov : ps->brush_bg_card;
    HPEN pen = CreatePen(PS_SOLID, 1, (dis->itemState & ODS_FOCUS) ? ps->colors->primary_accent : ps->colors->interface_border);
    HGDIOBJ old_brush = SelectObject(dis->hDC, brush);
    HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
    RECT r = dis->rcItem;

    Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, hovered ? ps->colors->primary_text : ps->colors->muted_text);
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
    SetTextColor(hdc, ps->colors->primary_text);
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
            SetTextColor((HDC)wParam, ps->colors->primary_text);
            SetBkColor((HDC)wParam, ps->colors->card_background);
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

    while (!ps->done && get_modal_message(&msg) > 0) {
        if (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd)) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_PROMPT_OK, BN_CLICKED), 0);
                continue;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_PROMPT_CANCEL, BN_CLICKED), 0);
                continue;
            }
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

    while (!ms.done && get_modal_message(&msg) > 0) {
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
    ms->brush_bg_card = CreateSolidBrush(ms->colors->card_background);
    ms->brush_bg_card_hov = CreateSolidBrush(ms->colors->card_hover_background);
    ms->pen_border = CreatePen(PS_SOLID, 1, ms->colors->interface_border);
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
        SetTextColor(hdc, ms->colors->primary_text);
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
    POINT pt = { *x, *y };
    HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(monitor, &mi);

    if (*x + width > mi.rcWork.right) *x = mi.rcWork.right - width;
    if (*y + height > mi.rcWork.bottom) *y = mi.rcWork.bottom - height;
    if (*x < mi.rcWork.left) *x = mi.rcWork.left;
    if (*y < mi.rcWork.top) *y = mi.rcWork.top;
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

    while (!ms.done && get_modal_message(&msg) > 0) {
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

enum {
    FORM_W = 560,
    FORM_LABEL_W = 130,
    FORM_FIELD_H = 22,
    FORM_ROW_GAP = 6,
    FORM_PAD = 16,
    FORM_SCRIPT_H = 96,
    FORM_HELP_H = 34,
    FORM_CHECK_H = 20,
    FORM_CHECK_BOX = 14,
    FORM_BTN_W = 90,
    FORM_BTN_H = 26,
    FORM_SOUND_FIELD_COUNT = 3,
    FORM_SOUND_BROWSE_W = 66,
    FORM_SOUND_PLAY_W = 46,
    FORM_SOUND_BUTTON_GAP = 4,
    FORM_FIELD_COUNT = 17,
    FORM_CHECK_COUNT = 4,
    FORM_RSS_URL_INDEX = 5,
    FORM_CARD_TYPE_INDEX = 6,
    FORM_PROMPT_LABEL_INDEX = 7,
    FORM_PROMPT_DEFAULT_INDEX = 8,
    FORM_PRIMARY_LABEL_INDEX = 9,
    FORM_SECONDARY_LABEL_INDEX = 10,
    FORM_SECONDARY_COMMAND_INDEX = 11,
    FORM_SECONDARY_ARGUMENTS_INDEX = 12,
    FORM_SOUND_INDEX = 13,
    FORM_SUCCESS_SOUND_INDEX = 14,
    FORM_FAILURE_SOUND_INDEX = 15,
    FORM_CATEGORY_INDEX = 16,
};

enum {
    IDC_FORM_FIELD_BASE = 700,
    IDC_FORM_SCRIPT = 730,
    IDC_FORM_CHECK_BASE = 731,
    IDC_FORM_SAVE = 740,
    IDC_FORM_CANCEL = 741,
    IDC_FORM_SOUND_BROWSE_BASE = 750,
    IDC_FORM_SOUND_PLAY_BASE = 760,
};

typedef struct {
    const Palette *colors;
    Entry *entry;
    const wchar_t *field_labels[FORM_FIELD_COUNT];
    HWND field_label_windows[FORM_FIELD_COUNT];
    HWND field_edits[FORM_FIELD_COUNT];
    HWND sound_browse_buttons[FORM_SOUND_FIELD_COUNT];
    HWND sound_play_buttons[FORM_SOUND_FIELD_COUNT];
    wchar_t field_values[FORM_FIELD_COUNT][512];
    const wchar_t *const *category_names;
    int category_count;
    const wchar_t *config_path;
    HWND script_edit;
    HWND type_help;
    wchar_t *script_value;
    const wchar_t *check_labels[FORM_CHECK_COUNT];
    HWND checks[FORM_CHECK_COUNT];
    bool check_values[FORM_CHECK_COUNT];
    HWND btn_save;
    HWND btn_cancel;
    bool save_hovered;
    bool cancel_hovered;
    HFONT font_label;
    HFONT font_button;
    HBRUSH brush_bg_dark;
    HBRUSH brush_bg_card;
    HBRUSH brush_bg_card_hov;
    bool confirmed;
    bool done;
} EntryFormState;

static void entry_form_create_fonts(EntryFormState *fs) {
    fs->font_label = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Segoe UI");
    fs->font_button = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
}

static void entry_form_create_brushes(EntryFormState *fs) {
    fs->brush_bg_dark = CreateSolidBrush(fs->colors->application_background);
    fs->brush_bg_card = CreateSolidBrush(fs->colors->card_background);
    fs->brush_bg_card_hov = CreateSolidBrush(fs->colors->card_hover_background);
}

static void entry_form_destroy_gdi(EntryFormState *fs) {
    if (fs->font_label) DeleteObject(fs->font_label);
    if (fs->font_button) DeleteObject(fs->font_button);
    if (fs->brush_bg_dark) DeleteObject(fs->brush_bg_dark);
    if (fs->brush_bg_card) DeleteObject(fs->brush_bg_card);
    if (fs->brush_bg_card_hov) DeleteObject(fs->brush_bg_card_hov);
}

static wchar_t *entry_form_join_script(const wchar_t *const *lines, int count) {
    size_t total = 1;
    wchar_t *joined;
    wchar_t *dst;
    int i;
    for (i = 0; i < count; ++i) total += wcslen(lines[i]) + 2;
    joined = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!joined) return NULL;
    dst = joined;
    for (i = 0; i < count; ++i) {
        size_t len = wcslen(lines[i]);
        memcpy(dst, lines[i], len * sizeof(wchar_t));
        dst += len;
        if (i + 1 < count) {
            *dst++ = L'\r';
            *dst++ = L'\n';
        }
    }
    *dst = L'\0';
    return joined;
}

static int entry_form_content_height(void) {
    int h = FORM_PAD;
    h += FORM_FIELD_COUNT * (FORM_FIELD_H + FORM_ROW_GAP);
    h += FORM_HELP_H + FORM_ROW_GAP;
    h += FORM_SCRIPT_H + FORM_ROW_GAP;
    h += FORM_CHECK_COUNT * (FORM_CHECK_H + FORM_ROW_GAP);
    h += FORM_BTN_H + FORM_PAD;
    return h;
}

static WNDPROC g_script_edit_orig_proc;

static LRESULT CALLBACK entry_form_script_subclass_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_GETDLGCODE) {
        LRESULT code = CallWindowProcW(g_script_edit_orig_proc, hwnd, msg, wParam, lParam);
        return code & ~(LRESULT)(DLGC_WANTTAB | DLGC_WANTALLKEYS);
    }
    return CallWindowProcW(g_script_edit_orig_proc, hwnd, msg, wParam, lParam);
}

static void entry_form_create_category_combo(HWND hwnd, EntryFormState *fs, int id, int x, int y, int w) {
    int i;
    fs->field_edits[FORM_CATEGORY_INDEX] = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                                                            CBS_DROPDOWN | CBS_AUTOHSCROLL,
                                                            x, y, w, FORM_FIELD_H * 8,
                                                            hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(fs->field_edits[FORM_CATEGORY_INDEX], WM_SETFONT, (WPARAM)fs->font_label, TRUE);
    for (i = 0; i < fs->category_count; ++i) {
        ComboBox_AddString(fs->field_edits[FORM_CATEGORY_INDEX], fs->category_names[i]);
    }
    SetWindowTextW(fs->field_edits[FORM_CATEGORY_INDEX], fs->field_values[FORM_CATEGORY_INDEX]);
}

typedef struct {
    const wchar_t *label;
    const wchar_t *value;
} CardTypeOption;

static const CardTypeOption g_card_types[] = {
    { L"Normal", L"" },
    { L"CPU Monitor", L"cpu" },
    { L"Memory Monitor", L"memory" },
    { L"Disk Monitor", L"disk" },
    { L"Network Monitor", L"network" },
    { L"Ethernet Activity", L"ethernet" },
    { L"Wi-Fi Activity", L"wifi-activity" },
    { L"Website Monitor (30s)", L"website" },
    { L"Application Monitor", L"process" },
    { L"General Status", L"status" },
    { L"Ping Monitor (30s)", L"ping" },
    { L"GPU Monitor", L"gpu" },
    { L"Battery Status", L"battery" },
    { L"Wi-Fi Status", L"wifi" },
    { L"Storage Free", L"storage" },
    { L"Prompt Action", L"prompt" },
    { L"Split Action", L"split" },
    { L"Application Toggle", L"toggle-process" },
    { L"Sound Only", L"sound" },
};

static bool entry_form_is_known_special_type(const wchar_t *card_type) {
    size_t i;
    if (!card_type || !card_type[0]) return false;
    for (i = 1; i < ARRAYSIZE(g_card_types); ++i) {
        if (_wcsicmp(card_type, g_card_types[i].value) == 0) return true;
    }
    return false;
}

static void entry_form_create_card_type_combo(HWND hwnd, EntryFormState *fs, int id, int x, int y, int w) {
    int i;
    int selected = -1;
    HWND combo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                                  x, y, w, FORM_FIELD_H * ((int)ARRAYSIZE(g_card_types) + 1),
                                  hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    fs->field_edits[FORM_CARD_TYPE_INDEX] = combo;
    SendMessageW(combo, WM_SETFONT, (WPARAM)fs->font_label, TRUE);
    for (i = 0; i < (int)ARRAYSIZE(g_card_types); ++i) {
        ComboBox_AddString(combo, g_card_types[i].label);
        if (_wcsicmp(fs->field_values[FORM_CARD_TYPE_INDEX], g_card_types[i].value) == 0) selected = i;
    }
    if (selected < 0 && fs->field_values[FORM_CARD_TYPE_INDEX][0]) {
        selected = ComboBox_AddString(combo, fs->field_values[FORM_CARD_TYPE_INDEX]);
    }
    ComboBox_SetCurSel(combo, selected >= 0 ? selected : 0);
}

static const wchar_t *entry_form_selected_card_type(const EntryFormState *fs) {
    int selected = ComboBox_GetCurSel(fs->field_edits[FORM_CARD_TYPE_INDEX]);
    if (selected >= 0 && selected < (int)ARRAYSIZE(g_card_types)) {
        return g_card_types[selected].value;
    }
    return L"";
}

static void entry_form_update_type_help(EntryFormState *fs) {
    const wchar_t *type = entry_form_selected_card_type(fs);
    const wchar_t *command_label = L"Command:";
    const wchar_t *help = L"Normal card: Command is the executable, document, or URI to launch.";
    if (_wcsicmp(type, L"website") == 0) {
        command_label = L"Website URL:";
        help = L"Enter a full HTTP(S) URL. The card checks it every 30 seconds; click opens it.";
    } else if (_wcsicmp(type, L"process") == 0) {
        command_label = L"Application:";
        help = L"Shows running state, PID, and CPU/RAM history for an executable. Click or right-click to start/restart it.";
    } else if (_wcsicmp(type, L"status") == 0) {
        help = L"Displays combined CPU, RAM, and uptime. Command is opened when the card is clicked.";
    } else if (_wcsicmp(type, L"ping") == 0) {
        command_label = L"Host or IP:";
        help = L"Pings a host every 30 seconds. Click refreshes it immediately.";
    } else if (_wcsicmp(type, L"storage") == 0) {
        command_label = L"Drive or path:";
        help = L"Displays free and used capacity. Click opens the configured location.";
    } else if (_wcsicmp(type, L"ethernet") == 0) {
        help = L"Displays receive and send activity for connected hardware Ethernet adapters. Click opens Ethernet settings.";
    } else if (_wcsicmp(type, L"wifi-activity") == 0) {
        help = L"Displays receive and send activity for connected hardware Wi-Fi adapters. Click opens Wi-Fi settings.";
    } else if (_wcsicmp(type, L"gpu") == 0) {
        help = L"Displays GPU activity and dedicated memory usage. Click opens Task Manager.";
    } else if (_wcsicmp(type, L"battery") == 0) {
        help = L"Displays charge, power source, and estimated runtime. Click opens power settings.";
    } else if (_wcsicmp(type, L"wifi") == 0) {
        help = L"Displays the connected network, signal quality, and link rates. Click opens Wi-Fi settings.";
    } else if (_wcsicmp(type, L"prompt") == 0) {
        help = L"Shows a native prompt, then replaces every {input} token in Command, Arguments, and embedded script lines.";
    } else if (_wcsicmp(type, L"split") == 0) {
        help = L"Adds two action buttons. Primary uses Command/Arguments; secondary uses the fields below.";
    } else if (_wcsicmp(type, L"toggle-process") == 0) {
        command_label = L"Application:";
        help = L"Shows an application state. Click starts it when stopped or stops it when running.";
    } else if (_wcsicmp(type, L"sound") == 0) {
        command_label = L"Command (unused):";
        help = L"Plays the Activation Sound without launching a command. WAV files are supported.";
    } else if (type[0]) {
        help = L"Built-in live card. Command controls the application opened when the card is clicked.";
    }
    if (fs->field_label_windows[2]) SetWindowTextW(fs->field_label_windows[2], command_label);
    if (fs->type_help) SetWindowTextW(fs->type_help, help);
}

static bool entry_form_field_is_visible(const EntryFormState *fs, int index) {
    const wchar_t *type = entry_form_selected_card_type(fs);
    if (_wcsicmp(type, L"sound") == 0 &&
        ((index >= 2 && index <= FORM_RSS_URL_INDEX) ||
         index == FORM_SUCCESS_SOUND_INDEX || index == FORM_FAILURE_SOUND_INDEX)) {
        return false;
    }
    if (index == FORM_RSS_URL_INDEX) return type[0] == L'\0';
    if (index >= FORM_PROMPT_LABEL_INDEX && index <= FORM_PROMPT_DEFAULT_INDEX) {
        return _wcsicmp(type, L"prompt") == 0;
    }
    if (index >= FORM_PRIMARY_LABEL_INDEX && index <= FORM_SECONDARY_ARGUMENTS_INDEX) {
        return _wcsicmp(type, L"split") == 0;
    }
    return true;
}

static void entry_form_layout_controls(HWND hwnd, EntryFormState *fs) {
    int y = FORM_PAD;
    int field_w = FORM_W - FORM_PAD - FORM_LABEL_W - FORM_PAD;
    int i;
    bool sound_only = _wcsicmp(entry_form_selected_card_type(fs), L"sound") == 0;
    RECT window_rect;
    RECT client_rect;
    int nonclient_w;
    int nonclient_h;

    for (i = 0; i < FORM_FIELD_COUNT; ++i) {
        bool visible = entry_form_field_is_visible(fs, i);
        int control_h = FORM_FIELD_H;
        bool sound_field = i >= FORM_SOUND_INDEX && i <= FORM_FAILURE_SOUND_INDEX;
        int sound_slot = i - FORM_SOUND_INDEX;
        ShowWindow(fs->field_label_windows[i], visible ? SW_SHOW : SW_HIDE);
        ShowWindow(fs->field_edits[i], visible ? SW_SHOW : SW_HIDE);
        if (sound_field) {
            ShowWindow(fs->sound_browse_buttons[sound_slot], visible ? SW_SHOW : SW_HIDE);
            ShowWindow(fs->sound_play_buttons[sound_slot], visible ? SW_SHOW : SW_HIDE);
        }
        if (!visible) continue;
        if (i == FORM_CARD_TYPE_INDEX) {
            control_h = FORM_FIELD_H * ((int)ARRAYSIZE(g_card_types) + 1);
        } else if (i == FORM_CATEGORY_INDEX) {
            control_h = FORM_FIELD_H * 8;
        }
        SetWindowPos(fs->field_label_windows[i], NULL, FORM_PAD, y + 3,
                     FORM_LABEL_W, FORM_FIELD_H, SWP_NOZORDER | SWP_NOACTIVATE);
        if (sound_field) {
            int edit_w = field_w - FORM_SOUND_PLAY_W - FORM_SOUND_BROWSE_W -
                         2 * FORM_SOUND_BUTTON_GAP;
            SetWindowPos(fs->field_edits[i], NULL, FORM_PAD + FORM_LABEL_W, y,
                         edit_w, control_h, SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(fs->sound_browse_buttons[sound_slot], NULL,
                         FORM_PAD + FORM_LABEL_W + edit_w + FORM_SOUND_BUTTON_GAP, y,
                         FORM_SOUND_BROWSE_W, FORM_FIELD_H, SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(fs->sound_play_buttons[sound_slot], NULL,
                         FORM_PAD + FORM_LABEL_W + edit_w + FORM_SOUND_BUTTON_GAP +
                         FORM_SOUND_BROWSE_W + FORM_SOUND_BUTTON_GAP, y,
                         FORM_SOUND_PLAY_W, FORM_FIELD_H, SWP_NOZORDER | SWP_NOACTIVATE);
        } else {
            SetWindowPos(fs->field_edits[i], NULL, FORM_PAD + FORM_LABEL_W, y,
                         field_w, control_h, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        y += FORM_FIELD_H + FORM_ROW_GAP;
    }

    SetWindowPos(fs->type_help, NULL, FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_HELP_H,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    y += FORM_HELP_H + FORM_ROW_GAP;
    ShowWindow(fs->script_edit, sound_only ? SW_HIDE : SW_SHOW);
    if (!sound_only) {
        SetWindowPos(fs->script_edit, NULL, FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_SCRIPT_H,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        y += FORM_SCRIPT_H + FORM_ROW_GAP;
    }
    for (i = 0; i < FORM_CHECK_COUNT; ++i) {
        ShowWindow(fs->checks[i], sound_only ? SW_HIDE : SW_SHOW);
        if (sound_only) continue;
        SetWindowPos(fs->checks[i], NULL, FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_CHECK_H,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        y += FORM_CHECK_H + FORM_ROW_GAP;
    }
    SetWindowPos(fs->btn_save, NULL, FORM_W - 2 * (FORM_BTN_W + 12), y,
                 FORM_BTN_W, FORM_BTN_H, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(fs->btn_cancel, NULL, FORM_W - (FORM_BTN_W + 12), y,
                 FORM_BTN_W, FORM_BTN_H, SWP_NOZORDER | SWP_NOACTIVATE);
    y += FORM_BTN_H + FORM_PAD;

    GetWindowRect(hwnd, &window_rect);
    GetClientRect(hwnd, &client_rect);
    nonclient_w = (window_rect.right - window_rect.left) - (client_rect.right - client_rect.left);
    nonclient_h = (window_rect.bottom - window_rect.top) - (client_rect.bottom - client_rect.top);
    SetWindowPos(hwnd, NULL, 0, 0, FORM_W + nonclient_w, y + nonclient_h,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(hwnd, NULL, TRUE);
}

static void entry_form_create_controls(HWND hwnd, EntryFormState *fs) {
    int y = FORM_PAD;
    int field_w = FORM_W - FORM_PAD - FORM_LABEL_W - FORM_PAD;
    int i;

    for (i = 0; i < FORM_FIELD_COUNT; ++i) {
        int id = IDC_FORM_FIELD_BASE + i;
        HWND label = CreateWindowExW(0, L"STATIC", fs->field_labels[i],
                                      WS_CHILD | WS_VISIBLE,
                                      FORM_PAD, y + 3, FORM_LABEL_W, FORM_FIELD_H, hwnd, NULL, NULL, NULL);
        fs->field_label_windows[i] = label;
        SendMessageW(label, WM_SETFONT, (WPARAM)fs->font_label, TRUE);
        if (i == FORM_CATEGORY_INDEX) {
            entry_form_create_category_combo(hwnd, fs, id, FORM_PAD + FORM_LABEL_W, y, field_w);
        } else if (i == FORM_CARD_TYPE_INDEX) {
            entry_form_create_card_type_combo(hwnd, fs, id, FORM_PAD + FORM_LABEL_W, y, field_w);
        } else {
            fs->field_edits[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", fs->field_values[i],
                                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                                  FORM_PAD + FORM_LABEL_W, y, field_w, FORM_FIELD_H,
                                                  hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
            SendMessageW(fs->field_edits[i], WM_SETFONT, (WPARAM)fs->font_label, TRUE);
            if (i >= FORM_SOUND_INDEX && i <= FORM_FAILURE_SOUND_INDEX) {
                int slot = i - FORM_SOUND_INDEX;
                fs->sound_browse_buttons[slot] = CreateWindowExW(0, L"BUTTON", L"Browse",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    0, 0, 0, 0, hwnd,
                    (HMENU)(INT_PTR)(IDC_FORM_SOUND_BROWSE_BASE + slot), NULL, NULL);
                fs->sound_play_buttons[slot] = CreateWindowExW(0, L"BUTTON", L"Play",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    0, 0, 0, 0, hwnd,
                    (HMENU)(INT_PTR)(IDC_FORM_SOUND_PLAY_BASE + slot), NULL, NULL);
                SendMessageW(fs->sound_browse_buttons[slot], WM_SETFONT, (WPARAM)fs->font_button, TRUE);
                SendMessageW(fs->sound_play_buttons[slot], WM_SETFONT, (WPARAM)fs->font_button, TRUE);
            }
        }
        y += FORM_FIELD_H + FORM_ROW_GAP;
    }

    fs->type_help = CreateWindowExW(0, L"STATIC", L"",
                                     WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_HELP_H,
                                     hwnd, NULL, NULL, NULL);
    SendMessageW(fs->type_help, WM_SETFONT, (WPARAM)fs->font_label, TRUE);
    entry_form_update_type_help(fs);
    y += FORM_HELP_H + FORM_ROW_GAP;

    fs->script_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", fs->script_value ? fs->script_value : L"",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                                       ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                                       FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_SCRIPT_H,
                                       hwnd, (HMENU)(INT_PTR)IDC_FORM_SCRIPT, NULL, NULL);
    SendMessageW(fs->script_edit, WM_SETFONT, (WPARAM)fs->font_label, TRUE);
    g_script_edit_orig_proc = (WNDPROC)SetWindowLongPtrW(fs->script_edit, GWLP_WNDPROC,
                                                          (LONG_PTR)entry_form_script_subclass_proc);
    y += FORM_SCRIPT_H + FORM_ROW_GAP;

    for (i = 0; i < FORM_CHECK_COUNT; ++i) {
        int id = IDC_FORM_CHECK_BASE + i;
        fs->checks[i] = CreateWindowExW(0, L"BUTTON", fs->check_labels[i],
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                         FORM_PAD, y, FORM_W - 2 * FORM_PAD, FORM_CHECK_H,
                                         hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
        y += FORM_CHECK_H + FORM_ROW_GAP;
    }

    fs->btn_save = CreateWindowExW(0, L"BUTTON", L"Save",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
                                    FORM_W - 2 * (FORM_BTN_W + 12), y, FORM_BTN_W, FORM_BTN_H,
                                    hwnd, (HMENU)(INT_PTR)IDC_FORM_SAVE, NULL, NULL);
    fs->btn_cancel = CreateWindowExW(0, L"BUTTON", L"Cancel",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                      FORM_W - (FORM_BTN_W + 12), y, FORM_BTN_W, FORM_BTN_H,
                                      hwnd, (HMENU)(INT_PTR)IDC_FORM_CANCEL, NULL, NULL);
    entry_form_layout_controls(hwnd, fs);
}

static void entry_form_draw_button(EntryFormState *fs, const DRAWITEMSTRUCT *dis, bool hovered) {
    wchar_t text[32];
    HBRUSH brush = hovered ? fs->brush_bg_card_hov : fs->brush_bg_card;
    HPEN pen = CreatePen(PS_SOLID, 1, (dis->itemState & ODS_FOCUS) ? fs->colors->primary_accent : fs->colors->interface_border);
    HGDIOBJ old_brush = SelectObject(dis->hDC, brush);
    HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
    RECT r = dis->rcItem;

    Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, hovered ? fs->colors->primary_text : fs->colors->muted_text);
    SelectObject(dis->hDC, fs->font_button);
    DrawTextW(dis->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void entry_form_draw_checkbox(EntryFormState *fs, const DRAWITEMSTRUCT *dis, bool checked) {
    wchar_t text[64];
    RECT box = { dis->rcItem.left, dis->rcItem.top + (FORM_CHECK_H - FORM_CHECK_BOX) / 2,
                 dis->rcItem.left + FORM_CHECK_BOX, dis->rcItem.top + (FORM_CHECK_H - FORM_CHECK_BOX) / 2 + FORM_CHECK_BOX };
    RECT text_rect = dis->rcItem;
    HPEN pen = CreatePen(PS_SOLID, 1, (dis->itemState & ODS_FOCUS) ? fs->colors->primary_accent : fs->colors->interface_border);
    HGDIOBJ old_brush;
    HGDIOBJ old_pen;

    FillRect(dis->hDC, &dis->rcItem, fs->brush_bg_dark);

    old_brush = SelectObject(dis->hDC, checked ? fs->brush_bg_card_hov : fs->brush_bg_card);
    old_pen = SelectObject(dis->hDC, pen);

    Rectangle(dis->hDC, box.left, box.top, box.right, box.bottom);
    SelectObject(dis->hDC, old_brush);
    SelectObject(dis->hDC, old_pen);
    DeleteObject(pen);

    if (checked) {
        RECT mark = { box.left + 3, box.top + 3, box.right - 3, box.bottom - 3 };
        HBRUSH mark_brush = CreateSolidBrush(fs->colors->primary_accent);
        FillRect(dis->hDC, &mark, mark_brush);
        DeleteObject(mark_brush);
    }

    GetWindowTextW(dis->hwndItem, text, (int)ARRAYSIZE(text));
    text_rect.left = box.right + 8;
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, fs->colors->primary_text);
    SelectObject(dis->hDC, fs->font_label);
    DrawTextW(dis->hDC, text, -1, &text_rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static int entry_form_check_index_from_id(int id) {
    return id - IDC_FORM_CHECK_BASE;
}

static void entry_form_resolve_sound_path(const EntryFormState *fs, const wchar_t *value,
                                          wchar_t *resolved, size_t resolved_count) {
    wchar_t base[MAX_PATH];
    if (!value || !value[0]) {
        resolved[0] = L'\0';
        return;
    }
    if (!PathIsRelativeW(value) || !fs->config_path || !fs->config_path[0]) {
        wcsncpy_s(resolved, resolved_count, value, _TRUNCATE);
        return;
    }
    wcsncpy_s(base, ARRAYSIZE(base), fs->config_path, _TRUNCATE);
    PathRemoveFileSpecW(base);
    if (!PathCombineW(resolved, base, value)) resolved[0] = L'\0';
}

static void entry_form_browse_sound(HWND hwnd, EntryFormState *fs, int slot) {
    OPENFILENAMEW ofn;
    wchar_t path[MAX_PATH] = L"";
    wchar_t resolved[MAX_PATH];
    if (slot < 0 || slot >= FORM_SOUND_FIELD_COUNT) return;
    GetWindowTextW(fs->field_edits[FORM_SOUND_INDEX + slot], path, ARRAYSIZE(path));
    entry_form_resolve_sound_path(fs, path, resolved, ARRAYSIZE(resolved));
    if (resolved[0]) wcsncpy_s(path, ARRAYSIZE(path), resolved, _TRUNCATE);
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Wave audio (*.wav)\0*.wav\0All files (*.*)\0*.*\0\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = ARRAYSIZE(path);
    ofn.lpstrDefExt = L"wav";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        SetWindowTextW(fs->field_edits[FORM_SOUND_INDEX + slot], path);
    }
}

static void entry_form_preview_sound(EntryFormState *fs, int slot) {
    wchar_t value[512];
    wchar_t resolved[MAX_PATH];
    if (slot < 0 || slot >= FORM_SOUND_FIELD_COUNT) return;
    GetWindowTextW(fs->field_edits[FORM_SOUND_INDEX + slot], value, ARRAYSIZE(value));
    entry_form_resolve_sound_path(fs, value, resolved, ARRAYSIZE(resolved));
    if (resolved[0]) PlaySoundW(resolved, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

static LRESULT entry_form_handle_drawitem(EntryFormState *fs, LPARAM lParam) {
    const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
    int check_index = entry_form_check_index_from_id((int)dis->CtlID);

    if (dis->CtlID == IDC_FORM_SAVE) {
        entry_form_draw_button(fs, dis, fs->save_hovered);
        return TRUE;
    }
    if (dis->CtlID == IDC_FORM_CANCEL) {
        entry_form_draw_button(fs, dis, fs->cancel_hovered);
        return TRUE;
    }
    if (check_index >= 0 && check_index < FORM_CHECK_COUNT) {
        entry_form_draw_checkbox(fs, dis, fs->check_values[check_index]);
        return TRUE;
    }
    return FALSE;
}

static void entry_form_update_button_hover(HWND hwnd, EntryFormState *fs, int x, int y) {
    POINT pt = { x, y };
    RECT save_rect, cancel_rect;
    bool over_save, over_cancel;
    ClientToScreen(hwnd, &pt);
    GetWindowRect(fs->btn_save, &save_rect);
    GetWindowRect(fs->btn_cancel, &cancel_rect);

    over_save = PtInRect(&save_rect, pt) != FALSE;
    over_cancel = PtInRect(&cancel_rect, pt) != FALSE;
    if (over_save != fs->save_hovered) {
        fs->save_hovered = over_save;
        InvalidateRect(fs->btn_save, NULL, FALSE);
    }
    if (over_cancel != fs->cancel_hovered) {
        fs->cancel_hovered = over_cancel;
        InvalidateRect(fs->btn_cancel, NULL, FALSE);
    }
}

static bool entry_form_collect_values(EntryFormState *fs) {
    int i;
    for (i = 0; i < FORM_FIELD_COUNT; ++i) {
        if (i == FORM_CARD_TYPE_INDEX) {
            int selected = ComboBox_GetCurSel(fs->field_edits[i]);
            if (selected >= 0 && selected < (int)ARRAYSIZE(g_card_types)) {
                wcscpy_s(fs->field_values[i], ARRAYSIZE(fs->field_values[i]), g_card_types[selected].value);
            } else {
                GetWindowTextW(fs->field_edits[i], fs->field_values[i], (int)ARRAYSIZE(fs->field_values[i]));
            }
        } else {
            GetWindowTextW(fs->field_edits[i], fs->field_values[i], (int)ARRAYSIZE(fs->field_values[i]));
        }
    }
    {
        int len = GetWindowTextLengthW(fs->script_edit);
        wchar_t *script_value = (wchar_t *)calloc((size_t)len + 1, sizeof(wchar_t));
        if (!script_value) return false;
        GetWindowTextW(fs->script_edit, script_value, len + 1);
        free(fs->script_value);
        fs->script_value = script_value;
    }
    return true;
}

static LRESULT entry_form_handle_command(HWND hwnd, EntryFormState *fs, WPARAM wParam) {
    int id = LOWORD(wParam);
    int check_index = entry_form_check_index_from_id(id);

    if (id >= IDC_FORM_SOUND_BROWSE_BASE &&
        id < IDC_FORM_SOUND_BROWSE_BASE + FORM_SOUND_FIELD_COUNT) {
        entry_form_browse_sound(hwnd, fs, id - IDC_FORM_SOUND_BROWSE_BASE);
        return 0;
    }
    if (id >= IDC_FORM_SOUND_PLAY_BASE &&
        id < IDC_FORM_SOUND_PLAY_BASE + FORM_SOUND_FIELD_COUNT) {
        entry_form_preview_sound(fs, id - IDC_FORM_SOUND_PLAY_BASE);
        return 0;
    }

    if (id == IDC_FORM_FIELD_BASE + FORM_CARD_TYPE_INDEX && HIWORD(wParam) == CBN_SELCHANGE) {
        entry_form_update_type_help(fs);
        entry_form_layout_controls(hwnd, fs);
        return 0;
    }

    if (id == IDC_FORM_SAVE) {
        if (!entry_form_collect_values(fs)) {
            show_message_dialog(hwnd, fs->colors, L"LaunchBox Error",
                                L"There was not enough memory to collect the card values.");
            return 0;
        }
        fs->confirmed = true;
        fs->done = true;
        DestroyWindow(hwnd);
        return 0;
    }
    if (id == IDC_FORM_CANCEL) {
        fs->confirmed = false;
        fs->done = true;
        DestroyWindow(hwnd);
        return 0;
    }
    if (check_index >= 0 && check_index < FORM_CHECK_COUNT && HIWORD(wParam) == BN_CLICKED) {
        fs->check_values[check_index] = !fs->check_values[check_index];
        InvalidateRect(fs->checks[check_index], NULL, FALSE);
        return 0;
    }
    return 0;
}

static void entry_form_paint(HWND hwnd, EntryFormState *fs) {
    PAINTSTRUCT ps_paint;
    RECT client;
    HDC hdc = BeginPaint(hwnd, &ps_paint);
    GetClientRect(hwnd, &client);
    FillRect(hdc, &client, fs->brush_bg_dark);
    EndPaint(hwnd, &ps_paint);
}

static LRESULT CALLBACK entry_form_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    EntryFormState *fs = (EntryFormState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            fs = (EntryFormState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)fs);
            entry_form_create_fonts(fs);
            entry_form_create_brushes(fs);
            entry_form_create_controls(hwnd, fs);
        } return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            entry_form_paint(hwnd, fs);
            return 0;
        case WM_CTLCOLORSTATIC:
            SetTextColor((HDC)wParam, fs->colors->primary_text);
            SetBkMode((HDC)wParam, TRANSPARENT);
            return (LRESULT)fs->brush_bg_dark;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            SetTextColor((HDC)wParam, fs->colors->primary_text);
            SetBkColor((HDC)wParam, fs->colors->card_background);
            return (LRESULT)fs->brush_bg_card;
        case WM_DRAWITEM:
            return entry_form_handle_drawitem(fs, lParam);
        case WM_MOUSEMOVE:
            entry_form_update_button_hover(hwnd, fs, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_COMMAND:
            return entry_form_handle_command(hwnd, fs, wParam);
        case WM_CLOSE:
            fs->confirmed = false;
            fs->done = true;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            entry_form_destroy_gdi(fs);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

static void entry_form_register_class(void) {
    static bool registered = false;
    WNDCLASSEXW wc;
    if (registered) return;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = entry_form_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"LaunchBoxEntryForm";
    RegisterClassExW(&wc);
    registered = true;
}

static HWND entry_form_create_window(HWND owner, EntryFormState *fs) {
    RECT owner_rect;
    RECT window_rect = {0, 0, FORM_W, entry_form_content_height()};
    int window_w, window_h;
    int x, y;
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD ex_style = WS_EX_DLGMODALFRAME;

    AdjustWindowRectEx(&window_rect, style, FALSE, ex_style);
    window_w = window_rect.right - window_rect.left;
    window_h = window_rect.bottom - window_rect.top;

    GetWindowRect(owner, &owner_rect);
    x = owner_rect.left + ((owner_rect.right - owner_rect.left) - window_w) / 2;
    y = owner_rect.top + ((owner_rect.bottom - owner_rect.top) - window_h) / 2;

    return CreateWindowExW(ex_style, L"LaunchBoxEntryForm", L"Edit Card", style,
                            x, y, window_w, window_h, owner, NULL, GetModuleHandleW(NULL), fs);
}

static bool entry_form_handle_enter_escape(HWND hwnd, EntryFormState *fs, const MSG *msg) {
    if (msg->message != WM_KEYDOWN) return false;
    if (msg->wParam == VK_ESCAPE) {
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_FORM_CANCEL, BN_CLICKED), 0);
        return true;
    }
    if (msg->wParam == VK_RETURN && msg->hwnd != fs->script_edit) {
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_FORM_SAVE, BN_CLICKED), 0);
        return true;
    }
    return false;
}

static void entry_form_run_modal_loop(HWND owner, HWND hwnd, EntryFormState *fs) {
    MSG msg;
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(fs->field_edits[0]);

    while (!fs->done && get_modal_message(&msg) > 0) {
        if (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd)) {
            if (entry_form_handle_enter_escape(hwnd, fs, &msg)) continue;
            if (IsDialogMessageW(hwnd, &msg)) continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
}

static bool entry_form_split_script(const wchar_t *script_value,
                                    wchar_t ***out_lines, int *out_count) {
    wchar_t **lines = NULL;
    int count = 0;
    const wchar_t *cursor = script_value;

    while (cursor && *cursor) {
        const wchar_t *line_end = cursor;
        const wchar_t *next;
        wchar_t **grown;
        size_t line_len;
        while (*line_end && *line_end != L'\r' && *line_end != L'\n') line_end++;
        line_len = (size_t)(line_end - cursor);

        grown = (wchar_t **)realloc(lines, (size_t)(count + 1) * sizeof(wchar_t *));
        if (!grown) goto fail;
        lines = grown;
        lines[count] = (wchar_t *)calloc(line_len + 1, sizeof(wchar_t));
        if (!lines[count]) goto fail;
        memcpy(lines[count], cursor, line_len * sizeof(wchar_t));
        count++;

        next = line_end;
        if (*next == L'\r') next++;
        if (*next == L'\n') next++;
        cursor = next;
    }

    *out_lines = lines;
    *out_count = count;
    return true;

fail:
    while (count > 0) free(lines[--count]);
    free(lines);
    return false;
}

static bool entry_form_replace_text(wchar_t **target, const wchar_t *value) {
    wchar_t *replacement = _wcsdup(value ? value : L"");
    if (!replacement) return false;
    free(*target);
    *target = replacement;
    return true;
}

static bool entry_form_apply_values(EntryFormState *fs, Entry *entry) {
    Entry updated;
    wchar_t **script_lines = NULL;
    int script_count = 0;
    int i;
    if (!entry_clone(&updated, entry)) return false;
    if (!entry_form_split_script(fs->script_value, &script_lines, &script_count) ||
        !entry_form_replace_text(&updated.title, fs->field_values[0]) ||
        !entry_form_replace_text(&updated.description, fs->field_values[1]) ||
        !entry_form_replace_text(&updated.command, fs->field_values[2]) ||
        !entry_form_replace_text(&updated.arguments, fs->field_values[3]) ||
        !entry_form_replace_text(&updated.working_directory, fs->field_values[4]) ||
        !entry_form_replace_text(&updated.rss_url, fs->field_values[FORM_RSS_URL_INDEX]) ||
        !entry_form_replace_text(&updated.card_type, fs->field_values[FORM_CARD_TYPE_INDEX]) ||
        !entry_form_replace_text(&updated.prompt_label, fs->field_values[FORM_PROMPT_LABEL_INDEX]) ||
        !entry_form_replace_text(&updated.prompt_default, fs->field_values[FORM_PROMPT_DEFAULT_INDEX]) ||
        !entry_form_replace_text(&updated.primary_label, fs->field_values[FORM_PRIMARY_LABEL_INDEX]) ||
        !entry_form_replace_text(&updated.secondary_label, fs->field_values[FORM_SECONDARY_LABEL_INDEX]) ||
        !entry_form_replace_text(&updated.secondary_command, fs->field_values[FORM_SECONDARY_COMMAND_INDEX]) ||
        !entry_form_replace_text(&updated.secondary_arguments, fs->field_values[FORM_SECONDARY_ARGUMENTS_INDEX]) ||
        !entry_form_replace_text(&updated.sound, fs->field_values[FORM_SOUND_INDEX]) ||
        !entry_form_replace_text(&updated.success_sound, fs->field_values[FORM_SUCCESS_SOUND_INDEX]) ||
        !entry_form_replace_text(&updated.failure_sound, fs->field_values[FORM_FAILURE_SOUND_INDEX]) ||
        !entry_form_replace_text(&updated.category, fs->field_values[FORM_CATEGORY_INDEX]) ||
        (entry_form_is_known_special_type(updated.card_type) &&
         !entry_form_replace_text(&updated.rss_url, L""))) {
        for (i = 0; i < script_count; ++i) free(script_lines[i]);
        free(script_lines);
        free_entry(&updated);
        return false;
    }
    for (i = 0; i < updated.script_count; ++i) free(updated.script_lines[i]);
    free(updated.script_lines);
    updated.script_lines = script_lines;
    updated.script_count = script_count;
    updated.run_hidden = fs->check_values[0];
    updated.keep_open = fs->check_values[1];
    updated.elevated = fs->check_values[2];
    updated.confirm_before_launch = fs->check_values[3];
    free_entry(entry);
    *entry = updated;
    return true;
}

bool prompt_entry_dialog(HWND owner, const Palette *colors, Entry *entry,
                          const wchar_t *const *category_names, int category_count,
                          const wchar_t *config_path) {
    EntryFormState fs;
    HWND hwnd;

    memset(&fs, 0, sizeof(fs));
    fs.colors = colors;
    fs.category_names = category_names;
    fs.category_count = category_count;
    fs.config_path = config_path;
    fs.field_labels[0] = L"Title:";
    fs.field_labels[1] = L"Description:";
    fs.field_labels[2] = L"Command:";
    fs.field_labels[3] = L"Arguments:";
    fs.field_labels[4] = L"Working Dir:";
    fs.field_labels[FORM_RSS_URL_INDEX] = L"RSS Feed URL:";
    fs.field_labels[FORM_CARD_TYPE_INDEX] = L"Card Type:";
    fs.field_labels[FORM_PROMPT_LABEL_INDEX] = L"Prompt Label:";
    fs.field_labels[FORM_PROMPT_DEFAULT_INDEX] = L"Prompt Default:";
    fs.field_labels[FORM_PRIMARY_LABEL_INDEX] = L"Primary Label:";
    fs.field_labels[FORM_SECONDARY_LABEL_INDEX] = L"Secondary Label:";
    fs.field_labels[FORM_SECONDARY_COMMAND_INDEX] = L"Secondary Command:";
    fs.field_labels[FORM_SECONDARY_ARGUMENTS_INDEX] = L"Secondary Arguments:";
    fs.field_labels[FORM_SOUND_INDEX] = L"Activation Sound:";
    fs.field_labels[FORM_SUCCESS_SOUND_INDEX] = L"Success Sound:";
    fs.field_labels[FORM_FAILURE_SOUND_INDEX] = L"Failure Sound:";
    fs.field_labels[FORM_CATEGORY_INDEX] = L"Category:";
    wcsncpy_s(fs.field_values[0], ARRAYSIZE(fs.field_values[0]), entry->title ? entry->title : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[1], ARRAYSIZE(fs.field_values[1]), entry->description ? entry->description : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[2], ARRAYSIZE(fs.field_values[2]), entry->command ? entry->command : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[3], ARRAYSIZE(fs.field_values[3]), entry->arguments ? entry->arguments : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[4], ARRAYSIZE(fs.field_values[4]), entry->working_directory ? entry->working_directory : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_RSS_URL_INDEX], ARRAYSIZE(fs.field_values[FORM_RSS_URL_INDEX]),
              entry->rss_url ? entry->rss_url : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_CARD_TYPE_INDEX], ARRAYSIZE(fs.field_values[FORM_CARD_TYPE_INDEX]),
              entry->card_type ? entry->card_type : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_PROMPT_LABEL_INDEX], ARRAYSIZE(fs.field_values[FORM_PROMPT_LABEL_INDEX]),
              entry->prompt_label ? entry->prompt_label : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_PROMPT_DEFAULT_INDEX], ARRAYSIZE(fs.field_values[FORM_PROMPT_DEFAULT_INDEX]),
              entry->prompt_default ? entry->prompt_default : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_PRIMARY_LABEL_INDEX], ARRAYSIZE(fs.field_values[FORM_PRIMARY_LABEL_INDEX]),
              entry->primary_label ? entry->primary_label : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_SECONDARY_LABEL_INDEX], ARRAYSIZE(fs.field_values[FORM_SECONDARY_LABEL_INDEX]),
              entry->secondary_label ? entry->secondary_label : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_SECONDARY_COMMAND_INDEX], ARRAYSIZE(fs.field_values[FORM_SECONDARY_COMMAND_INDEX]),
              entry->secondary_command ? entry->secondary_command : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_SECONDARY_ARGUMENTS_INDEX], ARRAYSIZE(fs.field_values[FORM_SECONDARY_ARGUMENTS_INDEX]),
              entry->secondary_arguments ? entry->secondary_arguments : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_SOUND_INDEX], ARRAYSIZE(fs.field_values[FORM_SOUND_INDEX]),
              entry->sound ? entry->sound : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_SUCCESS_SOUND_INDEX], ARRAYSIZE(fs.field_values[FORM_SUCCESS_SOUND_INDEX]),
              entry->success_sound ? entry->success_sound : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_FAILURE_SOUND_INDEX], ARRAYSIZE(fs.field_values[FORM_FAILURE_SOUND_INDEX]),
              entry->failure_sound ? entry->failure_sound : L"", _TRUNCATE);
    wcsncpy_s(fs.field_values[FORM_CATEGORY_INDEX], ARRAYSIZE(fs.field_values[FORM_CATEGORY_INDEX]),
              entry->category ? entry->category : L"", _TRUNCATE);
    fs.script_value = entry_form_join_script((const wchar_t *const *)entry->script_lines, entry->script_count);
    fs.check_labels[0] = L"Run Hidden";
    fs.check_labels[1] = L"Keep Window Open";
    fs.check_labels[2] = L"Requires Admin";
    fs.check_labels[3] = L"Confirm Before Launch";
    fs.check_values[0] = entry->run_hidden;
    fs.check_values[1] = entry->keep_open;
    fs.check_values[2] = entry->elevated;
    fs.check_values[3] = entry->confirm_before_launch;

    entry_form_register_class();
    hwnd = entry_form_create_window(owner, &fs);
    if (!hwnd) {
        free(fs.script_value);
        return false;
    }

    entry_form_run_modal_loop(owner, hwnd, &fs);

    if (fs.confirmed) {
        if (!entry_form_apply_values(&fs, entry)) {
            show_message_dialog(owner, colors, L"LaunchBox Error",
                                L"There was not enough memory to save the card values.");
            fs.confirmed = false;
        }
    }
    free(fs.script_value);
    return fs.confirmed;
}
