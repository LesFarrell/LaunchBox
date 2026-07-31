#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <shlwapi.h>
#include "json.h"
#include "palette.h"
#include "dialogs.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include <wctype.h>
#include <stdarg.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")

#define IDI_APP 101

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum {
    CARD_W = 280,
    CARD_W_MIN = 220,
    CARD_W_MAX = 360,
    CARD_H_MIN = 122,
    CARD_H_MAX = 196,
    CARD_PAD = 12,
    GRID_GAP = 10,
    HEADER_H = 60,
    FOOTER_H = 36,
    FOOTER_H_TALL = 64,
    MARGIN = 16,
    MIN_ROWS_VISIBLE = 1,
    BTN_H = 22,
    BTN_NEW_CATEGORY_W = 118,
    BTN_NEW_CARD_W = 98,
    BTN_COLLAPSE_ALL_W = 104,
    BTN_EDIT_W = 90,
    BTN_RELOAD_W = 110,
    SCROLLBAR_W = 12,
    SCROLLBAR_GAP = 10,
    SCROLLBAR_THUMB_MIN_H = 36,
    CARD_FLASH_MS = 140,
    MIN_CLIENT_W = 380,
    MIN_CLIENT_H = 240,
    ADMIN_BADGE_W = 56,
    ADMIN_BADGE_H = 18,
    CATEGORY_H = 28,
    CATEGORY_GAP = 14,
    CATEGORY_COLLAPSED_GAP = 3,
    CATEGORY_DRAG_THRESHOLD = 6,
    CATEGORY_FONT_H_DEFAULT = 18,
    CATEGORY_FONT_H_MIN = 8,
    CATEGORY_FONT_H_MAX = 48
};

typedef struct {
    RECT rect;
    int entry_index;
    bool hovered;
    bool pressed;
} CardVisual;

typedef struct {
    wchar_t *name;
    RECT rect;
    bool collapsed;
} CategoryVisual;

typedef struct {
    RECT rect;
    const wchar_t *label;
    bool hovered;
    bool pressed;
} FooterButton;

typedef struct {
    HWND hwnd;
    HANDLE single_instance_mutex;
    wchar_t exe_path[MAX_PATH];
    wchar_t config_path[MAX_PATH];
    wchar_t config_name[MAX_PATH];
    wchar_t state_path[MAX_PATH];
    Palette colors;
    EntryList entries;
    CardVisual *cards;
    CategoryVisual *categories;
    int category_count;
    int cols;
    int rows;
    int form_w;
    int form_h;
    int card_w;
    int category_h;
    int category_font_h;
    int footer_h;
    int grid_content_h;
    int scroll_h;
    int max_scroll;
    int scroll_y;
    RECT scroll_track_rect;
    bool scroll_dragging;
    int scroll_drag_offset;
    int hover_category;
    int hover_card;
    int pressed_category;
    bool category_dragging;
    int category_drag_start_y;
    int pressed_card;
    int card_drag_start_x;
    int card_drag_start_y;
    bool card_dragging;
    int card_drag_target_category;
    int flash_card;
    int context_menu_card;
    int context_menu_category;
    FooterButton btn_new_category;
    FooterButton btn_new_card;
    FooterButton btn_collapse_all;
    FooterButton btn_edit;
    FooterButton btn_reload;
    HFONT font_title;
    HFONT font_small;
    HFONT font_card_title;
    HFONT font_category;
    HFONT font_mono;
    HBRUSH brush_bg_dark;
    HBRUSH brush_bg_card;
    HBRUSH brush_bg_card_hov;
    HBRUSH brush_accent;
    HBRUSH brush_admin_bg;
    HBRUSH brush_admin_border;
    HBRUSH brush_border;
} AppState;

static AppState g_app = {0};

static void free_launch_copy(Entry *copy);
static void trim_display_text(wchar_t *dst, size_t dst_count, const wchar_t *src, size_t max_chars, bool tail);
static void set_scroll_y(AppState *app, int scroll_y);
static void ensure_category_cards_visible(AppState *app, int category_index);
static void recalc_layout(AppState *app, int client_w, int client_h);
static uint32_t hash_wstr_ci(const wchar_t *text);
static bool acquire_single_instance(AppState *app);
static void activate_existing_instance(void);
static void save_window_size(const AppState *app);
static void free_categories(AppState *app);
static bool sync_categories(AppState *app);
static void collapse_all_categories(AppState *app);
static void load_persisted_category_states(AppState *app);
static bool text_fits_rect(HDC hdc, const wchar_t *text, RECT rect, HFONT font, UINT format);
static void trim_text_to_rect(HDC hdc, const wchar_t *src, wchar_t *dst, size_t dst_count, RECT rect, HFONT font, UINT format);
static void handle_dropped_files(AppState *app, HDROP hdrop);
static void move_entry_to_category(AppState *app, int entry_index, const wchar_t *category_name);
static void delete_entry_at(AppState *app, int index);
static void prompt_new_category(AppState *app);
static void delete_category(AppState *app, int category_index);
static void rename_category(AppState *app, int category_index);
static void new_card_in_category(AppState *app, int category_index);
static void new_card_default(AppState *app);
static void show_category_context_menu(AppState *app, HWND hwnd, int category_index, int x, int y);

static wchar_t *wcsdup_local(const wchar_t *src) {
    if (!src) return NULL;
    size_t len = wcslen(src);
    wchar_t *copy = (wchar_t *)calloc(len + 1, sizeof(wchar_t));
    if (!copy) return NULL;
    memcpy(copy, src, (len + 1) * sizeof(wchar_t));
    return copy;
}

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static AppState *g_sort_app_ctx;

static int compare_entry_index_by_title(const void *a, const void *b) {
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    const wchar_t *ta = g_sort_app_ctx->entries.items[ia].title;
    const wchar_t *tb = g_sort_app_ctx->entries.items[ib].title;
    return _wcsicmp(ta ? ta : L"", tb ? tb : L"");
}

static int collect_category_entry_indices(AppState *app, const wchar_t *category_name, int *out_indices) {
    int count = 0;
    int j;
    for (j = 0; j < app->entries.count; ++j) {
        if (wcscmp(entry_category_name(&app->entries.items[j]), category_name) != 0) continue;
        out_indices[count++] = j;
    }
    g_sort_app_ctx = app;
    qsort(out_indices, (size_t)count, sizeof(int), compare_entry_index_by_title);
    return count;
}

static COLORREF rgb_hex(unsigned r, unsigned g, unsigned b) {
    return RGB(r, g, b);
}

static void init_palette(Palette *c) {
    c->bg_dark = rgb_hex(0x1A, 0x1D, 0x23);
    c->bg_card = rgb_hex(0x25, 0x28, 0x30);
    c->bg_card_hov = rgb_hex(0x2E, 0x32, 0x3C);
    c->accent = rgb_hex(0x3B, 0x82, 0xF6);
    c->accent_hov = rgb_hex(0x60, 0xA5, 0xFA);
    c->admin_bg = rgb_hex(0x4A, 0x1F, 0x24);
    c->admin_text = rgb_hex(0xB9, 0x9A, 0x55);
    c->admin_border = rgb_hex(0x63, 0x2C, 0x32);
    c->text_prim = rgb_hex(0xE5, 0xE7, 0xEB);
    c->text_muted = rgb_hex(0x6B, 0x72, 0x80);
    c->text_mono = rgb_hex(0x86, 0xEF, 0xAC);
    c->border = rgb_hex(0x37, 0x40, 0x4E);
}

static int clamp_i(int value, int min_value, int max_value) {
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

static int min_i(int a, int b) {
    return a < b ? a : b;
}

static int max_i(int a, int b) {
    return a > b ? a : b;
}

static int compute_cols_for_width(int count, int client_w) {
    int usable_w;
    int max_fit;
    int preferred;
    if (count < 1) return 1;
    usable_w = client_w - MARGIN * 2;
    if (usable_w <= CARD_W_MIN) return 1;
    max_fit = (usable_w + GRID_GAP) / (CARD_W_MIN + GRID_GAP);
    if (max_fit < 1) max_fit = 1;
    if (max_fit > count) max_fit = count;
    preferred = (usable_w + GRID_GAP) / (CARD_W + GRID_GAP);
    if (preferred < 1) preferred = 1;
    if (preferred > max_fit) preferred = max_fit;
    return preferred;
}

static void build_command_text(const Entry *entry, wchar_t *dst, size_t dst_count) {
    if (entry->script_count > 0) {
        swprintf(dst, dst_count, L"[script]  %ls", entry->script_lines[0]);
    } else {
        swprintf(dst, dst_count, L"%ls%ls%ls", entry->command,
                 (entry->arguments && entry->arguments[0]) ? L" " : L"",
                 entry->arguments ? entry->arguments : L"");
    }
}

static void build_dir_text(const Entry *entry, wchar_t *dst, size_t dst_count) {
    if (entry->working_directory && entry->working_directory[0]) {
        trim_display_text(dst, dst_count, entry->working_directory, 72, true);
    } else {
        wcscpy_s(dst, dst_count, L"(default dir)");
    }
}

static int measure_text_height(HDC hdc, const wchar_t *text, HFONT font, int width, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    RECT rect = {0, 0, width, 0};
    DrawTextW(hdc, text, -1, &rect, format | DT_CALCRECT);
    SelectObject(hdc, old_font);
    return rect.bottom - rect.top;
}

static int measure_line_height(HDC hdc, HFONT font) {
    return measure_text_height(hdc, L"Ag", font, 512, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
}

static int calculate_card_height(AppState *app, HDC hdc, const Entry *entry) {
    (void)app;
    (void)hdc;
    (void)entry;
    return CARD_H_MIN;
}

static int find_category_index(const AppState *app, const wchar_t *name) {
    int i;
    for (i = 0; i < app->category_count; ++i) {
        if (wcscmp(app->categories[i].name, name) == 0) return i;
    }
    return -1;
}

static void free_categories(AppState *app) {
    int i;
    for (i = 0; i < app->category_count; ++i) {
        free(app->categories[i].name);
    }
    free(app->categories);
    app->categories = NULL;
    app->category_count = 0;
}

static bool reorder_categories_like_existing(const AppState *app, CategoryVisual *categories, int category_count) {
    CategoryVisual *ordered;
    bool *used;
    int out = 0;
    int i;
    if (!app || !app->categories || app->category_count <= 0 || category_count <= 1) return true;
    ordered = (CategoryVisual *)calloc((size_t)category_count, sizeof(CategoryVisual));
    used = (bool *)calloc((size_t)category_count, sizeof(bool));
    if (!ordered || !used) {
        free(ordered);
        free(used);
        return false;
    }
    for (i = 0; i < app->category_count; ++i) {
        int j;
        for (j = 0; j < category_count; ++j) {
            if (used[j]) continue;
            if (wcscmp(app->categories[i].name, categories[j].name) != 0) continue;
            ordered[out++] = categories[j];
            used[j] = true;
            break;
        }
    }
    for (i = 0; i < category_count; ++i) {
        if (used[i]) continue;
        ordered[out++] = categories[i];
    }
    memcpy(categories, ordered, (size_t)category_count * sizeof(CategoryVisual));
    free(ordered);
    free(used);
    return true;
}

static void reorder_categories_from_ini(AppState *app) {
    CategoryVisual *ordered;
    bool *used;
    int out = 0;
    int i;
    if (!app || !app->state_path[0] || app->category_count <= 1) return;
    ordered = (CategoryVisual *)calloc((size_t)app->category_count, sizeof(CategoryVisual));
    used = (bool *)calloc((size_t)app->category_count, sizeof(bool));
    if (!ordered || !used) {
        free(ordered);
        free(used);
        return;
    }
    for (i = 0; i < app->category_count; ++i) {
        int j;
        for (j = 0; j < app->category_count; ++j) {
            int order;
            if (used[j]) continue;
            order = (int)GetPrivateProfileIntW(L"category_order", app->categories[j].name, -1, app->state_path);
            if (order != i) continue;
            ordered[out++] = app->categories[j];
            used[j] = true;
            break;
        }
    }
    for (i = 0; i < app->category_count; ++i) {
        if (used[i]) continue;
        ordered[out++] = app->categories[i];
    }
    memcpy(app->categories, ordered, (size_t)app->category_count * sizeof(CategoryVisual));
    free(ordered);
    free(used);
}

static int move_category(AppState *app, int index, int direction) {
    int target = index + direction;
    CategoryVisual tmp;
    if (!app || index < 0 || index >= app->category_count) return index;
    if (target < 0 || target >= app->category_count) return index;
    tmp = app->categories[index];
    app->categories[index] = app->categories[target];
    app->categories[target] = tmp;
    return target;
}

static int maybe_drag_category(AppState *app, int mouse_y_client) {
    int mouse_y_content;
    int current;
    bool moved = false;
    if (!app || !app->category_dragging || app->pressed_category < 0 || app->pressed_category >= app->category_count) return -1;
    mouse_y_content = mouse_y_client - HEADER_H + app->scroll_y;
    current = app->pressed_category;
    while (current > 0) {
        int prev_mid = (app->categories[current - 1].rect.top + app->categories[current - 1].rect.bottom) / 2;
        if (mouse_y_content >= prev_mid) break;
        current = move_category(app, current, -1);
        moved = true;
    }
    while (current + 1 < app->category_count) {
        int next_mid = (app->categories[current + 1].rect.top + app->categories[current + 1].rect.bottom) / 2;
        if (mouse_y_content <= next_mid) break;
        current = move_category(app, current, 1);
        moved = true;
    }
    if (!moved) return -1;
    app->pressed_category = current;
    recalc_layout(app, app->form_w, app->form_h);
    app->hover_category = current;
    return current;
}

static uint32_t hash_wstr_ci(const wchar_t *text) {
    uint32_t hash = 2166136261u;
    while (text && *text) {
        wchar_t ch = towlower(*text++);
        hash ^= (uint32_t)ch;
        hash *= 16777619u;
    }
    return hash;
}

static void activate_existing_instance(void) {
    HWND existing = FindWindowW(L"LaunchBoxWin32Class", L"LaunchBox");
    if (!existing) return;
    if (IsIconic(existing)) {
        ShowWindow(existing, SW_RESTORE);
    } else {
        ShowWindow(existing, SW_SHOW);
    }
    SetForegroundWindow(existing);
}

static bool acquire_single_instance(AppState *app) {
    wchar_t mutex_name[96];
    uint32_t hash;

    hash = hash_wstr_ci(app->exe_path);
    swprintf(mutex_name, ARRAY_COUNT(mutex_name), L"Local\\LaunchBoxWin32_%08X", hash);
    app->single_instance_mutex = CreateMutexW(NULL, FALSE, mutex_name);
    if (!app->single_instance_mutex) return true;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        activate_existing_instance();
        CloseHandle(app->single_instance_mutex);
        app->single_instance_mutex = NULL;
        return false;
    }
    return true;
}

static bool sync_categories(AppState *app) {
    CategoryVisual *new_categories = NULL;
    int new_count = 0;
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const wchar_t *name = entry_category_name(&app->entries.items[i]);
        int existing = -1;
        int j;
        for (j = 0; j < new_count; ++j) {
            if (wcscmp(new_categories[j].name, name) == 0) {
                existing = j;
                break;
            }
        }
        if (existing >= 0) continue;
        {
            CategoryVisual cat = {0};
            CategoryVisual *grown;
            int old_index = find_category_index(app, name);
            cat.name = wcsdup_local(name);
            if (!cat.name) goto fail;
            cat.collapsed = (old_index >= 0) ? app->categories[old_index].collapsed : false;
            grown = (CategoryVisual *)realloc(new_categories, (size_t)(new_count + 1) * sizeof(CategoryVisual));
            if (!grown) {
                free(cat.name);
                goto fail;
            }
            new_categories = grown;
            new_categories[new_count++] = cat;
        }
    }
    if (!reorder_categories_like_existing(app, new_categories, new_count)) goto fail;
    free_categories(app);
    app->categories = new_categories;
    app->category_count = new_count;
    app->hover_category = -1;
    app->pressed_category = -1;
    app->category_dragging = false;
    return true;

fail:
    if (new_categories) {
        for (i = 0; i < new_count; ++i) free(new_categories[i].name);
    }
    free(new_categories);
    return false;
}

static int get_scroll_area_right(const AppState *app) {
    if (app->max_scroll <= 0) return app->form_w - MARGIN;
    return app->form_w - MARGIN - SCROLLBAR_GAP - SCROLLBAR_W;
}

static bool get_scroll_thumb_rect(const AppState *app, RECT *thumb_rect) {
    int track_h;
    int thumb_h;
    int travel;
    int thumb_top;

    if (app->max_scroll <= 0) return false;
    if (app->scroll_track_rect.bottom <= app->scroll_track_rect.top) return false;

    track_h = app->scroll_track_rect.bottom - app->scroll_track_rect.top;
    thumb_h = (int)(((int64_t)app->scroll_h * track_h) / max_i(app->grid_content_h, 1));
    thumb_h = clamp_i(thumb_h, SCROLLBAR_THUMB_MIN_H, track_h);
    travel = track_h - thumb_h;
    thumb_top = app->scroll_track_rect.top;
    if (travel > 0 && app->max_scroll > 0) {
        thumb_top += (int)(((int64_t)app->scroll_y * travel) / app->max_scroll);
    }

    thumb_rect->left = app->scroll_track_rect.left;
    thumb_rect->top = thumb_top;
    thumb_rect->right = app->scroll_track_rect.right;
    thumb_rect->bottom = thumb_top + thumb_h;
    return true;
}

static int scroll_y_from_thumb_top(const AppState *app, int thumb_top) {
    RECT thumb_rect;
    int track_h;
    int thumb_h;
    int travel;
    int clamped_top;

    if (!get_scroll_thumb_rect(app, &thumb_rect)) return 0;
    track_h = app->scroll_track_rect.bottom - app->scroll_track_rect.top;
    thumb_h = thumb_rect.bottom - thumb_rect.top;
    travel = track_h - thumb_h;
    if (travel <= 0 || app->max_scroll <= 0) return 0;

    clamped_top = clamp_i(thumb_top, app->scroll_track_rect.top, app->scroll_track_rect.bottom - thumb_h);
    return (int)(((int64_t)(clamped_top - app->scroll_track_rect.top) * app->max_scroll) / travel);
}

static void set_scroll_y(AppState *app, int scroll_y) {
    app->scroll_y = clamp_i(scroll_y, 0, app->max_scroll);
}

static void ensure_category_cards_visible(AppState *app, int category_index) {
    const wchar_t *category_name;
    int i;
    int visible_top;
    int visible_bottom;
    int target_top;
    int target_bottom;
    bool found_card = false;

    if (!app || category_index < 0 || category_index >= app->category_count) return;
    if (app->scroll_h <= 0) return;

    category_name = app->categories[category_index].name;
    target_top = app->categories[category_index].rect.top;
    target_bottom = app->categories[category_index].rect.bottom;

    for (i = 0; i < app->entries.count; ++i) {
        if (IsRectEmpty(&app->cards[i].rect)) continue;
        if (wcscmp(entry_category_name(&app->entries.items[i]), category_name) != 0) continue;
        found_card = true;
        target_bottom = max_i(target_bottom, app->cards[i].rect.bottom);
    }

    visible_top = app->scroll_y;
    visible_bottom = app->scroll_y + app->scroll_h;

    if (target_top < visible_top) {
        set_scroll_y(app, target_top - GRID_GAP);
        return;
    }

    if (found_card && target_bottom > visible_bottom) {
        int next_scroll = target_bottom - app->scroll_h + CATEGORY_GAP;
        if (target_top < next_scroll) next_scroll = target_top;
        set_scroll_y(app, next_scroll);
    }
}

static void recalc_layout(AppState *app, int client_w, int client_h) {
    int i;
    int available_h;
    int footer_buttons_w = BTN_NEW_CARD_W + BTN_NEW_CATEGORY_W + BTN_COLLAPSE_ALL_W + BTN_EDIT_W + BTN_RELOAD_W + 76;
    HDC hdc;
    int content_right;
    int needs_scrollbar;

    app->form_w = client_w;
    app->form_h = client_h;
    app->footer_h = (client_w < 520) ? FOOTER_H_TALL : FOOTER_H;

    available_h = client_h - HEADER_H - app->footer_h - 8;
    if (available_h < MIN_ROWS_VISIBLE * CARD_H_MIN + MARGIN * 2) {
        available_h = MIN_ROWS_VISIBLE * CARD_H_MIN + MARGIN * 2;
    }
    app->scroll_h = available_h;

    free(app->cards);
    app->cards = NULL;
    hdc = GetDC(app->hwnd ? app->hwnd : NULL);
    app->category_h = max_i(CATEGORY_H, measure_line_height(hdc, app->font_category) + 10);
    needs_scrollbar = 0;
    for (;;) {
        int y = MARGIN;
        int visible_entries = 0;
        int available_w;

        int reserved_w = needs_scrollbar ? (SCROLLBAR_GAP + SCROLLBAR_W) : 0;
        content_right = client_w - MARGIN - reserved_w;
        for (i = 0; i < app->category_count; ++i) {
            if (!app->categories[i].collapsed) {
                int j;
                for (j = 0; j < app->entries.count; ++j) {
                    if (wcscmp(entry_category_name(&app->entries.items[j]), app->categories[i].name) == 0) {
                        visible_entries++;
                    }
                }
            }
        }
        app->cols = compute_cols_for_width(max_i(visible_entries, 1), client_w - reserved_w);
        app->rows = (visible_entries + app->cols - 1) / app->cols;
        available_w = content_right - MARGIN - ((app->cols > 0 ? app->cols - 1 : 0) * GRID_GAP);
        app->card_w = available_w / app->cols;
        app->card_w = clamp_i(app->card_w, CARD_W_MIN, CARD_W_MAX);

        if (app->entries.count > 0) {
            app->cards = (CardVisual *)realloc(app->cards, (size_t)app->entries.count * sizeof(CardVisual));
            if (!app->cards) break;
            for (i = 0; i < app->entries.count; ++i) {
                CardVisual *card = &app->cards[i];
                card->entry_index = i;
                SetRectEmpty(&card->rect);
            }
            {
                int *sorted_indices = (int *)malloc((size_t)app->entries.count * sizeof(int));
                if (!sorted_indices) break;
                for (i = 0; i < app->category_count; ++i) {
                    CategoryVisual *category = &app->categories[i];
                    int row_count = 0;
                    int row_top = 0;
                    int row_max_h = 0;
                    int cat_entry_count;
                    int k;
                    category->rect.left = MARGIN;
                    category->rect.top = y;
                    category->rect.right = content_right;
                    category->rect.bottom = y + app->category_h;
                    y += app->category_h + GRID_GAP;
                    if (category->collapsed) {
                        y += CATEGORY_COLLAPSED_GAP;
                        continue;
                    }
                    cat_entry_count = collect_category_entry_indices(app, category->name, sorted_indices);
                    for (k = 0; k < cat_entry_count; ++k) {
                        int j = sorted_indices[k];
                        CardVisual *card;
                        int col;
                        int card_h;
                        card = &app->cards[j];
                        col = row_count % app->cols;
                        card_h = calculate_card_height(app, hdc, &app->entries.items[j]);
                        card->rect.left = MARGIN + col * (app->card_w + GRID_GAP);
                        if (col == 0) {
                            if (row_count > 0) y += row_max_h + GRID_GAP;
                            row_top = y;
                            row_max_h = 0;
                        }
                        card->rect.top = row_top;
                        card->rect.right = card->rect.left + app->card_w;
                        card->rect.bottom = card->rect.top + card_h;
                        row_max_h = max_i(row_max_h, card_h);
                        row_count++;
                    }
                    if (row_count > 0) {
                        y += row_max_h + CATEGORY_GAP;
                    }
                }
                free(sorted_indices);
                app->grid_content_h = y;
            }
        } else {
            app->grid_content_h = MARGIN * 2;
        }

        if (app->scroll_h > app->grid_content_h) {
            app->scroll_h = app->grid_content_h;
        }
        app->max_scroll = app->grid_content_h - app->scroll_h;
        if (app->max_scroll < 0) app->max_scroll = 0;

        if (!needs_scrollbar && app->max_scroll > 0) {
            needs_scrollbar = 1;
            continue;
        }
        break;
    }
    ReleaseDC(app->hwnd ? app->hwnd : NULL, hdc);
    set_scroll_y(app, app->scroll_y);
    content_right = get_scroll_area_right(app);
    SetRect(&app->scroll_track_rect,
            content_right + SCROLLBAR_GAP,
            HEADER_H + MARGIN,
            content_right + SCROLLBAR_GAP + SCROLLBAR_W,
            HEADER_H + app->scroll_h - MARGIN);

    {
        int footer_y = app->form_h - app->footer_h;
        int button_top = footer_y + ((app->footer_h == FOOTER_H_TALL) ? 32 : 7);
        int button_left = app->form_w - footer_buttons_w;
        app->btn_new_card.rect.left = button_left;
        app->btn_new_card.rect.top = button_top;
        app->btn_new_card.rect.right = app->btn_new_card.rect.left + BTN_NEW_CARD_W;
        app->btn_new_card.rect.bottom = app->btn_new_card.rect.top + BTN_H;
        app->btn_new_card.label = L"New Card";

        button_left = app->btn_new_card.rect.right + 16;
        app->btn_new_category.rect.left = button_left;
        app->btn_new_category.rect.top = button_top;
        app->btn_new_category.rect.right = app->btn_new_category.rect.left + BTN_NEW_CATEGORY_W;
        app->btn_new_category.rect.bottom = app->btn_new_category.rect.top + BTN_H;
        app->btn_new_category.label = L"New Category";

        button_left = app->btn_new_category.rect.right + 16;
        app->btn_collapse_all.rect.left = button_left;
        app->btn_collapse_all.rect.top = button_top;
        app->btn_collapse_all.rect.right = app->btn_collapse_all.rect.left + BTN_COLLAPSE_ALL_W;
        app->btn_collapse_all.rect.bottom = app->btn_collapse_all.rect.top + BTN_H;
        app->btn_collapse_all.label = L"Collapse All";

        app->btn_edit.rect.left = app->btn_collapse_all.rect.right + 16;
        app->btn_edit.rect.top = button_top;
        app->btn_edit.rect.right = app->btn_edit.rect.left + BTN_EDIT_W;
        app->btn_edit.rect.bottom = app->btn_edit.rect.top + BTN_H;
        app->btn_edit.label = L"Edit Config";

        app->btn_reload.rect.left = app->btn_edit.rect.right + 16;
        app->btn_reload.rect.top = button_top;
        app->btn_reload.rect.right = app->btn_reload.rect.left + BTN_RELOAD_W;
        app->btn_reload.rect.bottom = app->btn_reload.rect.top + BTN_H;
        app->btn_reload.label = L"Reload Config";
    }
}

static void get_window_client_from_client_size(int client_w, int client_h, int *window_w, int *window_h) {
    RECT r = {0, 0, client_w, client_h};
    AdjustWindowRect(&r,
                     WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                     WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
                     FALSE);
    *window_w = r.right - r.left;
    *window_h = r.bottom - r.top;
}

static void show_error_box(const wchar_t *title, const wchar_t *message) {
    show_message_dialog(g_app.hwnd, &g_app.colors, title, message);
}

static bool create_default_config_file(const wchar_t *config_path) {
    static const char default_json[] =
        "[\r\n"
        "  {\r\n"
        "    \"title\": \"\",\r\n"
        "    \"description\": \"\",\r\n"
        "    \"category\": \"\",\r\n"
        "    \"command\": \"\",\r\n"
        "    \"arguments\": \"\",\r\n"
        "    \"script\": [],\r\n"
        "    \"workingDirectory\": \"\",\r\n"
        "    \"runHidden\": false,\r\n"
        "    \"keepOpen\": false,\r\n"
        "    \"requiresAdmin\": false\r\n"
        "  }\r\n"
        "]\r\n";
    HANDLE file = CreateFileW(config_path,
                              GENERIC_WRITE,
                              0,
                              NULL,
                              CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL,
                              NULL);
    DWORD written = 0;
    DWORD size = (DWORD)(sizeof(default_json) - 1);
    if (file == INVALID_HANDLE_VALUE) return false;
    if (!WriteFile(file, default_json, size, &written, NULL) || written != size) {
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);
    return true;
}

static bool load_entries(AppState *app, const wchar_t *config_path) {
    JsonLoadStatus status = load_entries_from_file(config_path, &app->entries);
    if (status == JSON_LOAD_OK) {
        if (sync_categories(app)) return true;
        show_error_box(L"LaunchBox Error", L"Failed to prepare categories.");
        return false;
    }
    if (status == JSON_LOAD_EMPTY) {
        show_error_box(L"LaunchBox", L"No entries found in config file.");
    } else if (status == JSON_LOAD_READ_ERROR) {
        show_error_box(L"LaunchBox Error", L"Failed to read config file.");
    } else {
        show_error_box(L"LaunchBox Error", L"Failed to parse config file.");
    }
    return false;
}

static wchar_t *join_script_lines(const Entry *entry) {
    int i;
    size_t total = 1;
    wchar_t *buf, *p;
    for (i = 0; i < entry->script_count; ++i) {
        total += wcslen(entry->script_lines[i]) + 2;
    }
    buf = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!buf) return NULL;
    p = buf;
    for (i = 0; i < entry->script_count; ++i) {
        size_t len = wcslen(entry->script_lines[i]);
        memcpy(p, entry->script_lines[i], len * sizeof(wchar_t));
        p += len;
        if (i + 1 < entry->script_count) {
            *p++ = L'\n';
        }
    }
    *p = L'\0';
    return buf;
}

static const wchar_t b64_table[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static wchar_t *base64_encode_utf16le(const wchar_t *text) {
    const unsigned char *bytes = (const unsigned char *)text;
    size_t byte_len = wcslen(text) * sizeof(wchar_t);
    size_t out_len = ((byte_len + 2) / 3) * 4;
    wchar_t *out = (wchar_t *)calloc(out_len + 1, sizeof(wchar_t));
    size_t i, j = 0;
    if (!out) return NULL;
    for (i = 0; i < byte_len; i += 3) {
        unsigned a = bytes[i];
        unsigned b = (i + 1 < byte_len) ? bytes[i + 1] : 0;
        unsigned c = (i + 2 < byte_len) ? bytes[i + 2] : 0;
        unsigned triple = (a << 16) | (b << 8) | c;
        out[j++] = b64_table[(triple >> 18) & 0x3F];
        out[j++] = b64_table[(triple >> 12) & 0x3F];
        out[j++] = (i + 1 < byte_len) ? b64_table[(triple >> 6) & 0x3F] : L'=';
        out[j++] = (i + 2 < byte_len) ? b64_table[triple & 0x3F] : L'=';
    }
    out[j] = L'\0';
    return out;
}

static wchar_t *build_command_line(const Entry *entry) {
    size_t len = 0;
    wchar_t *cmdline;
    const wchar_t *command = entry->command ? entry->command : L"";
    const wchar_t *args = entry->arguments ? entry->arguments : L"";
    len = wcslen(command) + 3;
    if (*args) len += 1 + wcslen(args);
    cmdline = (wchar_t *)calloc(len, sizeof(wchar_t));
    if (!cmdline) return NULL;
    swprintf(cmdline, len, L"\"%ls\"%ls%ls", command, *args ? L" " : L"", args);
    return cmdline;
}

static wchar_t *build_powershell_arguments(const Entry *entry, const wchar_t *encoded) {
    const wchar_t *no_exit = (!entry->run_hidden && entry->keep_open) ? L"-NoExit " : L"";
    size_t need = wcslen(no_exit) + wcslen(L"-EncodedCommand ") + wcslen(encoded) + 2;
    wchar_t *args = (wchar_t *)calloc(need, sizeof(wchar_t));
    if (!args) return NULL;
    swprintf(args, need, L"%ls-EncodedCommand %ls", no_exit, encoded);
    return args;
}

static bool file_exists_dir(const wchar_t *path) {
    DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL shell_execute_entry(const Entry *entry, const wchar_t *file, const wchar_t *params,
                                const wchar_t *cwd, PROCESS_INFORMATION *pi, bool *launch_cancelled) {
    SHELLEXECUTEINFOW exec_info;
    memset(&exec_info, 0, sizeof(exec_info));
    exec_info.cbSize = sizeof(exec_info);
    exec_info.fMask = SEE_MASK_NOCLOSEPROCESS;
    exec_info.hwnd = g_app.hwnd;
    exec_info.lpVerb = entry->elevated ? L"runas" : L"open";
    exec_info.lpFile = file;
    exec_info.lpParameters = params;
    exec_info.lpDirectory = cwd;
    exec_info.nShow = entry->run_hidden ? SW_HIDE : SW_SHOWNORMAL;
    if (!ShellExecuteExW(&exec_info)) {
        if (launch_cancelled) {
            *launch_cancelled = (GetLastError() == ERROR_CANCELLED);
        }
        return FALSE;
    }
    if (pi) {
        pi->hProcess = exec_info.hProcess;
    }
    return TRUE;
}

static DWORD WINAPI launch_thread_proc(LPVOID param) {
    Entry *entry = (Entry *)param;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    wchar_t *cmdline = NULL;
    wchar_t *script = NULL;
    wchar_t *encoded = NULL;
    wchar_t *ps_args = NULL;
    DWORD creation_flags = entry->run_hidden ? (CREATE_NO_WINDOW | DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP)
                                             : (CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP);
    BOOL ok = FALSE;
    bool launch_cancelled = false;
    const wchar_t *cwd = (entry->working_directory && entry->working_directory[0] && file_exists_dir(entry->working_directory))
        ? entry->working_directory
        : NULL;

    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    if (entry->script_count > 0) {
        script = join_script_lines(entry);
        if (!script) goto cleanup;
        encoded = base64_encode_utf16le(script);
        if (!encoded) goto cleanup;
        ps_args = build_powershell_arguments(entry, encoded);
        if (!ps_args) goto cleanup;
    }

    if (entry->elevated) {
        const wchar_t *file = entry->script_count > 0 ? L"powershell.exe" : (entry->command ? entry->command : L"");
        const wchar_t *params = entry->script_count > 0 ? ps_args : ((entry->arguments && entry->arguments[0]) ? entry->arguments : NULL);
        ok = shell_execute_entry(entry, file, params, cwd, &pi, &launch_cancelled);
    } else {
        if (entry->script_count > 0) {
            size_t need = wcslen(L"powershell.exe ") + wcslen(ps_args) + 4;
            wchar_t *ps_cmdline = (wchar_t *)calloc(need, sizeof(wchar_t));
            if (!ps_cmdline) goto cleanup;
            swprintf(ps_cmdline, need, L"powershell.exe %ls", ps_args);
            ok = CreateProcessW(NULL, ps_cmdline, NULL, NULL, FALSE, creation_flags, NULL, cwd, &si, &pi);
            free(ps_cmdline);
        } else {
            cmdline = build_command_line(entry);
            if (!cmdline) goto cleanup;
            ok = CreateProcessW(NULL, cmdline, NULL, NULL, FALSE, creation_flags, NULL, cwd, &si, &pi);
            if (!ok) {
                const wchar_t *file = entry->command ? entry->command : L"";
                const wchar_t *params = (entry->arguments && entry->arguments[0]) ? entry->arguments : NULL;
                ok = shell_execute_entry(entry, file, params, cwd, &pi, &launch_cancelled);
            }
        }
    }

cleanup:
    if (!ok && !launch_cancelled) {
        show_error_box(L"LaunchBox Error", L"Failed to launch command.");
    }
    if (pi.hProcess) CloseHandle(pi.hProcess);
    if (pi.hThread) CloseHandle(pi.hThread);
    free(cmdline);
    free(script);
    free(encoded);
    free(ps_args);
    free_launch_copy(entry);
    return 0;
}

static void launch_entry_async(const Entry *entry) {
    Entry *copy = (Entry *)calloc(1, sizeof(Entry));
    HANDLE thread = NULL;
    int i;
    if (!copy) return;
    copy->category = wcsdup_local(entry->category);
    copy->title = wcsdup_local(entry->title);
    copy->description = wcsdup_local(entry->description);
    copy->command = wcsdup_local(entry->command);
    copy->arguments = wcsdup_local(entry->arguments);
    copy->working_directory = wcsdup_local(entry->working_directory);
    copy->script_count = entry->script_count;
    copy->run_hidden = entry->run_hidden;
    copy->keep_open = entry->keep_open;
    copy->elevated = entry->elevated;
    if (entry->script_count > 0) {
        copy->script_lines = (wchar_t **)calloc((size_t)entry->script_count, sizeof(wchar_t *));
        if (!copy->script_lines) {
            free_entry(copy);
            free(copy);
            return;
        }
        for (i = 0; i < entry->script_count; ++i) {
            copy->script_lines[i] = wcsdup_local(entry->script_lines[i]);
        }
    }
    thread = CreateThread(NULL, 0, launch_thread_proc, copy, 0, NULL);
    if (thread == NULL) {
        free_entry(copy);
        free(copy);
        return;
    }
    CloseHandle(thread);
}

static void free_launch_copy(Entry *copy) {
    free_entry(copy);
    free(copy);
}

static void open_config_in_notepad(const AppState *app) {
    ShellExecuteW(app->hwnd, L"open", L"notepad.exe", app->config_path, NULL, SW_SHOWNORMAL);
}

static void reload_self(const AppState *app) {
    size_t need = wcslen(app->exe_path) + wcslen(app->config_path) + 8;
    wchar_t *params = (wchar_t *)calloc(need, sizeof(wchar_t));
    HINSTANCE result;
    if (!params) return;
    swprintf(params, need, L"\"%ls\"", app->config_path);
    result = ShellExecuteW(app->hwnd, L"open", app->exe_path, params, NULL, SW_SHOWNORMAL);
    free(params);
    if ((INT_PTR)result <= 32) {
        show_error_box(L"LaunchBox Error", L"Failed to reload LaunchBox.");
        return;
    }
    DestroyWindow(app->hwnd);
}

static void update_window_size_and_position(AppState *app) {
    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int ww, wh;
    int x, y;
    get_window_client_from_client_size(app->form_w, app->form_h, &ww, &wh);
    x = (sw - ww) / 2;
    y = (sh - wh) / 2;
    SetWindowPos(app->hwnd, NULL, x, y, ww, wh, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void draw_text_line(HDC hdc, const wchar_t *text, RECT rect, HFONT font, COLORREF color, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    COLORREF old_color = SetTextColor(hdc, color);
    int old_mode = SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, text, -1, &rect, format);
    SetBkMode(hdc, old_mode);
    SetTextColor(hdc, old_color);
    SelectObject(hdc, old_font);
}

static bool text_fits_rect(HDC hdc, const wchar_t *text, RECT rect, HFONT font, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    RECT calc = {0, 0, rect.right - rect.left, 0};
    bool fits;
    DrawTextW(hdc, text, -1, &calc, format | DT_CALCRECT);
    fits = calc.bottom <= (rect.bottom - rect.top);
    SelectObject(hdc, old_font);
    return fits;
}

static void trim_text_to_rect(HDC hdc, const wchar_t *src, wchar_t *dst, size_t dst_count, RECT rect, HFONT font, UINT format) {
    size_t len;
    size_t low;
    size_t high;
    size_t best = 0;
    if (dst_count == 0) return;
    dst[0] = L'\0';
    if (!src) return;
    len = wcslen(src);
    if (len + 1 <= dst_count) {
        wcscpy_s(dst, dst_count, src);
        if (text_fits_rect(hdc, dst, rect, font, format)) return;
    }

    if (dst_count <= 4) {
        wcscpy_s(dst, dst_count, L"...");
        return;
    }

    low = 0;
    high = len;
    while (low <= high) {
        size_t mid = low + (high - low) / 2;
        size_t keep = min_i((int)mid, (int)(dst_count - 4));
        if (keep > 0 &&
            keep < len &&
            src[keep] >= 0xDC00 && src[keep] <= 0xDFFF &&
            src[keep - 1] >= 0xD800 && src[keep - 1] <= 0xDBFF) {
            keep--;
        }
        wcsncpy_s(dst, dst_count, src, keep);
        wcscat_s(dst, dst_count, L"...");
        if (text_fits_rect(hdc, dst, rect, font, format)) {
            best = keep;
            low = mid + 1;
        } else {
            if (mid == 0) break;
            high = mid - 1;
        }
    }

    wcsncpy_s(dst, dst_count, src, best);
    wcscat_s(dst, dst_count, L"...");
}

static int draw_text_block_clipped(HDC hdc, const wchar_t *text, RECT rect, HFONT font, COLORREF color, UINT format) {
    wchar_t stack_buf[1024];
    wchar_t *draw_buf = stack_buf;
    size_t need = (text ? wcslen(text) : 0) + 4;
    HFONT old_font;
    COLORREF old_color;
    int old_mode;
    if (need > ARRAY_COUNT(stack_buf)) {
        draw_buf = (wchar_t *)calloc(need, sizeof(wchar_t));
        if (!draw_buf) return rect.bottom;
    }
    trim_text_to_rect(hdc, text ? text : L"", draw_buf,
                      draw_buf == stack_buf ? ARRAY_COUNT(stack_buf) : need,
                      rect, font, format);
    old_font = (HFONT)SelectObject(hdc, font);
    old_color = SetTextColor(hdc, color);
    old_mode = SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, draw_buf, -1, &rect, format);
    SetBkMode(hdc, old_mode);
    SetTextColor(hdc, old_color);
    SelectObject(hdc, old_font);
    if (draw_buf != stack_buf) free(draw_buf);
    return rect.bottom;
}

static void trim_display_text(wchar_t *dst, size_t dst_count, const wchar_t *src, size_t max_chars, bool tail) {
    size_t len = wcslen(src);
    if (len <= max_chars || dst_count == 0) {
        wcsncpy(dst, src, dst_count - 1);
        dst[dst_count - 1] = L'\0';
        return;
    }
    if (!tail) {
        size_t keep = max_chars > 1 ? max_chars - 1 : 0;
        wcsncpy(dst, src, keep);
        dst[keep] = L'\0';
        wcscat_s(dst, dst_count, L"\x2026");
    } else {
        size_t keep = max_chars > 1 ? max_chars - 1 : 0;
        dst[0] = L'\x2026';
        wcsncpy(dst + 1, src + (len - keep), dst_count - 2);
        dst[dst_count - 1] = L'\0';
    }
}

static void draw_footer_button(HDC hdc, const AppState *app, const FooterButton *btn) {
    HBRUSH brush = CreateSolidBrush(btn->hovered ? app->colors.bg_card_hov : app->colors.bg_card);
    HPEN pen = CreatePen(PS_SOLID, 1, app->colors.border);
    HGDIOBJ old_brush = SelectObject(hdc, brush);
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    Rectangle(hdc, btn->rect.left, btn->rect.top, btn->rect.right, btn->rect.bottom);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);

    {
        RECT text_rect = btn->rect;
        if (btn->pressed) OffsetRect(&text_rect, 1, 1);
        draw_text_line(hdc, btn->label, text_rect, app->font_small,
                       btn->hovered ? app->colors.text_prim : app->colors.text_muted,
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void paint_app(AppState *app, HDC hdc, RECT client) {
    HDC memdc = CreateCompatibleDC(hdc);
    HBITMAP membmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
    HGDIOBJ oldbmp = SelectObject(memdc, membmp);
    int i;
    int content_right = get_scroll_area_right(app);
    int content_bottom = min_i(HEADER_H + app->scroll_h, app->form_h - app->footer_h - 1);
    RECT content_clip = {0, HEADER_H, content_right, content_bottom};
    FillRect(memdc, &client, app->brush_bg_dark);

    {
        RECT r = {MARGIN, 12, client.right - MARGIN, 30};
        draw_text_line(memdc, L"LAUNCHBOX", r, app->font_title, app->colors.text_prim, DT_LEFT | DT_SINGLELINE);
    }
    {
        wchar_t status[256];
        RECT r = {MARGIN, 36, client.right - MARGIN, 52};
        swprintf(status, ARRAY_COUNT(status), L"%d commands loaded  \x00B7  %d categories  \x00B7  %ls",
                 app->entries.count, app->category_count, app->config_name);
        draw_text_line(memdc, status, r, app->font_small, app->colors.text_muted, DT_LEFT | DT_SINGLELINE);
    }

    {
        HPEN pen = CreatePen(PS_SOLID, 1, app->colors.border);
        HGDIOBJ old_pen = SelectObject(memdc, pen);
        MoveToEx(memdc, 0, HEADER_H - 1, NULL);
        LineTo(memdc, client.right, HEADER_H - 1);
        MoveToEx(memdc, 0, app->form_h - app->footer_h, NULL);
        LineTo(memdc, client.right, app->form_h - app->footer_h);
        SelectObject(memdc, old_pen);
        DeleteObject(pen);
    }

    SaveDC(memdc);
    IntersectClipRect(memdc, content_clip.left, content_clip.top, content_clip.right, content_clip.bottom);
    for (i = 0; i < app->category_count; ++i) {
        CategoryVisual *category = &app->categories[i];
        RECT category_rect = category->rect;
        wchar_t label[256];
        bool is_hover = (app->hover_category == i);
        bool is_pressed = (app->pressed_category == i);
        bool is_drop_target = (app->card_dragging && app->card_drag_target_category == i);
        HBRUSH cat_brush;
        HPEN cat_pen;
        HGDIOBJ old_brush;
        HGDIOBJ old_pen;

        OffsetRect(&category_rect, 0, HEADER_H - app->scroll_y);
        if (category_rect.bottom <= content_clip.top || category_rect.top >= content_clip.bottom) continue;

        cat_brush = CreateSolidBrush(is_drop_target ? app->colors.bg_card_hov : ((is_hover || is_pressed) ? app->colors.bg_card_hov : app->colors.bg_dark));
        cat_pen = CreatePen(PS_SOLID, is_drop_target ? 2 : 1, is_drop_target ? app->colors.accent : app->colors.border);
        old_brush = SelectObject(memdc, cat_brush);
        old_pen = SelectObject(memdc, cat_pen);
        Rectangle(memdc, category_rect.left, category_rect.top, category_rect.right, category_rect.bottom);
        SelectObject(memdc, old_brush);
        SelectObject(memdc, old_pen);
        DeleteObject(cat_brush);
        DeleteObject(cat_pen);

        swprintf(label, ARRAY_COUNT(label), L"%ls %ls", category->collapsed ? L"\x25B8" : L"\x25BE", category->name);
        draw_text_line(memdc, label,
                       (RECT){category_rect.left + 10, category_rect.top, category_rect.right - 10, category_rect.bottom},
                       app->font_category, app->colors.text_prim, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    RestoreDC(memdc, -1);

    for (i = 0; i < app->entries.count; ++i) {
        Entry *entry = &app->entries.items[i];
        CardVisual *card = &app->cards[i];
        RECT card_rect = card->rect;
        wchar_t cmd_text[512];
        wchar_t dir_text[512];
        int title_h = measure_line_height(memdc, app->font_card_title);
        int desc_line_h = measure_line_height(memdc, app->font_small);
        int cmd_line_h = measure_line_height(memdc, app->font_mono);
        int dir_h = desc_line_h;
        int content_top;
        int dir_top;
        int available_mid_h;
        int desc_need;
        int cmd_need;
        int desc_h;
        int cmd_h;
        int title_right = card_rect.right - CARD_PAD;
        bool is_hover = (app->hover_card == i);
        bool is_flash = (app->flash_card == i);
        bool is_being_dragged = (app->card_dragging && app->pressed_card == i);
        HBRUSH card_brush;
        RECT clip_rect;

        OffsetRect(&card_rect, 0, HEADER_H - app->scroll_y);
        if (card_rect.bottom <= content_clip.top || card_rect.top >= content_clip.bottom) continue;

        clip_rect = content_clip;
        IntersectClipRect(memdc, clip_rect.left, clip_rect.top, clip_rect.right, clip_rect.bottom);

        card_brush = CreateSolidBrush(is_flash ? app->colors.accent : (is_hover ? app->colors.bg_card_hov : app->colors.bg_card));
        FillRect(memdc, &card_rect, card_brush);
        DeleteObject(card_brush);

        if (is_being_dragged) {
            HPEN drag_pen = CreatePen(PS_DASH, 1, app->colors.accent_hov);
            HBRUSH old_brush = (HBRUSH)SelectObject(memdc, GetStockObject(NULL_BRUSH));
            HPEN old_pen = (HPEN)SelectObject(memdc, drag_pen);
            Rectangle(memdc, card_rect.left, card_rect.top, card_rect.right, card_rect.bottom);
            SelectObject(memdc, old_brush);
            SelectObject(memdc, old_pen);
            DeleteObject(drag_pen);
        }

        {
            RECT accent = {card_rect.left, card_rect.top, card_rect.left + 3, card_rect.bottom};
            FillRect(memdc, &accent, is_flash ? app->brush_bg_card_hov : app->brush_accent);
        }

        if (entry->elevated) {
            RECT badge_rect = {
                card_rect.right - CARD_PAD - ADMIN_BADGE_W,
                card_rect.top + CARD_PAD - 1,
                card_rect.right - CARD_PAD,
                card_rect.top + CARD_PAD - 1 + ADMIN_BADGE_H
            };
            RECT badge_text = {
                badge_rect.left + 2,
                badge_rect.top,
                badge_rect.right - 2,
                badge_rect.bottom
            };
            FillRect(memdc, &badge_rect, app->brush_admin_bg);
            FrameRect(memdc, &badge_rect, app->brush_admin_border);
            draw_text_line(memdc, L"ADMIN", badge_text, app->font_small, app->colors.admin_text,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            title_right = badge_rect.left - 8;
        }

        draw_text_line(memdc, entry->title, (RECT){card_rect.left + CARD_PAD, card_rect.top + CARD_PAD, title_right, card_rect.top + CARD_PAD + title_h},
                       app->font_card_title, app->colors.text_prim, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        build_command_text(entry, cmd_text, ARRAY_COUNT(cmd_text));
        build_dir_text(entry, dir_text, ARRAY_COUNT(dir_text));

        content_top = card_rect.top + CARD_PAD + title_h + 8;
        dir_top = card_rect.bottom - CARD_PAD - dir_h;
        available_mid_h = max_i(desc_line_h + cmd_line_h + 8, dir_top - content_top - 8);
        desc_need = measure_text_height(memdc, entry->description, app->font_small,
                                        app->card_w - CARD_PAD * 2, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        cmd_need = measure_text_height(memdc, cmd_text, app->font_mono,
                                       app->card_w - CARD_PAD * 2, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        desc_h = clamp_i(desc_need, desc_line_h, desc_line_h * 3);
        cmd_h = clamp_i(cmd_need, cmd_line_h, cmd_line_h * 4);
        if (desc_h + cmd_h + 8 > available_mid_h) {
            int overflow = desc_h + cmd_h + 8 - available_mid_h;
            int desc_slack = desc_h - desc_line_h;
            int reduce_desc = min_i(overflow, max_i(0, desc_slack));
            desc_h -= reduce_desc;
            overflow -= reduce_desc;
            if (overflow > 0) {
                int cmd_slack = cmd_h - cmd_line_h;
                int reduce_cmd = min_i(overflow, max_i(0, cmd_slack));
                cmd_h -= reduce_cmd;
            }
        }

        draw_text_block_clipped(memdc, entry->description,
                                (RECT){card_rect.left + CARD_PAD, content_top, card_rect.right - CARD_PAD, content_top + desc_h},
                                app->font_small, app->colors.text_muted,
                                DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        draw_text_block_clipped(memdc, cmd_text,
                                (RECT){card_rect.left + CARD_PAD, content_top + desc_h + 8, card_rect.right - CARD_PAD, content_top + desc_h + 8 + cmd_h},
                                app->font_mono, app->colors.text_mono,
                                DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        {
            wchar_t dir_line[540];
            swprintf(dir_line, ARRAY_COUNT(dir_line), L"\x25B6 %ls", dir_text);
            draw_text_line(memdc, dir_line, (RECT){card_rect.left + CARD_PAD, dir_top, card_rect.right - CARD_PAD, dir_top + dir_h},
                           app->font_small, app->colors.text_muted, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        SelectClipRgn(memdc, NULL);
    }

    {
        RECT r = {MARGIN, app->form_h - app->footer_h + 10, app->btn_collapse_all.rect.left - 16, app->form_h - app->footer_h + 26};
        draw_text_line(memdc, L"Click a card to launch  \x00B7  ESC to close", r, app->font_small,
                       app->colors.text_muted, DT_LEFT | DT_SINGLELINE);
    }

    draw_footer_button(memdc, app, &app->btn_new_card);
    draw_footer_button(memdc, app, &app->btn_new_category);
    draw_footer_button(memdc, app, &app->btn_collapse_all);
    draw_footer_button(memdc, app, &app->btn_edit);
    draw_footer_button(memdc, app, &app->btn_reload);

    if (app->max_scroll > 0) {
        RECT thumb_rect;
        HBRUSH track_brush = CreateSolidBrush(app->colors.bg_card);
        HBRUSH thumb_brush = CreateSolidBrush(app->scroll_dragging ? app->colors.accent_hov : app->colors.border);
        FillRect(memdc, &app->scroll_track_rect, track_brush);
        if (get_scroll_thumb_rect(app, &thumb_rect)) {
            FillRect(memdc, &thumb_rect, thumb_brush);
        }
        DeleteObject(track_brush);
        DeleteObject(thumb_brush);
    }

    BitBlt(hdc, 0, 0, client.right, client.bottom, memdc, 0, 0, SRCCOPY);
    SelectObject(memdc, oldbmp);
    DeleteObject(membmp);
    DeleteDC(memdc);
}

static bool point_in_rect_xy(RECT rect, int x, int y) {
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

static bool point_in_scrollbar(const AppState *app, int x, int y) {
    return app->max_scroll > 0 && point_in_rect_xy(app->scroll_track_rect, x, y);
}

static int hit_test_card(const AppState *app, int x, int y) {
    int i;
    if (y < HEADER_H || y >= HEADER_H + app->scroll_h) return -1;
    y = y - HEADER_H + app->scroll_y;
    for (i = 0; i < app->entries.count; ++i) {
        if (point_in_rect_xy(app->cards[i].rect, x, y)) return i;
    }
    return -1;
}

static int hit_test_category(const AppState *app, int x, int y) {
    int i;
    if (y < HEADER_H || y >= HEADER_H + app->scroll_h) return -1;
    y = y - HEADER_H + app->scroll_y;
    for (i = 0; i < app->category_count; ++i) {
        if (point_in_rect_xy(app->categories[i].rect, x, y)) return i;
    }
    return -1;
}

static int hit_test_footer_button(const AppState *app, int x, int y) {
    if (point_in_rect_xy(app->btn_collapse_all.rect, x, y)) return 1;
    if (point_in_rect_xy(app->btn_edit.rect, x, y)) return 2;
    if (point_in_rect_xy(app->btn_reload.rect, x, y)) return 3;
    if (point_in_rect_xy(app->btn_new_category.rect, x, y)) return 4;
    if (point_in_rect_xy(app->btn_new_card.rect, x, y)) return 5;
    return 0;
}

static void set_hover_state(AppState *app, int x, int y) {
    int new_hover = hit_test_card(app, x, y);
    int new_hover_category = hit_test_category(app, x, y);
    int footer_hit = hit_test_footer_button(app, x, y);
    bool changed = false;
    if (new_hover_category != app->hover_category) {
        app->hover_category = new_hover_category;
        changed = true;
    }
    if (new_hover != app->hover_card) {
        app->hover_card = new_hover;
        changed = true;
    }
    if (app->btn_collapse_all.hovered != (footer_hit == 1)) {
        app->btn_collapse_all.hovered = (footer_hit == 1);
        changed = true;
    }
    if (app->btn_edit.hovered != (footer_hit == 2)) {
        app->btn_edit.hovered = (footer_hit == 2);
        changed = true;
    }
    if (app->btn_reload.hovered != (footer_hit == 3)) {
        app->btn_reload.hovered = (footer_hit == 3);
        changed = true;
    }
    if (app->btn_new_category.hovered != (footer_hit == 4)) {
        app->btn_new_category.hovered = (footer_hit == 4);
        changed = true;
    }
    if (app->btn_new_card.hovered != (footer_hit == 5)) {
        app->btn_new_card.hovered = (footer_hit == 5);
        changed = true;
    }
    if (changed) InvalidateRect(app->hwnd, NULL, FALSE);
}

static void perform_footer_click(AppState *app, int which) {
    if (which == 1) collapse_all_categories(app);
    if (which == 2) open_config_in_notepad(app);
    if (which == 3) reload_self(app);
    if (which == 4) prompt_new_category(app);
    if (which == 5) new_card_default(app);
}

static void collapse_all_categories(AppState *app) {
    int i;
    bool changed = false;
    for (i = 0; i < app->category_count; ++i) {
        if (!app->categories[i].collapsed) {
            app->categories[i].collapsed = true;
            changed = true;
        }
    }
    if (!changed) return;
    recalc_layout(app, app->form_w, app->form_h);
    save_window_size(app);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void cleanup_fonts_brushes(AppState *app) {
    DeleteObject(app->font_title);
    DeleteObject(app->font_small);
    DeleteObject(app->font_card_title);
    DeleteObject(app->font_category);
    DeleteObject(app->font_mono);
    DeleteObject(app->brush_bg_dark);
    DeleteObject(app->brush_bg_card);
    DeleteObject(app->brush_bg_card_hov);
    DeleteObject(app->brush_accent);
    DeleteObject(app->brush_admin_bg);
    DeleteObject(app->brush_admin_border);
    DeleteObject(app->brush_border);
}

static void init_fonts_brushes(AppState *app) {
    app->font_title = CreateFontW(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Segoe UI");
    app->font_small = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Segoe UI");
    app->font_card_title = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                       DEFAULT_PITCH, L"Segoe UI");
    app->category_font_h = clamp_i((int)GetPrivateProfileIntW(L"fonts", L"category_height",
                                                              CATEGORY_FONT_H_DEFAULT, app->state_path),
                                   CATEGORY_FONT_H_MIN, CATEGORY_FONT_H_MAX);
    app->font_category = CreateFontW(-app->category_font_h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                     DEFAULT_PITCH, L"Segoe UI");
    app->font_mono = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 FIXED_PITCH, L"Consolas");
    app->brush_bg_dark = CreateSolidBrush(app->colors.bg_dark);
    app->brush_bg_card = CreateSolidBrush(app->colors.bg_card);
    app->brush_bg_card_hov = CreateSolidBrush(app->colors.bg_card_hov);
    app->brush_accent = CreateSolidBrush(app->colors.accent);
    app->brush_admin_bg = CreateSolidBrush(app->colors.admin_bg);
    app->brush_admin_border = CreateSolidBrush(app->colors.admin_border);
    app->brush_border = CreateSolidBrush(app->colors.border);
}

static bool entry_list_append(EntryList *list, const Entry *entry) {
    if (list->count == list->capacity) {
        int new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        Entry *items = (Entry *)realloc(list->items, (size_t)new_capacity * sizeof(Entry));
        if (!items) return false;
        list->items = items;
        list->capacity = new_capacity;
    }
    list->items[list->count] = *entry;
    list->count++;
    return true;
}

static bool has_entry_with_command(const AppState *app, const wchar_t *command) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        if (app->entries.items[i].command && _wcsicmp(app->entries.items[i].command, command) == 0) {
            return true;
        }
    }
    return false;
}

static void title_from_exe_path(const wchar_t *path, wchar_t *dst, size_t dst_count) {
    const wchar_t *base = wcsrchr(path, L'\\');
    const wchar_t *dot;
    size_t len;
    base = base ? base + 1 : path;
    dot = wcsrchr(base, L'.');
    len = dot ? (size_t)(dot - base) : wcslen(base);
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, base, len);
}

static bool has_entry_with_title_in_category(const AppState *app, const wchar_t *title, const wchar_t *category) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *existing = &app->entries.items[i];
        if (existing->title && _wcsicmp(existing->title, title) == 0 &&
            _wcsicmp(entry_category_name(existing), category) == 0) {
            return true;
        }
    }
    return false;
}

static wchar_t *decode_script_file_bytes(const unsigned char *data, DWORD size) {
    if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        size_t char_count = (size - 2) / sizeof(wchar_t);
        wchar_t *wide = (wchar_t *)calloc(char_count + 1, sizeof(wchar_t));
        if (!wide) return NULL;
        memcpy(wide, data + 2, char_count * sizeof(wchar_t));
        return wide;
    }
    if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        data += 3;
        size -= 3;
    }
    {
        int needed = MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)size, NULL, 0);
        wchar_t *wide;
        if (needed <= 0) return wcsdup_local(L"");
        wide = (wchar_t *)calloc((size_t)needed + 1, sizeof(wchar_t));
        if (!wide) return NULL;
        MultiByteToWideChar(CP_UTF8, 0, (const char *)data, (int)size, wide, needed);
        return wide;
    }
}

static bool read_script_file_lines(const wchar_t *path, wchar_t ***out_lines, int *out_count) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER size = {0};
    unsigned char *raw = NULL;
    DWORD read_bytes = 0;
    wchar_t *text = NULL;
    wchar_t **lines = NULL;
    int count = 0;
    int cap = 0;
    const wchar_t *p;
    bool ok = false;

    if (file == INVALID_HANDLE_VALUE) return false;
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 4 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    raw = (unsigned char *)calloc((size_t)size.QuadPart + 1, 1);
    if (!raw) {
        CloseHandle(file);
        return false;
    }
    if (!ReadFile(file, raw, (DWORD)size.QuadPart, &read_bytes, NULL)) {
        free(raw);
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);

    text = decode_script_file_bytes(raw, read_bytes);
    free(raw);
    if (!text) return false;

    p = text;
    while (*p) {
        const wchar_t *line_start = p;
        const wchar_t *line_end;
        wchar_t *line;
        size_t len;
        while (*p && *p != L'\n') p++;
        line_end = p;
        if (line_end > line_start && line_end[-1] == L'\r') line_end--;
        len = (size_t)(line_end - line_start);
        line = (wchar_t *)calloc(len + 1, sizeof(wchar_t));
        if (!line) goto fail;
        if (len > 0) memcpy(line, line_start, len * sizeof(wchar_t));
        if (count == cap) {
            int new_cap = cap == 0 ? 16 : cap * 2;
            wchar_t **new_lines = (wchar_t **)realloc(lines, (size_t)new_cap * sizeof(wchar_t *));
            if (!new_lines) {
                free(line);
                goto fail;
            }
            lines = new_lines;
            cap = new_cap;
        }
        lines[count++] = line;
        if (*p == L'\n') p++;
    }
    while (count > 0 && lines[count - 1][0] == L'\0') {
        free(lines[--count]);
    }

    ok = true;
    *out_lines = lines;
    *out_count = count;

fail:
    free(text);
    if (!ok) {
        while (count > 0) free(lines[--count]);
        free(lines);
    }
    return ok;
}

/* ── Batch-to-PowerShell conversion ──────────────────────────────────────── */
/*
 * Converts a bounded subset of batch syntax to equivalent PowerShell so a
 * dropped .bat becomes a self-contained "script" entry (like .ps1). This is
 * a structural transpiler, not line-by-line substitution: labels are
 * classified as either subroutines (referenced via "call :X" — emitted as
 * PowerShell functions) or retry-loops (a label whose body ends in an
 * "if <cond> goto SelfLabel" — emitted as a labeled "while ($true) {...}"
 * with break/continue, since PowerShell labels are only valid on loops).
 * Anything outside the recognized subset refuses the whole conversion
 * rather than guessing — see convert_batch_to_powershell()'s failure path.
 */

typedef struct {
    wchar_t **lines;
    int count;
    int cap;
} PsLineBuf;

static bool ps_buf_push(PsLineBuf *buf, const wchar_t *line) {
    if (buf->count == buf->cap) {
        int new_cap = buf->cap == 0 ? 32 : buf->cap * 2;
        wchar_t **grown = (wchar_t **)realloc(buf->lines, (size_t)new_cap * sizeof(wchar_t *));
        if (!grown) return false;
        buf->lines = grown;
        buf->cap = new_cap;
    }
    buf->lines[buf->count] = wcsdup_local(line);
    if (!buf->lines[buf->count]) return false;
    buf->count++;
    return true;
}

static void ps_buf_free(PsLineBuf *buf) {
    int i;
    for (i = 0; i < buf->count; ++i) free(buf->lines[i]);
    free(buf->lines);
    buf->lines = NULL;
    buf->count = 0;
    buf->cap = 0;
}

static bool ps_buf_pushf(PsLineBuf *buf, const wchar_t *fmt, ...) {
    wchar_t tmp[1024];
    va_list args;
    va_start(args, fmt);
    vswprintf(tmp, ARRAY_COUNT(tmp), fmt, args);
    va_end(args);
    return ps_buf_push(buf, tmp);
}

static const wchar_t *bat_skip_ws(const wchar_t *s) {
    while (*s == L' ' || *s == L'\t') s++;
    return s;
}

static void bat_trim_copy(wchar_t *dst, size_t dst_count, const wchar_t *src) {
    const wchar_t *start = bat_skip_ws(src);
    size_t len = wcslen(start);
    while (len > 0 && (start[len - 1] == L' ' || start[len - 1] == L'\t' || start[len - 1] == L'\r')) len--;
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, start, len);
}

static bool bat_starts_with_i(const wchar_t *s, const wchar_t *prefix) {
    size_t len = wcslen(prefix);
    return _wcsnicmp(s, prefix, len) == 0;
}

static bool bat_is_blank_or_comment(const wchar_t *trimmed) {
    return trimmed[0] == L'\0' || bat_starts_with_i(trimmed, L"rem ") || wcscmp(trimmed, L"rem") == 0 ||
           bat_starts_with_i(trimmed, L"::");
}

/* Rewrites %1..%9 (positional args) and %VAR% into PowerShell $ form. Inside
   a function scope, %N becomes $pN to match the "param($p1, $p2, ...)"
   signature emitted for converted subroutines; at top level (no positional
   parameters exist) it becomes $N unchanged, which will simply be an
   unbound variable if the source script never actually defines it there. */
static void bat_rewrite_vars(const wchar_t *src, wchar_t *dst, size_t dst_count, bool in_function_scope) {
    size_t di = 0;
    const wchar_t *p = src;
    while (*p && di + 1 < dst_count) {
        if (*p == L'%' && iswdigit(p[1])) {
            dst[di++] = L'$';
            if (in_function_scope && di + 1 < dst_count) dst[di++] = L'p';
            dst[di++] = p[1];
            p += 2;
        } else if (*p == L'%') {
            const wchar_t *close = wcschr(p + 1, L'%');
            if (close && close > p + 1) {
                size_t name_len = (size_t)(close - (p + 1));
                if (di + 1 + name_len < dst_count) {
                    dst[di++] = L'$';
                    wcsncpy_s(dst + di, dst_count - di, p + 1, name_len);
                    di += name_len;
                }
                p = close + 1;
            } else {
                dst[di++] = *p++;
            }
        } else {
            dst[di++] = *p++;
        }
    }
    dst[di] = L'\0';
}

/* Extracts the label name from a "goto Name" / "call :Name" / ":Name" fragment. */
static void bat_extract_label_name(const wchar_t *src, wchar_t *dst, size_t dst_count) {
    wchar_t tmp[256];
    size_t len;
    bat_trim_copy(tmp, ARRAY_COUNT(tmp), src);
    len = wcslen(tmp);
    while (len > 0 && (iswspace(tmp[len - 1]) || tmp[len - 1] == L')')) len--;
    tmp[len] = L'\0';
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, tmp, len);
}

/* Like bat_extract_label_name(), but for "call :Label arg1 arg2" — stops at
   the first whitespace instead of only trimming trailing whitespace, since
   a call line may carry arguments after the label name. */
static void bat_extract_call_label(const wchar_t *src, wchar_t *dst, size_t dst_count) {
    const wchar_t *start = bat_skip_ws(src);
    size_t len = 0;
    while (start[len] && !iswspace(start[len])) len++;
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, start, len);
}

typedef enum { BLOCK_TOPLEVEL, BLOCK_FUNCTION, BLOCK_LOOP } BlockKind;

typedef struct {
    wchar_t label[128];   /* empty for the top-level block */
    int start;             /* first line index of the block body (after the label line) */
    int end;               /* one past the last line index belonging to this block */
    BlockKind kind;
    int self_goto_line;    /* index of the "goto <own label>" line, for BLOCK_LOOP; -1 otherwise */
    bool merged_into_prev;  /* true if this block's body was folded into the previous block via fallthrough */
    bool is_function_scope; /* true if this block runs inside a function's param($p1..) scope */
} BatBlock;

/* Does this trimmed line consist of "goto <label>" (optionally inside a "( ... )")? */
static bool bat_line_is_goto_to(const wchar_t *trimmed, const wchar_t *label) {
    wchar_t target[256];
    if (!bat_starts_with_i(trimmed, L"goto ")) return false;
    bat_extract_label_name(trimmed + 5, target, ARRAY_COUNT(target));
    return _wcsicmp(target, label) == 0;
}

/*
 * Splits the file into a top-level block plus one block per label, then
 * classifies each label block as a subroutine (called via "call :X") or a
 * self-loop (its body contains "goto <own label>" and is never called).
 * A label matching neither shape — or matching both — fails the conversion.
 */
static bool bat_segment_blocks(const wchar_t **lines, int count, BatBlock **out_blocks, int *out_block_count,
                                wchar_t *fail_reason, size_t fail_reason_count) {
    BatBlock *blocks = NULL;
    int block_count = 0;
    int block_cap = 0;
    int i;

    for (i = 0; i <= count; ++i) {
        wchar_t trimmed[1024];
        bool is_label = false;
        if (i < count) {
            bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[i]);
            is_label = (trimmed[0] == L':' && trimmed[1] != L'\0' && trimmed[1] != L':');
        }
        if (is_label || i == count) {
            if (block_count == block_cap) {
                int new_cap = block_cap == 0 ? 8 : block_cap * 2;
                BatBlock *grown = (BatBlock *)realloc(blocks, (size_t)new_cap * sizeof(BatBlock));
                if (!grown) { free(blocks); return false; }
                blocks = grown;
                block_cap = new_cap;
            }
            if (block_count > 0) blocks[block_count - 1].end = i;
            if (i < count) {
                memset(&blocks[block_count], 0, sizeof(BatBlock));
                bat_extract_label_name(trimmed + 1, blocks[block_count].label, ARRAY_COUNT(blocks[block_count].label));
                blocks[block_count].start = i + 1;
                blocks[block_count].self_goto_line = -1;
                block_count++;
            }
        }
    }

    /* Insert a synthetic top-level block covering lines before the first label. */
    {
        int first_label_line = (block_count > 0) ? blocks[0].start - 1 : count;
        BatBlock top;
        memset(&top, 0, sizeof(top));
        top.label[0] = L'\0';
        top.start = 0;
        top.end = first_label_line;
        top.kind = BLOCK_TOPLEVEL;
        top.self_goto_line = -1;
        blocks = (BatBlock *)realloc(blocks, (size_t)(block_count + 1) * sizeof(BatBlock));
        if (!blocks) return false;
        memmove(blocks + 1, blocks, (size_t)block_count * sizeof(BatBlock));
        blocks[0] = top;
        block_count++;
    }

    for (i = 1; i < block_count; ++i) {
        int j;
        bool called = false;
        int self_goto = -1;
        for (j = 0; j < count; ++j) {
            wchar_t trimmed[1024];
            bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[j]);
            if (bat_starts_with_i(trimmed, L"call :")) {
                wchar_t target[256];
                bat_extract_call_label(trimmed + 6, target, ARRAY_COUNT(target));
                if (_wcsicmp(target, blocks[i].label) == 0) called = true;
            }
            if (j >= blocks[i].start && j < blocks[i].end && bat_line_is_goto_to(trimmed, blocks[i].label)) {
                self_goto = j;
            }
        }
        if (called && self_goto >= 0) {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is both called and self-looping — ambiguous, not supported.", blocks[i].label);
            free(blocks);
            return false;
        }
        if (called) {
            blocks[i].kind = BLOCK_FUNCTION;
        } else if (self_goto >= 0) {
            blocks[i].kind = BLOCK_LOOP;
            blocks[i].self_goto_line = self_goto;
        } else {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is never called and never loops — unsupported goto/label usage.", blocks[i].label);
            free(blocks);
            return false;
        }
    }

    /*
     * Batch has no real block nesting — falling off the end of one label's
     * body runs straight into the next label. A BLOCK_LOOP label that is
     * never called on its own and whose body starts exactly where the
     * previous block ends is reached only via that fallthrough, so its body
     * logically belongs inside whatever the previous block is (a function
     * or another loop). Merge it in rather than emitting it as an
     * unreachable sibling. If the previous block's last real statement is
     * an explicit exit, the fallthrough never happens and merging would
     * silently attach dead code to a case that shouldn't be reached — treat
     * that shape as unsupported instead of guessing.
     */
    for (i = 2; i < block_count; ++i) {
        BatBlock *prev = &blocks[i - 1];
        BatBlock *cur = &blocks[i];
        int last;
        wchar_t last_trimmed[1024] = L"";
        if (cur->kind != BLOCK_LOOP) continue;
        if (cur->start - 1 != prev->end) continue; /* not immediately after prev's label line */
        if (prev->merged_into_prev) continue;

        for (last = prev->end - 1; last >= prev->start; --last) {
            bat_trim_copy(last_trimmed, ARRAY_COUNT(last_trimmed), lines[last]);
            if (!bat_is_blank_or_comment(last_trimmed)) break;
        }
        if (last_trimmed[0] != L'\0' &&
            (bat_starts_with_i(last_trimmed, L"exit /b") || bat_starts_with_i(last_trimmed, L"goto :eof"))) {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is unreachable (previous block always exits before falling through).", cur->label);
            free(blocks);
            return false;
        }

        prev->end = cur->end;
        cur->merged_into_prev = true;
        cur->is_function_scope = (prev->kind == BLOCK_FUNCTION) || prev->is_function_scope;
    }

    *out_blocks = blocks;
    *out_block_count = block_count;
    return true;
}

/* Converts one already-classified statement line (no labels/goto/call — those
   are handled structurally by the caller). Returns false + fail_reason on an
   unrecognized statement. */
/* Strips a trailing ">nul", ">nul 2>&1", or "2>&1" redirection from a
   trimmed command segment (PowerShell doesn't need it for these idioms). */
static void bat_strip_redirection(wchar_t *line) {
    wchar_t *hit = StrStrIW(line, L">nul 2>&1");
    if (!hit) hit = StrStrIW(line, L"2>&1");
    if (!hit) hit = StrStrIW(line, L">nul");
    if (hit) {
        while (hit > line && (hit[-1] == L' ' || hit[-1] == L'\t')) hit--;
        *hit = L'\0';
    }
}

/* Converts a single non-piped command segment (no leading/trailing pipe) to
   its PowerShell equivalent expression, e.g. "sc query %1" -> "& sc.exe query $1".
   Returns false with fail_reason set if the segment isn't recognized. */
static bool bat_convert_pipe_segment(const wchar_t *raw_segment, wchar_t *dst, size_t dst_count,
                                     bool in_function_scope, wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t seg[1024];
    wchar_t value_rw[1024];
    bat_trim_copy(seg, ARRAY_COUNT(seg), raw_segment);
    bat_strip_redirection(seg);
    bat_trim_copy(seg, ARRAY_COUNT(seg), seg);

    if (bat_starts_with_i(seg, L"sc stop ") || bat_starts_with_i(seg, L"sc query ") || bat_starts_with_i(seg, L"sc start ")) {
        bat_rewrite_vars(seg + 3, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        swprintf(dst, dst_count, L"& sc.exe %ls", value_rw);
        return true;
    }
    if (bat_starts_with_i(seg, L"findstr ")) {
        /* Kept as the real findstr.exe (not Select-String): this pipe chain
           is typically consumed by a following "if errorlevel" check, and
           $LASTEXITCODE only reflects the last NATIVE executable run — a
           PowerShell cmdlet like Select-String would leave it stale. */
        bat_rewrite_vars(seg + 8, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        swprintf(dst, dst_count, L"findstr.exe %ls", value_rw);
        return true;
    }

    if (fail_reason) {
        swprintf(fail_reason, fail_reason_count, L"Unsupported command in pipe: \"%ls\"", seg);
    }
    return false;
}

/* Splits a line on top-level '|' characters (there is no quoting to worry
   about in the recognized idioms) and converts each segment, joining them
   into a single PowerShell pipeline expression. */
static bool bat_convert_pipeline(const wchar_t *line, wchar_t *dst, size_t dst_count, bool in_function_scope,
                                  wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t work[1024];
    wchar_t *segment;
    wchar_t *next_token = NULL;
    wchar_t joined[1024] = L"";
    bool first = true;
    wcscpy_s(work, ARRAY_COUNT(work), line);
    segment = wcstok_s(work, L"|", &next_token);
    while (segment) {
        wchar_t converted[512];
        if (!bat_convert_pipe_segment(segment, converted, ARRAY_COUNT(converted), in_function_scope, fail_reason, fail_reason_count)) {
            return false;
        }
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L" | ");
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L"(");
        wcscat_s(joined, ARRAY_COUNT(joined), converted);
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L")");
        first = false;
        segment = wcstok_s(NULL, L"|", &next_token);
    }
    swprintf(dst, dst_count, L"%ls", joined);
    return true;
}

static bool convert_batch_stmt(const wchar_t *raw_line, bool in_function_scope, PsLineBuf *out,
                                wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t line[1024];
    wchar_t value_rw[1024];
    bat_trim_copy(line, ARRAY_COUNT(line), raw_line);

    if (bat_is_blank_or_comment(line)) return true;
    if (bat_starts_with_i(line, L"@echo off") || bat_starts_with_i(line, L"echo off")) return true;

    if (wcschr(line, L'|') != NULL) {
        wchar_t piped[1024];
        if (!bat_convert_pipeline(line, piped, ARRAY_COUNT(piped), in_function_scope, fail_reason, fail_reason_count)) return false;
        return ps_buf_push(out, piped);
    }

    if (bat_starts_with_i(line, L"set ")) {
        const wchar_t *rest = bat_skip_ws(line + 4);
        const wchar_t *eq = wcschr(rest, L'=');
        if (eq) {
            wchar_t name[256], value[768];
            size_t name_len = (size_t)(eq - rest);
            if (name_len >= ARRAY_COUNT(name)) name_len = ARRAY_COUNT(name) - 1;
            wcsncpy_s(name, ARRAY_COUNT(name), rest, name_len);
            wcscpy_s(value, ARRAY_COUNT(value), eq + 1);
            bat_rewrite_vars(value, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
            return ps_buf_pushf(out, L"$%ls = '%ls'", name, value_rw);
        }
    }

    if (bat_starts_with_i(line, L"echo.")) return ps_buf_push(out, L"Write-Host ''");
    if (bat_starts_with_i(line, L"echo ")) {
        bat_rewrite_vars(line + 5, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"Write-Host \"%ls\"", value_rw);
    }

    if (wcscmp(line, L"pause") == 0) return ps_buf_push(out, L"Read-Host 'Press Enter to close'");

    if (bat_starts_with_i(line, L"timeout /t ")) {
        int seconds = _wtoi(bat_skip_ws(line + 11));
        return ps_buf_pushf(out, L"Start-Sleep -Seconds %d", seconds);
    }

    if (bat_starts_with_i(line, L"sc stop ") || bat_starts_with_i(line, L"sc query ") || bat_starts_with_i(line, L"sc start ")) {
        bat_rewrite_vars(line + 3, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"& sc.exe %ls", value_rw);
    }

    if (bat_starts_with_i(line, L"taskkill ") || bat_starts_with_i(line, L"taskkill.exe ")) {
        const wchar_t *rest = wcschr(line, L' ');
        bat_rewrite_vars(rest ? rest + 1 : L"", value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"& taskkill.exe %ls", value_rw);
    }

    if (fail_reason) {
        swprintf(fail_reason, fail_reason_count, L"Unsupported batch statement: \"%ls\"", line);
    }
    return false;
}

/*
 * Recognizes exactly the fixed idiom:
 *   net session >nul 2>&1
 *   if %errorlevel% neq 0 (
 *       ...
 *       powershell -Command "Start-Process '%~f0' -Verb RunAs"
 *       exit /b
 *   )
 * emitted as a single PowerShell elevation guard. Returns the number of
 * source lines consumed (0 if the lines at *i do not match this idiom).
 */
static int bat_try_admin_elevation_idiom(const wchar_t **lines, int count, int i, PsLineBuf *out) {
    wchar_t l0[1024], l1[1024];
    int j;
    bool saw_start_process = false;
    int consumed;
    if (i >= count) return 0;
    bat_trim_copy(l0, ARRAY_COUNT(l0), lines[i]);
    if (!bat_starts_with_i(l0, L"net session")) return 0;
    if (i + 1 >= count) return 0;
    bat_trim_copy(l1, ARRAY_COUNT(l1), lines[i + 1]);
    if (!(bat_starts_with_i(l1, L"if %errorlevel% neq 0") || bat_starts_with_i(l1, L"if not %errorlevel% == 0"))) return 0;
    if (wcschr(l1, L'(') == NULL) return 0;

    for (j = i + 2; j < count; ++j) {
        wchar_t lt[1024];
        bat_trim_copy(lt, ARRAY_COUNT(lt), lines[j]);
        if (wcscmp(lt, L")") == 0) { j++; break; }
        if (bat_starts_with_i(lt, L"powershell") && StrStrIW(lt, L"start-process")) saw_start_process = true;
    }
    if (!saw_start_process) return 0;
    consumed = j - i;

    ps_buf_push(out, L"if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {");
    ps_buf_push(out, L"  Write-Host 'Requesting administrative privileges...'");
    ps_buf_push(out, L"  Start-Process -FilePath (Get-Process -Id $PID).Path -Verb RunAs");
    ps_buf_push(out, L"  return");
    ps_buf_push(out, L"}");
    return consumed;
}

/* Emits the statements in lines[start:end), skipping labels/goto/call (the
   caller already accounted for those structurally) and the admin-elevation
   idiom (handled specially). Returns false with fail_reason set on the
   first unrecognized statement. */
/*
 * Handles a multi-line "if errorlevel 1 ( <body...> )" block whose body
 * contains (or is) a "goto <self_label>" — the batch retry-loop idiom.
 * The goto is replaced with "continue <self_label>"; every other line in
 * the body is converted normally and the whole thing is wrapped in
 * "if ($LASTEXITCODE -ne 0) { ... }". Returns the number of source lines
 * consumed (0 if lines[i] does not open such a block).
 */
static int bat_try_errorlevel_if_block(const wchar_t **lines, int count, int i, const wchar_t *self_label,
                                        bool in_function_scope, PsLineBuf *out, wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t head[1024];
    int j, close_line;
    bat_trim_copy(head, ARRAY_COUNT(head), lines[i]);
    if (!bat_starts_with_i(head, L"if errorlevel 1 (") && !bat_starts_with_i(head, L"if errorlevel 1(")) return 0;

    close_line = -1;
    for (j = i + 1; j < count; ++j) {
        wchar_t t[1024];
        bat_trim_copy(t, ARRAY_COUNT(t), lines[j]);
        if (wcscmp(t, L")") == 0) { close_line = j; break; }
    }
    if (close_line < 0) return 0;

    if (!ps_buf_push(out, L"if ($LASTEXITCODE -ne 0) {")) return -1;
    for (j = i + 1; j < close_line; ++j) {
        wchar_t t[1024];
        bat_trim_copy(t, ARRAY_COUNT(t), lines[j]);
        if (bat_is_blank_or_comment(t)) continue;
        if (self_label && bat_line_is_goto_to(t, self_label)) {
            if (!ps_buf_pushf(out, L"  continue %ls", self_label)) return -1;
            continue;
        }
        {
            PsLineBuf inner = {0};
            if (!convert_batch_stmt(lines[j], in_function_scope, &inner, fail_reason, fail_reason_count)) {
                ps_buf_free(&inner);
                return -1;
            }
            {
                int k;
                for (k = 0; k < inner.count; ++k) {
                    if (!ps_buf_pushf(out, L"  %ls", inner.lines[k])) { ps_buf_free(&inner); return -1; }
                }
            }
            ps_buf_free(&inner);
        }
    }
    if (!ps_buf_push(out, L"}")) return -1;
    return close_line - i + 1;
}

/* Finds the merged-in loop block (if any) whose label line is exactly
   src_line_index, so a mid-body label can be expanded into its own
   ":Label while ($true) { ... }" wrapper instead of being skipped. */
static BatBlock *bat_find_merged_loop_at_label(BatBlock *blocks, int block_count, int label_line_index) {
    int i;
    for (i = 0; i < block_count; ++i) {
        if (blocks[i].merged_into_prev && blocks[i].start - 1 == label_line_index) return &blocks[i];
    }
    return NULL;
}

static bool convert_block_body(const wchar_t **lines, int count, int start, int end, const wchar_t *self_label,
                                int self_goto_line, bool in_function_scope, BatBlock *all_blocks, int all_block_count,
                                PsLineBuf *out, wchar_t *fail_reason, size_t fail_reason_count) {
    int i = start;
    (void)self_goto_line;
    while (i < end) {
        wchar_t trimmed[1024];
        bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[i]);

        if (bat_is_blank_or_comment(trimmed)) { i++; continue; }
        if (trimmed[0] == L':' ) {
            BatBlock *nested = bat_find_merged_loop_at_label(all_blocks, all_block_count, i);
            if (nested) {
                if (!ps_buf_pushf(out, L":%ls while ($true) {", nested->label)) return false;
                {
                    PsLineBuf body = {0};
                    int k;
                    if (!convert_block_body(lines, count, nested->start, nested->end, nested->label, nested->self_goto_line,
                                             in_function_scope, all_blocks, all_block_count, &body, fail_reason, fail_reason_count)) {
                        ps_buf_free(&body);
                        return false;
                    }
                    for (k = 0; k < body.count; ++k) {
                        if (!ps_buf_pushf(out, L"  %ls", body.lines[k])) { ps_buf_free(&body); return false; }
                    }
                    ps_buf_free(&body);
                }
                if (!ps_buf_push(out, L"  break")) return false;
                if (!ps_buf_push(out, L"}")) return false;
                i = nested->end;
                continue;
            }
            i++;
            continue;               /* a label with no merged block — shouldn't occur */
        }
        if (self_label && bat_line_is_goto_to(trimmed, self_label)) {
            if (!ps_buf_pushf(out, L"continue %ls", self_label)) return false;
            i++;
            continue;
        }
        if (bat_starts_with_i(trimmed, L"if errorlevel 1 goto ")) {
            wchar_t target[256];
            bat_extract_label_name(trimmed + 21, target, ARRAY_COUNT(target));
            if (self_label && _wcsicmp(target, self_label) == 0) {
                if (!ps_buf_pushf(out, L"if ($LASTEXITCODE -ne 0) { continue %ls }", self_label)) return false;
                i++;
                continue;
            }
            if (fail_reason) {
                swprintf(fail_reason, fail_reason_count, L"Unsupported 'if errorlevel 1 goto %ls': target is not this block's own label.", target);
            }
            return false;
        }

        {
            int consumed = (int)bat_try_errorlevel_if_block(lines, count, i, self_label, in_function_scope, out, fail_reason, fail_reason_count);
            if (consumed < 0) return false;
            if (consumed > 0) { i += consumed; continue; }
        }

        {
            int consumed = bat_try_admin_elevation_idiom(lines, count, i, out);
            if (consumed > 0) { i += consumed; continue; }
        }

        if (bat_starts_with_i(trimmed, L"call :")) {
            wchar_t target[256];
            bat_extract_call_label(trimmed + 6, target, ARRAY_COUNT(target));
            /* forward remaining args on the call line, e.g. "call :Fn %1" —
               args are rewritten in the CALLER's scope, not the callee's. */
            {
                const wchar_t *after = trimmed + 6 + wcslen(target);
                wchar_t args_rw[512] = L"";
                const wchar_t *args_start = bat_skip_ws(after);
                if (*args_start) bat_rewrite_vars(args_start, args_rw, ARRAY_COUNT(args_rw), in_function_scope);
                if (!ps_buf_pushf(out, L"%ls %ls", target, args_rw)) return false;
            }
            i++;
            continue;
        }

        if (bat_starts_with_i(trimmed, L"exit /b")) {
            if (!ps_buf_push(out, L"return")) return false;
            i++;
            continue;
        }
        if (bat_starts_with_i(trimmed, L"goto :eof")) {
            if (!ps_buf_push(out, L"return")) return false;
            i++;
            continue;
        }

        if (!convert_batch_stmt(lines[i], in_function_scope, out, fail_reason, fail_reason_count)) return false;
        i++;
    }
    return true;
}

static bool convert_batch_to_powershell(const wchar_t **src_lines, int src_count, wchar_t ***out_lines, int *out_count) {
    PsLineBuf buf = {0};
    BatBlock *blocks = NULL;
    int block_count = 0;
    int b;
    wchar_t fail_reason[512] = {0};

    if (!bat_segment_blocks(src_lines, src_count, &blocks, &block_count, fail_reason, ARRAY_COUNT(fail_reason))) {
        show_error_box(L"LaunchBox — Batch Conversion Failed", fail_reason[0] ? fail_reason : L"Could not analyze label structure.");
        return false;
    }

    for (b = 0; b < block_count; ++b) {
        BatBlock *blk = &blocks[b];
        if (blk->merged_into_prev) continue; /* emitted inline by the parent block via convert_block_body() */
        if (blk->kind == BLOCK_TOPLEVEL) {
            if (!convert_block_body(src_lines, src_count, blk->start, blk->end, NULL, -1, false, blocks, block_count,
                                     &buf, fail_reason, ARRAY_COUNT(fail_reason))) {
                goto fail;
            }
        } else if (blk->kind == BLOCK_FUNCTION) {
            if (!ps_buf_pushf(&buf, L"function %ls {", blk->label)) goto alloc_fail;
            if (!ps_buf_push(&buf, L"  param($p1, $p2, $p3, $p4, $p5, $p6, $p7, $p8, $p9)")) goto alloc_fail;
            {
                PsLineBuf body = {0};
                int k;
                if (!convert_block_body(src_lines, src_count, blk->start, blk->end, blk->label, blk->self_goto_line,
                                         true, blocks, block_count, &body, fail_reason, ARRAY_COUNT(fail_reason))) {
                    ps_buf_free(&body);
                    goto fail;
                }
                for (k = 0; k < body.count; ++k) {
                    if (!ps_buf_pushf(&buf, L"  %ls", body.lines[k])) { ps_buf_free(&body); goto alloc_fail; }
                }
                ps_buf_free(&body);
            }
            if (!ps_buf_push(&buf, L"}")) goto alloc_fail;
        } else { /* BLOCK_LOOP, not merged into a parent — a standalone retry loop */
            if (!ps_buf_pushf(&buf, L":%ls while ($true) {", blk->label)) goto alloc_fail;
            {
                PsLineBuf body = {0};
                int k;
                if (!convert_block_body(src_lines, src_count, blk->start, blk->end, blk->label, blk->self_goto_line,
                                         blk->is_function_scope, blocks, block_count, &body, fail_reason, ARRAY_COUNT(fail_reason))) {
                    ps_buf_free(&body);
                    goto fail;
                }
                for (k = 0; k < body.count; ++k) {
                    if (!ps_buf_pushf(&buf, L"  %ls", body.lines[k])) { ps_buf_free(&body); goto alloc_fail; }
                }
                ps_buf_free(&body);
            }
            /* convert_block_body() already places "continue <label>" inside
               the translated "if ($LASTEXITCODE -ne 0) { ... }" guard; batch
               semantics are "if the condition is false, fall through and stop
               looping", so the loop's natural end is an unconditional break. */
            if (!ps_buf_push(&buf, L"  break")) goto alloc_fail;
            if (!ps_buf_push(&buf, L"}")) goto alloc_fail;
        }
    }

    free(blocks);
    *out_lines = buf.lines;
    *out_count = buf.count;
    return true;

alloc_fail:
    show_error_box(L"LaunchBox Error", L"Out of memory while converting batch file.");
fail:
    ps_buf_free(&buf);
    free(blocks);
    if (fail_reason[0]) {
        show_error_box(L"LaunchBox — Batch Conversion Failed", fail_reason);
    }
    return false;
}

static bool build_batch_script_entry(AppState *app, const wchar_t *path, Entry *out_entry) {
    wchar_t title[MAX_PATH];
    wchar_t **src_lines = NULL;
    int src_count = 0;
    wchar_t **ps_lines = NULL;
    int ps_count = 0;

    title_from_exe_path(path, title, ARRAY_COUNT(title));
    if (has_entry_with_title_in_category(app, title, L"General")) return false;
    if (!read_script_file_lines(path, &src_lines, &src_count)) return false;

    if (!convert_batch_to_powershell((const wchar_t **)src_lines, src_count, &ps_lines, &ps_count)) {
        for (int i = 0; i < src_count; ++i) free(src_lines[i]);
        free(src_lines);
        return false;
    }
    for (int i = 0; i < src_count; ++i) free(src_lines[i]);
    free(src_lines);

    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->category = wcsdup_local(L"General");
    out_entry->title = wcsdup_local(title);
    out_entry->description = wcsdup_local(L"Converted from batch file");
    out_entry->command = wcsdup_local(L"");
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    out_entry->script_lines = ps_lines;
    out_entry->script_count = ps_count;
    if (!out_entry->category || !out_entry->title || !out_entry->description || !out_entry->command ||
        !out_entry->arguments || !out_entry->working_directory) {
        free_entry(out_entry);
        return false;
    }
    return true;
}

static bool build_exe_entry(AppState *app, const wchar_t *path, Entry *out_entry) {
    wchar_t title[MAX_PATH];
    if (has_entry_with_command(app, path)) return false;
    title_from_exe_path(path, title, ARRAY_COUNT(title));

    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->category = wcsdup_local(L"General");
    out_entry->title = wcsdup_local(title);
    out_entry->description = wcsdup_local(L"");
    out_entry->command = wcsdup_local(path);
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    if (!out_entry->category || !out_entry->title || !out_entry->description || !out_entry->command ||
        !out_entry->arguments || !out_entry->working_directory) {
        free_entry(out_entry);
        return false;
    }
    return true;
}

static bool build_script_entry(AppState *app, const wchar_t *path, Entry *out_entry) {
    wchar_t title[MAX_PATH];
    title_from_exe_path(path, title, ARRAY_COUNT(title));
    if (has_entry_with_title_in_category(app, title, L"General")) return false;

    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->category = wcsdup_local(L"General");
    out_entry->title = wcsdup_local(title);
    out_entry->description = wcsdup_local(L"");
    out_entry->command = wcsdup_local(L"");
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    if (!out_entry->category || !out_entry->title || !out_entry->description || !out_entry->command ||
        !out_entry->arguments || !out_entry->working_directory) {
        free_entry(out_entry);
        return false;
    }
    if (!read_script_file_lines(path, &out_entry->script_lines, &out_entry->script_count)) {
        free_entry(out_entry);
        return false;
    }
    return true;
}

static void handle_dropped_files(AppState *app, HDROP hdrop) {
    UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, NULL, 0);
    UINT i;
    bool added_any = false;
    for (i = 0; i < count; ++i) {
        wchar_t path[MAX_PATH];
        const wchar_t *ext;
        Entry entry;
        bool built = false;
        if (!DragQueryFileW(hdrop, i, path, ARRAY_COUNT(path))) continue;
        ext = wcsrchr(path, L'.');
        if (!ext) continue;
        if (_wcsicmp(ext, L".exe") == 0) {
            built = build_exe_entry(app, path, &entry);
        } else if (_wcsicmp(ext, L".bat") == 0 || _wcsicmp(ext, L".cmd") == 0) {
            built = build_batch_script_entry(app, path, &entry);
        } else if (_wcsicmp(ext, L".ps1") == 0) {
            built = build_script_entry(app, path, &entry);
        } else {
            continue;
        }
        if (!built) continue;

        if (!entry_list_append(&app->entries, &entry)) {
            free_entry(&entry);
            continue;
        }
        added_any = true;
    }
    DragFinish(hdrop);
    if (!added_any) return;

    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void move_entry_to_category(AppState *app, int entry_index, const wchar_t *category_name) {
    Entry *entry;
    wchar_t *new_category;
    if (!app || entry_index < 0 || entry_index >= app->entries.count) return;
    entry = &app->entries.items[entry_index];
    if (wcscmp(entry_category_name(entry), category_name) == 0) return;

    new_category = wcsdup_local(category_name);
    if (!new_category) return;
    free(entry->category);
    entry->category = new_category;

    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
}

static void trim_wstr_inplace(wchar_t *text) {
    wchar_t *start = text;
    size_t len;
    while (*start && iswspace(*start)) start++;
    if (start != text) memmove(text, start, (wcslen(start) + 1) * sizeof(wchar_t));
    len = wcslen(text);
    while (len > 0 && iswspace(text[len - 1])) text[--len] = L'\0';
}

static bool category_name_exists(const AppState *app, const wchar_t *name) {
    int i;
    for (i = 0; i < app->category_count; ++i) {
        if (_wcsicmp(app->categories[i].name, name) == 0) return true;
    }
    return false;
}

static bool build_new_category_entry(const wchar_t *category, Entry *out_entry) {
    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->category = wcsdup_local(category);
    out_entry->title = wcsdup_local(L"New Command");
    out_entry->description = wcsdup_local(L"");
    out_entry->command = wcsdup_local(L"");
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    if (!out_entry->category || !out_entry->title || !out_entry->description || !out_entry->command ||
        !out_entry->arguments || !out_entry->working_directory) {
        free_entry(out_entry);
        return false;
    }
    return true;
}

static void prompt_new_category(AppState *app) {
    wchar_t *name;
    Entry entry;

    if (!app) return;
    name = prompt_text_dialog(app->hwnd, &app->colors, L"New Category", L"Category name:", NULL);
    if (!name) return;

    trim_wstr_inplace(name);
    if (!name[0]) {
        free(name);
        return;
    }
    if (category_name_exists(app, name)) {
        show_error_box(L"LaunchBox", L"A category with that name already exists.");
        free(name);
        return;
    }

    if (!build_new_category_entry(name, &entry)) {
        show_error_box(L"LaunchBox Error", L"Out of memory while creating category.");
        free(name);
        return;
    }
    if (!entry_list_append(&app->entries, &entry)) {
        free_entry(&entry);
        show_error_box(L"LaunchBox Error", L"Out of memory while creating category.");
        free(name);
        return;
    }

    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        free(name);
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    ensure_category_cards_visible(app, find_category_index(app, name));
    InvalidateRect(app->hwnd, NULL, FALSE);
    free(name);
}

static bool reassign_category_entries(AppState *app, const wchar_t *from_name, const wchar_t *to_name) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        Entry *entry = &app->entries.items[i];
        wchar_t *new_category;
        if (wcscmp(entry_category_name(entry), from_name) != 0) continue;
        new_category = wcsdup_local(to_name);
        if (!new_category) return false;
        free(entry->category);
        entry->category = new_category;
    }
    return true;
}

static bool persist_category_change(AppState *app) {
    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return false;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    return true;
}

static void delete_category(AppState *app, int category_index) {
    wchar_t message[MAX_PATH + 64];
    wchar_t name[128];
    if (!app || category_index < 0 || category_index >= app->category_count) return;
    if (_wcsicmp(app->categories[category_index].name, L"General") == 0) return;

    wcsncpy_s(name, ARRAY_COUNT(name), app->categories[category_index].name, _TRUNCATE);
    swprintf(message, ARRAY_COUNT(message), L"Move all commands in \"%ls\" to General?", name);
    if (!show_confirm_dialog(app->hwnd, &app->colors, L"Delete Category", message)) {
        return;
    }

    if (!reassign_category_entries(app, name, L"General")) {
        show_error_box(L"LaunchBox Error", L"Out of memory while deleting category.");
        return;
    }
    if (!persist_category_change(app)) return;
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static int find_category_index_ci(const AppState *app, const wchar_t *name) {
    int i;
    for (i = 0; i < app->category_count; ++i) {
        if (_wcsicmp(app->categories[i].name, name) == 0) return i;
    }
    return -1;
}

static void rename_category(AppState *app, int category_index) {
    wchar_t old_name[128];
    wchar_t final_name[128];
    wchar_t *new_name;
    int collide_index;
    if (!app || category_index < 0 || category_index >= app->category_count) return;
    wcsncpy_s(old_name, ARRAY_COUNT(old_name), app->categories[category_index].name, _TRUNCATE);

    new_name = prompt_text_dialog(app->hwnd, &app->colors, L"Rename Category", L"Category name:", old_name);
    if (!new_name) return;

    trim_wstr_inplace(new_name);
    if (!new_name[0] || wcscmp(new_name, old_name) == 0) {
        free(new_name);
        return;
    }

    collide_index = find_category_index_ci(app, new_name);
    wcsncpy_s(final_name, ARRAY_COUNT(final_name),
              (collide_index >= 0) ? app->categories[collide_index].name : new_name, _TRUNCATE);
    free(new_name);

    if (!reassign_category_entries(app, old_name, final_name)) {
        show_error_box(L"LaunchBox Error", L"Out of memory while renaming category.");
        return;
    }
    if (!persist_category_change(app)) return;
    ensure_category_cards_visible(app, find_category_index(app, final_name));
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void entry_list_remove_at(EntryList *list, int index) {
    if (index < 0 || index >= list->count) return;
    free_entry(&list->items[index]);
    memmove(&list->items[index], &list->items[index + 1],
            (size_t)(list->count - index - 1) * sizeof(Entry));
    list->count--;
}

static const wchar_t **collect_category_names(const AppState *app) {
    const wchar_t **names = (const wchar_t **)calloc((size_t)app->category_count, sizeof(wchar_t *));
    int i;
    if (!names) return NULL;
    for (i = 0; i < app->category_count; ++i) names[i] = app->categories[i].name;
    return names;
}

static void edit_entry_at(AppState *app, int index) {
    const wchar_t **category_names;
    bool confirmed;
    if (!app || index < 0 || index >= app->entries.count) return;

    category_names = collect_category_names(app);
    confirmed = prompt_entry_dialog(app->hwnd, &app->colors, &app->entries.items[index],
                                     category_names, app->category_count);
    free(category_names);
    if (!confirmed) return;

    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void new_card_with_category(AppState *app, const wchar_t *category_name) {
    Entry entry;
    const wchar_t **category_names;
    bool confirmed;
    if (!app) return;

    memset(&entry, 0, sizeof(entry));
    entry.category = wcsdup_local(category_name);
    entry.title = wcsdup_local(L"");
    entry.description = wcsdup_local(L"");
    entry.command = wcsdup_local(L"");
    entry.arguments = wcsdup_local(L"");
    entry.working_directory = wcsdup_local(L"");
    entry.keep_open = true;
    if (!entry.category || !entry.title || !entry.description || !entry.command ||
        !entry.arguments || !entry.working_directory) {
        show_error_box(L"LaunchBox Error", L"Out of memory while creating command.");
        free_entry(&entry);
        return;
    }

    category_names = collect_category_names(app);
    confirmed = prompt_entry_dialog(app->hwnd, &app->colors, &entry, category_names, app->category_count);
    free(category_names);
    if (!confirmed) {
        free_entry(&entry);
        return;
    }

    if (!entry_list_append(&app->entries, &entry)) {
        free_entry(&entry);
        show_error_box(L"LaunchBox Error", L"Out of memory while creating command.");
        return;
    }
    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    ensure_category_cards_visible(app, find_category_index(app, entry.category));
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void new_card_in_category(AppState *app, int category_index) {
    if (!app || category_index < 0 || category_index >= app->category_count) return;
    new_card_with_category(app, app->categories[category_index].name);
}

static void new_card_default(AppState *app) {
    new_card_with_category(app, L"General");
}

static void delete_entry_at(AppState *app, int index) {
    wchar_t message[MAX_PATH + 64];
    if (!app || index < 0 || index >= app->entries.count) return;

    swprintf(message, ARRAY_COUNT(message), L"Remove \"%ls\" from LaunchBox?", app->entries.items[index].title);
    if (!show_confirm_dialog(app->hwnd, &app->colors, L"Remove Entry", message)) {
        return;
    }

    entry_list_remove_at(&app->entries, index);
    app->hover_card = -1;
    app->pressed_card = -1;
    app->flash_card = -1;

    if (!sync_categories(app)) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories.");
        return;
    }
    if (!save_entries_to_file(app->config_path, &app->entries)) {
        show_error_box(L"LaunchBox Error", L"Failed to save config file.");
    }
    recalc_layout(app, app->form_w, app->form_h);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void show_category_context_menu(AppState *app, HWND hwnd, int category_index, int x, int y) {
    POINT pt = { x, y };
    const wchar_t *items[3];
    int item_count = 0;
    int new_card_slot, rename_slot, delete_slot;
    int choice;

    new_card_slot = item_count;
    items[item_count++] = L"New Card";
    rename_slot = item_count;
    items[item_count++] = L"Rename";
    delete_slot = -1;
    if (_wcsicmp(app->categories[category_index].name, L"General") != 0) {
        delete_slot = item_count;
        items[item_count++] = L"Delete";
    }

    ClientToScreen(hwnd, &pt);
    choice = show_context_menu(hwnd, &app->colors, pt.x, pt.y, items, item_count);
    if (choice == new_card_slot) {
        new_card_in_category(app, category_index);
    } else if (choice == rename_slot) {
        rename_category(app, category_index);
    } else if (choice == delete_slot) {
        delete_category(app, category_index);
    }
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState *app = &g_app;
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            TrackMouseEvent(&tme);
            if (app->scroll_dragging) {
                int thumb_top = GET_Y_LPARAM(lParam) - app->scroll_drag_offset;
                int next = scroll_y_from_thumb_top(app, thumb_top);
                if (next != app->scroll_y) {
                    app->scroll_y = next;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            if (!app->scroll_dragging && app->pressed_category >= 0) {
                int mouse_y = GET_Y_LPARAM(lParam);
                if (!app->category_dragging &&
                    abs(mouse_y - app->category_drag_start_y) >= CATEGORY_DRAG_THRESHOLD) {
                    app->category_dragging = true;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                if (app->category_dragging) {
                    int moved_to = maybe_drag_category(app, mouse_y);
                    if (moved_to >= 0) {
                        ensure_category_cards_visible(app, moved_to);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
            if (!app->scroll_dragging && app->pressed_category < 0 && app->pressed_card >= 0) {
                int x = GET_X_LPARAM(lParam);
                int y = GET_Y_LPARAM(lParam);
                if (!app->card_dragging &&
                    (abs(x - app->card_drag_start_x) >= CATEGORY_DRAG_THRESHOLD ||
                     abs(y - app->card_drag_start_y) >= CATEGORY_DRAG_THRESHOLD)) {
                    app->card_dragging = true;
                }
                if (app->card_dragging) {
                    int target = hit_test_category(app, x, y);
                    if (target != app->card_drag_target_category) {
                        app->card_drag_target_category = target;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
            set_hover_state(app, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        } return 0;
        case WM_MOUSELEAVE:
            app->hover_category = -1;
            app->hover_card = -1;
            app->btn_collapse_all.hovered = false;
            app->btn_edit.hovered = false;
            app->btn_reload.hovered = false;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_RBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int card = hit_test_card(app, x, y);
            int category = hit_test_category(app, x, y);
            if (card >= 0) {
                POINT pt = { x, y };
                const wchar_t *items[2] = { L"Edit", L"Delete" };
                int choice;
                /* Store the target separately from hover_card: opening the
                   popup moves the cursor off the card and onto the menu,
                   which triggers WM_MOUSELEAVE and resets hover_card to -1
                   before the user's selection is processed. */
                app->context_menu_card = card;
                app->hover_card = card;
                InvalidateRect(hwnd, NULL, FALSE);
                ClientToScreen(hwnd, &pt);
                choice = show_context_menu(hwnd, &app->colors, pt.x, pt.y, items, 2);
                if (choice == 0) edit_entry_at(app, card);
                else if (choice == 1) delete_entry_at(app, card);
            } else if (category >= 0) {
                show_category_context_menu(app, hwnd, category, x, y);
            }
        } return 0;
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            if (point_in_scrollbar(app, x, y)) {
                RECT thumb_rect;
                if (get_scroll_thumb_rect(app, &thumb_rect) && point_in_rect_xy(thumb_rect, x, y)) {
                    app->scroll_dragging = true;
                    app->scroll_drag_offset = y - thumb_rect.top;
                } else if (get_scroll_thumb_rect(app, &thumb_rect)) {
                    int next = app->scroll_y + ((y < thumb_rect.top) ? -app->scroll_h : app->scroll_h);
                    app->scroll_y = clamp_i(next, 0, app->max_scroll);
                }
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            app->pressed_category = hit_test_category(app, x, y);
            app->category_dragging = false;
            app->category_drag_start_y = y;
            app->pressed_card = hit_test_card(app, x, y);
            app->card_drag_start_x = x;
            app->card_drag_start_y = y;
            app->card_dragging = false;
            app->card_drag_target_category = -1;
            app->btn_collapse_all.pressed = hit_test_footer_button(app, x, y) == 1;
            app->btn_edit.pressed = hit_test_footer_button(app, x, y) == 2;
            app->btn_reload.pressed = hit_test_footer_button(app, x, y) == 3;
            app->btn_new_category.pressed = hit_test_footer_button(app, x, y) == 4;
            app->btn_new_card.pressed = hit_test_footer_button(app, x, y) == 5;
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int hit_category = hit_test_category(app, x, y);
            int hit_card = hit_test_card(app, x, y);
            int hit_button = hit_test_footer_button(app, x, y);
            int pressed_category = app->pressed_category;
            int pressed_card = app->pressed_card;
            bool fire_collapse_all = app->btn_collapse_all.pressed && hit_button == 1;
            bool fire_edit = app->btn_edit.pressed && hit_button == 2;
            bool fire_reload = app->btn_reload.pressed && hit_button == 3;
            bool fire_new_category = app->btn_new_category.pressed && hit_button == 4;
            bool fire_new_card = app->btn_new_card.pressed && hit_button == 5;
            bool was_dragging = app->scroll_dragging;
            bool was_category_dragging = app->category_dragging;
            bool was_card_dragging = app->card_dragging;
            int card_drag_target_category = app->card_drag_target_category;
            app->pressed_category = -1;
            app->category_dragging = false;
            app->pressed_card = -1;
            app->card_dragging = false;
            app->card_drag_target_category = -1;
            app->btn_collapse_all.pressed = false;
            app->btn_edit.pressed = false;
            app->btn_reload.pressed = false;
            app->btn_new_category.pressed = false;
            app->btn_new_card.pressed = false;
            app->scroll_dragging = false;
            ReleaseCapture();
            InvalidateRect(hwnd, NULL, FALSE);
            if (was_dragging) return 0;
            if (was_card_dragging) {
                if (pressed_card >= 0 && card_drag_target_category >= 0) {
                    move_entry_to_category(app, pressed_card, app->categories[card_drag_target_category].name);
                    ensure_category_cards_visible(app, find_category_index(app, entry_category_name(&app->entries.items[pressed_card])));
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            } else if (was_category_dragging && pressed_category >= 0) {
                ensure_category_cards_visible(app, pressed_category);
                save_window_size(app);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (pressed_category >= 0 && pressed_category == hit_category) {
                app->categories[pressed_category].collapsed = !app->categories[pressed_category].collapsed;
                recalc_layout(app, app->form_w, app->form_h);
                if (!app->categories[pressed_category].collapsed) {
                    ensure_category_cards_visible(app, pressed_category);
                }
                save_window_size(app);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (pressed_card >= 0 && pressed_card == hit_card) {
                Entry *entry = &app->entries.items[pressed_card];
                app->hover_card = pressed_card;
                app->flash_card = pressed_card;
                KillTimer(hwnd, 1);
                SetTimer(hwnd, 1, CARD_FLASH_MS, NULL);
                InvalidateRect(hwnd, NULL, FALSE);
                launch_entry_async(entry);
            } else if (fire_collapse_all) {
                perform_footer_click(app, 1);
            } else if (fire_edit) {
                perform_footer_click(app, 2);
            } else if (fire_reload) {
                perform_footer_click(app, 3);
            } else if (fire_new_category) {
                perform_footer_click(app, 4);
            } else if (fire_new_card) {
                perform_footer_click(app, 5);
            }
        } return 0;
        case WM_DROPFILES:
            handle_dropped_files(app, (HDROP)wParam);
            return 0;
        case WM_TIMER:
            if (wParam == 1) {
                KillTimer(hwnd, 1);
                if (app->flash_card != -1) {
                    app->flash_card = -1;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int next = app->scroll_y - (delta / WHEEL_DELTA) * 40;
            next = clamp_i(next, 0, app->max_scroll);
            if (next != app->scroll_y) {
                app->scroll_y = next;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        } return 0;
        case WM_SIZE: {
            int client_w = LOWORD(lParam);
            int client_h = HIWORD(lParam);
            if (client_w > 0 && client_h > 0) {
                recalc_layout(app, client_w, client_h);
                if (wParam != SIZE_MINIMIZED && !IsZoomed(hwnd)) {
                    save_window_size(app);
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
        } return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mmi = (MINMAXINFO *)lParam;
            int ww, wh;
            get_window_client_from_client_size(MIN_CLIENT_W, MIN_CLIENT_H, &ww, &wh);
            mmi->ptMinTrackSize.x = ww;
            mmi->ptMinTrackSize.y = wh;
        } return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (wParam == VK_DELETE) {
                delete_entry_at(app, app->hover_card);
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        case WM_PAINT: {
            PAINTSTRUCT ps;
            RECT client;
            HDC hdc = BeginPaint(hwnd, &ps);
            GetClientRect(hwnd, &client);
            paint_app(app, hdc, client);
            EndPaint(hwnd, &ps);
        } return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            if (!IsIconic(hwnd) && !IsZoomed(hwnd)) {
                save_window_size(app);
            }
            if (app->single_instance_mutex) {
                CloseHandle(app->single_instance_mutex);
                app->single_instance_mutex = NULL;
            }
            cleanup_fonts_brushes(app);
            free(app->cards);
            free_categories(app);
            free_entries(&app->entries);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void build_default_config_path(wchar_t *path, size_t count, const wchar_t *exe_path) {
    wchar_t dir[MAX_PATH];
    wcscpy_s(dir, ARRAY_COUNT(dir), exe_path);
    PathRemoveFileSpecW(dir);
    swprintf(path, count, L"%ls\\launchbox.json", dir);
}

static void build_window_state_path(wchar_t *path, size_t count, const wchar_t *exe_path) {
    wchar_t dir[MAX_PATH];
    wcscpy_s(dir, ARRAY_COUNT(dir), exe_path);
    PathRemoveFileSpecW(dir);
    swprintf(path, count, L"%ls\\launchbox_window.ini", dir);
}

static void load_persisted_window_size(AppState *app) {
    int saved_w;
    int saved_h;
    saved_w = (int)GetPrivateProfileIntW(L"window", L"width", app->form_w, app->state_path);
    saved_h = (int)GetPrivateProfileIntW(L"window", L"height", app->form_h, app->state_path);
    app->form_w = max_i(saved_w, MIN_CLIENT_W);
    app->form_h = max_i(saved_h, MIN_CLIENT_H);
}

static void load_persisted_category_states(AppState *app) {
    int i;
    if (!app->state_path[0]) return;
    for (i = 0; i < app->category_count; ++i) {
        CategoryVisual *category = &app->categories[i];
        category->collapsed = GetPrivateProfileIntW(L"categories",
                                                    category->name,
                                                    category->collapsed ? 1 : 0,
                                                    app->state_path) != 0;
    }
    reorder_categories_from_ini(app);
}

static void save_window_size(const AppState *app) {
    int i;
    wchar_t width_text[16];
    wchar_t height_text[16];
    wchar_t order_text[16];
    wchar_t font_h_text[16];
    if (!app->state_path[0]) return;
    if (app->form_w < MIN_CLIENT_W || app->form_h < MIN_CLIENT_H) return;
    swprintf(width_text, ARRAY_COUNT(width_text), L"%d", app->form_w);
    swprintf(height_text, ARRAY_COUNT(height_text), L"%d", app->form_h);
    WritePrivateProfileStringW(L"window", L"width", width_text, app->state_path);
    WritePrivateProfileStringW(L"window", L"height", height_text, app->state_path);
    swprintf(font_h_text, ARRAY_COUNT(font_h_text), L"%d", app->category_font_h);
    WritePrivateProfileStringW(L"fonts", L"category_height", font_h_text, app->state_path);
    for (i = 0; i < app->category_count; ++i) {
        WritePrivateProfileStringW(L"categories",
                                   app->categories[i].name,
                                   app->categories[i].collapsed ? L"1" : L"0",
                                   app->state_path);
        swprintf(order_text, ARRAY_COUNT(order_text), L"%d", i);
        WritePrivateProfileStringW(L"category_order",
                                   app->categories[i].name,
                                   order_text,
                                   app->state_path);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prev, PWSTR cmd_line, int show_cmd) {
    WNDCLASSEXW wc;
    MSG msg;
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    (void)prev;
    (void)cmd_line;
    InitCommonControls();

    memset(&g_app, 0, sizeof(g_app));
    g_app.hover_category = -1;
    g_app.hover_card = -1;
    g_app.pressed_category = -1;
    g_app.pressed_card = -1;
    g_app.flash_card = -1;
    g_app.context_menu_card = -1;
    g_app.context_menu_category = -1;
    init_palette(&g_app.colors);

    GetModuleFileNameW(NULL, g_app.exe_path, ARRAY_COUNT(g_app.exe_path));
    if (!acquire_single_instance(&g_app)) {
        if (argv) LocalFree(argv);
        return 0;
    }
    build_window_state_path(g_app.state_path, ARRAY_COUNT(g_app.state_path), g_app.exe_path);
    if (argc > 1) {
        wcscpy_s(g_app.config_path, ARRAY_COUNT(g_app.config_path), argv[1]);
    } else {
        build_default_config_path(g_app.config_path, ARRAY_COUNT(g_app.config_path), g_app.exe_path);
    }
    if (argv) LocalFree(argv);

    if (GetFileAttributesW(g_app.config_path) == INVALID_FILE_ATTRIBUTES) {
        if (!create_default_config_file(g_app.config_path)) {
            show_error_box(L"LaunchBox Error", L"Config file not found, and a default config could not be created.");
            return 1;
        }
    }

    {
        const wchar_t *base = wcsrchr(g_app.config_path, L'\\');
        wcscpy_s(g_app.config_name, ARRAY_COUNT(g_app.config_name), base ? base + 1 : g_app.config_path);
    }

    if (!load_entries(&g_app, g_app.config_path)) return 1;
    init_fonts_brushes(&g_app);
    recalc_layout(&g_app,
                  3 * CARD_W + 2 * GRID_GAP + MARGIN * 2,
                  HEADER_H + (4 * CARD_H_MIN + 3 * GRID_GAP + MARGIN * 2) + FOOTER_H + 8);
    load_persisted_window_size(&g_app);
    load_persisted_category_states(&g_app);
    recalc_layout(&g_app, g_app.form_w, g_app.form_h);

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wndproc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hCursor = LoadCursor(NULL, IDC_HAND);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"LaunchBoxWin32Class";
    if (!RegisterClassExW(&wc)) return 1;

    g_app.hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, L"LaunchBox",
                                 WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                                 WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
                                 CW_USEDEFAULT, CW_USEDEFAULT, g_app.form_w, g_app.form_h,
                                 NULL, NULL, instance, NULL);
    if (!g_app.hwnd) return 1;

    update_window_size_and_position(&g_app);
    ShowWindow(g_app.hwnd, show_cmd ? show_cmd : SW_SHOWNORMAL);
    UpdateWindow(g_app.hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
