#include "text_prompt_dialog.h"
#include "modal_message_loop.h"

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

    while (!ps->done && modal_message_get(&msg) > 0) {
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
