#include "entry_editor_dialog.h"
#include "message_dialog.h"
#include "modal_message_loop.h"
#include "../entry_kind.h"
#include "../entries/entry_editor_values.h"
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shlwapi.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shlwapi.lib")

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
    FORM_FIELD_COUNT = ENTRY_EDITOR_FIELD_COUNT,
    FORM_CHECK_COUNT = ENTRY_EDITOR_CHECK_COUNT,
    FORM_RSS_URL_INDEX = ENTRY_EDITOR_RSS_URL_FIELD,
    FORM_CARD_TYPE_INDEX = ENTRY_EDITOR_CARD_TYPE_FIELD,
    FORM_PROMPT_LABEL_INDEX = ENTRY_EDITOR_PROMPT_LABEL_FIELD,
    FORM_PROMPT_DEFAULT_INDEX = ENTRY_EDITOR_PROMPT_DEFAULT_FIELD,
    FORM_PRIMARY_LABEL_INDEX = ENTRY_EDITOR_PRIMARY_LABEL_FIELD,
    FORM_SECONDARY_LABEL_INDEX = ENTRY_EDITOR_SECONDARY_LABEL_FIELD,
    FORM_SECONDARY_COMMAND_INDEX = ENTRY_EDITOR_SECONDARY_COMMAND_FIELD,
    FORM_SECONDARY_ARGUMENTS_INDEX = ENTRY_EDITOR_SECONDARY_ARGUMENTS_FIELD,
    FORM_SOUND_INDEX = ENTRY_EDITOR_SOUND_FIELD,
    FORM_SUCCESS_SOUND_INDEX = ENTRY_EDITOR_SUCCESS_SOUND_FIELD,
    FORM_FAILURE_SOUND_INDEX = ENTRY_EDITOR_FAILURE_SOUND_FIELD,
    FORM_CATEGORY_INDEX = ENTRY_EDITOR_CATEGORY_FIELD,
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
    EntryEditorValues values;
    const wchar_t *const *category_names;
    int category_count;
    const wchar_t *config_path;
    HWND script_edit;
    HWND type_help;
    const wchar_t *check_labels[FORM_CHECK_COUNT];
    HWND checks[FORM_CHECK_COUNT];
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
    SetWindowTextW(fs->field_edits[FORM_CATEGORY_INDEX], fs->values.fields[FORM_CATEGORY_INDEX]);
}

static void entry_form_create_card_type_combo(HWND hwnd, EntryFormState *fs, int id, int x, int y, int w) {
    int i;
    int selected = -1;
    HWND combo = CreateWindowExW(WS_EX_CLIENTEDGE, L"COMBOBOX", L"",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                                  x, y, w, FORM_FIELD_H * ((int)card_type_count() + 1),
                                  hwnd, (HMENU)(INT_PTR)id, NULL, NULL);
    fs->field_edits[FORM_CARD_TYPE_INDEX] = combo;
    SendMessageW(combo, WM_SETFONT, (WPARAM)fs->font_label, TRUE);
    for (i = 0; i < (int)card_type_count(); ++i) {
        const CardTypeDescriptor *type = card_type_at((size_t)i);
        ComboBox_AddString(combo, type->label);
        if (_wcsicmp(fs->values.fields[FORM_CARD_TYPE_INDEX], type->value) == 0) selected = i;
    }
    if (selected < 0 && fs->values.fields[FORM_CARD_TYPE_INDEX][0]) {
        selected = ComboBox_AddString(combo, fs->values.fields[FORM_CARD_TYPE_INDEX]);
    }
    ComboBox_SetCurSel(combo, selected >= 0 ? selected : 0);
}

static const wchar_t *entry_form_selected_card_type(const EntryFormState *fs) {
    int selected = ComboBox_GetCurSel(fs->field_edits[FORM_CARD_TYPE_INDEX]);
    if (selected >= 0 && selected < (int)card_type_count()) {
        return card_type_at((size_t)selected)->value;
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
            control_h = FORM_FIELD_H * ((int)card_type_count() + 1);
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
            fs->field_edits[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", fs->values.fields[i],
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

    fs->script_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", fs->values.script ? fs->values.script : L"",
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
        entry_form_draw_checkbox(fs, dis, fs->values.checks[check_index]);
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
            if (selected >= 0 && selected < (int)card_type_count()) {
                wcscpy_s(fs->values.fields[i], ARRAYSIZE(fs->values.fields[i]),
                          card_type_at((size_t)selected)->value);
            } else {
                GetWindowTextW(fs->field_edits[i], fs->values.fields[i], (int)ARRAYSIZE(fs->values.fields[i]));
            }
        } else {
            GetWindowTextW(fs->field_edits[i], fs->values.fields[i], (int)ARRAYSIZE(fs->values.fields[i]));
        }
    }
    {
        int len = GetWindowTextLengthW(fs->script_edit);
        wchar_t *script_value = (wchar_t *)calloc((size_t)len + 1, sizeof(wchar_t));
        if (!script_value) return false;
        GetWindowTextW(fs->script_edit, script_value, len + 1);
        free(fs->values.script);
        fs->values.script = script_value;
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
        fs->values.checks[check_index] = !fs->values.checks[check_index];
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

    while (!fs->done && modal_message_get(&msg) > 0) {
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
    if (!entry_editor_values_init(&fs.values, entry)) return false;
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
    fs.check_labels[0] = L"Run Hidden";
    fs.check_labels[1] = L"Keep Window Open";
    fs.check_labels[2] = L"Requires Admin";
    fs.check_labels[3] = L"Confirm Before Launch";
    entry_form_register_class();
    hwnd = entry_form_create_window(owner, &fs);
    if (!hwnd) {
        entry_editor_values_cleanup(&fs.values);
        return false;
    }

    entry_form_run_modal_loop(owner, hwnd, &fs);

    if (fs.confirmed) {
        if (!entry_editor_values_apply(&fs.values, entry)) {
            show_message_dialog(owner, colors, L"LaunchBox Error",
                                L"There was not enough memory to save the card values.");
            fs.confirmed = false;
        }
    }
    entry_editor_values_cleanup(&fs.values);
    return fs.confirmed;
}
