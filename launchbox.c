#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <objbase.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <mmsystem.h>
#include "json.h"
#include "palette.h"
#include "dialogs.h"
#include "feed_parser.h"
#include "script_io.h"
#include "entry_kind.h"
#include "process_match.h"
#include "path_utils.h"
#include "batch_convert.h"
#include "monitor_state.h"
#include "process_runtime.h"
#include "layout.h"
#include "live_card_runtime.h"
#include "web_status_runtime.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include <wctype.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "winmm.lib")

#define IDI_APP 101

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

#define WM_APP_LAUNCH_STARTED (WM_APP + 1)
#define WM_APP_LAUNCH_ENDED   (WM_APP + 2)
#define WM_APP_RSS_UPDATED    (WM_APP + 3)
#define WM_APP_WEBSITE_UPDATED (WM_APP + 4)
#define WM_APP_LIVE_CARD_UPDATED (WM_APP + 5)

#define IDC_CATEGORY_COMBO 1001
#define CATEGORY_COMBO_LIST_SUBCLASS_ID 1002

#define RSS_CYCLE_TIMER_ID 2
#define RSS_CYCLE_MS 30000
#define RSS_REFRESH_CYCLES 120
#define MONITOR_TIMER_ID 3
#define MONITOR_SAMPLE_MS 1000
#define WEBSITE_REFRESH_CYCLES 1
#define DRAG_SCROLL_TIMER_ID 4
#define DRAG_SCROLL_MS 30
#define DRAG_SCROLL_EDGE 48
#define DRAG_SCROLL_MIN_STEP 4
#define DRAG_SCROLL_MAX_STEP 24

typedef struct {
    wchar_t *title;
    wchar_t *category;
} RunNotify;

typedef struct {
    wchar_t *title;
    wchar_t *category;
    int instances;
} RunningMark;

typedef struct {
    wchar_t *key;
    HICON icon;
} IconCacheItem;

enum {
    CARD_W = 280,
    CARD_W_MIN = 220,
    CARD_W_MAX = 360,
    CARD_H_MIN = 150,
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
    CATEGORY_COMBO_W = 240,
    CATEGORY_COMBO_H = 300,
    CATEGORY_COMBO_TOP = 16,
    CATEGORY_COMBO_ITEM_H = 24,
    CATEGORY_COMBO_BUTTON_W = 28,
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
    EntryList entries;
    CategoryVisual *categories;
    int category_count;
} EntryTransaction;

typedef struct {
    bool active;
    wchar_t path[MAX_PATH];
    wchar_t **original_lines;
    int original_count;
    wchar_t **updated_lines;
    int updated_count;
} PendingScriptEdit;

typedef struct {
    RECT rect;
    const wchar_t *label;
    bool hovered;
    bool pressed;
} FooterButton;

typedef struct {
    HWND hwnd;
    HWND category_combo;
    HANDLE single_instance_mutex;
    wchar_t exe_path[MAX_PATH];
    wchar_t config_path[MAX_PATH];
    wchar_t config_name[MAX_PATH];
    wchar_t state_path[MAX_PATH];
    wchar_t scripts_dir[MAX_PATH];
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
    int category_drag_grab_x;
    int category_drag_grab_y;
    int pressed_card;
    int card_drag_start_x;
    int card_drag_start_y;
    bool card_dragging;
    int card_drag_target_category;
    int card_drag_target_card;
    bool card_drag_insert_after;
    int card_drag_grab_x;
    int card_drag_grab_y;
    int last_mouse_x;
    int last_mouse_y;
    int flash_card;
    int context_menu_card;
    int context_menu_category;
    bool search_active;
    wchar_t search_text[128];
    int search_match_card;
    RunningMark *running;
    int running_count;
    int running_capacity;
    IconCacheItem *icon_cache;
    int icon_cache_count;
    int icon_cache_capacity;
    MonitorState monitor;
    ProcessRuntime process_runtime;
    LiveCardRuntime live_card_runtime;
    WebStatusRuntime web_status_runtime;
    bool sounds_muted;
    FooterButton btn_new_category;
    FooterButton btn_new_card;
    FooterButton btn_collapse_all;
    FooterButton btn_edit;
    FooterButton btn_reload;
    HFONT font_title;
    HFONT font_small;
    HFONT font_admin_badge;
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
static void refresh_category_combo(AppState *app);
static void position_category_combo(AppState *app);
static bool create_category_combo(AppState *app, HINSTANCE instance);
static void jump_to_selected_category(AppState *app);
static bool draw_category_combo_item(AppState *app, const DRAWITEMSTRUCT *draw);
static LRESULT CALLBACK category_combo_subclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                 UINT_PTR subclass_id, DWORD_PTR ref_data);
static LRESULT CALLBACK category_combo_list_subclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                      UINT_PTR subclass_id, DWORD_PTR ref_data);
static void recalc_layout(AppState *app, int client_w, int client_h);
static uint32_t hash_wstr_ci(const wchar_t *text);
static bool acquire_single_instance(AppState *app);
static void activate_existing_instance(void);
static bool ensure_unicode_ini_file(const wchar_t *path);
static void save_window_size(const AppState *app);
static void free_categories(AppState *app);
static bool sync_categories(AppState *app);
static void collapse_all_categories(AppState *app);
static void load_persisted_category_states(AppState *app);
static bool text_fits_rect(HDC hdc, const wchar_t *text, RECT rect, HFONT font, UINT format);
static void trim_text_to_rect(HDC hdc, const wchar_t *src, wchar_t *dst, size_t dst_count, RECT rect, HFONT font, UINT format);
static void handle_dropped_files(AppState *app, HDROP hdrop);
static bool resolve_script_file_path(const AppState *app, const wchar_t *script_file, wchar_t *out, size_t out_count);
static void move_entry_to_category(AppState *app, int entry_index, const wchar_t *category_name);
static void reorder_entry_within_category(AppState *app, int dragged_index, int target_index, bool insert_after);
static int find_nearest_card_in_category(const AppState *app, int category_index, int exclude_index,
                                         int content_x, int content_y, bool *out_insert_after);
static void delete_entry_at(AppState *app, int index);
static void duplicate_entry_at(AppState *app, int index);
static void set_category_color(AppState *app, int category_index);
static void reset_category_color(AppState *app, int category_index);
static void persist_category_color(const AppState *app, int category_index);
static void prompt_new_category(AppState *app);
static void delete_category(AppState *app, int category_index);
static void rename_category(AppState *app, int category_index);
static void new_card_in_category(AppState *app, int category_index);
static void new_card_default(AppState *app);
static void launch_card_at(AppState *app, HWND hwnd, int index, bool secondary_action);
static bool entry_is_running(AppState *app, const Entry *entry);
static void running_add(AppState *app, const wchar_t *title, const wchar_t *category);
static void running_remove(AppState *app, const wchar_t *title, const wchar_t *category);
static HICON get_entry_icon(AppState *app, const Entry *entry);
static void free_icon_cache(AppState *app);
static void scroll_card_into_view(AppState *app, int index);
static void search_update_match(AppState *app);
static void search_begin(AppState *app);
static void search_end(AppState *app);
static void show_category_context_menu(AppState *app, HWND hwnd, int category_index, int x, int y);
static ProcessState *find_process_state(AppState *app, const wchar_t *target, bool create);
static void sample_process_states(AppState *app);
static void free_process_states(AppState *app);
static LiveCardState *find_live_card_state(AppState *app, const wchar_t *type,
                                           const wchar_t *target, bool create);
static void sample_live_card_states(AppState *app);
static void free_live_card_states(AppState *app);

static wchar_t *wcsdup_local(const wchar_t *src) {
    if (!src) return NULL;
    size_t len = wcslen(src);
    wchar_t *copy = (wchar_t *)calloc(len + 1, sizeof(wchar_t));
    if (!copy) return NULL;
    memcpy(copy, src, (len + 1) * sizeof(wchar_t));
    return copy;
}

static ProcessState *find_process_state(AppState *app, const wchar_t *target, bool create) {
    return process_runtime_find(&app->process_runtime, target, create);
}

static void sample_process_state(AppState *app, ProcessState *state) {
    process_runtime_sample_one(&app->process_runtime, state,
                               app->monitor.logical_processors);
}

static void sample_process_states(AppState *app) {
    process_runtime_sample_all(&app->process_runtime, &app->entries,
                               app->monitor.logical_processors);
}

static void free_process_states(AppState *app) {
    process_runtime_cleanup(&app->process_runtime);
}

static LiveCardState *find_live_card_state(AppState *app, const wchar_t *type,
                                           const wchar_t *target, bool create) {
    return live_card_runtime_find(&app->live_card_runtime, type, target, create);
}

static void sample_live_card_states(AppState *app) {
    live_card_runtime_sample_all(&app->live_card_runtime, &app->entries);
}

static void free_live_card_states(AppState *app) {
    live_card_runtime_cleanup(&app->live_card_runtime);
}

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static AppState *g_sort_app_ctx;

static int compare_entry_index_by_order(const void *a, const void *b) {
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    const Entry *ea = &g_sort_app_ctx->entries.items[ia];
    const Entry *eb = &g_sort_app_ctx->entries.items[ib];
    if (ea->sort_order != eb->sort_order) {
        if (ea->sort_order < 0) return 1;
        if (eb->sort_order < 0) return -1;
        return (ea->sort_order < eb->sort_order) ? -1 : 1;
    }
    return _wcsicmp(ea->title ? ea->title : L"", eb->title ? eb->title : L"");
}

static int collect_category_entry_indices(AppState *app, const wchar_t *category_name, int *out_indices) {
    int count = 0;
    int j;
    for (j = 0; j < app->entries.count; ++j) {
        if (wcscmp(entry_category_name(&app->entries.items[j]), category_name) != 0) continue;
        out_indices[count++] = j;
    }
    g_sort_app_ctx = app;
    qsort(out_indices, (size_t)count, sizeof(int), compare_entry_index_by_order);
    return count;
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
    return layout_compute_columns(count, client_w, MARGIN, GRID_GAP,
                                  CARD_W, CARD_W_MIN);
}

static void build_command_text(const Entry *entry, wchar_t *dst, size_t dst_count) {
    if (entry->script_count > 0) {
        swprintf(dst, dst_count, L"[script]  %ls", entry->script_lines[0]);
    } else if (entry->script_file && entry->script_file[0]) {
        swprintf(dst, dst_count, L"[script]  %ls", entry->script_file);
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

static const wchar_t *monitor_launch_target(const Entry *entry) {
    if (!entry_is_monitor(entry)) return NULL;
    if (_wcsicmp(entry->card_type, L"ethernet") == 0) return L"ms-settings:network-ethernet";
    if (_wcsicmp(entry->card_type, L"wifi-activity") == 0) return L"ms-settings:network-wifi";
    if (_wcsicmp(entry->card_type, L"cpu") == 0 ||
        _wcsicmp(entry->card_type, L"gpu") == 0 ||
        _wcsicmp(entry->card_type, L"memory") == 0 ||
        _wcsicmp(entry->card_type, L"status") == 0) return L"taskmgr.exe";
    return L"resmon.exe";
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

static void sample_timed_monitor_cards(AppState *app) {
    bool has_system_monitor = false;
    bool has_process_monitor = false;
    bool has_live_card = false;
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        if (entry_is_monitor(entry)) has_system_monitor = true;
        if (entry_is_process(entry) || entry_is_toggle_process(entry)) has_process_monitor = true;
        if (entry_is_live_card(entry)) has_live_card = true;
    }
    if (has_system_monitor) monitor_state_sample(&app->monitor);
    if (has_process_monitor) sample_process_states(app);
    if (has_live_card) sample_live_card_states(app);
}

static void invalidate_visible_monitor_cards(AppState *app) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        int category_index;
        RECT rect;
        if (!entry_is_monitor(&app->entries.items[i]) && !entry_is_process(&app->entries.items[i]) &&
            !entry_is_live_card(&app->entries.items[i]) &&
            !entry_is_toggle_process(&app->entries.items[i])) continue;
        if (entry_is_live_card(&app->entries.items[i]) &&
            (_wcsicmp(app->entries.items[i].card_type, L"ping") == 0 ||
             _wcsicmp(app->entries.items[i].card_type, L"storage") == 0)) continue;
        category_index = app->cards[i].category_index;
        if (category_index >= 0 && app->categories[category_index].collapsed) continue;
        rect = app->cards[i].rect;
        OffsetRect(&rect, 0, HEADER_H - app->scroll_y);
        InvalidateRect(app->hwnd, &rect, FALSE);
    }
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
            cat.has_color = (old_index >= 0) ? app->categories[old_index].has_color : false;
            cat.color = (old_index >= 0) ? app->categories[old_index].color : 0;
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
    refresh_category_combo(app);
    return true;

fail:
    if (new_categories) {
        for (i = 0; i < new_count; ++i) free(new_categories[i].name);
    }
    free(new_categories);
    return false;
}

static void refresh_category_combo(AppState *app) {
    int i;
    if (!app || !app->category_combo) return;

    SendMessageW(app->category_combo, WM_SETREDRAW, FALSE, 0);
    SendMessageW(app->category_combo, CB_RESETCONTENT, 0, 0);
    SendMessageW(app->category_combo, CB_ADDSTRING, 0, (LPARAM)L"Jump to category\x2026");
    for (i = 0; i < app->category_count; ++i) {
        SendMessageW(app->category_combo, CB_ADDSTRING, 0, (LPARAM)app->categories[i].name);
    }
    SendMessageW(app->category_combo, CB_SETCURSEL, 0, 0);
    SendMessageW(app->category_combo, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(app->category_combo, NULL, FALSE);
}

static void position_category_combo(AppState *app) {
    int width;
    int left;
    if (!app || !app->category_combo) return;

    width = min_i(CATEGORY_COMBO_W, max_i(150, app->form_w - MARGIN * 2));
    left = max_i(MARGIN, app->form_w - MARGIN - width);
    SetWindowPos(app->category_combo, NULL, left, CATEGORY_COMBO_TOP, width, CATEGORY_COMBO_H,
                 SWP_NOACTIVATE | SWP_NOZORDER);
    InvalidateRect(app->category_combo, NULL, FALSE);
}

static int get_scroll_area_right(const AppState *app) {
    if (app->max_scroll <= 0) return app->form_w - MARGIN;
    return app->form_w - MARGIN - SCROLLBAR_GAP - SCROLLBAR_W;
}

static bool get_scroll_thumb_rect(const AppState *app, RECT *thumb_rect) {
    return layout_get_scroll_thumb_rect(app->scroll_track_rect, app->scroll_h,
                                        app->grid_content_h, app->max_scroll,
                                        app->scroll_y, SCROLLBAR_THUMB_MIN_H,
                                        thumb_rect);
}

static int scroll_y_from_thumb_top(const AppState *app, int thumb_top) {
    RECT thumb_rect;
    int thumb_h;
    if (!get_scroll_thumb_rect(app, &thumb_rect)) return 0;
    thumb_h = thumb_rect.bottom - thumb_rect.top;
    return layout_scroll_y_from_thumb_top(app->scroll_track_rect, thumb_h,
                                          app->max_scroll, thumb_top);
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

static void scroll_card_into_view(AppState *app, int index) {
    RECT rect;
    int visible_top;
    int visible_bottom;

    if (!app || index < 0 || index >= app->entries.count || !app->cards) return;
    if (app->scroll_h <= 0 || IsRectEmpty(&app->cards[index].rect)) return;

    rect = app->cards[index].rect;
    visible_top = app->scroll_y;
    visible_bottom = app->scroll_y + app->scroll_h;

    if (rect.top < visible_top) {
        set_scroll_y(app, rect.top - GRID_GAP);
    } else if (rect.bottom > visible_bottom) {
        set_scroll_y(app, rect.bottom - app->scroll_h + GRID_GAP);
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
    position_category_combo(app);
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
            CardVisual *resized_cards = (CardVisual *)realloc(
                app->cards, (size_t)app->entries.count * sizeof(CardVisual));
            if (!resized_cards) break;
            app->cards = resized_cards;
            for (i = 0; i < app->entries.count; ++i) {
                CardVisual *card = &app->cards[i];
                card->entry_index = i;
                card->category_index = -1;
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
                        card->category_index = i;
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
    bool needs_save = false;
    JsonLoadStatus status = load_config_from_file(config_path, &app->entries,
                                                  &app->colors, &needs_save);
    if (status == JSON_LOAD_OK) {
        if (sync_categories(app)) {
            if (needs_save && !save_config_to_file(config_path, &app->entries, &app->colors)) {
                show_error_box(L"LaunchBox Error",
                               L"The config loaded, but its default colours could not be saved.");
            }
            return true;
        }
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

static bool save_app_config(const AppState *app) {
    return save_config_to_file(app->config_path, &app->entries, &app->colors);
}

static void reconcile_background_states(AppState *app) {
    web_status_runtime_sync(&app->web_status_runtime, &app->entries);
    web_status_runtime_start_all(&app->web_status_runtime, &app->entries);
    sample_process_states(app);
    sample_live_card_states(app);
}

static void discard_entry_transaction(EntryTransaction *backup) {
    int i;
    free_entries(&backup->entries);
    for (i = 0; i < backup->category_count; ++i) free(backup->categories[i].name);
    free(backup->categories);
    memset(backup, 0, sizeof(*backup));
}

static void discard_pending_script_edit(PendingScriptEdit *pending) {
    if (!pending) return;
    free_script_lines(pending->original_lines, pending->original_count);
    free_script_lines(pending->updated_lines, pending->updated_count);
    memset(pending, 0, sizeof(*pending));
}

static bool begin_entry_transaction(AppState *app, EntryTransaction *backup) {
    int i;
    if (!entry_list_clone(&backup->entries, &app->entries)) goto failed;
    if (app->category_count > 0) {
        backup->categories = (CategoryVisual *)calloc((size_t)app->category_count,
                                                       sizeof(CategoryVisual));
        if (!backup->categories) goto failed;
    }
    for (i = 0; i < app->category_count; ++i) {
        backup->categories[i] = app->categories[i];
        backup->categories[i].name = wcsdup_local(app->categories[i].name);
        if (!backup->categories[i].name) goto failed;
        backup->category_count++;
    }
    return true;

failed:
    discard_entry_transaction(backup);
    show_error_box(L"LaunchBox Error", L"Out of memory while preparing the change.");
    return false;
}

static void rollback_entry_transaction(AppState *app, EntryTransaction *backup) {
    free_entries(&app->entries);
    app->entries = backup->entries;
    memset(&backup->entries, 0, sizeof(backup->entries));
    free_categories(app);
    app->categories = backup->categories;
    app->category_count = backup->category_count;
    backup->categories = NULL;
    backup->category_count = 0;
    app->hover_category = -1;
    app->pressed_category = -1;
    app->category_dragging = false;
    refresh_category_combo(app);
    reconcile_background_states(app);
    recalc_layout(app, app->form_w, app->form_h);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static bool commit_entry_transaction(AppState *app, EntryTransaction *backup) {
    bool categories_ok = sync_categories(app);
    bool save_ok = categories_ok && save_app_config(app);
    if (!categories_ok) {
        show_error_box(L"LaunchBox Error", L"Failed to update categories. The change was rolled back.");
    } else if (!save_ok) {
        show_error_box(L"LaunchBox Error", L"Failed to save the config file. The change was rolled back.");
    }
    if (!categories_ok || !save_ok) {
        rollback_entry_transaction(app, backup);
        return false;
    }
    discard_entry_transaction(backup);
    reconcile_background_states(app);
    recalc_layout(app, app->form_w, app->form_h);
    InvalidateRect(app->hwnd, NULL, FALSE);
    return true;
}

static bool write_all_bytes(HANDLE file, const void *data, size_t size) {
    const unsigned char *cursor = (const unsigned char *)data;
    while (size > 0) {
        DWORD chunk = size > MAXDWORD ? MAXDWORD : (DWORD)size;
        DWORD written = 0;
        if (!WriteFile(file, cursor, chunk, &written, NULL) || written == 0) return false;
        cursor += written;
        size -= written;
    }
    return true;
}

static bool ensure_unicode_ini_file(const wchar_t *path) {
    static const unsigned char utf16le_bom[2] = { 0xFF, 0xFE };
    HANDLE input = INVALID_HANDLE_VALUE;
    HANDLE output = INVALID_HANDLE_VALUE;
    LARGE_INTEGER file_size;
    unsigned char *bytes = NULL;
    wchar_t *wide = NULL;
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    DWORD read = 0;
    size_t offset = 0;
    int wide_count = 0;
    bool use_utf8 = true;
    bool ok = false;

    input = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (input == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        output = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL, NULL);
        if (output == INVALID_HANDLE_VALUE) return false;
        ok = write_all_bytes(output, utf16le_bom, sizeof(utf16le_bom)) &&
             FlushFileBuffers(output);
        if (!CloseHandle(output)) ok = false;
        return ok;
    }
    if (!GetFileSizeEx(input, &file_size) || file_size.QuadPart < 0 ||
        file_size.QuadPart > 1024 * 1024) goto cleanup;
    bytes = (unsigned char *)malloc((size_t)file_size.QuadPart + 1);
    if (!bytes) goto cleanup;
    if (file_size.QuadPart > 0 &&
        (!ReadFile(input, bytes, (DWORD)file_size.QuadPart, &read, NULL) ||
         read != (DWORD)file_size.QuadPart)) goto cleanup;
    CloseHandle(input);
    input = INVALID_HANDLE_VALUE;
    if (read >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        ok = true;
        goto cleanup;
    }
    if (read >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) offset = 3;
    if ((size_t)read > offset) {
        wide_count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                         (const char *)bytes + offset,
                                         (int)((size_t)read - offset), NULL, 0);
        if (wide_count <= 0) {
            wide_count = MultiByteToWideChar(CP_ACP, 0, (const char *)bytes,
                                             (int)read, NULL, 0);
            offset = 0;
            use_utf8 = false;
        }
        if (wide_count <= 0) goto cleanup;
        wide = (wchar_t *)malloc((size_t)wide_count * sizeof(wchar_t));
        if (!wide) goto cleanup;
        if (MultiByteToWideChar(use_utf8 ? CP_UTF8 : CP_ACP,
                                use_utf8 ? MB_ERR_INVALID_CHARS : 0,
                                (const char *)bytes + offset,
                                (int)((size_t)read - offset), wide, wide_count) != wide_count) goto cleanup;
    }
    wcscpy_s(directory, ARRAY_COUNT(directory), path);
    PathRemoveFileSpecW(directory);
    if (!directory[0]) wcscpy_s(directory, ARRAY_COUNT(directory), L".");
    if (!GetTempFileNameW(directory, L"lbx", 0, temp_path)) goto cleanup;
    output = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        goto cleanup;
    }
    ok = write_all_bytes(output, utf16le_bom, sizeof(utf16le_bom)) &&
         (wide_count == 0 || write_all_bytes(output, wide,
                                              (size_t)wide_count * sizeof(wchar_t))) &&
         FlushFileBuffers(output);
    if (!CloseHandle(output)) ok = false;
    output = INVALID_HANDLE_VALUE;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);

cleanup:
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (output != INVALID_HANDLE_VALUE) CloseHandle(output);
    free(bytes);
    free(wide);
    return ok;
}

static bool write_script_lines_to_handle(HANDLE file, wchar_t *const *lines, int count) {
    static const unsigned char utf8_bom[3] = { 0xEF, 0xBB, 0xBF };
    int i;
    if (!write_all_bytes(file, utf8_bom, sizeof(utf8_bom))) return false;
    for (i = 0; i < count; ++i) {
        char *utf8_line;
        int utf8_len;
        const wchar_t *line = lines[i];
        int wlen = (int)wcslen(line);
        utf8_len = wlen > 0
            ? WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                  line, wlen, NULL, 0, NULL, NULL)
            : 0;
        if (wlen > 0 && utf8_len <= 0) return false;
        utf8_line = (char *)malloc((size_t)utf8_len + 2);
        if (!utf8_line) return false;
        if (wlen > 0 && WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                            line, wlen, utf8_line, utf8_len,
                                            NULL, NULL) != utf8_len) {
            free(utf8_line);
            return false;
        }
        utf8_line[utf8_len] = '\r';
        utf8_line[utf8_len + 1] = '\n';
        if (!write_all_bytes(file, utf8_line, (size_t)utf8_len + 2)) {
            free(utf8_line);
            return false;
        }
        free(utf8_line);
    }
    return FlushFileBuffers(file) != FALSE;
}

static bool write_script_lines_to_file(const wchar_t *path, wchar_t *const *lines, int count, DWORD attrs) {
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    HANDLE file;
    bool ok;

    wcscpy_s(directory, ARRAY_COUNT(directory), path);
    PathRemoveFileSpecW(directory);
    if (!directory[0]) wcscpy_s(directory, ARRAY_COUNT(directory), L".");
    if (!GetTempFileNameW(directory, L"lbx", 0, temp_path)) return false;
    file = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, attrs, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        return false;
    }
    ok = write_script_lines_to_handle(file, lines, count);
    if (!CloseHandle(file)) ok = false;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);
    return ok;
}

static wchar_t *write_script_temp_file(const Entry *entry) {
    wchar_t temp_dir[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    wchar_t guid_text[40];
    wchar_t *result;
    HANDLE file;
    bool ok;
    GUID guid;
    if (!GetTempPathW(ARRAY_COUNT(temp_dir), temp_dir)) return NULL;
    if (CoCreateGuid(&guid) != S_OK ||
        StringFromGUID2(&guid, guid_text, ARRAY_COUNT(guid_text)) <= 0) return NULL;
    if (swprintf_s(temp_path, ARRAY_COUNT(temp_path), L"%lslbx-%ls.ps1",
                   temp_dir, guid_text) < 0) return NULL;
    file = CreateFileW(temp_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                       NULL, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    ok = write_script_lines_to_handle(file, entry->script_lines, entry->script_count);
    result = ok ? wcsdup_local(temp_path) : NULL;
    if (!CloseHandle(file)) {
        free(result);
        result = NULL;
    }
    if (!result) {
        DeleteFileW(temp_path);
        return NULL;
    }
    return result;
}

static wchar_t *build_powershell_arguments(const Entry *entry, const wchar_t *script_path) {
    const wchar_t *no_exit = (!entry->run_hidden && entry->keep_open) ? L"-NoExit " : L"";
    size_t need = wcslen(no_exit) + wcslen(L"-ExecutionPolicy Bypass -File \"") + wcslen(script_path) + 4;
    wchar_t *args = (wchar_t *)calloc(need, sizeof(wchar_t));
    if (!args) return NULL;
    swprintf(args, need, L"%ls-ExecutionPolicy Bypass -File \"%ls\"", no_exit, script_path);
    return args;
}

static wchar_t *join_script_lines(wchar_t *const *lines, int count) {
    size_t total = 1;
    size_t offset = 0;
    wchar_t *text;
    int i;
    for (i = 0; i < count; ++i) {
        size_t length = wcslen(lines[i]);
        if (length > SIZE_MAX - total - 2) return NULL;
        total += length + 2;
    }
    text = (wchar_t *)calloc(total, sizeof(wchar_t));
    if (!text) return NULL;
    for (i = 0; i < count; ++i) {
        size_t length = wcslen(lines[i]);
        memcpy(text + offset, lines[i], length * sizeof(wchar_t));
        offset += length;
        text[offset++] = L'\r';
        text[offset++] = L'\n';
    }
    return text;
}

static wchar_t *load_entry_script_text(const Entry *entry) {
    wchar_t **loaded_lines = NULL;
    int loaded_count = 0;
    wchar_t *text;
    if (entry->script_count > 0) {
        return join_script_lines(entry->script_lines, entry->script_count);
    }
    if (entry->script_file && entry->script_file[0]) {
        wchar_t full_path[MAX_PATH];
        if (!resolve_script_file_path(&g_app, entry->script_file,
                                      full_path, ARRAY_COUNT(full_path)) ||
            !read_script_file_lines(full_path, &loaded_lines, &loaded_count)) return NULL;
        text = join_script_lines(loaded_lines, loaded_count);
        free_script_lines(loaded_lines, loaded_count);
        return text;
    }
    return NULL;
}

static HANDLE create_script_pipe(wchar_t *pipe_name, size_t pipe_name_count) {
    GUID guid;
    wchar_t guid_text[40];
    wchar_t full_name[128];
    if (CoCreateGuid(&guid) != S_OK ||
        StringFromGUID2(&guid, guid_text, ARRAY_COUNT(guid_text)) <= 0) return INVALID_HANDLE_VALUE;
    if (swprintf_s(pipe_name, pipe_name_count, L"lbx-%ls", guid_text) < 0 ||
        swprintf_s(full_name, ARRAY_COUNT(full_name), L"\\\\.\\pipe\\%ls", pipe_name) < 0) {
        return INVALID_HANDLE_VALUE;
    }
    return CreateNamedPipeW(full_name,
                            PIPE_ACCESS_OUTBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                            1, 64 * 1024, 0, 15000, NULL);
}

static wchar_t *build_pipe_powershell_arguments(const Entry *entry, const wchar_t *pipe_name) {
    static const wchar_t format[] =
        L"%ls-NoProfile -ExecutionPolicy Bypass -Command \""
        L"$p=[IO.Pipes.NamedPipeClientStream]::new('.','%ls',[IO.Pipes.PipeDirection]::In);"
        L"$p.Connect(15000);$b=[IO.BinaryReader]::new($p);$n=$b.ReadInt32();$d=$b.ReadBytes($n);"
        L"if($d.Length-ne$n){throw 'Incomplete LaunchBox script'};"
        L"& ([ScriptBlock]::Create([Text.Encoding]::UTF8.GetString($d)))\"";
    const wchar_t *no_exit = (!entry->run_hidden && entry->keep_open) ? L"-NoExit " : L"";
    size_t needed = wcslen(format) + wcslen(no_exit) + wcslen(pipe_name) + 1;
    wchar_t *args = (wchar_t *)calloc(needed, sizeof(wchar_t));
    if (!args) return NULL;
    if (swprintf_s(args, needed, format, no_exit, pipe_name) < 0) {
        free(args);
        return NULL;
    }
    return args;
}

static bool write_pipe_bytes(HANDLE pipe, const unsigned char *bytes, size_t length) {
    while (length > 0) {
        OVERLAPPED overlapped;
        DWORD chunk = length > 64 * 1024 ? 64 * 1024 : (DWORD)length;
        DWORD written = 0;
        bool ok;
        memset(&overlapped, 0, sizeof(overlapped));
        overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (!overlapped.hEvent) return false;
        ok = WriteFile(pipe, bytes, chunk, &written, &overlapped) != FALSE;
        if (!ok && GetLastError() == ERROR_IO_PENDING) {
            ok = GetOverlappedResult(pipe, &overlapped, &written, TRUE) != FALSE;
        }
        CloseHandle(overlapped.hEvent);
        if (!ok || written == 0) return false;
        bytes += written;
        length -= written;
    }
    return true;
}

static bool send_script_to_pipe(HANDLE pipe, HANDLE process, const wchar_t *script) {
    OVERLAPPED connect;
    HANDLE wait_handles[2];
    DWORD wait_count = 1;
    DWORD wait_result;
    DWORD transferred = 0;
    int utf8_length;
    char *utf8 = NULL;
    bool connected = false;
    bool ok = false;

    memset(&connect, 0, sizeof(connect));
    connect.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!connect.hEvent) return false;
    if (ConnectNamedPipe(pipe, &connect)) {
        connected = true;
    } else {
        DWORD error = GetLastError();
        if (error == ERROR_PIPE_CONNECTED) {
            connected = true;
        } else if (error != ERROR_IO_PENDING) {
            CloseHandle(connect.hEvent);
            return false;
        }
    }
    if (!connected) {
        wait_handles[0] = connect.hEvent;
        if (process) wait_handles[wait_count++] = process;
        wait_result = WaitForMultipleObjects(wait_count, wait_handles, FALSE, 15000);
        if (wait_result != WAIT_OBJECT_0 ||
            !GetOverlappedResult(pipe, &connect, &transferred, FALSE)) {
            CancelIoEx(pipe, &connect);
            CloseHandle(connect.hEvent);
            return false;
        }
    }
    CloseHandle(connect.hEvent);
    utf8_length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, script, -1,
                                      NULL, 0, NULL, NULL);
    if (utf8_length <= 0) goto cleanup;
    utf8 = (char *)malloc((size_t)utf8_length);
    if (!utf8) goto cleanup;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, script, -1,
                            utf8, utf8_length, NULL, NULL) != utf8_length) goto cleanup;
    {
        uint32_t payload_length = (uint32_t)(utf8_length - 1);
        ok = write_pipe_bytes(pipe, (const unsigned char *)&payload_length,
                              sizeof(payload_length)) &&
             write_pipe_bytes(pipe, (const unsigned char *)utf8, payload_length) &&
             FlushFileBuffers(pipe);
    }

cleanup:
    DisconnectNamedPipe(pipe);
    free(utf8);
    return ok;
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

static bool file_exists_dir(const wchar_t *path) {
    DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static bool resolve_entry_working_directory(const Entry *entry, wchar_t *out, size_t out_count) {
    wchar_t config_dir[MAX_PATH];
    if (!entry->working_directory || !entry->working_directory[0]) return false;
    if (!PathIsRelativeW(entry->working_directory)) {
        if (wcscpy_s(out, out_count, entry->working_directory) != 0) return false;
    } else {
        wcscpy_s(config_dir, ARRAY_COUNT(config_dir), g_app.config_path);
        PathRemoveFileSpecW(config_dir);
        if (!config_dir[0]) wcscpy_s(config_dir, ARRAY_COUNT(config_dir), L".");
        if (!PathCombineW(out, config_dir, entry->working_directory)) return false;
    }
    return file_exists_dir(out);
}

static void play_card_sound(const wchar_t *sound_path) {
    wchar_t config_dir[MAX_PATH];
    wchar_t resolved[MAX_PATH];
    const wchar_t *path = sound_path;
    if (g_app.sounds_muted || !path || !path[0]) return;
    if (PathIsRelativeW(path)) {
        wcscpy_s(config_dir, ARRAY_COUNT(config_dir), g_app.config_path);
        PathRemoveFileSpecW(config_dir);
        if (!PathCombineW(resolved, config_dir, path)) return;
        path = resolved;
    }
    PlaySoundW(path, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

static void play_card_result_sound(const Entry *entry, bool succeeded) {
    play_card_sound(succeeded ? entry->success_sound : entry->failure_sound);
}

static bool shell_open_card_target(HWND hwnd, const Entry *entry, const wchar_t *target,
                                   const wchar_t *error_message) {
    HINSTANCE result = ShellExecuteW(hwnd, L"open", target, NULL, NULL, SW_SHOWNORMAL);
    bool succeeded = (INT_PTR)result > 32;
    play_card_result_sound(entry, succeeded);
    if (!succeeded && error_message) show_error_box(L"LaunchBox Error", error_message);
    return succeeded;
}

static void post_run_notify(UINT message, const Entry *entry) {
    RunNotify *notify = (RunNotify *)calloc(1, sizeof(*notify));
    if (!notify) return;
    notify->title = wcsdup_local(entry->title ? entry->title : L"");
    notify->category = wcsdup_local(entry_category_name(entry));
    if (!notify->title || !notify->category ||
        !PostMessageW(g_app.hwnd, message, 0, (LPARAM)notify)) {
        free(notify->title);
        free(notify->category);
        free(notify);
    }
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
    wchar_t *script_path = NULL;
    wchar_t *script_text = NULL;
    wchar_t *ps_args = NULL;
    HANDLE script_pipe = INVALID_HANDLE_VALUE;
    wchar_t pipe_name[64];
    DWORD creation_flags = entry->run_hidden ? (CREATE_NO_WINDOW | DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP)
                                             : (CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP);
    BOOL ok = FALSE;
    bool launch_cancelled = false;
    bool script_is_temp = false;
    bool have_script = entry->script_count > 0 || (entry->script_file && entry->script_file[0]);
    wchar_t cwd_buffer[MAX_PATH];
    const wchar_t *cwd = resolve_entry_working_directory(entry, cwd_buffer, ARRAY_COUNT(cwd_buffer))
        ? cwd_buffer : NULL;

    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    post_run_notify(WM_APP_LAUNCH_STARTED, entry);

    if (have_script) {
        if (entry->elevated) {
            script_text = load_entry_script_text(entry);
            if (!script_text) goto cleanup;
            script_pipe = create_script_pipe(pipe_name, ARRAY_COUNT(pipe_name));
            if (script_pipe == INVALID_HANDLE_VALUE) goto cleanup;
            ps_args = build_pipe_powershell_arguments(entry, pipe_name);
        } else {
            if (entry->script_count > 0) {
                script_path = write_script_temp_file(entry);
                script_is_temp = true;
            } else {
                wchar_t full_path[MAX_PATH];
                if (resolve_script_file_path(&g_app, entry->script_file,
                                             full_path, ARRAY_COUNT(full_path))) {
                    script_path = wcsdup_local(full_path);
                }
            }
            if (!script_path) goto cleanup;
            ps_args = build_powershell_arguments(entry, script_path);
        }
        if (!ps_args) goto cleanup;
    }

    if (entry->elevated) {
        const wchar_t *file = have_script ? L"powershell.exe" : (entry->command ? entry->command : L"");
        const wchar_t *params = have_script ? ps_args : ((entry->arguments && entry->arguments[0]) ? entry->arguments : NULL);
        ok = shell_execute_entry(entry, file, params, cwd, &pi, &launch_cancelled);
        if (ok && have_script && !send_script_to_pipe(script_pipe, pi.hProcess, script_text)) {
            ok = FALSE;
        }
    } else {
        if (have_script) {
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
    if (ok) play_card_result_sound(entry, true);
    else if (!launch_cancelled) play_card_result_sound(entry, false);
    if (!ok && !launch_cancelled) {
        show_error_box(L"LaunchBox Error", L"Failed to launch command.");
    }
    if (pi.hProcess) WaitForSingleObject(pi.hProcess, INFINITE);
    if (script_pipe != INVALID_HANDLE_VALUE) CloseHandle(script_pipe);
    if (script_path && script_is_temp) DeleteFileW(script_path);
    if (pi.hProcess) CloseHandle(pi.hProcess);
    if (pi.hThread) CloseHandle(pi.hThread);
    post_run_notify(WM_APP_LAUNCH_ENDED, entry);
    free(cmdline);
    free(script_path);
    free(script_text);
    free(ps_args);
    free_launch_copy(entry);
    return 0;
}

static Entry *copy_entry_for_launch(const Entry *entry) {
    Entry *copy = (Entry *)calloc(1, sizeof(*copy));
    if (!copy) return NULL;
    if (!entry_clone(copy, entry)) {
        free(copy);
        return NULL;
    }
    return copy;
}

static void launch_entry_async(const Entry *entry) {
    Entry *copy = copy_entry_for_launch(entry);
    HANDLE thread;
    if (!copy) return;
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

static void reload_self(AppState *app) {
    size_t need = wcslen(app->exe_path) + wcslen(app->config_path) + 8;
    wchar_t *params = (wchar_t *)calloc(need, sizeof(wchar_t));
    HINSTANCE result;
    if (!params) return;
    swprintf(params, need, L"\"%ls\"", app->config_path);
    if (app->single_instance_mutex) {
        CloseHandle(app->single_instance_mutex);
        app->single_instance_mutex = NULL;
    }
    result = ShellExecuteW(app->hwnd, L"open", app->exe_path, params, NULL, SW_SHOWNORMAL);
    free(params);
    if ((INT_PTR)result <= 32) {
        acquire_single_instance(app);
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
    if (dst_count == 0) return;
    if (len <= max_chars) {
        wcsncpy_s(dst, dst_count, src, _TRUNCATE);
        return;
    }
    if (!tail) {
        size_t keep = max_chars > 1 ? max_chars - 1 : 0;
        if (keep >= dst_count) keep = dst_count - 1;
        wcsncpy_s(dst, dst_count, src, keep);
        dst[keep] = L'\0';
        wcscat_s(dst, dst_count, L"\x2026");
    } else {
        size_t keep = max_chars > 1 ? max_chars - 1 : 0;
        if (dst_count < 2) {
            dst[0] = L'\0';
            return;
        }
        if (keep > dst_count - 2) keep = dst_count - 2;
        dst[0] = L'\x2026';
        wcsncpy_s(dst + 1, dst_count - 1, src + (len - keep), keep);
        dst[keep + 1] = L'\0';
    }
}

static void draw_footer_button(HDC hdc, const AppState *app, const FooterButton *btn) {
    HBRUSH brush = CreateSolidBrush(btn->hovered ? app->colors.card_hover_background : app->colors.card_background);
    HPEN pen = CreatePen(PS_SOLID, 1, app->colors.interface_border);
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
                       btn->hovered ? app->colors.primary_text : app->colors.muted_text,
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void format_rate(double bytes_per_second, wchar_t *text, size_t count) {
    if (bytes_per_second >= 1024.0 * 1024.0 * 1024.0) {
        swprintf(text, count, L"%.1f GB/s", bytes_per_second / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes_per_second >= 1024.0 * 1024.0) {
        swprintf(text, count, L"%.1f MB/s", bytes_per_second / (1024.0 * 1024.0));
    } else if (bytes_per_second >= 1024.0) {
        swprintf(text, count, L"%.1f KB/s", bytes_per_second / 1024.0);
    } else {
        swprintf(text, count, L"%.0f B/s", bytes_per_second);
    }
}

static double monitor_graph_max(const double *first, const double *second, int count, double fixed_max) {
    double maximum = fixed_max;
    int i;
    if (maximum > 0.0) return maximum;
    for (i = 0; i < count; ++i) {
        if (first && first[i] > maximum) maximum = first[i];
        if (second && second[i] > maximum) maximum = second[i];
    }
    return maximum > 0.0 ? maximum * 1.1 : 1.0;
}

static void draw_monitor_series(HDC hdc, RECT rect, const double *values, int count,
                                double maximum, COLORREF color) {
    POINT points[MONITOR_HISTORY];
    HPEN pen;
    HPEN old_pen;
    int width = max_i(1, rect.right - rect.left - 2);
    int height = max_i(1, rect.bottom - rect.top - 2);
    int i;
    if (!values || count <= 0 || maximum <= 0.0) return;
    for (i = 0; i < count; ++i) {
        double value = values[i] < maximum ? values[i] : maximum;
        points[i].x = rect.left + 1 + (count > 1 ? (i * width) / (count - 1) : width);
        points[i].y = rect.bottom - 2 - (int)((value / maximum) * height);
    }
    pen = CreatePen(PS_SOLID, 2, color);
    old_pen = (HPEN)SelectObject(hdc, pen);
    if (count == 1) SetPixel(hdc, points[0].x, points[0].y, color);
    else Polyline(hdc, points, count);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

static void draw_monitor_graph(HDC hdc, const AppState *app, RECT rect,
                               const double *first, const double *second,
                               int count, double fixed_max, bool ghosted) {
    double maximum = monitor_graph_max(first, second, count, fixed_max);
    HPEN grid_pen = CreatePen(PS_DOT, 1, app->colors.interface_border);
    HPEN old_pen = (HPEN)SelectObject(hdc, grid_pen);
    HBRUSH old_brush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    int middle = rect.top + (rect.bottom - rect.top) / 2;
    Rectangle(hdc, rect.left, rect.top, rect.right, rect.bottom);
    MoveToEx(hdc, rect.left + 1, middle, NULL);
    LineTo(hdc, rect.right - 1, middle);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(grid_pen);
    draw_monitor_series(hdc, rect, first, count, maximum,
                        ghosted ? app->colors.interface_border : app->colors.graph_primary_line);
    if (second) {
        draw_monitor_series(hdc, rect, second, count, maximum,
                            ghosted ? app->colors.muted_text : app->colors.graph_secondary_line);
    }
}

static void draw_monitor_content(HDC hdc, const AppState *app, const Entry *entry,
                                 RECT card_rect, int title_h, bool ghosted) {
    const MonitorState *monitor = &app->monitor;
    wchar_t value_text[192];
    wchar_t footer_text[96];
    wchar_t first_rate[48];
    wchar_t second_rate[48];
    const double *first = NULL;
    const double *second = NULL;
    double fixed_max = 0.0;
    int latest = monitor->count > 0 ? monitor->count - 1 : 0;
    RECT value_rect = {card_rect.left + CARD_PAD, card_rect.top + CARD_PAD + title_h + 5,
                       card_rect.right - CARD_PAD, card_rect.top + CARD_PAD + title_h + 22};
    RECT graph_rect = {card_rect.left + CARD_PAD, value_rect.bottom + 3,
                       card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD - 19};
    RECT footer_rect = {card_rect.left + CARD_PAD, card_rect.bottom - CARD_PAD - 14,
                        card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD + 2};

    if (_wcsicmp(entry->card_type, L"cpu") == 0) {
        double current = monitor->count > 0 ? monitor->cpu[latest] : 0.0;
        swprintf(value_text, ARRAY_COUNT(value_text), L"%.0f%% usage  |  %lu logical processors",
                 current, (unsigned long)monitor->logical_processors);
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Task Manager");
        first = monitor->cpu;
        fixed_max = 100.0;
    } else if (_wcsicmp(entry->card_type, L"memory") == 0) {
        double used_gb = (double)monitor->memory_used / (1024.0 * 1024.0 * 1024.0);
        double total_gb = (double)monitor->memory_total / (1024.0 * 1024.0 * 1024.0);
        swprintf(value_text, ARRAY_COUNT(value_text), L"%.1f / %.1f GB used  |  %lu%%",
                 used_gb, total_gb, (unsigned long)monitor->memory_load);
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Task Manager");
        first = monitor->memory;
        fixed_max = 100.0;
    } else if (_wcsicmp(entry->card_type, L"disk") == 0) {
        format_rate(monitor->count > 0 ? monitor->disk_read[latest] : 0.0, first_rate, ARRAY_COUNT(first_rate));
        format_rate(monitor->count > 0 ? monitor->disk_write[latest] : 0.0, second_rate, ARRAY_COUNT(second_rate));
        swprintf(value_text, ARRAY_COUNT(value_text), L"Read %ls  |  Write %ls", first_rate, second_rate);
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Resource Monitor");
        first = monitor->disk_read;
        second = monitor->disk_write;
    } else if (_wcsicmp(entry->card_type, L"network") == 0) {
        format_rate(monitor->count > 0 ? monitor->network_down[latest] : 0.0, first_rate, ARRAY_COUNT(first_rate));
        format_rate(monitor->count > 0 ? monitor->network_up[latest] : 0.0, second_rate, ARRAY_COUNT(second_rate));
        swprintf(value_text, ARRAY_COUNT(value_text), L"Down %ls  |  Up %ls", first_rate, second_rate);
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Resource Monitor");
        first = monitor->network_down;
        second = monitor->network_up;
    } else if (_wcsicmp(entry->card_type, L"ethernet") == 0) {
        if (!monitor->ethernet_activity.connected) {
            wcscpy_s(value_text, ARRAY_COUNT(value_text), L"Ethernet disconnected");
        } else {
            format_rate(monitor->count > 0 ? monitor->ethernet_down[latest] : 0.0,
                        first_rate, ARRAY_COUNT(first_rate));
            format_rate(monitor->count > 0 ? monitor->ethernet_up[latest] : 0.0,
                        second_rate, ARRAY_COUNT(second_rate));
            swprintf(value_text, ARRAY_COUNT(value_text), L"Down %ls  |  Up %ls", first_rate, second_rate);
        }
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Ethernet settings");
        first = monitor->ethernet_down;
        second = monitor->ethernet_up;
    } else if (_wcsicmp(entry->card_type, L"wifi-activity") == 0) {
        if (!monitor->wifi_activity.connected) {
            wcscpy_s(value_text, ARRAY_COUNT(value_text), L"Wi-Fi disconnected");
        } else {
            format_rate(monitor->count > 0 ? monitor->wifi_down[latest] : 0.0,
                        first_rate, ARRAY_COUNT(first_rate));
            format_rate(monitor->count > 0 ? monitor->wifi_up[latest] : 0.0,
                        second_rate, ARRAY_COUNT(second_rate));
            swprintf(value_text, ARRAY_COUNT(value_text), L"Down %ls  |  Up %ls", first_rate, second_rate);
        }
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Wi-Fi settings");
        first = monitor->wifi_down;
        second = monitor->wifi_up;
    } else if (_wcsicmp(entry->card_type, L"gpu") == 0) {
        double current = monitor->count > 0 ? monitor->gpu[latest] : 0.0;
        double memory_gb = monitor->gpu_memory_used / (1024.0 * 1024.0 * 1024.0);
        if (!monitor->gpu_ready) {
            wcscpy_s(value_text, ARRAY_COUNT(value_text), L"GPU utilization unavailable");
        } else if (monitor->gpu_memory_ready) {
            swprintf(value_text, ARRAY_COUNT(value_text), L"%.0f%% usage  |  %.1f GB dedicated memory",
                     current, memory_gb);
        } else {
            swprintf(value_text, ARRAY_COUNT(value_text), L"%.0f%% usage  |  memory unavailable", current);
        }
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open Task Manager");
        first = monitor->gpu;
        fixed_max = 100.0;
    } else {
        ULONGLONG uptime_minutes = GetTickCount64() / 60000;
        double current_cpu = monitor->count > 0 ? monitor->cpu[latest] : 0.0;
        swprintf(value_text, ARRAY_COUNT(value_text), L"CPU %.0f%%  |  RAM %lu%%",
                 current_cpu, (unsigned long)monitor->memory_load);
        swprintf(footer_text, ARRAY_COUNT(footer_text), L"Uptime %llud %lluh  \x00B7  Click for Task Manager",
                 uptime_minutes / (60 * 24), (uptime_minutes / 60) % 24);
        first = monitor->cpu;
        second = monitor->memory;
        fixed_max = 100.0;
    }

    draw_text_line(hdc, value_text, value_rect, app->font_small,
                   ghosted ? app->colors.muted_text : app->colors.primary_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_monitor_graph(hdc, app, graph_rect, first, second, monitor->count, fixed_max, ghosted);
    draw_text_line(hdc, footer_text, footer_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.muted_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void draw_live_card_content(HDC hdc, AppState *app, const Entry *entry,
                                   RECT card_rect, int title_h, bool ghosted) {
    LiveCardState *state = find_live_card_state(app, entry->card_type, entry->command, false);
    const wchar_t *value = state ? state->value : L"Waiting for update...";
    const wchar_t *detail = state ? state->detail : L"";
    const wchar_t *footer = L"Click to refresh";
    COLORREF value_color = app->colors.primary_text;
    RECT value_rect = {card_rect.left + CARD_PAD, card_rect.top + CARD_PAD + title_h + 9,
                       card_rect.right - CARD_PAD, card_rect.top + CARD_PAD + title_h + 31};
    RECT detail_rect = {card_rect.left + CARD_PAD, value_rect.bottom + 8,
                        card_rect.right - CARD_PAD, value_rect.bottom + 28};
    RECT footer_rect = {card_rect.left + CARD_PAD, card_rect.bottom - CARD_PAD - 14,
                        card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD + 2};
    if (state && state->ready) value_color = state->ok ? app->colors.success_text : app->colors.failure_text;
    if (_wcsicmp(entry->card_type, L"battery") == 0) footer = L"\x25B6 Click to open battery settings";
    else if (_wcsicmp(entry->card_type, L"wifi") == 0) footer = L"\x25B6 Click to open Wi-Fi settings";
    else if (_wcsicmp(entry->card_type, L"storage") == 0) footer = L"\x25B6 Click to open this location";
    draw_text_line(hdc, value, value_rect, app->font_card_title,
                   ghosted ? app->colors.muted_text : value_color,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, detail, detail_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.monospace_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, footer, footer_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.muted_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void draw_toggle_card_content(HDC hdc, AppState *app, const Entry *entry,
                                     RECT card_rect, int title_h, bool ghosted) {
    bool known = true;
    bool enabled = false;
    wchar_t detail[384];
    const wchar_t *value;
    const wchar_t *footer;
    COLORREF value_color;
    RECT value_rect = {card_rect.left + CARD_PAD, card_rect.top + CARD_PAD + title_h + 12,
                       card_rect.right - CARD_PAD, card_rect.top + CARD_PAD + title_h + 38};
    RECT detail_rect = {card_rect.left + CARD_PAD, value_rect.bottom + 4,
                        card_rect.right - CARD_PAD, value_rect.bottom + 24};
    RECT footer_rect = {card_rect.left + CARD_PAD, card_rect.bottom - CARD_PAD - 18,
                        card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD + 2};
    ProcessState *state = find_process_state(app, entry->command, false);
    enabled = state && state->running;
    known = entry->command && entry->command[0];
    swprintf_s(detail, ARRAY_COUNT(detail), L"Application: %ls",
               entry->command && entry->command[0] ? entry->command : L"(not configured)");
    value = !known ? L"Unavailable" : (enabled ? L"On" : L"Off");
    footer = !known ? L"Check the configured target" : (enabled ? L"\x25B6 Click to turn off" : L"\x25B6 Click to turn on");
    value_color = !known ? app->colors.muted_text :
                  (enabled ? app->colors.success_text : app->colors.failure_text);
    draw_text_line(hdc, value, value_rect, app->font_card_title,
                   ghosted ? app->colors.muted_text : value_color,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, detail, detail_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.primary_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, footer, footer_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.muted_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void draw_process_content(HDC hdc, AppState *app, const Entry *entry,
                                 RECT card_rect, int title_h, bool ghosted) {
    ProcessState *process = find_process_state(app, entry->command, false);
    wchar_t value_text[256];
    wchar_t detail_text[256];
    const wchar_t *footer_text;
    COLORREF value_color;
    RECT value_rect = {card_rect.left + CARD_PAD, card_rect.top + CARD_PAD + title_h + 4,
                       card_rect.right - CARD_PAD, card_rect.top + CARD_PAD + title_h + 21};
    RECT detail_rect = {card_rect.left + CARD_PAD, value_rect.bottom + 1,
                        card_rect.right - CARD_PAD, value_rect.bottom + 18};
    RECT graph_rect = {card_rect.left + CARD_PAD, detail_rect.bottom + 2,
                       card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD - 19};
    RECT footer_rect = {card_rect.left + CARD_PAD, card_rect.bottom - CARD_PAD - 14,
                        card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD + 2};

    if (process && process->running) {
        double memory_mb = (double)process->working_set / (1024.0 * 1024.0);
        if (process->process_count > 1) {
            swprintf_s(value_text, ARRAY_COUNT(value_text), L"Running  \x00B7  PID %lu (+%lu)",
                       (unsigned long)process->pid, (unsigned long)(process->process_count - 1));
        } else {
            swprintf_s(value_text, ARRAY_COUNT(value_text), L"Running  \x00B7  PID %lu",
                       (unsigned long)process->pid);
        }
        swprintf_s(detail_text, ARRAY_COUNT(detail_text), L"CPU %.1f%%  \x00B7  RAM %.1f MB",
                   process->cpu_percent, memory_mb);
        footer_text = L"\x25B6 Click to restart  \x00B7  right-click for controls";
        value_color = app->colors.success_text;
    } else {
        wcscpy_s(value_text, ARRAY_COUNT(value_text), L"Stopped  \x00B7  PID --");
        wcscpy_s(detail_text, ARRAY_COUNT(detail_text), L"CPU 0.0%  \x00B7  RAM 0.0 MB");
        footer_text = L"\x25B6 Click to start  \x00B7  right-click for controls";
        value_color = app->colors.failure_text;
    }

    draw_text_line(hdc, value_text, value_rect, app->font_card_title,
                   ghosted ? app->colors.muted_text : value_color,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, detail_text, detail_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.primary_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (process && process->history_count > 0) {
        double memory_max = monitor_graph_max(process->memory_history, NULL,
                                              process->history_count, 0.0);
        draw_monitor_graph(hdc, app, graph_rect, process->cpu_history, NULL,
                           process->history_count, 100.0, ghosted);
        draw_monitor_series(hdc, graph_rect, process->memory_history,
                            process->history_count, memory_max,
                            ghosted ? app->colors.muted_text : app->colors.graph_secondary_line);
    } else {
        draw_monitor_graph(hdc, app, graph_rect, NULL, NULL, 0, 100.0, ghosted);
    }
    draw_text_line(hdc, footer_text, footer_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.muted_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static RECT split_secondary_rect(const AppState *app, int index) {
    RECT rect = {0, 0, 0, 0};
    if (!app || index < 0 || index >= app->entries.count || !entry_is_split(&app->entries.items[index])) return rect;
    rect = app->cards[index].rect;
    rect.top = rect.bottom - 30;
    rect.left = (rect.left + rect.right) / 2;
    OffsetRect(&rect, 0, HEADER_H - app->scroll_y);
    return rect;
}

static void draw_live_status_content(HDC hdc, AppState *app, const Entry *entry,
                                     RECT card_rect, int title_h, bool ghosted) {
    wchar_t value_text[256];
    wchar_t detail_text[256];
    wchar_t footer_text[256];
    COLORREF value_color = app->colors.primary_text;
    RECT value_rect = {card_rect.left + CARD_PAD, card_rect.top + CARD_PAD + title_h + 9,
                       card_rect.right - CARD_PAD, card_rect.top + CARD_PAD + title_h + 31};
    RECT detail_rect = {card_rect.left + CARD_PAD, value_rect.bottom + 8,
                        card_rect.right - CARD_PAD, value_rect.bottom + 28};
    RECT footer_rect = {card_rect.left + CARD_PAD, card_rect.bottom - CARD_PAD - 14,
                        card_rect.right - CARD_PAD, card_rect.bottom - CARD_PAD + 2};
    if (entry_is_process(entry)) {
        draw_process_content(hdc, app, entry, card_rect, title_h, ghosted);
        return;
    }
    if (entry_is_website(entry)) {
        WebsiteState *website = web_status_runtime_find_website(
            &app->web_status_runtime, entry->command);
        if (!website || !website->checked) {
            wcscpy_s(value_text, ARRAY_COUNT(value_text),
                      website ? website->status : L"Waiting for website check...");
            wcscpy_s(detail_text, ARRAY_COUNT(detail_text), entry->command ? entry->command : L"");
        } else if (website->online) {
            swprintf_s(value_text, ARRAY_COUNT(value_text), L"Online  \x00B7  %llums",
                       website->response_ms);
            swprintf_s(detail_text, ARRAY_COUNT(detail_text), L"HTTP %lu  \x00B7  %ls",
                       (unsigned long)website->status_code, entry->command ? entry->command : L"");
            value_color = app->colors.success_text;
        } else {
            wcscpy_s(value_text, ARRAY_COUNT(value_text), L"Offline");
            if (website->status_code) {
                swprintf_s(detail_text, ARRAY_COUNT(detail_text), L"%ls  \x00B7  HTTP %lu",
                           website->status, (unsigned long)website->status_code);
            } else {
                wcscpy_s(detail_text, ARRAY_COUNT(detail_text), website->status);
            }
            value_color = app->colors.failure_text;
        }
        wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to open website");
    } else {
        ProcessState *process = find_process_state(app, entry->command, false);
        if (process && process->running) {
            double memory_mb = (double)process->working_set / (1024.0 * 1024.0);
            swprintf_s(value_text, ARRAY_COUNT(value_text), L"Running  \x00B7  CPU %.1f%%",
                       process->cpu_percent);
            swprintf_s(detail_text, ARRAY_COUNT(detail_text), L"RAM %.1f MB  \x00B7  %lu process%ls",
                       memory_mb, (unsigned long)process->process_count,
                       process->process_count == 1 ? L"" : L"es");
            wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to restart  \x00B7  right-click for controls");
            value_color = app->colors.success_text;
        } else {
            wcscpy_s(value_text, ARRAY_COUNT(value_text), L"Not running");
            swprintf_s(detail_text, ARRAY_COUNT(detail_text), L"Target: %ls",
                       entry->command ? entry->command : L"");
            wcscpy_s(footer_text, ARRAY_COUNT(footer_text), L"\x25B6 Click to start  \x00B7  right-click for controls");
            value_color = app->colors.failure_text;
        }
    }
    draw_text_line(hdc, value_text, value_rect, app->font_card_title,
                   ghosted ? app->colors.muted_text : value_color,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, detail_text, detail_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.primary_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    draw_text_line(hdc, footer_text, footer_rect, app->font_small,
                   ghosted ? app->colors.interface_border : app->colors.muted_text,
                   DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void paint_app(AppState *app, HDC hdc, RECT client) {
    HDC memdc = CreateCompatibleDC(hdc);
    HBITMAP membmp = CreateCompatibleBitmap(hdc, client.right, client.bottom);
    HGDIOBJ oldbmp = SelectObject(memdc, membmp);
    int i;
    int content_right = get_scroll_area_right(app);
    int content_bottom = min_i(HEADER_H + app->scroll_h, app->form_h - app->footer_h - 1);
    int title_line_h = measure_line_height(memdc, app->font_card_title);
    int small_line_h = measure_line_height(memdc, app->font_small);
    int mono_line_h = measure_line_height(memdc, app->font_mono);
    RECT content_clip = {0, HEADER_H, content_right, content_bottom};
    FillRect(memdc, &client, app->brush_bg_dark);

    {
        RECT r = {MARGIN, 12, client.right - MARGIN, 30};
        draw_text_line(memdc, L"LAUNCHBOX", r, app->font_title, app->colors.primary_text, DT_LEFT | DT_SINGLELINE);
    }
    {
        wchar_t status[256];
        RECT r = {MARGIN, 36, client.right - MARGIN, 52};
        swprintf(status, ARRAY_COUNT(status), L"%d commands loaded  \x00B7  %d categories  \x00B7  %ls",
                 app->entries.count, app->category_count, app->config_name);
        draw_text_line(memdc, status, r, app->font_small, app->colors.muted_text, DT_LEFT | DT_SINGLELINE);
    }

    if (app->search_active) {
        RECT box = {client.right - MARGIN - 220, 17, client.right - MARGIN, 43};
        bool has_match = (app->search_match_card >= 0);
        HBRUSH box_brush = CreateSolidBrush(app->colors.card_background);
        HPEN box_pen = CreatePen(PS_SOLID, 1, has_match || app->search_text[0] == L'\0' ? app->colors.primary_accent : app->colors.interface_border);
        HGDIOBJ old_brush = SelectObject(memdc, box_brush);
        HGDIOBJ old_pen = SelectObject(memdc, box_pen);
        wchar_t label[160];
        RECT text_rect = {box.left + 8, box.top, box.right - 8, box.bottom};

        Rectangle(memdc, box.left, box.top, box.right, box.bottom);
        SelectObject(memdc, old_brush);
        SelectObject(memdc, old_pen);
        DeleteObject(box_brush);
        DeleteObject(box_pen);

        if (app->search_text[0] == L'\0') {
            swprintf(label, ARRAY_COUNT(label), L"Search\x2026 (Esc to cancel)");
            draw_text_line(memdc, label, text_rect, app->font_small, app->colors.muted_text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        } else {
            swprintf(label, ARRAY_COUNT(label), L"%ls%ls", app->search_text, has_match ? L"" : L"  (no match)");
            draw_text_line(memdc, label, text_rect, app->font_small,
                           has_match ? app->colors.primary_text : app->colors.muted_text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }

    {
        HPEN pen = CreatePen(PS_SOLID, 1, app->colors.interface_border);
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
        bool is_category_ghosted = (app->category_dragging && app->pressed_category == i);
        bool is_drop_target = (app->card_dragging && app->card_drag_target_category == i);
        HBRUSH cat_brush;
        HPEN cat_pen;
        HGDIOBJ old_brush;
        HGDIOBJ old_pen;

        OffsetRect(&category_rect, 0, HEADER_H - app->scroll_y);
        if (category_rect.bottom <= content_clip.top || category_rect.top >= content_clip.bottom) continue;

        cat_brush = is_category_ghosted ? app->brush_bg_dark :
                    ((is_drop_target || is_hover || is_pressed) ? app->brush_bg_card_hov :
                                                                  app->brush_bg_dark);
        cat_pen = CreatePen(is_category_ghosted ? PS_DASH : PS_SOLID,
                            is_drop_target ? 2 : 1,
                            is_drop_target ? app->colors.primary_accent : app->colors.interface_border);
        old_brush = SelectObject(memdc, cat_brush);
        old_pen = SelectObject(memdc, cat_pen);
        Rectangle(memdc, category_rect.left, category_rect.top, category_rect.right, category_rect.bottom);
        SelectObject(memdc, old_brush);
        SelectObject(memdc, old_pen);
        DeleteObject(cat_pen);

        swprintf(label, ARRAY_COUNT(label), L"%ls %ls", category->collapsed ? L"\x25B8" : L"\x25BE", category->name);
        draw_text_line(memdc, label,
                       (RECT){category_rect.left + 10, category_rect.top, category_rect.right - 10, category_rect.bottom},
                       app->font_category, is_category_ghosted ? app->colors.muted_text : app->colors.primary_text,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    RestoreDC(memdc, -1);

    for (i = 0; i < app->entries.count; ++i) {
        Entry *entry = &app->entries.items[i];
        CardVisual *card = &app->cards[i];
        RECT card_rect = card->rect;
        wchar_t cmd_text[512];
        wchar_t dir_text[512];
        int title_h = title_line_h;
        int desc_line_h = small_line_h;
        int cmd_line_h = mono_line_h;
        int dir_h = desc_line_h;
        int content_top;
        int dir_top;
        int available_mid_h;
        int desc_need;
        int cmd_need;
        int desc_h;
        int cmd_h;
        int desc_cmd_gap;
        int title_right = card_rect.right - CARD_PAD;
        int title_left = card_rect.left + CARD_PAD;
        const wchar_t *description_text = entry->description;
        bool is_rss = entry->rss_url && entry->rss_url[0];
        bool is_monitor = entry_is_monitor(entry);
        bool is_live_status = entry_is_website(entry) || entry_is_process(entry);
        bool is_live_card = entry_is_live_card(entry);
        bool is_toggle = entry_is_toggle_process(entry);
        RssState *rss = is_rss ? web_status_runtime_find_rss(
            &app->web_status_runtime, entry->rss_url) : NULL;
        int entry_category_index = card->category_index;
        HICON icon = get_entry_icon(app, entry);
        bool is_hover = (app->hover_card == i);
        bool is_flash = (app->flash_card == i);
        bool is_being_dragged = (app->card_dragging && app->pressed_card == i);
        bool is_category_ghosted = (app->category_dragging && entry_category_index == app->pressed_category);
        bool is_running = entry_is_running(app, entry);
        HBRUSH card_brush;
        RECT clip_rect;

        OffsetRect(&card_rect, 0, HEADER_H - app->scroll_y);
        if (card_rect.bottom <= content_clip.top || card_rect.top >= content_clip.bottom) continue;

        clip_rect = content_clip;
        IntersectClipRect(memdc, clip_rect.left, clip_rect.top, clip_rect.right, clip_rect.bottom);

        card_brush = (is_being_dragged || is_category_ghosted) ? app->brush_bg_dark :
                     (is_flash ? app->brush_accent :
                      (is_hover ? app->brush_bg_card_hov : app->brush_bg_card));
        FillRect(memdc, &card_rect, card_brush);

        if (is_being_dragged || is_category_ghosted) {
            HPEN drag_pen = CreatePen(PS_DASH, 1, is_category_ghosted ? app->colors.interface_border : app->colors.hover_accent);
            HBRUSH old_brush = (HBRUSH)SelectObject(memdc, GetStockObject(NULL_BRUSH));
            HPEN old_pen = (HPEN)SelectObject(memdc, drag_pen);
            Rectangle(memdc, card_rect.left, card_rect.top, card_rect.right, card_rect.bottom);
            SelectObject(memdc, old_brush);
            SelectObject(memdc, old_pen);
            DeleteObject(drag_pen);
        }

        if (app->card_dragging && app->card_drag_target_card == i) {
            RECT indicator = card_rect;
            if (app->card_drag_insert_after) {
                indicator.left = card_rect.right - 3;
            } else {
                indicator.right = card_rect.left + 3;
            }
            FillRect(memdc, &indicator, app->brush_accent);
        }

        if (app->search_active && app->search_match_card == i) {
            HPEN match_pen = CreatePen(PS_SOLID, 2, app->colors.primary_accent);
            HBRUSH old_brush = (HBRUSH)SelectObject(memdc, GetStockObject(NULL_BRUSH));
            HPEN old_pen = (HPEN)SelectObject(memdc, match_pen);
            Rectangle(memdc, card_rect.left, card_rect.top, card_rect.right, card_rect.bottom);
            SelectObject(memdc, old_brush);
            SelectObject(memdc, old_pen);
            DeleteObject(match_pen);
        }

        {
            RECT accent = {card_rect.left, card_rect.top, card_rect.left + 3, card_rect.bottom};
            if (is_category_ghosted) {
                FillRect(memdc, &accent, app->brush_border);
            } else if (is_flash) {
                FillRect(memdc, &accent, app->brush_bg_card_hov);
            } else {
                if (entry_category_index >= 0 && app->categories[entry_category_index].has_color) {
                    HBRUSH cat_brush = CreateSolidBrush(app->categories[entry_category_index].color);
                    FillRect(memdc, &accent, cat_brush);
                    DeleteObject(cat_brush);
                } else {
                    FillRect(memdc, &accent, app->brush_accent);
                }
            }
        }

        if (entry->elevated && !is_category_ghosted) {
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
            draw_text_line(memdc, L"ADMIN", badge_text, app->font_admin_badge, app->colors.admin_badge_text,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            title_right = badge_rect.left - 8;
        }

        if (icon && !is_category_ghosted) {
            DrawIconEx(memdc, card_rect.left + CARD_PAD, card_rect.top + CARD_PAD, icon, 20, 20, 0, NULL, DI_NORMAL);
            title_left = card_rect.left + CARD_PAD + 20 + 8;
        }

        if (is_running && !is_category_ghosted) {
            RECT dot_rect = {
                card_rect.right - CARD_PAD - 10,
                card_rect.bottom - CARD_PAD - 10,
                card_rect.right - CARD_PAD,
                card_rect.bottom - CARD_PAD
            };
            HBRUSH dot_brush = CreateSolidBrush(app->colors.success_text);
            HGDIOBJ old_brush = SelectObject(memdc, dot_brush);
            HGDIOBJ old_pen = SelectObject(memdc, GetStockObject(NULL_PEN));
            Ellipse(memdc, dot_rect.left, dot_rect.top, dot_rect.right, dot_rect.bottom);
            SelectObject(memdc, old_brush);
            SelectObject(memdc, old_pen);
            DeleteObject(dot_brush);
        }

        draw_text_line(memdc, entry->title, (RECT){title_left, card_rect.top + CARD_PAD, title_right, card_rect.top + CARD_PAD + title_h},
                       app->font_card_title, is_category_ghosted ? app->colors.muted_text : app->colors.primary_text,
                       DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (is_monitor) {
            draw_monitor_content(memdc, app, entry, card_rect, title_h, is_category_ghosted);
            SelectClipRgn(memdc, NULL);
            continue;
        }
        if (is_live_status) {
            draw_live_status_content(memdc, app, entry, card_rect, title_h, is_category_ghosted);
            SelectClipRgn(memdc, NULL);
            continue;
        }
        if (is_live_card) {
            draw_live_card_content(memdc, app, entry, card_rect, title_h, is_category_ghosted);
            SelectClipRgn(memdc, NULL);
            continue;
        }
        if (is_toggle) {
            draw_toggle_card_content(memdc, app, entry, card_rect, title_h, is_category_ghosted);
            SelectClipRgn(memdc, NULL);
            continue;
        }
        if (is_rss) {
            if (rss && rss->count > 0 && rss->current >= 0 && rss->current < rss->count) {
                description_text = rss->titles[rss->current];
                cmd_text[0] = L'\0';
            } else {
                description_text = (rss && rss->status[0]) ? rss->status : L"Loading news feed...";
                wcscpy_s(cmd_text, ARRAY_COUNT(cmd_text), L"RSS news feed");
            }
            swprintf(dir_text, ARRAY_COUNT(dir_text), L"%ls \x00B7 click to open article",
                     entry->title ? entry->title : L"News");
        } else {
            build_command_text(entry, cmd_text, ARRAY_COUNT(cmd_text));
            build_dir_text(entry, dir_text, ARRAY_COUNT(dir_text));
            if (entry_is_prompt(entry)) {
                swprintf_s(dir_text, ARRAY_COUNT(dir_text), L"Prompt: %ls",
                           entry->prompt_label && entry->prompt_label[0] ? entry->prompt_label : L"Enter a value");
            }
        }

        content_top = card_rect.top + CARD_PAD + title_h + 8;
        dir_top = card_rect.bottom - CARD_PAD - dir_h;
        available_mid_h = max_i(desc_line_h + cmd_line_h + 8, dir_top - content_top - 8);
        desc_need = measure_text_height(memdc, description_text, app->font_small,
                                        app->card_w - CARD_PAD * 2, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        cmd_need = cmd_text[0]
            ? measure_text_height(memdc, cmd_text, app->font_mono,
                                  app->card_w - CARD_PAD * 2, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX)
            : 0;
        desc_h = clamp_i(desc_need, desc_line_h, desc_line_h * 3);
        cmd_h = cmd_text[0] ? clamp_i(cmd_need, cmd_line_h, cmd_line_h * 4) : 0;
        desc_cmd_gap = cmd_h > 0 ? 8 : 0;
        if (desc_h + cmd_h + desc_cmd_gap > available_mid_h) {
            int overflow = desc_h + cmd_h + desc_cmd_gap - available_mid_h;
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

        draw_text_block_clipped(memdc, description_text,
                                (RECT){card_rect.left + CARD_PAD, content_top, card_rect.right - CARD_PAD, content_top + desc_h},
                                app->font_small, is_category_ghosted ? app->colors.interface_border :
                                                 (is_rss ? app->colors.primary_text : app->colors.muted_text),
                                DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        if (cmd_h > 0) {
            draw_text_block_clipped(memdc, cmd_text,
                                    (RECT){card_rect.left + CARD_PAD, content_top + desc_h + desc_cmd_gap,
                                           card_rect.right - CARD_PAD, content_top + desc_h + desc_cmd_gap + cmd_h},
                                    app->font_mono, is_category_ghosted ? app->colors.muted_text : app->colors.monospace_text,
                                    DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        }
        if (entry_is_split(entry)) {
            RECT bar = {card_rect.left + CARD_PAD, card_rect.bottom - 30,
                        card_rect.right - CARD_PAD, card_rect.bottom - 6};
            RECT primary = bar;
            RECT secondary = bar;
            HPEN pen = CreatePen(PS_SOLID, 1, app->colors.interface_border);
            HGDIOBJ old_pen = SelectObject(memdc, pen);
            primary.right = (bar.left + bar.right) / 2;
            secondary.left = primary.right;
            MoveToEx(memdc, bar.left, bar.top, NULL);
            LineTo(memdc, bar.right, bar.top);
            MoveToEx(memdc, primary.right, bar.top, NULL);
            LineTo(memdc, primary.right, bar.bottom);
            SelectObject(memdc, old_pen);
            DeleteObject(pen);
            draw_text_line(memdc,
                           entry->primary_label && entry->primary_label[0] ? entry->primary_label : L"Run",
                           primary, app->font_small,
                           is_category_ghosted ? app->colors.interface_border : app->colors.primary_text,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            draw_text_line(memdc,
                           entry->secondary_label && entry->secondary_label[0] ? entry->secondary_label : L"More",
                           secondary, app->font_small,
                           is_category_ghosted ? app->colors.interface_border : app->colors.hover_accent,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            wchar_t dir_line[540];
            swprintf(dir_line, ARRAY_COUNT(dir_line), L"\x25B6 %ls", dir_text);
            draw_text_line(memdc, dir_line, (RECT){card_rect.left + CARD_PAD, dir_top, card_rect.right - CARD_PAD, dir_top + dir_h},
                           app->font_small, is_category_ghosted ? app->colors.interface_border : app->colors.muted_text,
                           DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        SelectClipRgn(memdc, NULL);
    }

    {
        RECT r = {MARGIN, app->form_h - app->footer_h + 10, app->btn_collapse_all.rect.left - 16, app->form_h - app->footer_h + 26};
        draw_text_line(memdc, L"Click a card to launch  \x00B7  ESC to close", r, app->font_small,
                       app->colors.muted_text, DT_LEFT | DT_SINGLELINE);
    }

    draw_footer_button(memdc, app, &app->btn_new_card);
    draw_footer_button(memdc, app, &app->btn_new_category);
    draw_footer_button(memdc, app, &app->btn_collapse_all);
    draw_footer_button(memdc, app, &app->btn_edit);
    draw_footer_button(memdc, app, &app->btn_reload);

    if (app->max_scroll > 0) {
        RECT thumb_rect;
        HBRUSH track_brush = CreateSolidBrush(app->colors.card_background);
        HBRUSH thumb_brush = CreateSolidBrush(app->scroll_dragging ? app->colors.hover_accent : app->colors.interface_border);
        FillRect(memdc, &app->scroll_track_rect, track_brush);
        if (get_scroll_thumb_rect(app, &thumb_rect)) {
            FillRect(memdc, &thumb_rect, thumb_brush);
        }
        DeleteObject(track_brush);
        DeleteObject(thumb_brush);
    }

    if (app->category_dragging && app->pressed_category >= 0 && app->pressed_category < app->category_count) {
        CategoryVisual *drag_category = &app->categories[app->pressed_category];
        int card_count = 0;
        int display_count;
        int mini_cols;
        int mini_rows;
        int preview_w = min_i(640, max_i(280, content_right - MARGIN * 2));
        int header_h = app->category_h;
        int mini_h = 44;
        int mini_gap = 6;
        int preview_h;
        int category_w = max_i(1, drag_category->rect.right - drag_category->rect.left);
        int scaled_grab_x;
        int gx;
        int gy;
        int j;
        int displayed = 0;
        HDC ghost_dc;
        HBITMAP ghost_bmp;
        HGDIOBJ old_ghost_bmp;
        RECT local_rect;
        HBRUSH preview_bg;
        HBRUSH header_bg;
        HBRUSH tile_bg;
        HBRUSH category_accent;
        HPEN preview_pen;
        HGDIOBJ old_pen;
        HGDIOBJ old_brush;
        wchar_t category_label[320];
        BLENDFUNCTION blend;

        for (j = 0; j < app->entries.count; ++j) {
            if (wcscmp(entry_category_name(&app->entries.items[j]), drag_category->name) == 0) card_count++;
        }
        display_count = drag_category->collapsed ? 0 : min_i(card_count, 6);
        mini_cols = max_i(1, min_i(3, display_count));
        mini_rows = display_count > 0 ? (display_count + mini_cols - 1) / mini_cols : 0;
        preview_h = header_h + (mini_rows > 0 ? 10 + mini_rows * mini_h + (mini_rows - 1) * mini_gap : 0);
        if (card_count > display_count && display_count > 0) preview_h += 24;

        scaled_grab_x = app->category_drag_grab_x * preview_w / category_w;
        gx = clamp_i(app->last_mouse_x - scaled_grab_x, MARGIN, max_i(MARGIN, client.right - preview_w - MARGIN));
        gy = clamp_i(app->last_mouse_y - app->category_drag_grab_y, HEADER_H,
                     max_i(HEADER_H, app->form_h - app->footer_h - preview_h));

        ghost_dc = CreateCompatibleDC(memdc);
        ghost_bmp = CreateCompatibleBitmap(memdc, preview_w, preview_h);
        old_ghost_bmp = SelectObject(ghost_dc, ghost_bmp);
        local_rect = (RECT){0, 0, preview_w, preview_h};
        preview_bg = CreateSolidBrush(app->colors.application_background);
        header_bg = CreateSolidBrush(app->colors.card_hover_background);
        tile_bg = CreateSolidBrush(app->colors.card_background);
        category_accent = CreateSolidBrush(drag_category->has_color ? drag_category->color : app->colors.primary_accent);
        preview_pen = CreatePen(PS_SOLID, 2, drag_category->has_color ? drag_category->color : app->colors.primary_accent);

        FillRect(ghost_dc, &local_rect, preview_bg);
        FillRect(ghost_dc, &(RECT){0, 0, preview_w, header_h}, header_bg);
        FillRect(ghost_dc, &(RECT){0, 0, 4, header_h}, category_accent);
        old_pen = SelectObject(ghost_dc, preview_pen);
        old_brush = SelectObject(ghost_dc, GetStockObject(NULL_BRUSH));
        Rectangle(ghost_dc, 0, 0, preview_w, preview_h);
        SelectObject(ghost_dc, old_brush);
        SelectObject(ghost_dc, old_pen);

        swprintf(category_label, ARRAY_COUNT(category_label), L"%ls  \x00B7  %d card%ls",
                 drag_category->name, card_count, card_count == 1 ? L"" : L"s");
        draw_text_line(ghost_dc, category_label, (RECT){14, 0, preview_w - 12, header_h},
                       app->font_category, app->colors.primary_text,
                       DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        for (j = 0; j < app->entries.count && displayed < display_count; ++j) {
            Entry *entry = &app->entries.items[j];
            int col;
            int row;
            int tile_w;
            RECT tile;
            RECT accent;
            if (wcscmp(entry_category_name(entry), drag_category->name) != 0) continue;
            col = displayed % mini_cols;
            row = displayed / mini_cols;
            tile_w = (preview_w - 20 - (mini_cols - 1) * mini_gap) / mini_cols;
            tile.left = 10 + col * (tile_w + mini_gap);
            tile.top = header_h + 10 + row * (mini_h + mini_gap);
            tile.right = tile.left + tile_w;
            tile.bottom = tile.top + mini_h;
            accent = (RECT){tile.left, tile.top, tile.left + 3, tile.bottom};
            FillRect(ghost_dc, &tile, tile_bg);
            FrameRect(ghost_dc, &tile, app->brush_border);
            FillRect(ghost_dc, &accent, category_accent);
            draw_text_line(ghost_dc, entry->title,
                           (RECT){tile.left + 10, tile.top, tile.right - 8, tile.bottom},
                           app->font_small, app->colors.primary_text,
                           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            displayed++;
        }

        if (card_count > display_count && display_count > 0) {
            wchar_t more_label[64];
            swprintf(more_label, ARRAY_COUNT(more_label), L"+%d more", card_count - display_count);
            draw_text_line(ghost_dc, more_label,
                           (RECT){10, preview_h - 22, preview_w - 10, preview_h - 3},
                           app->font_small, app->colors.muted_text,
                           DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }

        memset(&blend, 0, sizeof(blend));
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 210;
        AlphaBlend(memdc, gx, gy, preview_w, preview_h, ghost_dc, 0, 0, preview_w, preview_h, blend);

        SelectObject(ghost_dc, old_ghost_bmp);
        DeleteObject(preview_pen);
        DeleteObject(category_accent);
        DeleteObject(tile_bg);
        DeleteObject(header_bg);
        DeleteObject(preview_bg);
        DeleteObject(ghost_bmp);
        DeleteDC(ghost_dc);
    }

    if (app->card_dragging && app->pressed_card >= 0) {
        int idx = app->pressed_card;
        Entry *drag_entry = &app->entries.items[idx];
        int w = app->cards[idx].rect.right - app->cards[idx].rect.left;
        int h = app->cards[idx].rect.bottom - app->cards[idx].rect.top;
        int gx = app->last_mouse_x - app->card_drag_grab_x;
        int gy = app->last_mouse_y - app->card_drag_grab_y;
        HDC ghost_dc = CreateCompatibleDC(memdc);
        HBITMAP ghost_bmp = CreateCompatibleBitmap(memdc, w, h);
        HGDIOBJ old_ghost_bmp = SelectObject(ghost_dc, ghost_bmp);
        RECT local_rect = {0, 0, w, h};
        HPEN ghost_pen = CreatePen(PS_SOLID, 2, app->colors.primary_accent);
        HGDIOBJ old_pen = SelectObject(ghost_dc, ghost_pen);
        HGDIOBJ old_brush = SelectObject(ghost_dc, GetStockObject(NULL_BRUSH));
        HICON ghost_icon = get_entry_icon(app, drag_entry);
        int text_left = 10;
        BLENDFUNCTION blend;

        FillRect(ghost_dc, &local_rect, app->brush_bg_card_hov);
        Rectangle(ghost_dc, 0, 0, w, h);
        SelectObject(ghost_dc, old_brush);
        SelectObject(ghost_dc, old_pen);
        DeleteObject(ghost_pen);

        if (ghost_icon) {
            DrawIconEx(ghost_dc, 10, 10, ghost_icon, 20, 20, 0, NULL, DI_NORMAL);
            text_left = 10 + 20 + 8;
        }
        draw_text_line(ghost_dc, drag_entry->title, (RECT){text_left, 10, w - 10, 34},
                       app->font_card_title, app->colors.primary_text, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        memset(&blend, 0, sizeof(blend));
        blend.BlendOp = AC_SRC_OVER;
        blend.SourceConstantAlpha = 200;
        AlphaBlend(memdc, gx, gy, w, h, ghost_dc, 0, 0, w, h, blend);

        SelectObject(ghost_dc, old_ghost_bmp);
        DeleteObject(ghost_bmp);
        DeleteDC(ghost_dc);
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
    return layout_hit_test_cards(app->cards, app->entries.count, HEADER_H,
                                 app->scroll_h, app->scroll_y, x, y);
}

static int hit_test_category(const AppState *app, int x, int y) {
    return layout_hit_test_categories(app->categories, app->category_count,
                                      HEADER_H, app->scroll_h, app->scroll_y,
                                      x, y);
}

/* Like hit_test_category, but covers a category's whole body (its header plus
   the card grid beneath it, down to the next category's header) rather than
   just the header bar, so a card can be dropped anywhere within a category. */
static int hit_test_category_zone(const AppState *app, int x, int y) {
    (void)x;
    return layout_hit_test_category_zone(app->categories, app->category_count,
                                         app->grid_content_h, HEADER_H,
                                         app->scroll_h, app->scroll_y, y);
}

/* Finds the card in the given category whose center is closest to the point
   (in content-space, i.e. matching CardVisual.rect), and reports whether the
   point sits past that card in reading order (so the drop should insert
   after it) or before it. Used to make a dropped card land as close as
   possible to where the mouse actually released, rather than snapping to
   whichever single card the cursor happens to be directly over. */
static int find_nearest_card_in_category(const AppState *app, int category_index, int exclude_index,
                                         int content_x, int content_y, bool *out_insert_after) {
    return layout_find_nearest_card(app->cards, app->entries.count,
                                    category_index, exclude_index,
                                    content_x, content_y, out_insert_after);
}

static void update_card_drag_target(AppState *app, int x, int y) {
    int target;
    int target_card = -1;
    bool insert_after = false;
    int hit_y = clamp_i(y, HEADER_H, HEADER_H + app->scroll_h - 1);
    target = hit_test_category_zone(app, x, hit_y);
    if (target >= 0) {
        int content_y = hit_y - HEADER_H + app->scroll_y;
        target_card = find_nearest_card_in_category(app, target,
                                                     app->pressed_card, x, content_y, &insert_after);
    }
    app->card_drag_target_category = target;
    app->card_drag_target_card = target_card;
    app->card_drag_insert_after = insert_after;
}

static bool auto_scroll_active_drag(AppState *app) {
    int top = HEADER_H;
    int bottom = HEADER_H + app->scroll_h;
    int distance = 0;
    int direction = 0;
    int step;
    int next;
    if ((!app->card_dragging && !app->category_dragging) ||
        app->max_scroll <= 0 || app->scroll_h <= 0) return false;
    if (app->last_mouse_y < top + DRAG_SCROLL_EDGE && app->scroll_y > 0) {
        direction = -1;
        distance = top + DRAG_SCROLL_EDGE - app->last_mouse_y;
    } else if (app->last_mouse_y >= bottom - DRAG_SCROLL_EDGE && app->scroll_y < app->max_scroll) {
        direction = 1;
        distance = app->last_mouse_y - (bottom - DRAG_SCROLL_EDGE) + 1;
    }
    if (direction == 0) return false;
    distance = clamp_i(distance, 1, DRAG_SCROLL_EDGE);
    step = DRAG_SCROLL_MIN_STEP +
           ((DRAG_SCROLL_MAX_STEP - DRAG_SCROLL_MIN_STEP) * distance) /
           DRAG_SCROLL_EDGE;
    next = clamp_i(app->scroll_y + direction * step, 0, app->max_scroll);
    if (next == app->scroll_y) return false;
    app->scroll_y = next;
    if (app->category_dragging) {
        maybe_drag_category(app, app->last_mouse_y);
    } else {
        update_card_drag_target(app, app->last_mouse_x, app->last_mouse_y);
    }
    return true;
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
    DeleteObject(app->font_admin_badge);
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
    app->font_admin_badge = CreateFontW(-11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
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
    app->brush_bg_dark = CreateSolidBrush(app->colors.application_background);
    app->brush_bg_card = CreateSolidBrush(app->colors.card_background);
    app->brush_bg_card_hov = CreateSolidBrush(app->colors.card_hover_background);
    app->brush_accent = CreateSolidBrush(app->colors.primary_accent);
    app->brush_admin_bg = CreateSolidBrush(app->colors.admin_badge_background);
    app->brush_admin_border = CreateSolidBrush(app->colors.admin_badge_border);
    app->brush_border = CreateSolidBrush(app->colors.interface_border);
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

static int running_find(const AppState *app, const wchar_t *title, const wchar_t *category) {
    int i;
    for (i = 0; i < app->running_count; ++i) {
        if (_wcsicmp(app->running[i].title, title) == 0 && _wcsicmp(app->running[i].category, category) == 0) {
            return i;
        }
    }
    return -1;
}

static void running_add(AppState *app, const wchar_t *title, const wchar_t *category) {
    int existing = running_find(app, title, category);
    RunningMark *mark;
    if (existing >= 0) {
        app->running[existing].instances++;
        return;
    }
    if (app->running_count == app->running_capacity) {
        int capacity = app->running_capacity == 0 ? 8 : app->running_capacity * 2;
        RunningMark *running = (RunningMark *)realloc(app->running,
                                                       (size_t)capacity * sizeof(RunningMark));
        if (!running) return;
        app->running = running;
        app->running_capacity = capacity;
    }
    mark = &app->running[app->running_count];
    memset(mark, 0, sizeof(*mark));
    mark->title = wcsdup_local(title);
    mark->category = wcsdup_local(category);
    if (!mark->title || !mark->category) {
        free(mark->title);
        free(mark->category);
        memset(mark, 0, sizeof(*mark));
        return;
    }
    mark->instances = 1;
    app->running_count++;
}

static void running_remove(AppState *app, const wchar_t *title, const wchar_t *category) {
    int i = running_find(app, title, category);
    if (i < 0) return;
    if (app->running[i].instances > 1) {
        app->running[i].instances--;
        return;
    }
    free(app->running[i].title);
    free(app->running[i].category);
    app->running[i] = app->running[app->running_count - 1];
    app->running_count--;
}

static void free_running_marks(AppState *app) {
    int i;
    for (i = 0; i < app->running_count; ++i) {
        free(app->running[i].title);
        free(app->running[i].category);
    }
    free(app->running);
    app->running = NULL;
    app->running_count = 0;
    app->running_capacity = 0;
}

static bool entry_is_running(AppState *app, const Entry *entry) {
    return running_find(app, entry->title ? entry->title : L"", entry_category_name(entry)) >= 0;
}

static bool icon_cache_try_get(AppState *app, const wchar_t *key, HICON *out) {
    int i;
    for (i = 0; i < app->icon_cache_count; ++i) {
        if (wcscmp(app->icon_cache[i].key, key) == 0) {
            *out = app->icon_cache[i].icon;
            return true;
        }
    }
    return false;
}

static void icon_cache_add(AppState *app, const wchar_t *key, HICON icon) {
    wchar_t *key_copy;
    if (app->icon_cache_count == app->icon_cache_capacity) {
        int new_cap = app->icon_cache_capacity == 0 ? 16 : app->icon_cache_capacity * 2;
        IconCacheItem *items = (IconCacheItem *)realloc(app->icon_cache, (size_t)new_cap * sizeof(IconCacheItem));
        if (!items) return;
        app->icon_cache = items;
        app->icon_cache_capacity = new_cap;
    }
    key_copy = wcsdup_local(key);
    if (!key_copy) {
        if (icon) DestroyIcon(icon);
        return;
    }
    app->icon_cache[app->icon_cache_count].key = key_copy;
    app->icon_cache[app->icon_cache_count].icon = icon;
    app->icon_cache_count++;
}

static void free_icon_cache(AppState *app) {
    int i;
    for (i = 0; i < app->icon_cache_count; ++i) {
        if (app->icon_cache[i].icon) DestroyIcon(app->icon_cache[i].icon);
        free(app->icon_cache[i].key);
    }
    free(app->icon_cache);
    app->icon_cache = NULL;
    app->icon_cache_count = 0;
    app->icon_cache_capacity = 0;
}

static HICON get_entry_icon(AppState *app, const Entry *entry) {
    wchar_t key[MAX_PATH + 16];
    HICON cached;
    HICON icon = NULL;
    SHFILEINFOW info;
    bool have_script = entry->script_count > 0 || (entry->script_file && entry->script_file[0]);

    if (!have_script && entry->command && entry->command[0]) {
        wcsncpy_s(key, ARRAY_COUNT(key), entry->command, _TRUNCATE);
    } else if (have_script) {
        wcscpy_s(key, ARRAY_COUNT(key), L"\x01SCRIPT");
    } else {
        wcscpy_s(key, ARRAY_COUNT(key), L"\x01NONE");
    }
    if (icon_cache_try_get(app, key, &cached)) return cached;

    memset(&info, 0, sizeof(info));
    if (!have_script && entry->command && entry->command[0]) {
        wchar_t resolved[MAX_PATH];
        const wchar_t *path = entry->command;
        if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES &&
            SearchPathW(NULL, path, NULL, ARRAY_COUNT(resolved), resolved, NULL) > 0) {
            path = resolved;
        }
        if (SHGetFileInfoW(path, 0, &info, sizeof(info), SHGFI_ICON | SHGFI_LARGEICON)) {
            icon = info.hIcon;
        }
    } else {
        const wchar_t *ext = have_script ? L"x.ps1" : L"x.exe";
        if (SHGetFileInfoW(ext, FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                           SHGFI_ICON | SHGFI_LARGEICON | SHGFI_USEFILEATTRIBUTES)) {
            icon = info.hIcon;
        }
    }
    icon_cache_add(app, key, icon);
    return icon;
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

static bool ensure_scripts_dir(const AppState *app) {
    if (CreateDirectoryW(app->scripts_dir, NULL)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

/* entry->script_file always holds a filename relative to app->scripts_dir,
   never a full path — that keeps the whole LaunchBox folder (exe + config +
   scripts) relocatable: copy or move it anywhere (a different drive, a
   different machine) and scripts_dir is recomputed from config_path at
   startup, so references to it keep resolving correctly. */
static bool resolve_script_file_path(const AppState *app, const wchar_t *script_file, wchar_t *out, size_t out_count) {
    if (!script_file || !script_file[0]) return false;
    swprintf(out, out_count, L"%ls\\%ls", app->scripts_dir, script_file);
    return true;
}

/* Picks "<base_name>.ps1", or "<base_name> (2).ps1", " (3)", etc. if that
   name is already taken in the scripts folder — two different dropped files
   can share a filename, so collisions are resolved Explorer-style rather
   than one silently overwriting the other. Returns just the filename (see
   resolve_script_file_path above), not a full path. */
static wchar_t *make_unique_script_filename(const AppState *app, const wchar_t *base_name) {
    wchar_t name[MAX_PATH];
    wchar_t full_path[MAX_PATH];
    int suffix;
    for (suffix = 0; suffix < 1000; ++suffix) {
        if (suffix == 0) {
            swprintf(name, ARRAY_COUNT(name), L"%ls.ps1", base_name);
        } else {
            swprintf(name, ARRAY_COUNT(name), L"%ls (%d).ps1", base_name, suffix + 1);
        }
        swprintf(full_path, ARRAY_COUNT(full_path), L"%ls\\%ls", app->scripts_dir, name);
        if (GetFileAttributesW(full_path) == INVALID_FILE_ATTRIBUTES) {
            return wcsdup_local(name);
        }
    }
    return NULL;
}

static bool build_batch_script_entry(AppState *app, const wchar_t *path, Entry *out_entry) {
    wchar_t title[MAX_PATH];
    wchar_t **src_lines = NULL;
    int src_count = 0;
    wchar_t **ps_lines = NULL;
    int ps_count = 0;
    wchar_t *filename;
    wchar_t full_path[MAX_PATH];

    title_from_exe_path(path, title, ARRAY_COUNT(title));
    if (has_entry_with_title_in_category(app, title, L"General")) return false;
    if (!read_script_file_lines(path, &src_lines, &src_count)) return false;

    if (!convert_batch_to_powershell((const wchar_t **)src_lines, src_count,
                                     &ps_lines, &ps_count, show_error_box)) {
        free_script_lines(src_lines, src_count);
        return false;
    }
    free_script_lines(src_lines, src_count);

    if (!ensure_scripts_dir(app)) {
        free_script_lines(ps_lines, ps_count);
        return false;
    }
    filename = make_unique_script_filename(app, title);
    if (!filename || !resolve_script_file_path(app, filename, full_path, ARRAY_COUNT(full_path)) ||
        !write_script_lines_to_file(full_path, ps_lines, ps_count, FILE_ATTRIBUTE_NORMAL)) {
        free(filename);
        free_script_lines(ps_lines, ps_count);
        return false;
    }
    free_script_lines(ps_lines, ps_count);

    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->sort_order = -1;
    out_entry->category = wcsdup_local(L"General");
    out_entry->title = wcsdup_local(title);
    out_entry->description = wcsdup_local(L"Converted from batch file");
    out_entry->command = wcsdup_local(L"");
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    out_entry->script_file = filename;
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
    out_entry->sort_order = -1;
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
    wchar_t *filename;
    wchar_t full_path[MAX_PATH];
    title_from_exe_path(path, title, ARRAY_COUNT(title));
    if (has_entry_with_title_in_category(app, title, L"General")) return false;

    if (!ensure_scripts_dir(app)) return false;
    filename = make_unique_script_filename(app, title);
    if (!filename || !resolve_script_file_path(app, filename, full_path, ARRAY_COUNT(full_path))) {
        free(filename);
        return false;
    }
    if (!CopyFileW(path, full_path, FALSE)) {
        free(filename);
        return false;
    }

    memset(out_entry, 0, sizeof(*out_entry));
    out_entry->sort_order = -1;
    out_entry->category = wcsdup_local(L"General");
    out_entry->title = wcsdup_local(title);
    out_entry->description = wcsdup_local(L"");
    out_entry->command = wcsdup_local(L"");
    out_entry->arguments = wcsdup_local(L"");
    out_entry->working_directory = wcsdup_local(L"");
    out_entry->keep_open = true;
    out_entry->script_file = filename;
    if (!out_entry->category || !out_entry->title || !out_entry->description || !out_entry->command ||
        !out_entry->arguments || !out_entry->working_directory) {
        free_entry(out_entry);
        return false;
    }
    return true;
}

static void handle_dropped_files(AppState *app, HDROP hdrop) {
    UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, NULL, 0);
    UINT i;
    bool added_any = false;
    EntryTransaction backup = {0};
    if (!begin_entry_transaction(app, &backup)) {
        DragFinish(hdrop);
        return;
    }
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
    if (!added_any) {
        discard_entry_transaction(&backup);
        return;
    }
    commit_entry_transaction(app, &backup);
}

static void move_entry_to_category(AppState *app, int entry_index, const wchar_t *category_name) {
    Entry *entry;
    wchar_t *new_category;
    EntryTransaction backup = {0};
    if (!app || entry_index < 0 || entry_index >= app->entries.count) return;
    entry = &app->entries.items[entry_index];
    if (wcscmp(entry_category_name(entry), category_name) == 0) return;

    new_category = wcsdup_local(category_name);
    if (!new_category) return;
    if (!begin_entry_transaction(app, &backup)) {
        free(new_category);
        return;
    }
    free(entry->category);
    entry->category = new_category;
    commit_entry_transaction(app, &backup);
}

static void reorder_entry_within_category(AppState *app, int dragged_index, int target_index, bool insert_after) {
    const wchar_t *category_name;
    int *order;
    int count;
    int insert_pos = -1;
    int next_order = 0;
    int i;
    EntryTransaction backup = {0};

    if (!app || dragged_index < 0 || dragged_index >= app->entries.count) return;
    if (target_index < 0 || target_index >= app->entries.count || target_index == dragged_index) return;
    category_name = entry_category_name(&app->entries.items[dragged_index]);
    if (wcscmp(entry_category_name(&app->entries.items[target_index]), category_name) != 0) return;

    order = (int *)malloc((size_t)app->entries.count * sizeof(int));
    if (!order) return;
    count = collect_category_entry_indices(app, category_name, order);

    {
        int write = 0;
        for (i = 0; i < count; ++i) {
            if (order[i] == dragged_index) continue;
            order[write++] = order[i];
        }
        count = write;
    }
    for (i = 0; i < count; ++i) {
        if (order[i] == target_index) {
            insert_pos = insert_after ? i + 1 : i;
            break;
        }
    }
    if (insert_pos < 0) insert_pos = count;
    if (!begin_entry_transaction(app, &backup)) {
        free(order);
        return;
    }
    for (i = count; i > insert_pos; --i) order[i] = order[i - 1];
    order[insert_pos] = dragged_index;
    count++;

    for (i = 0; i < count; ++i) {
        app->entries.items[order[i]].sort_order = next_order;
        next_order += 10;
    }
    free(order);
    commit_entry_transaction(app, &backup);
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
    out_entry->sort_order = -1;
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
    EntryTransaction backup = {0};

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
    if (!begin_entry_transaction(app, &backup)) {
        free_entry(&entry);
        free(name);
        return;
    }
    if (!entry_list_append(&app->entries, &entry)) {
        free_entry(&entry);
        discard_entry_transaction(&backup);
        show_error_box(L"LaunchBox Error", L"Out of memory while creating category.");
        free(name);
        return;
    }
    if (commit_entry_transaction(app, &backup)) {
        ensure_category_cards_visible(app, find_category_index(app, name));
    }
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

static void delete_category(AppState *app, int category_index) {
    wchar_t message[MAX_PATH + 64];
    wchar_t name[128];
    EntryTransaction backup = {0};
    if (!app || category_index < 0 || category_index >= app->category_count) return;
    if (_wcsicmp(app->categories[category_index].name, L"General") == 0) return;

    wcsncpy_s(name, ARRAY_COUNT(name), app->categories[category_index].name, _TRUNCATE);
    swprintf(message, ARRAY_COUNT(message), L"Move all commands in \"%ls\" to General?", name);
    if (!show_confirm_dialog(app->hwnd, &app->colors, L"Delete Category", message)) {
        return;
    }

    if (!begin_entry_transaction(app, &backup)) return;
    if (!reassign_category_entries(app, name, L"General")) {
        show_error_box(L"LaunchBox Error", L"Out of memory while deleting category.");
        rollback_entry_transaction(app, &backup);
        return;
    }
    commit_entry_transaction(app, &backup);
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
    bool had_color;
    COLORREF saved_color;
    EntryTransaction backup = {0};
    if (!app || category_index < 0 || category_index >= app->category_count) return;
    wcsncpy_s(old_name, ARRAY_COUNT(old_name), app->categories[category_index].name, _TRUNCATE);
    had_color = app->categories[category_index].has_color;
    saved_color = app->categories[category_index].color;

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

    if (!begin_entry_transaction(app, &backup)) return;
    if (!reassign_category_entries(app, old_name, final_name)) {
        show_error_box(L"LaunchBox Error", L"Out of memory while renaming category.");
        rollback_entry_transaction(app, &backup);
        return;
    }
    if (!commit_entry_transaction(app, &backup)) return;

    /* sync_categories can't match the renamed category by its old name, so its
       custom color (if any) would otherwise be silently dropped; carry it over
       to the new name here, unless the rename merged into an existing category
       that already has its own color. */
    if (collide_index < 0 && had_color) {
        int new_index = find_category_index(app, final_name);
        if (new_index >= 0) {
            app->categories[new_index].has_color = true;
            app->categories[new_index].color = saved_color;
            persist_category_color(app, new_index);
        }
    }
    if (app->state_path[0]) {
        WritePrivateProfileStringW(L"category_colors", old_name, NULL, app->state_path);
    }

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

/* Wraps prompt_entry_dialog() so a file-based script entry (entry->script_file
   set) is edited the same way an embedded one is: the file's content is
   loaded into entry->script_lines just for the dialog, written back to the
   file on Save, and entry->script_lines/script_count are reset to empty
   afterward so the entry stays file-referencing rather than getting
   re-embedded into launchbox.json. Entries without script_file pass straight
   through to prompt_entry_dialog unchanged. */
static bool edit_entry_via_dialog(AppState *app, Entry *entry,
                                  const wchar_t *const *category_names, int category_count,
                                  PendingScriptEdit *pending_script) {
    bool is_file_script = entry->script_file && entry->script_file[0];
    wchar_t full_path[MAX_PATH];
    bool confirmed;
    Entry original = {0};

    if (!entry_clone(&original, entry)) {
        show_error_box(L"LaunchBox Error", L"Out of memory while preparing the card editor.");
        return false;
    }

    if (is_file_script) {
        if (!pending_script ||
            !resolve_script_file_path(app, entry->script_file, full_path, ARRAY_COUNT(full_path)) ||
            !read_script_file_lines(full_path, &pending_script->original_lines,
                                    &pending_script->original_count) ||
            !read_script_file_lines(full_path, &entry->script_lines, &entry->script_count)) {
            show_error_box(L"LaunchBox Error", L"Failed to read script file for editing.");
            discard_pending_script_edit(pending_script);
            free_entry(&original);
            return false;
        }
    }

    confirmed = prompt_entry_dialog(app->hwnd, &app->colors, entry, category_names, category_count,
                                    app->config_path);

    if (is_file_script) {
        int i;
        if (confirmed) {
            pending_script->active = true;
            wcscpy_s(pending_script->path, ARRAY_COUNT(pending_script->path), full_path);
            pending_script->updated_lines = entry->script_lines;
            pending_script->updated_count = entry->script_count;
            entry->script_lines = NULL;
            entry->script_count = 0;
        } else {
            for (i = 0; i < entry->script_count; ++i) free(entry->script_lines[i]);
            free(entry->script_lines);
            entry->script_lines = NULL;
            entry->script_count = 0;
            discard_pending_script_edit(pending_script);
        }
    }
    if (!confirmed) {
        free_entry(entry);
        *entry = original;
    } else {
        free_entry(&original);
    }
    return confirmed;
}

static void edit_entry_at(AppState *app, int index) {
    const wchar_t **category_names;
    bool confirmed;
    EntryTransaction backup = {0};
    PendingScriptEdit pending_script = {0};
    if (!app || index < 0 || index >= app->entries.count) return;

    if (!begin_entry_transaction(app, &backup)) return;
    category_names = collect_category_names(app);
    confirmed = edit_entry_via_dialog(app, &app->entries.items[index], category_names,
                                      app->category_count, &pending_script);
    free(category_names);
    if (!confirmed) {
        discard_entry_transaction(&backup);
        return;
    }
    if (pending_script.active &&
        !write_script_lines_to_file(pending_script.path, pending_script.updated_lines,
                                    pending_script.updated_count, FILE_ATTRIBUTE_NORMAL)) {
        show_error_box(L"LaunchBox Error", L"Failed to save script file. The change was rolled back.");
        rollback_entry_transaction(app, &backup);
        discard_pending_script_edit(&pending_script);
        return;
    }
    if (!commit_entry_transaction(app, &backup) && pending_script.active &&
        !write_script_lines_to_file(pending_script.path, pending_script.original_lines,
                                    pending_script.original_count, FILE_ATTRIBUTE_NORMAL)) {
        show_error_box(L"LaunchBox Error",
                       L"The config was rolled back, but the original script file could not be restored.");
    }
    discard_pending_script_edit(&pending_script);
}

static void new_card_with_category(AppState *app, const wchar_t *category_name) {
    Entry entry;
    Entry *added_entry;
    const wchar_t **category_names;
    bool confirmed;
    EntryTransaction backup = {0};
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
    confirmed = edit_entry_via_dialog(app, &entry, category_names, app->category_count, NULL);
    free(category_names);
    if (!confirmed) {
        free_entry(&entry);
        return;
    }

    if (!begin_entry_transaction(app, &backup)) {
        free_entry(&entry);
        return;
    }
    added_entry = entry_list_append(&app->entries, &entry);
    if (!added_entry) {
        free_entry(&entry);
        discard_entry_transaction(&backup);
        show_error_box(L"LaunchBox Error", L"Out of memory while creating command.");
        return;
    }
    if (commit_entry_transaction(app, &backup)) {
        ensure_category_cards_visible(app, find_category_index(app, added_entry->category));
    }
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
    EntryTransaction backup = {0};
    if (!app || index < 0 || index >= app->entries.count) return;

    swprintf(message, ARRAY_COUNT(message), L"Remove \"%ls\" from LaunchBox?", app->entries.items[index].title);
    if (!show_confirm_dialog(app->hwnd, &app->colors, L"Remove Entry", message)) {
        return;
    }

    if (!begin_entry_transaction(app, &backup)) return;
    entry_list_remove_at(&app->entries, index);
    app->hover_card = -1;
    app->pressed_card = -1;
    app->flash_card = -1;

    commit_entry_transaction(app, &backup);
}

static void duplicate_entry_at(AppState *app, int index) {
    Entry copy;
    Entry *added_entry;
    const Entry *src;
    wchar_t title_copy[300];
    EntryTransaction backup = {0};

    if (!app || index < 0 || index >= app->entries.count) return;
    src = &app->entries.items[index];

    swprintf(title_copy, ARRAY_COUNT(title_copy), L"%ls (Copy)", src->title ? src->title : L"");
    if (!entry_clone(&copy, src)) {
        show_error_box(L"LaunchBox Error", L"Out of memory while duplicating command.");
        return;
    }
    free(copy.title);
    copy.title = wcsdup_local(title_copy);
    copy.sort_order = -1;
    if (!copy.title) {
        free_entry(&copy);
        show_error_box(L"LaunchBox Error", L"Out of memory while duplicating command.");
        return;
    }

    if (!begin_entry_transaction(app, &backup)) {
        free_entry(&copy);
        return;
    }
    added_entry = entry_list_append(&app->entries, &copy);
    if (!added_entry) {
        free_entry(&copy);
        discard_entry_transaction(&backup);
        show_error_box(L"LaunchBox Error", L"Out of memory while duplicating command.");
        return;
    }
    if (commit_entry_transaction(app, &backup)) {
        ensure_category_cards_visible(app, find_category_index(app, added_entry->category));
    }
}

static void show_category_context_menu(AppState *app, HWND hwnd, int category_index, int x, int y) {
    POINT pt = { x, y };
    const wchar_t *items[5];
    int item_count = 0;
    int new_card_slot, rename_slot, color_slot, reset_color_slot, delete_slot;
    int choice;

    new_card_slot = item_count;
    items[item_count++] = L"New Card";
    rename_slot = item_count;
    items[item_count++] = L"Rename";
    color_slot = item_count;
    items[item_count++] = L"Color\x2026";
    reset_color_slot = -1;
    if (app->categories[category_index].has_color) {
        reset_color_slot = item_count;
        items[item_count++] = L"Reset Color";
    }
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
    } else if (choice == color_slot) {
        set_category_color(app, category_index);
    } else if (choice == reset_color_slot) {
        reset_category_color(app, category_index);
    } else if (choice == delete_slot) {
        delete_category(app, category_index);
    }
}

static void show_background_context_menu(AppState *app, HWND hwnd, int x, int y) {
    POINT pt = { x, y };
    const wchar_t *items[1];
    int choice;
    items[0] = app->sounds_muted ? L"Enable Card Sounds" : L"Mute Card Sounds";
    ClientToScreen(hwnd, &pt);
    choice = show_context_menu(hwnd, &app->colors, pt.x, pt.y, items, 1);
    if (choice == 0) {
        app->sounds_muted = !app->sounds_muted;
        WritePrivateProfileStringW(L"sound", L"muted", app->sounds_muted ? L"1" : L"0", app->state_path);
        if (app->sounds_muted) PlaySoundW(NULL, NULL, 0);
    }
}

static bool stop_monitored_processes(const Entry *entry) {
    HANDLE snapshot;
    PROCESSENTRY32W process;
    wchar_t target[MAX_PATH];
    bool found = false;
    bool stopped = true;
    normalize_process_target(entry->command, target, ARRAY_COUNT(target));
    if (!target[0]) return false;
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;
    memset(&process, 0, sizeof(process));
    process.dwSize = sizeof(process);
    if (Process32FirstW(snapshot, &process)) {
        do {
            HANDLE query_handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                              FALSE, process.th32ProcessID);
            if (process_matches_target(&process, query_handle, target)) {
                HANDLE stop_handle;
                found = true;
                stop_handle = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE,
                                          FALSE, process.th32ProcessID);
                if (!stop_handle || !TerminateProcess(stop_handle, 0)) {
                    stopped = false;
                } else {
                    WaitForSingleObject(stop_handle, 5000);
                }
                if (stop_handle) CloseHandle(stop_handle);
            }
            if (query_handle) CloseHandle(query_handle);
        } while (Process32NextW(snapshot, &process));
    }
    CloseHandle(snapshot);
    return !found || stopped;
}

static void start_or_restart_process_card(AppState *app, HWND hwnd, int index) {
    Entry *entry = &app->entries.items[index];
    ProcessState *state = find_process_state(app, entry->command, true);
    bool running = state && state->running;
    if (!entry->command || !entry->command[0]) {
        show_error_box(L"LaunchBox", L"Set the application executable in the card's Command field first.");
        return;
    }
    if (running) {
        wchar_t message[320];
        swprintf_s(message, ARRAY_COUNT(message), L"Restart %ls?", entry->command);
        if (!show_confirm_dialog(hwnd, &app->colors, L"Restart Application", message)) return;
        if (!stop_monitored_processes(entry)) {
            show_error_box(L"LaunchBox", L"The application could not be stopped. It may require administrator rights.");
            return;
        }
    } else if (entry->confirm_before_launch) {
        wchar_t message[320];
        swprintf_s(message, ARRAY_COUNT(message), L"Start %ls?", entry->command);
        if (!show_confirm_dialog(hwnd, &app->colors, L"Start Application", message)) return;
    }
    launch_entry_async(entry);
    sample_process_state(app, state);
    InvalidateRect(hwnd, NULL, FALSE);
}

static wchar_t *replace_input_tokens(const wchar_t *source, const wchar_t *input) {
    static const wchar_t token[] = L"{input}";
    const wchar_t *cursor;
    size_t source_len;
    size_t input_len;
    size_t token_len = ARRAY_COUNT(token) - 1;
    size_t count = 0;
    size_t result_len;
    wchar_t *result;
    wchar_t *out;
    if (!source) source = L"";
    if (!input) input = L"";
    source_len = wcslen(source);
    input_len = wcslen(input);
    cursor = source;
    while ((cursor = wcsstr(cursor, token)) != NULL) {
        count++;
        cursor += token_len;
    }
    result_len = source_len + count * input_len - count * token_len;
    result = (wchar_t *)calloc(result_len + 1, sizeof(wchar_t));
    if (!result) return NULL;
    cursor = source;
    out = result;
    while (true) {
        const wchar_t *match = wcsstr(cursor, token);
        size_t prefix = match ? (size_t)(match - cursor) : wcslen(cursor);
        memcpy(out, cursor, prefix * sizeof(wchar_t));
        out += prefix;
        if (!match) break;
        memcpy(out, input, input_len * sizeof(wchar_t));
        out += input_len;
        cursor = match + token_len;
    }
    *out = L'\0';
    return result;
}

static void launch_prompt_card(AppState *app, HWND hwnd, Entry *entry) {
    wchar_t *input;
    Entry action;
    wchar_t *command = NULL;
    wchar_t *arguments = NULL;
    wchar_t **lines = NULL;
    int i;
    input = prompt_text_dialog(hwnd, &app->colors,
                               entry->title && entry->title[0] ? entry->title : L"Card Input",
                               entry->prompt_label && entry->prompt_label[0] ? entry->prompt_label : L"Enter a value:",
                               entry->prompt_default && entry->prompt_default[0] ? entry->prompt_default : NULL);
    if (!input) return;
    command = replace_input_tokens(entry->command, input);
    arguments = replace_input_tokens(entry->arguments, input);
    if (entry->script_count > 0) {
        lines = (wchar_t **)calloc((size_t)entry->script_count, sizeof(wchar_t *));
        if (lines) {
            for (i = 0; i < entry->script_count; ++i) {
                lines[i] = replace_input_tokens(entry->script_lines[i], input);
                if (!lines[i]) break;
            }
            if (i != entry->script_count) {
                while (i-- > 0) free(lines[i]);
                free(lines);
                lines = NULL;
            }
        }
    }
    free(input);
    if (!command || !arguments || (entry->script_count > 0 && !lines)) goto cleanup;
    action = *entry;
    action.command = command;
    action.arguments = arguments;
    action.script_lines = lines;
    action.card_type = L"";
    action.rss_url = L"";
    launch_entry_async(&action);
cleanup:
    if (lines) {
        for (i = 0; i < entry->script_count; ++i) free(lines[i]);
        free(lines);
    }
    free(command);
    free(arguments);
}

static void launch_split_secondary(Entry *entry) {
    Entry action;
    if (!entry->secondary_command || !entry->secondary_command[0]) {
        show_error_box(L"LaunchBox", L"This split card has no secondary command configured.");
        return;
    }
    action = *entry;
    action.command = entry->secondary_command;
    action.arguments = entry->secondary_arguments ? entry->secondary_arguments : L"";
    action.script_lines = NULL;
    action.script_count = 0;
    action.script_file = L"";
    action.rss_url = L"";
    action.card_type = L"";
    launch_entry_async(&action);
}

static void toggle_process_card(AppState *app, Entry *entry) {
    ProcessState *state;
    if (!entry->command || !entry->command[0]) {
        show_error_box(L"LaunchBox", L"Set the application executable in the card's Command field first.");
        return;
    }
    state = find_process_state(app, entry->command, true);
    if (!state) {
        show_error_box(L"LaunchBox Error", L"The application monitor could not be prepared.");
        return;
    }
    sample_process_state(app, state);
    if (state && state->running) {
        if (!stop_monitored_processes(entry)) {
            play_card_result_sound(entry, false);
            show_error_box(L"LaunchBox", L"The application could not be stopped. It may require administrator rights.");
        } else {
            play_card_result_sound(entry, true);
        }
    } else {
        launch_entry_async(entry);
    }
}

static void launch_card_at(AppState *app, HWND hwnd, int index, bool secondary_action) {
    Entry *entry;
    if (!app || index < 0 || index >= app->entries.count) return;
    entry = &app->entries.items[index];
    play_card_sound(entry->sound);
    if (entry_is_sound(entry)) return;
    if (entry_is_toggle_process(entry)) {
        ProcessState *process_state = find_process_state(app, entry->command, false);
        bool on = process_state && process_state->running;
        if (entry->confirm_before_launch) {
            wchar_t message[320];
            swprintf_s(message, ARRAY_COUNT(message), L"Turn %ls \"%ls\"?", on ? L"off" : L"on", entry->title);
            if (!show_confirm_dialog(hwnd, &app->colors, L"Confirm Toggle", message)) return;
        }
        toggle_process_card(app, entry);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (entry_is_website(entry)) {
        shell_open_card_target(hwnd, entry, entry->command,
                               L"Failed to open the monitored website.");
        return;
    }
    if (entry_is_process(entry)) {
        start_or_restart_process_card(app, hwnd, index);
        return;
    }
    if (entry_is_live_card(entry)) {
        HINSTANCE result = (HINSTANCE)33;
        if (_wcsicmp(entry->card_type, L"ping") == 0) {
            LiveCardState *state = find_live_card_state(app, entry->card_type, entry->command, true);
            if (state && !state->fetching) {
                live_card_runtime_refresh(&app->live_card_runtime, state);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return;
        }
        if (_wcsicmp(entry->card_type, L"battery") == 0) {
            result = ShellExecuteW(hwnd, L"open", L"ms-settings:powersleep", NULL, NULL, SW_SHOWNORMAL);
        } else if (_wcsicmp(entry->card_type, L"wifi") == 0) {
            result = ShellExecuteW(hwnd, L"open", L"ms-settings:network-wifi", NULL, NULL, SW_SHOWNORMAL);
        } else if (_wcsicmp(entry->card_type, L"storage") == 0) {
            result = ShellExecuteW(hwnd, L"open", entry->command && entry->command[0] ? entry->command : L"C:\\",
                                   NULL, NULL, SW_SHOWNORMAL);
        }
        play_card_result_sound(entry, (INT_PTR)result > 32);
        if ((INT_PTR)result <= 32) {
            show_error_box(L"LaunchBox Error", L"Failed to open the live card target.");
        }
        return;
    }
    if (entry_is_monitor(entry)) {
        const wchar_t *target = monitor_launch_target(entry);
        HINSTANCE result;
        if (entry->confirm_before_launch) {
            wchar_t message[320];
            swprintf(message, ARRAY_COUNT(message), L"Launch \"%ls\"?", entry->title ? entry->title : L"");
            if (!show_confirm_dialog(hwnd, &app->colors, L"Confirm Launch", message)) return;
        }
        app->hover_card = index;
        app->flash_card = index;
        KillTimer(hwnd, 1);
        SetTimer(hwnd, 1, CARD_FLASH_MS, NULL);
        InvalidateRect(hwnd, NULL, FALSE);
        result = ShellExecuteW(hwnd, L"open", target, NULL, NULL, SW_SHOWNORMAL);
        play_card_result_sound(entry, (INT_PTR)result > 32);
        if ((INT_PTR)result <= 32) {
            show_error_box(L"LaunchBox Error", L"Failed to open the system monitor application.");
        }
        return;
    }
    if (entry->rss_url && entry->rss_url[0]) {
        RssState *rss = web_status_runtime_find_rss(
            &app->web_status_runtime, entry->rss_url);
        app->hover_card = index;
        app->flash_card = index;
        KillTimer(hwnd, 1);
        SetTimer(hwnd, 1, CARD_FLASH_MS, NULL);
        InvalidateRect(hwnd, NULL, FALSE);
        if (rss && rss->count > 0 && rss->current >= 0 && rss->current < rss->count &&
            rss->links[rss->current] && rss->links[rss->current][0]) {
            if (is_openable_feed_link(rss->links[rss->current])) {
                HINSTANCE result = ShellExecuteW(hwnd, L"open", rss->links[rss->current], NULL, NULL, SW_SHOWNORMAL);
                play_card_result_sound(entry, (INT_PTR)result > 32);
            } else {
                show_error_box(L"LaunchBox", L"This news article link is not a web address and was not opened.");
            }
        } else {
            web_status_runtime_start_rss(&app->web_status_runtime, rss);
        }
        return;
    }
    if (entry->confirm_before_launch) {
        wchar_t message[320];
        swprintf(message, ARRAY_COUNT(message), L"Launch \"%ls\"?", entry->title ? entry->title : L"");
        if (!show_confirm_dialog(hwnd, &app->colors, L"Confirm Launch", message)) {
            return;
        }
    }
    app->hover_card = index;
    app->flash_card = index;
    KillTimer(hwnd, 1);
    SetTimer(hwnd, 1, CARD_FLASH_MS, NULL);
    InvalidateRect(hwnd, NULL, FALSE);
    if (entry_is_prompt(entry)) launch_prompt_card(app, hwnd, entry);
    else if (entry_is_split(entry) && secondary_action) launch_split_secondary(entry);
    else launch_entry_async(entry);
}

static void search_update_match(AppState *app) {
    int i;
    int category_index;

    app->search_match_card = -1;
    if (app->search_text[0] == L'\0') return;

    for (i = 0; i < app->entries.count; ++i) {
        if (StrStrIW(app->entries.items[i].title, app->search_text) != NULL) {
            app->search_match_card = i;
            break;
        }
    }
    if (app->search_match_card < 0) return;

    category_index = find_category_index(app, entry_category_name(&app->entries.items[app->search_match_card]));
    if (category_index >= 0 && app->categories[category_index].collapsed) {
        app->categories[category_index].collapsed = false;
        recalc_layout(app, app->form_w, app->form_h);
    }
    scroll_card_into_view(app, app->search_match_card);
}

static void search_begin(AppState *app) {
    app->search_active = true;
    app->search_text[0] = L'\0';
    app->search_match_card = -1;
    if (app->category_combo) ShowWindow(app->category_combo, SW_HIDE);
}

static void search_end(AppState *app) {
    app->search_active = false;
    app->search_text[0] = L'\0';
    app->search_match_card = -1;
    if (app->category_combo) ShowWindow(app->category_combo, SW_SHOW);
}

static wchar_t *get_category_combo_item_text(HWND combo, int item) {
    LRESULT length;
    wchar_t *text;

    if (item == CB_ERR) return NULL;
    length = SendMessageW(combo, CB_GETLBTEXTLEN, item, 0);
    if (length == CB_ERR) return NULL;

    text = (wchar_t *)calloc((size_t)length + 1, sizeof(wchar_t));
    if (text) SendMessageW(combo, CB_GETLBTEXT, item, (LPARAM)text);
    return text;
}

static void draw_category_combo_control(HWND hwnd, HDC hdc, AppState *app) {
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
    FillRect(hdc, &rect, app->brush_bg_card);
    FrameRect(hdc, &rect, active ? app->brush_accent : app->brush_border);

    button_rect = rect;
    button_rect.left = max_i(rect.left, rect.right - CATEGORY_COMBO_BUTTON_W);
    FillRect(hdc, &button_rect, active ? app->brush_bg_card_hov : app->brush_bg_card);
    {
        HPEN divider = CreatePen(PS_SOLID, 1, app->colors.interface_border);
        HGDIOBJ old_divider = SelectObject(hdc, divider);
        MoveToEx(hdc, button_rect.left, button_rect.top + 4, NULL);
        LineTo(hdc, button_rect.left, button_rect.bottom - 4);
        SelectObject(hdc, old_divider);
        DeleteObject(divider);
    }

    selection = (int)SendMessageW(hwnd, CB_GETCURSEL, 0, 0);
    text_value = get_category_combo_item_text(hwnd, selection);
    if (text_value) {
        text_rect = rect;
        text_rect.left += 9;
        text_rect.right = button_rect.left - 5;
        old_font = SelectObject(hdc, app->font_card_title);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, selection == 0 ? app->colors.muted_text : app->colors.primary_text);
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
    arrow_brush = CreateSolidBrush(app->colors.muted_text);
    arrow_pen = CreatePen(PS_SOLID, 1, app->colors.muted_text);
    old_brush = SelectObject(hdc, arrow_brush);
    old_pen = SelectObject(hdc, arrow_pen);
    Polygon(hdc, arrow, ARRAY_COUNT(arrow));
    SelectObject(hdc, old_pen);
    SelectObject(hdc, old_brush);
    DeleteObject(arrow_pen);
    DeleteObject(arrow_brush);
}

static void paint_category_combo_buffered(HWND hwnd, HDC hdc, AppState *app) {
    RECT rect;
    HDC memdc;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL;

    GetClientRect(hwnd, &rect);
    memdc = CreateCompatibleDC(hdc);
    if (memdc) bitmap = CreateCompatibleBitmap(hdc, rect.right, rect.bottom);
    if (bitmap) old_bitmap = SelectObject(memdc, bitmap);

    if (memdc && bitmap && old_bitmap) {
        draw_category_combo_control(hwnd, memdc, app);
        BitBlt(hdc, 0, 0, rect.right, rect.bottom, memdc, 0, 0, SRCCOPY);
        SelectObject(memdc, old_bitmap);
    } else {
        draw_category_combo_control(hwnd, hdc, app);
    }

    if (bitmap) DeleteObject(bitmap);
    if (memdc) DeleteDC(memdc);
}

static LRESULT CALLBACK category_combo_subclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                 UINT_PTR subclass_id, DWORD_PTR ref_data) {
    AppState *app = (AppState *)ref_data;
    (void)subclass_id;

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            paint_category_combo_buffered(hwnd, hdc, app);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            draw_category_combo_control(hwnd, (HDC)wParam, app);
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case CB_SHOWDROPDOWN: {
            LRESULT result = DefSubclassProc(hwnd, msg, wParam, lParam);
            InvalidateRect(hwnd, NULL, FALSE);
            return result;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, category_combo_subclass, IDC_CATEGORY_COMBO);
            break;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

static LRESULT CALLBACK category_combo_list_subclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                                      UINT_PTR subclass_id, DWORD_PTR ref_data) {
    AppState *app = (AppState *)ref_data;
    if (msg == WM_ERASEBKGND) {
        RECT rect;
        GetClientRect(hwnd, &rect);
        FillRect((HDC)wParam, &rect, app->brush_bg_card);
        return 1;
    }
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, category_combo_list_subclass, subclass_id);
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

static void jump_to_selected_category(AppState *app) {
    int selection;
    int category_index;

    selection = (int)SendMessageW(app->category_combo, CB_GETCURSEL, 0, 0);
    category_index = selection - 1; /* Item zero is the prompt. */
    if (category_index >= 0 && category_index < app->category_count) {
        set_scroll_y(app, app->categories[category_index].rect.top - MARGIN);
        InvalidateRect(app->hwnd, NULL, FALSE);
    }

    SendMessageW(app->category_combo, CB_SETCURSEL, 0, 0);
    SetFocus(app->hwnd);
}

static void paint_category_combo_item(HDC hdc, const RECT *rect, AppState *app,
                                      const wchar_t *text, UINT item_id, UINT state) {
    RECT text_rect = *rect;
    HBRUSH background = (state & ODS_SELECTED) ? app->brush_bg_card_hov : app->brush_bg_card;
    COLORREF text_color = (item_id == 0) ? app->colors.muted_text : app->colors.primary_text;
    HGDIOBJ old_font;

    FillRect(hdc, rect, background);
    old_font = SelectObject(hdc, app->font_card_title);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, text_color);
    text_rect.left += 8;
    text_rect.right -= 6;
    DrawTextW(hdc, text, -1, &text_rect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, old_font);
}

static bool draw_category_combo_item(AppState *app, const DRAWITEMSTRUCT *draw) {
    wchar_t *text;
    RECT paint_rect;
    HDC paint_dc;
    HDC memdc = NULL;
    HBITMAP bitmap = NULL;
    HGDIOBJ old_bitmap = NULL;
    int width;
    int height;

    if (!draw || draw->CtlID != IDC_CATEGORY_COMBO || draw->itemID == (UINT)-1) return false;
    paint_rect = draw->rcItem;
    paint_dc = draw->hDC;

    text = get_category_combo_item_text(draw->hwndItem, (int)draw->itemID);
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

    paint_category_combo_item(paint_dc, &paint_rect, app, text, draw->itemID, draw->itemState);
    if (paint_dc == memdc) {
        BitBlt(draw->hDC, draw->rcItem.left, draw->rcItem.top, width, height, memdc, 0, 0, SRCCOPY);
        SelectObject(memdc, old_bitmap);
    }

    if (bitmap) DeleteObject(bitmap);
    if (memdc) DeleteDC(memdc);
    free(text);
    return true;
}

static bool create_category_combo(AppState *app, HINSTANCE instance) {
    COMBOBOXINFO combo_info;
    HWND combo;

    combo = CreateWindowExW(0, WC_COMBOBOXW, L"",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST |
                            CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
                            0, 0, CATEGORY_COMBO_W, CATEGORY_COMBO_H,
                            app->hwnd, (HMENU)(INT_PTR)IDC_CATEGORY_COMBO, instance, NULL);
    if (!combo) return false;
    app->category_combo = combo;

    if (!SetWindowSubclass(combo, category_combo_subclass, IDC_CATEGORY_COMBO, (DWORD_PTR)app)) {
        DestroyWindow(combo);
        app->category_combo = NULL;
        return false;
    }

    memset(&combo_info, 0, sizeof(combo_info));
    combo_info.cbSize = sizeof(combo_info);
    if (GetComboBoxInfo(combo, &combo_info) && combo_info.hwndList) {
        SetWindowSubclass(combo_info.hwndList, category_combo_list_subclass,
                          CATEGORY_COMBO_LIST_SUBCLASS_ID, (DWORD_PTR)app);
    }

    SendMessageW(combo, WM_SETFONT, (WPARAM)app->font_card_title, TRUE);
    SendMessageW(combo, CB_SETITEMHEIGHT, (WPARAM)-1, CATEGORY_COMBO_ITEM_H);
    refresh_category_combo(app);
    position_category_combo(app);
    return true;
}

static void cancel_pointer_interaction(HWND hwnd, AppState *app) {
    bool active = app->pressed_category >= 0 || app->category_dragging ||
                  app->pressed_card >= 0 || app->card_dragging || app->scroll_dragging ||
                  app->btn_collapse_all.pressed || app->btn_edit.pressed ||
                  app->btn_reload.pressed || app->btn_new_category.pressed ||
                  app->btn_new_card.pressed;
    app->pressed_category = -1;
    app->category_dragging = false;
    app->pressed_card = -1;
    app->card_dragging = false;
    app->card_drag_target_category = -1;
    app->card_drag_target_card = -1;
    app->card_drag_insert_after = false;
    app->scroll_dragging = false;
    app->btn_collapse_all.pressed = false;
    app->btn_edit.pressed = false;
    app->btn_reload.pressed = false;
    app->btn_new_category.pressed = false;
    app->btn_new_card.pressed = false;
    KillTimer(hwnd, DRAG_SCROLL_TIMER_ID);
    if (active) InvalidateRect(hwnd, NULL, FALSE);
}

static void handle_mouse_move(HWND hwnd, AppState *app, LPARAM lParam) {
    TRACKMOUSEEVENT tme;
    memset(&tme, 0, sizeof(tme));
    tme.cbSize = sizeof(tme);
    tme.dwFlags = TME_LEAVE;
    tme.hwndTrack = hwnd;
    TrackMouseEvent(&tme);
    app->last_mouse_x = GET_X_LPARAM(lParam);
    app->last_mouse_y = GET_Y_LPARAM(lParam);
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
            SetTimer(hwnd, DRAG_SCROLL_TIMER_ID, DRAG_SCROLL_MS, NULL);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        if (app->category_dragging) {
            int moved_to = maybe_drag_category(app, mouse_y);
            if (moved_to >= 0) {
                ensure_category_cards_visible(app, moved_to);
            }
            InvalidateRect(hwnd, NULL, FALSE);
            SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
        }
    }
    if (!app->scroll_dragging && app->pressed_category < 0 && app->pressed_card >= 0) {
        int x = GET_X_LPARAM(lParam);
        int y = GET_Y_LPARAM(lParam);
        if (!app->card_dragging &&
            (abs(x - app->card_drag_start_x) >= CATEGORY_DRAG_THRESHOLD ||
             abs(y - app->card_drag_start_y) >= CATEGORY_DRAG_THRESHOLD)) {
            app->card_dragging = true;
            SetTimer(hwnd, DRAG_SCROLL_TIMER_ID, DRAG_SCROLL_MS, NULL);
        }
        if (app->card_dragging) {
            update_card_drag_target(app, x, y);
            InvalidateRect(hwnd, NULL, FALSE);
            SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
        }
    }
    set_hover_state(app, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
}

static void handle_right_button_down(HWND hwnd, AppState *app, LPARAM lParam) {
    int x = GET_X_LPARAM(lParam);
    int y = GET_Y_LPARAM(lParam);
    int card = hit_test_card(app, x, y);
    int category = hit_test_category(app, x, y);
    if (card >= 0) {
        POINT pt = { x, y };
        const wchar_t *items[4];
        int item_count = 0;
        int process_slot = -1;
        int edit_slot;
        int duplicate_slot;
        int delete_slot;
        int choice;
        if (entry_is_process(&app->entries.items[card])) {
            ProcessState *state = find_process_state(app, app->entries.items[card].command, false);
            process_slot = item_count;
            items[item_count++] = (state && state->running) ? L"Restart Application" : L"Start Application";
        }
        edit_slot = item_count;
        items[item_count++] = L"Edit";
        duplicate_slot = item_count;
        items[item_count++] = L"Duplicate";
        delete_slot = item_count;
        items[item_count++] = L"Delete";
        /* Store the target separately from hover_card: opening the
           popup moves the cursor off the card and onto the menu,
           which triggers WM_MOUSELEAVE and resets hover_card to -1
           before the user's selection is processed. */
        app->context_menu_card = card;
        app->hover_card = card;
        InvalidateRect(hwnd, NULL, FALSE);
        ClientToScreen(hwnd, &pt);
        choice = show_context_menu(hwnd, &app->colors, pt.x, pt.y, items, item_count);
        if (process_slot >= 0 && choice == process_slot) start_or_restart_process_card(app, hwnd, card);
        else if (choice == edit_slot) edit_entry_at(app, card);
        else if (choice == duplicate_slot) duplicate_entry_at(app, card);
        else if (choice == delete_slot) delete_entry_at(app, card);
    } else if (category >= 0) {
        show_category_context_menu(app, hwnd, category, x, y);
    } else {
        show_background_context_menu(app, hwnd, x, y);
    }
}

static LRESULT handle_left_button_down(HWND hwnd, AppState *app, LPARAM lParam) {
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
    if (app->pressed_category >= 0) {
        RECT screen_rect = app->categories[app->pressed_category].rect;
        OffsetRect(&screen_rect, 0, HEADER_H - app->scroll_y);
        app->category_drag_grab_x = x - screen_rect.left;
        app->category_drag_grab_y = y - screen_rect.top;
    }
    app->pressed_card = hit_test_card(app, x, y);
    app->card_drag_start_x = x;
    app->card_drag_start_y = y;
    app->card_dragging = false;
    app->card_drag_target_category = -1;
    app->card_drag_target_card = -1;
    app->card_drag_insert_after = false;
    if (app->pressed_card >= 0) {
        RECT screen_rect = app->cards[app->pressed_card].rect;
        OffsetRect(&screen_rect, 0, HEADER_H - app->scroll_y);
        app->card_drag_grab_x = x - screen_rect.left;
        app->card_drag_grab_y = y - screen_rect.top;
    }
    app->btn_collapse_all.pressed = hit_test_footer_button(app, x, y) == 1;
    app->btn_edit.pressed = hit_test_footer_button(app, x, y) == 2;
    app->btn_reload.pressed = hit_test_footer_button(app, x, y) == 3;
    app->btn_new_category.pressed = hit_test_footer_button(app, x, y) == 4;
    app->btn_new_card.pressed = hit_test_footer_button(app, x, y) == 5;
    SetCapture(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
    return 0;
}

static LRESULT handle_left_button_up(HWND hwnd, AppState *app, LPARAM lParam) {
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
    int card_drag_target_card = app->card_drag_target_card;
    bool card_drag_insert_after = app->card_drag_insert_after;
    app->pressed_category = -1;
    app->category_dragging = false;
    app->pressed_card = -1;
    app->card_dragging = false;
    app->card_drag_target_category = -1;
    app->card_drag_target_card = -1;
    app->card_drag_insert_after = false;
    app->btn_collapse_all.pressed = false;
    app->btn_edit.pressed = false;
    app->btn_reload.pressed = false;
    app->btn_new_category.pressed = false;
    app->btn_new_card.pressed = false;
    app->scroll_dragging = false;
    KillTimer(hwnd, DRAG_SCROLL_TIMER_ID);
    ReleaseCapture();
    InvalidateRect(hwnd, NULL, FALSE);
    if (was_dragging) return 0;
    if (was_card_dragging) {
        if (pressed_card >= 0 && card_drag_target_card >= 0) {
            wchar_t *target_category = wcsdup_local(entry_category_name(&app->entries.items[card_drag_target_card]));
            if (target_category) {
                if (wcscmp(entry_category_name(&app->entries.items[pressed_card]), target_category) != 0) {
                    move_entry_to_category(app, pressed_card, target_category);
                }
                reorder_entry_within_category(app, pressed_card, card_drag_target_card, card_drag_insert_after);
                ensure_category_cards_visible(app, find_category_index(app, target_category));
                free(target_category);
            }
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (pressed_card >= 0 && card_drag_target_category >= 0) {
            move_entry_to_category(app, pressed_card, app->categories[card_drag_target_category].name);
            ensure_category_cards_visible(app, find_category_index(app, entry_category_name(&app->entries.items[pressed_card])));
            InvalidateRect(hwnd, NULL, FALSE);
        }
    } else if (was_category_dragging && pressed_category >= 0) {
        ensure_category_cards_visible(app, pressed_category);
        refresh_category_combo(app);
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
        {
            RECT secondary_rect = split_secondary_rect(app, pressed_card);
            bool secondary = !IsRectEmpty(&secondary_rect) && point_in_rect_xy(secondary_rect, x, y);
            launch_card_at(app, hwnd, pressed_card, secondary);
        }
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
    return 0;
}

static LRESULT handle_timer(HWND hwnd, AppState *app, WPARAM wParam, LPARAM lParam) {
    if (wParam == 1) {
        KillTimer(hwnd, 1);
        if (app->flash_card != -1) {
            app->flash_card = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    if (wParam == DRAG_SCROLL_TIMER_ID) {
        if (!app->card_dragging && !app->category_dragging) {
            KillTimer(hwnd, DRAG_SCROLL_TIMER_ID);
        } else if (auto_scroll_active_drag(app)) {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    if (wParam == RSS_CYCLE_TIMER_ID) {
        web_status_runtime_tick(&app->web_status_runtime, &app->entries,
                                RSS_REFRESH_CYCLES, WEBSITE_REFRESH_CYCLES);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    if (wParam == MONITOR_TIMER_ID) {
        sample_timed_monitor_cards(app);
        invalidate_visible_monitor_cards(app);
        return 0;
    }
    return DefWindowProcW(hwnd, WM_TIMER, wParam, lParam);
}

static LRESULT handle_key_down(HWND hwnd, AppState *app, WPARAM wParam, LPARAM lParam) {
    if (app->search_active) {
        if (wParam == VK_ESCAPE) {
            search_end(app);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (wParam == VK_RETURN) {
            int match = app->search_match_card;
            search_end(app);
            InvalidateRect(hwnd, NULL, FALSE);
            if (match >= 0) launch_card_at(app, hwnd, match, false);
            return 0;
        }
        if (wParam == VK_BACK) {
            size_t len = wcslen(app->search_text);
            if (len > 0) {
                app->search_text[len - 1] = L'\0';
                search_update_match(app);
            } else {
                search_end(app);
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        return 0;
    }
    if (wParam == VK_ESCAPE) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (wParam == VK_DELETE) {
        delete_entry_at(app, app->hover_card);
        return 0;
    }
    if ((wParam == VK_RETURN || wParam == VK_SPACE) && app->hover_card >= 0) {
        launch_card_at(app, hwnd, app->hover_card, false);
        return 0;
    }
    if (wParam == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        search_begin(app);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    return DefWindowProcW(hwnd, WM_KEYDOWN, wParam, lParam);
}

static LRESULT handle_char(HWND hwnd, AppState *app, WPARAM wParam) {
    if (wParam < 0x20) return 0;
    if (!app->search_active) {
        /* A leading space launches the hovered card (handled in
           WM_KEYDOWN) rather than starting a search; '/' opens an
           empty search box without being inserted into it. */
        if (wParam == L' ') return 0;
        if (wParam == L'/') {
            search_begin(app);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        search_begin(app);
    }
    {
        size_t len = wcslen(app->search_text);
        if (len + 1 < ARRAY_COUNT(app->search_text)) {
            app->search_text[len] = (wchar_t)wParam;
            app->search_text[len + 1] = L'\0';
            search_update_match(app);
        }
    }
    InvalidateRect(hwnd, NULL, FALSE);
    return 0;
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AppState *app = &g_app;
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_CATEGORY_COMBO && HIWORD(wParam) == CBN_SELENDOK) {
                jump_to_selected_category(app);
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *)lParam;
            if (measure && measure->CtlID == IDC_CATEGORY_COMBO) {
                measure->itemHeight = 24;
                return TRUE;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT *draw = (DRAWITEMSTRUCT *)lParam;
            if (draw_category_combo_item(app, draw)) return TRUE;
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC: {
            HDC control_dc = (HDC)wParam;
            SetTextColor(control_dc, app->colors.primary_text);
            SetBkColor(control_dc, app->colors.card_background);
            return (LRESULT)app->brush_bg_card;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE:
            handle_mouse_move(hwnd, app, lParam);
            return 0;
        case WM_MOUSELEAVE:
            app->hover_category = -1;
            app->hover_card = -1;
            app->btn_collapse_all.hovered = false;
            app->btn_edit.hovered = false;
            app->btn_reload.hovered = false;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        case WM_RBUTTONDOWN:
            handle_right_button_down(hwnd, app, lParam);
            return 0;
        case WM_LBUTTONDOWN:
            return handle_left_button_down(hwnd, app, lParam);
        case WM_LBUTTONUP:
            return handle_left_button_up(hwnd, app, lParam);
        case WM_DROPFILES:
            handle_dropped_files(app, (HDROP)wParam);
            return 0;
        case WM_TIMER:
            return handle_timer(hwnd, app, wParam, lParam);
        case WM_APP_RSS_UPDATED: {
            web_status_runtime_apply_rss_update(&app->web_status_runtime,
                                                (void *)lParam);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_WEBSITE_UPDATED: {
            web_status_runtime_apply_website_update(&app->web_status_runtime,
                                                    (void *)lParam);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_LIVE_CARD_UPDATED: {
            live_card_runtime_apply_update(&app->live_card_runtime, (void *)lParam);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_LAUNCH_STARTED: {
            RunNotify *notify = (RunNotify *)lParam;
            running_add(app, notify->title, notify->category);
            free(notify->title);
            free(notify->category);
            free(notify);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_LAUNCH_ENDED: {
            RunNotify *notify = (RunNotify *)lParam;
            running_remove(app, notify->title, notify->category);
            free(notify->title);
            free(notify->category);
            free(notify);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int next = app->scroll_y - (delta / WHEEL_DELTA) * 40;
            next = clamp_i(next, 0, app->max_scroll);
            if (next != app->scroll_y) {
                app->scroll_y = next;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        } return 0;
        case WM_CANCELMODE:
        case WM_CAPTURECHANGED:
            cancel_pointer_interaction(hwnd, app);
            return 0;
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
            return handle_key_down(hwnd, app, wParam, lParam);
        case WM_CHAR:
            return handle_char(hwnd, app, wParam);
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
            KillTimer(hwnd, RSS_CYCLE_TIMER_ID);
            KillTimer(hwnd, MONITOR_TIMER_ID);
            KillTimer(hwnd, DRAG_SCROLL_TIMER_ID);
            if (!IsIconic(hwnd) && !IsZoomed(hwnd)) {
                save_window_size(app);
            }
            if (app->single_instance_mutex) {
                CloseHandle(app->single_instance_mutex);
                app->single_instance_mutex = NULL;
            }
            cleanup_fonts_brushes(app);
            free_running_marks(app);
            free_icon_cache(app);
            web_status_runtime_cleanup(&app->web_status_runtime);
            free_process_states(app);
            free_live_card_states(app);
            monitor_state_cleanup(&app->monitor);
            free(app->cards);
            free_categories(app);
            free_entries(&app->entries);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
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

static void load_persisted_category_colors(AppState *app) {
    int i;
    if (!app->state_path[0]) return;
    for (i = 0; i < app->category_count; ++i) {
        wchar_t hex[16];
        CategoryVisual *category = &app->categories[i];
        GetPrivateProfileStringW(L"category_colors", category->name, L"", hex, ARRAY_COUNT(hex), app->state_path);
        if (hex[0]) {
            unsigned long value = wcstoul(hex, NULL, 16);
            category->color = RGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
            category->has_color = true;
        } else {
            category->has_color = false;
        }
    }
}

static void persist_category_color(const AppState *app, int category_index) {
    const CategoryVisual *category;
    if (!app->state_path[0] || category_index < 0 || category_index >= app->category_count) return;
    category = &app->categories[category_index];
    if (category->has_color) {
        wchar_t hex[16];
        swprintf(hex, ARRAY_COUNT(hex), L"%02X%02X%02X",
                 GetRValue(category->color), GetGValue(category->color), GetBValue(category->color));
        WritePrivateProfileStringW(L"category_colors", category->name, hex, app->state_path);
    } else {
        WritePrivateProfileStringW(L"category_colors", category->name, NULL, app->state_path);
    }
}

static bool pick_color(HWND owner, COLORREF initial, COLORREF *out) {
    static COLORREF custom_colors[16];
    CHOOSECOLORW cc;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = owner;
    cc.rgbResult = initial;
    cc.lpCustColors = custom_colors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    *out = cc.rgbResult;
    return true;
}

static void set_category_color(AppState *app, int category_index) {
    COLORREF chosen;
    if (category_index < 0 || category_index >= app->category_count) return;
    if (!pick_color(app->hwnd, app->categories[category_index].has_color ? app->categories[category_index].color : app->colors.primary_accent,
                    &chosen)) {
        return;
    }
    app->categories[category_index].color = chosen;
    app->categories[category_index].has_color = true;
    persist_category_color(app, category_index);
    InvalidateRect(app->hwnd, NULL, FALSE);
}

static void reset_category_color(AppState *app, int category_index) {
    if (category_index < 0 || category_index >= app->category_count) return;
    app->categories[category_index].has_color = false;
    app->categories[category_index].color = 0;
    persist_category_color(app, category_index);
    InvalidateRect(app->hwnd, NULL, FALSE);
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
    g_app.search_match_card = -1;
    g_app.card_drag_target_category = -1;
    g_app.card_drag_target_card = -1;
    palette_init(&g_app.colors);

    GetModuleFileNameW(NULL, g_app.exe_path, ARRAY_COUNT(g_app.exe_path));
    if (!acquire_single_instance(&g_app)) {
        if (argv) LocalFree(argv);
        return 0;
    }
    build_window_state_path(g_app.state_path, ARRAY_COUNT(g_app.state_path), g_app.exe_path);
    if (!ensure_unicode_ini_file(g_app.state_path)) {
        show_error_box(L"LaunchBox Error", L"Failed to prepare the window settings file.");
        if (argv) LocalFree(argv);
        return 1;
    }
    g_app.sounds_muted = GetPrivateProfileIntW(L"sound", L"muted", 0, g_app.state_path) != 0;
    if (argc > 1) {
        wcscpy_s(g_app.config_path, ARRAY_COUNT(g_app.config_path), argv[1]);
    } else {
        build_default_config_path(g_app.config_path, ARRAY_COUNT(g_app.config_path), g_app.exe_path);
    }
    if (argv) LocalFree(argv);
    build_scripts_dir_path(g_app.scripts_dir, ARRAY_COUNT(g_app.scripts_dir), g_app.config_path);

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
    monitor_state_init(&g_app.monitor);
    sample_process_states(&g_app);
    init_fonts_brushes(&g_app);
    recalc_layout(&g_app,
                  3 * CARD_W + 2 * GRID_GAP + MARGIN * 2,
                  HEADER_H + (4 * CARD_H_MIN + 3 * GRID_GAP + MARGIN * 2) + FOOTER_H + 8);
    load_persisted_window_size(&g_app);
    load_persisted_category_states(&g_app);
    load_persisted_category_colors(&g_app);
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
                                 WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN,
                                 CW_USEDEFAULT, CW_USEDEFAULT, g_app.form_w, g_app.form_h,
                                 NULL, NULL, instance, NULL);
    if (!g_app.hwnd) return 1;

    live_card_runtime_init(&g_app.live_card_runtime, g_app.hwnd,
                           WM_APP_LIVE_CARD_UPDATED);
    web_status_runtime_init(&g_app.web_status_runtime, g_app.hwnd,
                            WM_APP_RSS_UPDATED, WM_APP_WEBSITE_UPDATED);
    web_status_runtime_sync(&g_app.web_status_runtime, &g_app.entries);

    if (!create_category_combo(&g_app, instance)) {
        show_error_box(L"LaunchBox Error", L"Failed to create the category list.");
        DestroyWindow(g_app.hwnd);
        return 1;
    }

    SetTimer(g_app.hwnd, RSS_CYCLE_TIMER_ID, RSS_CYCLE_MS, NULL);
    SetTimer(g_app.hwnd, MONITOR_TIMER_ID, MONITOR_SAMPLE_MS, NULL);
    sample_live_card_states(&g_app);
    web_status_runtime_start_all(&g_app.web_status_runtime, &g_app.entries);

    update_window_size_and_position(&g_app);
    ShowWindow(g_app.hwnd, show_cmd ? show_cmd : SW_SHOWNORMAL);
    UpdateWindow(g_app.hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
