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
#include <winhttp.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <objbase.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <icmpapi.h>
#include <wlanapi.h>
#include <mmsystem.h>
#include "json.h"
#include "palette.h"
#include "dialogs.h"
#include "feed_parser.h"
#include "script_io.h"
#include "entry_kind.h"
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
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wlanapi.lib")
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

#define RSS_MAX_ITEMS 20
#define RSS_CYCLE_TIMER_ID 2
#define RSS_CYCLE_MS 30000
#define RSS_REFRESH_CYCLES 120
#define MONITOR_TIMER_ID 3
#define MONITOR_SAMPLE_MS 1000
#define MONITOR_HISTORY 60
#define WEBSITE_REFRESH_CYCLES 2
#define PING_REFRESH_CYCLES 60
#define STORAGE_REFRESH_CYCLES 30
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

typedef struct {
    wchar_t *url;
    wchar_t *titles[RSS_MAX_ITEMS];
    wchar_t *links[RSS_MAX_ITEMS];
    int count;
    int current;
    int cycles_since_refresh;
    bool fetching;
    ULONGLONG request_generation;
    wchar_t status[160];
} RssState;

typedef struct {
    wchar_t *url;
    wchar_t *titles[RSS_MAX_ITEMS];
    wchar_t *links[RSS_MAX_ITEMS];
    int count;
    ULONGLONG request_generation;
    wchar_t error[160];
} RssFetchResult;

typedef struct {
    HWND hwnd;
    wchar_t *url;
    RssFetchResult *result;
} RssFetchRequest;

typedef struct {
    bool connected;
    bool sample_ready;
    ULONGLONG previous_in;
    ULONGLONG previous_out;
    ULONGLONG previous_tick;
} InterfaceActivityState;

typedef struct {
    double cpu[MONITOR_HISTORY];
    double memory[MONITOR_HISTORY];
    double disk_read[MONITOR_HISTORY];
    double disk_write[MONITOR_HISTORY];
    double network_down[MONITOR_HISTORY];
    double network_up[MONITOR_HISTORY];
    double ethernet_down[MONITOR_HISTORY];
    double ethernet_up[MONITOR_HISTORY];
    double wifi_down[MONITOR_HISTORY];
    double wifi_up[MONITOR_HISTORY];
    double gpu[MONITOR_HISTORY];
    int count;
    ULONGLONG previous_idle;
    ULONGLONG previous_kernel;
    ULONGLONG previous_user;
    bool cpu_ready;
    DWORD logical_processors;
    DWORD memory_load;
    ULONGLONG memory_total;
    ULONGLONG memory_used;
    PDH_HQUERY disk_query;
    PDH_HCOUNTER disk_read_counter;
    PDH_HCOUNTER disk_write_counter;
    PDH_HCOUNTER network_down_counter;
    PDH_HCOUNTER network_up_counter;
    PDH_HCOUNTER gpu_counter;
    PDH_HCOUNTER gpu_memory_counter;
    bool disk_ready;
    bool network_ready;
    InterfaceActivityState ethernet_activity;
    InterfaceActivityState wifi_activity;
    bool gpu_ready;
    bool gpu_memory_ready;
    ULONGLONG gpu_memory_used;
} MonitorState;

typedef struct {
    wchar_t *url;
    bool fetching;
    bool checked;
    bool online;
    DWORD status_code;
    ULONGLONG response_ms;
    int cycles_since_refresh;
    ULONGLONG request_generation;
    wchar_t status[160];
} WebsiteState;

typedef struct {
    wchar_t *url;
    bool online;
    DWORD status_code;
    ULONGLONG response_ms;
    ULONGLONG request_generation;
    wchar_t error[160];
} WebsiteResult;

typedef struct {
    HWND hwnd;
    wchar_t *url;
    WebsiteResult *result;
} WebsiteRequest;

typedef struct {
    wchar_t *target;
    bool running;
    bool cpu_ready;
    DWORD pid;
    DWORD process_count;
    ULONGLONG working_set;
    ULONGLONG previous_process_time;
    ULONGLONG previous_sample_tick;
    double cpu_percent;
    double cpu_history[MONITOR_HISTORY];
    double memory_history[MONITOR_HISTORY];
    int history_count;
} ProcessState;

typedef struct {
    wchar_t *type;
    wchar_t *target;
    bool ready;
    bool ok;
    bool fetching;
    int cycles_since_refresh;
    ULONGLONG request_generation;
    wchar_t value[192];
    wchar_t detail[256];
} LiveCardState;

typedef struct {
    wchar_t *type;
    wchar_t *target;
    bool ok;
    ULONGLONG request_generation;
    wchar_t value[192];
    wchar_t detail[256];
} LiveCardResult;

typedef struct {
    HWND hwnd;
    wchar_t *type;
    wchar_t *target;
    LiveCardResult *result;
} LiveCardRequest;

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
    RECT rect;
    int entry_index;
    int category_index;
    bool hovered;
    bool pressed;
} CardVisual;

typedef struct {
    wchar_t *name;
    RECT rect;
    bool collapsed;
    bool has_color;
    COLORREF color;
} CategoryVisual;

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
    RssState *rss_feeds;
    int rss_feed_count;
    int rss_feed_capacity;
    MonitorState monitor;
    WebsiteState *websites;
    int website_count;
    int website_capacity;
    ProcessState *processes;
    int process_count;
    int process_capacity;
    LiveCardState *live_cards;
    int live_card_count;
    int live_card_capacity;
    ULONGLONG next_request_generation;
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
static int find_nearest_card_in_category(const AppState *app, const wchar_t *category_name, int exclude_index,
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
static RssState *find_rss_state(AppState *app, const wchar_t *url);
static void initialize_rss_states(AppState *app);
static void start_rss_fetch(AppState *app, RssState *rss);
static void start_all_rss_fetches(AppState *app);
static void free_rss_state(RssState *rss);
static void initialize_monitor_state(AppState *app);
static void sample_monitor_state(AppState *app);
static void cleanup_monitor_state(AppState *app);
static WebsiteState *find_website_state(AppState *app, const wchar_t *url, bool create);
static void start_website_fetch(AppState *app, WebsiteState *website);
static void start_all_website_fetches(AppState *app);
static void free_website_states(AppState *app);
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

static void free_rss_result(RssFetchResult *result) {
    int i;
    if (!result) return;
    free(result->url);
    for (i = 0; i < RSS_MAX_ITEMS; ++i) {
        free(result->titles[i]);
        free(result->links[i]);
    }
    free(result);
}

static void clear_rss_articles(RssState *rss) {
    int i;
    if (!rss) return;
    for (i = 0; i < RSS_MAX_ITEMS; ++i) {
        free(rss->titles[i]);
        free(rss->links[i]);
        rss->titles[i] = NULL;
        rss->links[i] = NULL;
    }
    rss->count = 0;
    rss->current = 0;
}

static void free_rss_state(RssState *rss) {
    if (!rss) return;
    clear_rss_articles(rss);
    free(rss->url);
    memset(rss, 0, sizeof(*rss));
}

static ULONGLONG filetime_value(FILETIME value) {
    ULARGE_INTEGER combined;
    combined.LowPart = value.dwLowDateTime;
    combined.HighPart = value.dwHighDateTime;
    return combined.QuadPart;
}

static bool pdh_value(PDH_HCOUNTER counter, double *value) {
    PDH_FMT_COUNTERVALUE formatted;
    DWORD type = 0;
    PDH_STATUS status = PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, &type, &formatted);
    if (status != ERROR_SUCCESS ||
        (formatted.CStatus != PDH_CSTATUS_VALID_DATA && formatted.CStatus != PDH_CSTATUS_NEW_DATA)) return false;
    *value = formatted.doubleValue > 0.0 ? formatted.doubleValue : 0.0;
    return true;
}

static bool pdh_array_sum(PDH_HCOUNTER counter, double *value) {
    DWORD size = 0;
    DWORD count = 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *items = NULL;
    PDH_STATUS status;
    DWORD i;
    double total = 0.0;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, NULL);
    if (status != PDH_MORE_DATA || size == 0) return false;
    items = (PDH_FMT_COUNTERVALUE_ITEM_W *)malloc(size);
    if (!items) return false;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items);
    if (status != ERROR_SUCCESS) {
        free(items);
        return false;
    }
    for (i = 0; i < count; ++i) {
        if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
            items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) {
            if (items[i].FmtValue.doubleValue > 0.0) total += items[i].FmtValue.doubleValue;
        }
    }
    free(items);
    *value = total;
    return true;
}

static bool pdh_array_max(PDH_HCOUNTER counter, double *value) {
    DWORD size = 0;
    DWORD count = 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *items = NULL;
    PDH_STATUS status;
    DWORD i;
    double maximum = 0.0;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, NULL);
    if (status != PDH_MORE_DATA || size == 0) return false;
    items = (PDH_FMT_COUNTERVALUE_ITEM_W *)malloc(size);
    if (!items) return false;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items);
    if (status != ERROR_SUCCESS) {
        free(items);
        return false;
    }
    for (i = 0; i < count; ++i) {
        if ((items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
             items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) &&
            items[i].FmtValue.doubleValue > maximum) {
            maximum = items[i].FmtValue.doubleValue;
        }
    }
    free(items);
    *value = maximum;
    return true;
}

static void monitor_push(MonitorState *monitor, double cpu, double memory,
                         double disk_read, double disk_write,
                         double network_down, double network_up,
                         double ethernet_down, double ethernet_up,
                         double wifi_down, double wifi_up, double gpu) {
    int index;
    if (monitor->count == MONITOR_HISTORY) {
        memmove(monitor->cpu, monitor->cpu + 1, sizeof(monitor->cpu) - sizeof(monitor->cpu[0]));
        memmove(monitor->memory, monitor->memory + 1, sizeof(monitor->memory) - sizeof(monitor->memory[0]));
        memmove(monitor->disk_read, monitor->disk_read + 1, sizeof(monitor->disk_read) - sizeof(monitor->disk_read[0]));
        memmove(monitor->disk_write, monitor->disk_write + 1, sizeof(monitor->disk_write) - sizeof(monitor->disk_write[0]));
        memmove(monitor->network_down, monitor->network_down + 1, sizeof(monitor->network_down) - sizeof(monitor->network_down[0]));
        memmove(monitor->network_up, monitor->network_up + 1, sizeof(monitor->network_up) - sizeof(monitor->network_up[0]));
        memmove(monitor->ethernet_down, monitor->ethernet_down + 1, sizeof(monitor->ethernet_down) - sizeof(monitor->ethernet_down[0]));
        memmove(monitor->ethernet_up, monitor->ethernet_up + 1, sizeof(monitor->ethernet_up) - sizeof(monitor->ethernet_up[0]));
        memmove(monitor->wifi_down, monitor->wifi_down + 1, sizeof(monitor->wifi_down) - sizeof(monitor->wifi_down[0]));
        memmove(monitor->wifi_up, monitor->wifi_up + 1, sizeof(monitor->wifi_up) - sizeof(monitor->wifi_up[0]));
        memmove(monitor->gpu, monitor->gpu + 1, sizeof(monitor->gpu) - sizeof(monitor->gpu[0]));
        index = MONITOR_HISTORY - 1;
    } else {
        index = monitor->count++;
    }
    monitor->cpu[index] = cpu;
    monitor->memory[index] = memory;
    monitor->disk_read[index] = disk_read;
    monitor->disk_write[index] = disk_write;
    monitor->network_down[index] = network_down;
    monitor->network_up[index] = network_up;
    monitor->ethernet_down[index] = ethernet_down;
    monitor->ethernet_up[index] = ethernet_up;
    monitor->wifi_down[index] = wifi_down;
    monitor->wifi_up[index] = wifi_up;
    monitor->gpu[index] = gpu;
}

static void sample_interface_activity(InterfaceActivityState *activity, ULONG interface_type,
                                      double *down, double *up) {
    PMIB_IF_TABLE2 table = NULL;
    ULONGLONG received = 0;
    ULONGLONG sent = 0;
    ULONGLONG tick = GetTickCount64();
    ULONG i;
    bool connected = false;
    *down = 0.0;
    *up = 0.0;
    if (GetIfTable2(&table) != NO_ERROR) {
        activity->connected = false;
        activity->sample_ready = false;
        return;
    }
    for (i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2 *row = &table->Table[i];
        if (row->Type != interface_type ||
            row->OperStatus != IfOperStatusUp ||
            row->MediaConnectState != MediaConnectStateConnected ||
            !row->InterfaceAndOperStatusFlags.HardwareInterface) continue;
        connected = true;
        received += row->InOctets;
        sent += row->OutOctets;
    }
    FreeMibTable(table);
    activity->connected = connected;
    if (connected && activity->sample_ready && tick > activity->previous_tick &&
        received >= activity->previous_in && sent >= activity->previous_out) {
        double seconds = (tick - activity->previous_tick) / 1000.0;
        *down = (received - activity->previous_in) / seconds;
        *up = (sent - activity->previous_out) / seconds;
    }
    activity->previous_in = received;
    activity->previous_out = sent;
    activity->previous_tick = tick;
    activity->sample_ready = connected;
}

static void sample_monitor_state(AppState *app) {
    MonitorState *monitor = &app->monitor;
    FILETIME idle_time;
    FILETIME kernel_time;
    FILETIME user_time;
    MEMORYSTATUSEX memory;
    ULONGLONG idle;
    ULONGLONG kernel;
    ULONGLONG user;
    double cpu = 0.0;
    double memory_percent = 0.0;
    double disk_read = 0.0;
    double disk_write = 0.0;
    double network_down = 0.0;
    double network_up = 0.0;
    double ethernet_down = 0.0;
    double ethernet_up = 0.0;
    double wifi_down = 0.0;
    double wifi_up = 0.0;
    double gpu = 0.0;
    double gpu_memory = 0.0;

    if (GetSystemTimes(&idle_time, &kernel_time, &user_time)) {
        idle = filetime_value(idle_time);
        kernel = filetime_value(kernel_time);
        user = filetime_value(user_time);
        if (monitor->cpu_ready) {
            ULONGLONG idle_delta = idle - monitor->previous_idle;
            ULONGLONG total_delta = (kernel - monitor->previous_kernel) + (user - monitor->previous_user);
            if (total_delta > 0 && idle_delta <= total_delta) {
                cpu = 100.0 * (double)(total_delta - idle_delta) / (double)total_delta;
            }
        }
        monitor->previous_idle = idle;
        monitor->previous_kernel = kernel;
        monitor->previous_user = user;
        monitor->cpu_ready = true;
    }

    memset(&memory, 0, sizeof(memory));
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        monitor->memory_load = memory.dwMemoryLoad;
        monitor->memory_total = memory.ullTotalPhys;
        monitor->memory_used = memory.ullTotalPhys - memory.ullAvailPhys;
        memory_percent = (double)memory.dwMemoryLoad;
    }

    if (monitor->disk_query && PdhCollectQueryData(monitor->disk_query) == ERROR_SUCCESS) {
        if (monitor->disk_ready) {
            pdh_value(monitor->disk_read_counter, &disk_read);
            pdh_value(monitor->disk_write_counter, &disk_write);
        }
        if (monitor->network_ready) {
            pdh_array_sum(monitor->network_down_counter, &network_down);
            pdh_array_sum(monitor->network_up_counter, &network_up);
        }
        if (monitor->gpu_ready) {
            pdh_array_max(monitor->gpu_counter, &gpu);
        }
        if (monitor->gpu_memory_ready) {
            pdh_array_sum(monitor->gpu_memory_counter, &gpu_memory);
            monitor->gpu_memory_used = gpu_memory > 0.0 ? (ULONGLONG)gpu_memory : 0;
        }
        if (gpu > 100.0) gpu = 100.0;
    }

    sample_interface_activity(&monitor->ethernet_activity, IF_TYPE_ETHERNET_CSMACD,
                              &ethernet_down, &ethernet_up);
    sample_interface_activity(&monitor->wifi_activity, IF_TYPE_IEEE80211,
                              &wifi_down, &wifi_up);

    monitor_push(monitor, cpu, memory_percent, disk_read, disk_write, network_down, network_up,
                 ethernet_down, ethernet_up, wifi_down, wifi_up, gpu);
}

static void initialize_monitor_state(AppState *app) {
    MonitorState *monitor = &app->monitor;
    bool disk_read_added = false;
    bool disk_write_added = false;
    bool network_down_added = false;
    bool network_up_added = false;
    bool gpu_added = false;
    bool gpu_memory_added = false;
    memset(monitor, 0, sizeof(*monitor));
    monitor->logical_processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (PdhOpenQueryW(NULL, 0, &monitor->disk_query) == ERROR_SUCCESS) {
        disk_read_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                 L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", 0,
                                                 &monitor->disk_read_counter) == ERROR_SUCCESS;
        disk_write_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", 0,
                                                  &monitor->disk_write_counter) == ERROR_SUCCESS;
        network_down_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                    L"\\Network Interface(*)\\Bytes Received/sec", 0,
                                                    &monitor->network_down_counter) == ERROR_SUCCESS;
        network_up_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\Network Interface(*)\\Bytes Sent/sec", 0,
                                                  &monitor->network_up_counter) == ERROR_SUCCESS;
        gpu_added = PdhAddEnglishCounterW(monitor->disk_query,
                                           L"\\GPU Engine(*)\\Utilization Percentage", 0,
                                           &monitor->gpu_counter) == ERROR_SUCCESS;
        gpu_memory_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\GPU Process Memory(*)\\Dedicated Usage", 0,
                                                  &monitor->gpu_memory_counter) == ERROR_SUCCESS;
        monitor->disk_ready = disk_read_added && disk_write_added;
        monitor->network_ready = network_down_added && network_up_added;
        monitor->gpu_ready = gpu_added;
        monitor->gpu_memory_ready = gpu_memory_added;
        if ((monitor->disk_ready || monitor->network_ready || monitor->gpu_ready ||
             monitor->gpu_memory_ready) &&
            PdhCollectQueryData(monitor->disk_query) == ERROR_SUCCESS) {
            sample_monitor_state(app);
            return;
        }
        PdhCloseQuery(monitor->disk_query);
        monitor->disk_query = NULL;
    }
    sample_monitor_state(app);
}

static void cleanup_monitor_state(AppState *app) {
    if (app->monitor.disk_query) PdhCloseQuery(app->monitor.disk_query);
    memset(&app->monitor, 0, sizeof(app->monitor));
}

static wchar_t *download_rss_xml(const wchar_t *url, wchar_t *error, size_t error_count) {
    URL_COMPONENTSW parts;
    wchar_t host[256] = L"";
    wchar_t path[2048] = L"";
    wchar_t extra[1024] = L"";
    wchar_t object_name[3072];
    HINTERNET session = NULL;
    HINTERNET connection = NULL;
    HINTERNET request = NULL;
    char *bytes = NULL;
    size_t length = 0;
    wchar_t *xml = NULL;
    DWORD status = 0;
    DWORD status_size = sizeof(status);
    memset(&parts, 0, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.lpszHostName = host;
    parts.dwHostNameLength = ARRAY_COUNT(host);
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = ARRAY_COUNT(path);
    parts.lpszExtraInfo = extra;
    parts.dwExtraInfoLength = ARRAY_COUNT(extra);
    if (!WinHttpCrackUrl(url, 0, 0, &parts)) goto failed;
    swprintf(object_name, ARRAY_COUNT(object_name), L"%ls%ls", path[0] ? path : L"/", extra);
    session = WinHttpOpen(L"LaunchBox RSS/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto failed;
    WinHttpSetTimeouts(session, 5000, 5000, 5000, 10000);
    connection = WinHttpConnect(session, host, parts.nPort, 0);
    if (!connection) goto failed;
    request = WinHttpOpenRequest(connection, L"GET", object_name, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request) goto failed;
    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL)) goto failed;
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX) || status < 200 || status >= 300) goto failed;
    for (;;) {
        DWORD available = 0;
        DWORD read = 0;
        char *grown;
        if (!WinHttpQueryDataAvailable(request, &available)) goto failed;
        if (available == 0) break;
        if (length + available > 2 * 1024 * 1024) goto failed;
        grown = (char *)realloc(bytes, length + available + 1);
        if (!grown) goto failed;
        bytes = grown;
        if (!WinHttpReadData(request, bytes + length, available, &read)) goto failed;
        length += read;
    }
    if (!bytes || length == 0) goto failed;
    xml = decode_feed_document((const unsigned char *)bytes, length);
    if (!xml) goto failed;
    free(bytes);
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return xml;

failed:
    if (error && error_count > 0) wcscpy_s(error, error_count, L"Unable to update the news feed");
    free(bytes);
    free(xml);
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    return NULL;
}

static DWORD WINAPI rss_fetch_thread_proc(LPVOID parameter) {
    RssFetchRequest *request = (RssFetchRequest *)parameter;
    RssFetchResult *result = request->result;
    wchar_t *xml = NULL;
    result->url = request->url;
    request->url = NULL;
    xml = download_rss_xml(result->url, result->error, ARRAY_COUNT(result->error));
    if (xml) {
        result->count = parse_feed_items(xml, result->titles, result->links, RSS_MAX_ITEMS);
        if (result->count == 0 && !result->error[0]) {
            wcscpy_s(result->error, ARRAY_COUNT(result->error), L"No news articles were found");
        }
    }
    free(xml);
    if (!PostMessageW(request->hwnd, WM_APP_RSS_UPDATED, 0, (LPARAM)result)) {
        free_rss_result(result);
    }
    free(request->url);
    free(request);
    return 0;
}

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static RssState *find_rss_state(AppState *app, const wchar_t *url) {
    int i;
    if (!app || !url || !url[0]) return NULL;
    for (i = 0; i < app->rss_feed_count; ++i) {
        if (app->rss_feeds[i].url && wcscmp(app->rss_feeds[i].url, url) == 0) {
            return &app->rss_feeds[i];
        }
    }
    return NULL;
}

static void free_rss_states(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->rss_feed_count; ++i) free_rss_state(&app->rss_feeds[i]);
    free(app->rss_feeds);
    app->rss_feeds = NULL;
    app->rss_feed_count = 0;
    app->rss_feed_capacity = 0;
}

static bool rss_state_is_referenced(const AppState *app, const RssState *rss) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const wchar_t *url = app->entries.items[i].rss_url;
        if (url && url[0] && wcscmp(url, rss->url) == 0) return true;
    }
    return false;
}

static void prune_rss_states(AppState *app) {
    int i = 0;
    while (i < app->rss_feed_count) {
        if (rss_state_is_referenced(app, &app->rss_feeds[i])) {
            i++;
            continue;
        }
        free_rss_state(&app->rss_feeds[i]);
        app->rss_feed_count--;
        if (i < app->rss_feed_count) {
            memmove(&app->rss_feeds[i], &app->rss_feeds[i + 1],
                    (size_t)(app->rss_feed_count - i) * sizeof(RssState));
        }
        memset(&app->rss_feeds[app->rss_feed_count], 0, sizeof(RssState));
    }
}

static void initialize_rss_states(AppState *app) {
    int i;
    if (!app) return;
    prune_rss_states(app);
    for (i = 0; i < app->entries.count; ++i) {
        const wchar_t *url = app->entries.items[i].rss_url;
        RssState *rss;
        if (!url || !url[0] || find_rss_state(app, url)) continue;
        if (app->rss_feed_count == app->rss_feed_capacity) {
            int new_cap = app->rss_feed_capacity == 0 ? 8 : app->rss_feed_capacity * 2;
            RssState *feeds = (RssState *)realloc(app->rss_feeds, (size_t)new_cap * sizeof(RssState));
            if (!feeds) break;
            app->rss_feeds = feeds;
            app->rss_feed_capacity = new_cap;
        }
        rss = &app->rss_feeds[app->rss_feed_count];
        memset(rss, 0, sizeof(*rss));
        rss->url = wcsdup_local(url);
        if (!rss->url) continue;
        wcscpy_s(rss->status, ARRAY_COUNT(rss->status), L"Loading news feed...");
        app->rss_feed_count++;
    }
}

static void start_rss_fetch(AppState *app, RssState *rss) {
    RssFetchRequest *request;
    RssFetchResult *result;
    HANDLE thread;
    if (!app || !app->hwnd || !rss || !rss->url || rss->fetching) return;
    request = (RssFetchRequest *)calloc(1, sizeof(RssFetchRequest));
    if (!request) return;
    result = (RssFetchResult *)calloc(1, sizeof(RssFetchResult));
    if (!result) {
        free(request);
        return;
    }
    request->hwnd = app->hwnd;
    request->result = result;
    result->request_generation = ++app->next_request_generation;
    rss->request_generation = result->request_generation;
    request->url = wcsdup_local(rss->url);
    if (!request->url) {
        free(result);
        free(request);
        return;
    }
    rss->fetching = true;
    if (rss->count == 0) wcscpy_s(rss->status, ARRAY_COUNT(rss->status), L"Loading news feed...");
    thread = CreateThread(NULL, 0, rss_fetch_thread_proc, request, 0, NULL);
    if (!thread) {
        rss->fetching = false;
        wcscpy_s(rss->status, ARRAY_COUNT(rss->status), L"Unable to start the news update");
        free(result);
        free(request->url);
        free(request);
        return;
    }
    CloseHandle(thread);
}

static void start_all_rss_fetches(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->rss_feed_count; ++i) {
        if (app->rss_feeds[i].count == 0 && !app->rss_feeds[i].fetching) {
            start_rss_fetch(app, &app->rss_feeds[i]);
        }
    }
}

static void free_website_result(WebsiteResult *result) {
    if (!result) return;
    free(result->url);
    free(result);
}

static bool probe_website(const wchar_t *url, DWORD *status_code,
                          ULONGLONG *response_ms, wchar_t *error, size_t error_count) {
    URL_COMPONENTSW parts;
    wchar_t host[256] = L"";
    wchar_t path[2048] = L"";
    wchar_t extra[1024] = L"";
    wchar_t object_name[3072];
    HINTERNET session = NULL;
    HINTERNET connection = NULL;
    HINTERNET request = NULL;
    DWORD status = 0;
    DWORD status_size = sizeof(status);
    ULONGLONG started = GetTickCount64();
    bool ok = false;

    memset(&parts, 0, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.lpszHostName = host;
    parts.dwHostNameLength = ARRAY_COUNT(host);
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = ARRAY_COUNT(path);
    parts.lpszExtraInfo = extra;
    parts.dwExtraInfoLength = ARRAY_COUNT(extra);
    if (!WinHttpCrackUrl(url, 0, 0, &parts) ||
        (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS)) goto cleanup;
    swprintf_s(object_name, ARRAY_COUNT(object_name), L"%ls%ls", path[0] ? path : L"/", extra);
    session = WinHttpOpen(L"LaunchBox Website Monitor/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto cleanup;
    WinHttpSetTimeouts(session, 5000, 5000, 5000, 10000);
    connection = WinHttpConnect(session, host, parts.nPort, 0);
    if (!connection) goto cleanup;
    request = WinHttpOpenRequest(connection, L"GET", object_name, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request ||
        !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX)) goto cleanup;
    ok = status >= 200 && status < 400;

cleanup:
    if (status_code) *status_code = status;
    if (response_ms) *response_ms = GetTickCount64() - started;
    if (!ok && error && error_count > 0) {
        wcscpy_s(error, error_count,
                  status ? L"Website returned an error" : L"Website could not be reached");
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    return ok;
}

static DWORD WINAPI website_fetch_thread_proc(LPVOID parameter) {
    WebsiteRequest *request = (WebsiteRequest *)parameter;
    WebsiteResult *result = request->result;
    result->url = request->url;
    request->url = NULL;
    result->online = probe_website(result->url, &result->status_code,
                                   &result->response_ms, result->error,
                                   ARRAY_COUNT(result->error));
    if (!PostMessageW(request->hwnd, WM_APP_WEBSITE_UPDATED, 0, (LPARAM)result)) {
        free_website_result(result);
    }
    free(request->url);
    free(request);
    return 0;
}

static WebsiteState *find_website_state(AppState *app, const wchar_t *url, bool create) {
    int i;
    WebsiteState *state;
    if (!app || !url || !url[0]) return NULL;
    for (i = 0; i < app->website_count; ++i) {
        if (app->websites[i].url && _wcsicmp(app->websites[i].url, url) == 0) return &app->websites[i];
    }
    if (!create) return NULL;
    if (app->website_count == app->website_capacity) {
        int capacity = app->website_capacity == 0 ? 4 : app->website_capacity * 2;
        WebsiteState *states = (WebsiteState *)realloc(app->websites,
                                                        (size_t)capacity * sizeof(WebsiteState));
        if (!states) return NULL;
        app->websites = states;
        app->website_capacity = capacity;
    }
    state = &app->websites[app->website_count];
    memset(state, 0, sizeof(*state));
    state->url = wcsdup_local(url);
    if (!state->url) return NULL;
    wcscpy_s(state->status, ARRAY_COUNT(state->status), L"Checking website...");
    app->website_count++;
    return state;
}

static void start_website_fetch(AppState *app, WebsiteState *website) {
    WebsiteRequest *request;
    WebsiteResult *result;
    HANDLE thread;
    if (!app || !app->hwnd || !website || !website->url || website->fetching) return;
    request = (WebsiteRequest *)calloc(1, sizeof(WebsiteRequest));
    if (!request) return;
    result = (WebsiteResult *)calloc(1, sizeof(WebsiteResult));
    if (!result) {
        free(request);
        return;
    }
    request->hwnd = app->hwnd;
    request->result = result;
    result->request_generation = ++app->next_request_generation;
    website->request_generation = result->request_generation;
    request->url = wcsdup_local(website->url);
    if (!request->url) {
        free(result);
        free(request);
        return;
    }
    website->fetching = true;
    thread = CreateThread(NULL, 0, website_fetch_thread_proc, request, 0, NULL);
    if (!thread) {
        website->fetching = false;
        wcscpy_s(website->status, ARRAY_COUNT(website->status), L"Unable to start website check");
        free(result);
        free(request->url);
        free(request);
        return;
    }
    CloseHandle(thread);
}

static void start_all_website_fetches(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        if (entry->card_type && _wcsicmp(entry->card_type, L"website") == 0) {
            WebsiteState *state = find_website_state(app, entry->command, true);
            if (state && !state->checked && !state->fetching) start_website_fetch(app, state);
        }
    }
}

static bool website_state_is_referenced(const AppState *app, const WebsiteState *website) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        if (entry_is_website(entry) && entry->command &&
            _wcsicmp(entry->command, website->url) == 0) return true;
    }
    return false;
}

static void prune_website_states(AppState *app) {
    int i = 0;
    while (i < app->website_count) {
        if (website_state_is_referenced(app, &app->websites[i])) {
            i++;
            continue;
        }
        free(app->websites[i].url);
        app->website_count--;
        if (i < app->website_count) {
            memmove(&app->websites[i], &app->websites[i + 1],
                    (size_t)(app->website_count - i) * sizeof(WebsiteState));
        }
        memset(&app->websites[app->website_count], 0, sizeof(WebsiteState));
    }
}

static void free_website_states(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->website_count; ++i) free(app->websites[i].url);
    free(app->websites);
    app->websites = NULL;
    app->website_count = 0;
    app->website_capacity = 0;
}

static void process_target_name(const wchar_t *target, wchar_t *name, size_t name_count) {
    wchar_t path[MAX_PATH];
    const wchar_t *start = target ? target : L"";
    const wchar_t *end;
    const wchar_t *base;
    wchar_t *extension;
    size_t length;

    while (*start && iswspace(*start)) start++;
    if (*start == L'"') {
        start++;
        end = wcschr(start, L'"');
        if (!end) end = start + wcslen(start);
    } else {
        end = start + wcslen(start);
        while (end > start && iswspace(end[-1])) end--;
    }
    length = (size_t)(end - start);
    if (length >= ARRAY_COUNT(path)) length = ARRAY_COUNT(path) - 1;
    wmemcpy(path, start, length);
    path[length] = L'\0';

    base = PathFindFileNameW(path);
    wcscpy_s(name, name_count, base);
    extension = PathFindExtensionW(name);
    if (extension && _wcsicmp(extension, L".exe") == 0) *extension = L'\0';
}

static bool process_target_is_path(const wchar_t *target) {
    return target && !PathIsRelativeW(target) &&
           (wcschr(target, L'\\') != NULL || wcschr(target, L'/') != NULL);
}

static void normalize_process_target(const wchar_t *target, wchar_t *normalized,
                                     size_t normalized_count) {
    wchar_t unquoted[MAX_PATH];
    const wchar_t *start = target ? target : L"";
    const wchar_t *end;
    size_t length;
    while (*start && iswspace(*start)) start++;
    if (*start == L'"') {
        start++;
        end = wcschr(start, L'"');
        if (!end) end = start + wcslen(start);
    } else {
        end = start + wcslen(start);
        while (end > start && iswspace(end[-1])) end--;
    }
    length = (size_t)(end - start);
    if (length >= ARRAY_COUNT(unquoted)) length = ARRAY_COUNT(unquoted) - 1;
    wmemcpy(unquoted, start, length);
    unquoted[length] = L'\0';
    if (process_target_is_path(unquoted)) {
        DWORD copied = GetFullPathNameW(unquoted, (DWORD)normalized_count, normalized, NULL);
        if (copied == 0 || copied >= normalized_count) {
            wcsncpy_s(normalized, normalized_count, unquoted, _TRUNCATE);
        }
    } else {
        process_target_name(unquoted, normalized, normalized_count);
    }
}

static bool process_matches_target(const PROCESSENTRY32W *process, HANDLE handle,
                                   const wchar_t *normalized_target) {
    if (process_target_is_path(normalized_target)) {
        wchar_t image_path[MAX_PATH];
        DWORD image_count = ARRAY_COUNT(image_path);
        return handle && QueryFullProcessImageNameW(handle, 0, image_path, &image_count) &&
               _wcsicmp(image_path, normalized_target) == 0;
    }
    {
        wchar_t name[MAX_PATH];
        process_target_name(process->szExeFile, name, ARRAY_COUNT(name));
        return _wcsicmp(name, normalized_target) == 0;
    }
}

static ProcessState *find_process_state(AppState *app, const wchar_t *target, bool create) {
    int i;
    wchar_t normalized[MAX_PATH];
    ProcessState *state;
    normalize_process_target(target, normalized, ARRAY_COUNT(normalized));
    if (!app || !normalized[0]) return NULL;
    for (i = 0; i < app->process_count; ++i) {
        if (app->processes[i].target && _wcsicmp(app->processes[i].target, normalized) == 0) {
            return &app->processes[i];
        }
    }
    if (!create) return NULL;
    if (app->process_count == app->process_capacity) {
        int capacity = app->process_capacity == 0 ? 4 : app->process_capacity * 2;
        ProcessState *states = (ProcessState *)realloc(app->processes,
                                                       (size_t)capacity * sizeof(ProcessState));
        if (!states) return NULL;
        app->processes = states;
        app->process_capacity = capacity;
    }
    state = &app->processes[app->process_count];
    memset(state, 0, sizeof(*state));
    state->target = wcsdup_local(normalized);
    if (!state->target) return NULL;
    app->process_count++;
    return state;
}

static void sample_process_state(AppState *app, ProcessState *state) {
    HANDLE snapshot;
    PROCESSENTRY32W process;
    ULONGLONG process_time = 0;
    ULONGLONG working_set = 0;
    ULONGLONG now = GetTickCount64();
    DWORD count = 0;
    DWORD pid = 0;
    if (!app || !state || !state->target || !state->target[0]) return;
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        memset(&process, 0, sizeof(process));
        process.dwSize = sizeof(process);
        if (Process32FirstW(snapshot, &process)) {
            do {
                HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
                                            FALSE, process.th32ProcessID);
                if (!handle) {
                    handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                         FALSE, process.th32ProcessID);
                }
                if (process_matches_target(&process, handle, state->target)) {
                    if (pid == 0) pid = process.th32ProcessID;
                    count++;
                    if (handle) {
                        FILETIME created, exited, kernel, user;
                        PROCESS_MEMORY_COUNTERS memory;
                        if (GetProcessTimes(handle, &created, &exited, &kernel, &user)) {
                            process_time += filetime_value(kernel) + filetime_value(user);
                        }
                        memset(&memory, 0, sizeof(memory));
                        if (GetProcessMemoryInfo(handle, &memory, sizeof(memory))) {
                            working_set += memory.WorkingSetSize;
                        }
                        CloseHandle(handle);
                        handle = NULL;
                    }
                }
                if (handle) CloseHandle(handle);
            } while (Process32NextW(snapshot, &process));
        }
        CloseHandle(snapshot);
    }
    if (count > 0 && state->cpu_ready && now > state->previous_sample_tick &&
        process_time >= state->previous_process_time && app->monitor.logical_processors > 0) {
        double elapsed_100ns = (double)(now - state->previous_sample_tick) * 10000.0;
        state->cpu_percent = 100.0 * (double)(process_time - state->previous_process_time) /
                             (elapsed_100ns * app->monitor.logical_processors);
        if (state->cpu_percent > 100.0) state->cpu_percent = 100.0;
    } else {
        state->cpu_percent = 0.0;
    }
    state->running = count > 0;
    state->pid = pid;
    state->process_count = count;
    state->working_set = working_set;
    state->previous_process_time = process_time;
    state->previous_sample_tick = now;
    state->cpu_ready = count > 0;
    if (state->history_count == MONITOR_HISTORY) {
        memmove(state->cpu_history, state->cpu_history + 1,
                sizeof(state->cpu_history) - sizeof(state->cpu_history[0]));
        memmove(state->memory_history, state->memory_history + 1,
                sizeof(state->memory_history) - sizeof(state->memory_history[0]));
        state->cpu_history[MONITOR_HISTORY - 1] = state->cpu_percent;
        state->memory_history[MONITOR_HISTORY - 1] = (double)working_set / (1024.0 * 1024.0);
    } else {
        state->cpu_history[state->history_count] = state->cpu_percent;
        state->memory_history[state->history_count] = (double)working_set / (1024.0 * 1024.0);
        state->history_count++;
    }
}

static void sample_process_states(AppState *app) {
    int i;
    if (!app) return;
    {
        int state_index = 0;
        while (state_index < app->process_count) {
            bool referenced = false;
            int entry_index;
            for (entry_index = 0; entry_index < app->entries.count; ++entry_index) {
                const Entry *entry = &app->entries.items[entry_index];
                wchar_t normalized[MAX_PATH];
                if (!entry->card_type ||
                    (_wcsicmp(entry->card_type, L"process") != 0 &&
                     _wcsicmp(entry->card_type, L"toggle-process") != 0)) continue;
                normalize_process_target(entry->command, normalized, ARRAY_COUNT(normalized));
                if (_wcsicmp(normalized, app->processes[state_index].target) == 0) {
                    referenced = true;
                    break;
                }
            }
            if (referenced) {
                state_index++;
                continue;
            }
            free(app->processes[state_index].target);
            app->process_count--;
            if (state_index < app->process_count) {
                memmove(&app->processes[state_index], &app->processes[state_index + 1],
                        (size_t)(app->process_count - state_index) * sizeof(ProcessState));
            }
            memset(&app->processes[app->process_count], 0, sizeof(ProcessState));
        }
    }
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        if (entry->card_type && (_wcsicmp(entry->card_type, L"process") == 0 ||
                                 _wcsicmp(entry->card_type, L"toggle-process") == 0)) {
            find_process_state(app, entry->command, true);
        }
    }
    for (i = 0; i < app->process_count; ++i) sample_process_state(app, &app->processes[i]);
}

static void free_process_states(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->process_count; ++i) free(app->processes[i].target);
    free(app->processes);
    app->processes = NULL;
    app->process_count = 0;
    app->process_capacity = 0;
}

static LiveCardState *find_live_card_state(AppState *app, const wchar_t *type,
                                           const wchar_t *target, bool create) {
    int i;
    LiveCardState *state;
    if (!app || !card_type_is_live(type)) return NULL;
    if (!target) target = L"";
    for (i = 0; i < app->live_card_count; ++i) {
        state = &app->live_cards[i];
        if (_wcsicmp(state->type, type) == 0 && _wcsicmp(state->target, target) == 0) return state;
    }
    if (!create) return NULL;
    if (app->live_card_count == app->live_card_capacity) {
        int capacity = app->live_card_capacity == 0 ? 8 : app->live_card_capacity * 2;
        LiveCardState *states = (LiveCardState *)realloc(app->live_cards,
                                                         (size_t)capacity * sizeof(LiveCardState));
        if (!states) return NULL;
        app->live_cards = states;
        app->live_card_capacity = capacity;
    }
    state = &app->live_cards[app->live_card_count];
    memset(state, 0, sizeof(*state));
    state->type = wcsdup_local(type);
    state->target = wcsdup_local(target);
    if (!state->type || !state->target) {
        free(state->type);
        free(state->target);
        memset(state, 0, sizeof(*state));
        return NULL;
    }
    wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Waiting for update...");
    app->live_card_count++;
    return state;
}

static void sample_battery_card(LiveCardState *state) {
    SYSTEM_POWER_STATUS power;
    memset(&power, 0, sizeof(power));
    state->ready = true;
    if (!GetSystemPowerStatus(&power)) {
        state->ok = false;
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Battery unavailable");
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail), L"Windows could not read power status");
        return;
    }
    if (power.BatteryFlag == 128) {
        state->ok = false;
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"No battery detected");
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail),
                  power.ACLineStatus == 1 ? L"Connected to mains power" : L"Desktop or battery not present");
        return;
    }
    state->ok = true;
    if (power.BatteryLifePercent == 255) {
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Battery level unknown");
    } else {
        swprintf_s(state->value, ARRAY_COUNT(state->value), L"%u%%  \x00B7  %ls",
                   (unsigned)power.BatteryLifePercent,
                   power.ACLineStatus == 1 ? L"plugged in" : L"on battery");
    }
    if (power.BatteryLifeTime != (DWORD)-1 && power.ACLineStatus != 1) {
        swprintf_s(state->detail, ARRAY_COUNT(state->detail), L"Estimated %luh %lum remaining",
                   (unsigned long)(power.BatteryLifeTime / 3600),
                   (unsigned long)((power.BatteryLifeTime / 60) % 60));
    } else {
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail),
                  power.ACLineStatus == 1 ? L"Charging or fully charged" : L"Runtime estimate unavailable");
    }
}

static void copy_wifi_ssid(const DOT11_SSID *ssid, wchar_t *out, size_t out_count) {
    int needed;
    if (!ssid || ssid->uSSIDLength == 0) {
        wcscpy_s(out, out_count, L"Unknown network");
        return;
    }
    needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)ssid->ucSSID,
                                 (int)ssid->uSSIDLength, out, (int)out_count - 1);
    if (needed <= 0) {
        needed = MultiByteToWideChar(CP_ACP, 0, (const char *)ssid->ucSSID,
                                     (int)ssid->uSSIDLength, out, (int)out_count - 1);
    }
    if (needed < 0) needed = 0;
    out[needed] = L'\0';
}

static void sample_wifi_card(LiveCardState *state) {
    HANDLE client = NULL;
    DWORD negotiated = 0;
    PWLAN_INTERFACE_INFO_LIST interfaces = NULL;
    DWORD i;
    state->ready = true;
    state->ok = false;
    wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Wi-Fi disconnected");
    wcscpy_s(state->detail, ARRAY_COUNT(state->detail), L"No connected wireless interface");
    if (WlanOpenHandle(2, NULL, &negotiated, &client) != ERROR_SUCCESS) return;
    if (WlanEnumInterfaces(client, NULL, &interfaces) != ERROR_SUCCESS) goto cleanup;
    for (i = 0; i < interfaces->dwNumberOfItems; ++i) {
        WLAN_INTERFACE_INFO *info = &interfaces->InterfaceInfo[i];
        WLAN_CONNECTION_ATTRIBUTES *connection = NULL;
        DWORD size = 0;
        WLAN_OPCODE_VALUE_TYPE opcode;
        wchar_t ssid[DOT11_SSID_MAX_LENGTH + 1];
        if (info->isState != wlan_interface_state_connected) continue;
        if (WlanQueryInterface(client, &info->InterfaceGuid, wlan_intf_opcode_current_connection,
                               NULL, &size, (PVOID *)&connection, &opcode) != ERROR_SUCCESS) continue;
        copy_wifi_ssid(&connection->wlanAssociationAttributes.dot11Ssid, ssid, ARRAY_COUNT(ssid));
        swprintf_s(state->value, ARRAY_COUNT(state->value), L"%ls  \x00B7  %lu%% signal",
                   ssid, (unsigned long)connection->wlanAssociationAttributes.wlanSignalQuality);
        swprintf_s(state->detail, ARRAY_COUNT(state->detail), L"Receive %.1f  \x00B7  transmit %.1f Mbps",
                   connection->wlanAssociationAttributes.ulRxRate / 1000.0,
                   connection->wlanAssociationAttributes.ulTxRate / 1000.0);
        state->ok = true;
        WlanFreeMemory(connection);
        break;
    }
cleanup:
    if (interfaces) WlanFreeMemory(interfaces);
    WlanCloseHandle(client, NULL);
}

static void run_storage_check(LiveCardResult *result) {
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    ULARGE_INTEGER free_total;
    const wchar_t *path = result->target[0] ? result->target : L"C:\\";
    if (!GetDiskFreeSpaceExW(path, &available, &total, &free_total) || total.QuadPart == 0) {
        result->ok = false;
        wcscpy_s(result->value, ARRAY_COUNT(result->value), L"Storage unavailable");
        swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Could not read %ls", path);
        return;
    }
    result->ok = true;
    swprintf_s(result->value, ARRAY_COUNT(result->value), L"%.1f GB free  \x00B7  %.0f%% used",
               free_total.QuadPart / (1024.0 * 1024.0 * 1024.0),
               100.0 * (double)(total.QuadPart - free_total.QuadPart) / (double)total.QuadPart);
    swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls  \x00B7  %.1f GB total",
               path, total.QuadPart / (1024.0 * 1024.0 * 1024.0));
}

static void run_ping_check(LiveCardResult *result) {
    WSADATA wsa;
    ADDRINFOW hints;
    PADDRINFOW addresses = NULL;
    HANDLE icmp = INVALID_HANDLE_VALUE;
    unsigned char reply[sizeof(ICMP_ECHO_REPLY) + 64];
    static const char payload[] = "LaunchBox";
    DWORD replies;
    const wchar_t *target = result->target[0] ? result->target : L"1.1.1.1";
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) goto failed;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    if (GetAddrInfoW(target, NULL, &hints, &addresses) != 0 || !addresses) goto cleanup;
    icmp = IcmpCreateFile();
    if (icmp == INVALID_HANDLE_VALUE) goto cleanup;
    memset(reply, 0, sizeof(reply));
    replies = IcmpSendEcho(icmp, ((struct sockaddr_in *)addresses->ai_addr)->sin_addr.S_un.S_addr,
                           (LPVOID)payload, (WORD)(sizeof(payload) - 1), NULL,
                           reply, sizeof(reply), 1200);
    if (replies > 0) {
        PICMP_ECHO_REPLY echo = (PICMP_ECHO_REPLY)reply;
        if (echo->Status == IP_SUCCESS) {
            result->ok = true;
            swprintf_s(result->value, ARRAY_COUNT(result->value), L"Online  \x00B7  %lums",
                       (unsigned long)echo->RoundTripTime);
            swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Ping reply from %ls", target);
        } else {
            result->ok = false;
            wcscpy_s(result->value, ARRAY_COUNT(result->value), L"No ping reply");
            swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls returned ICMP status %lu",
                       target, (unsigned long)echo->Status);
        }
    } else {
        wcscpy_s(result->value, ARRAY_COUNT(result->value), L"No ping reply");
        swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls did not respond", target);
    }
cleanup:
    if (icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(icmp);
    if (addresses) FreeAddrInfoW(addresses);
    WSACleanup();
    if (result->value[0]) return;
failed:
    wcscpy_s(result->value, ARRAY_COUNT(result->value), L"Ping unavailable");
    swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Could not resolve or ping %ls", target);
}

static DWORD WINAPI live_card_thread_proc(LPVOID parameter) {
    LiveCardRequest *request = (LiveCardRequest *)parameter;
    LiveCardResult *result = request->result;
    result->type = request->type;
    result->target = request->target;
    request->type = NULL;
    request->target = NULL;
    if (_wcsicmp(result->type, L"ping") == 0) run_ping_check(result);
    else run_storage_check(result);
    if (!PostMessageW(request->hwnd, WM_APP_LIVE_CARD_UPDATED, 0, (LPARAM)result)) {
        free(result->type);
        free(result->target);
        free(result);
    }
    free(request->type);
    free(request->target);
    free(request);
    return 0;
}

static void start_live_card_fetch(AppState *app, LiveCardState *state) {
    LiveCardRequest *request;
    LiveCardResult *result;
    HANDLE thread;
    if (!app || !app->hwnd || !state || state->fetching) return;
    request = (LiveCardRequest *)calloc(1, sizeof(LiveCardRequest));
    if (!request) return;
    result = (LiveCardResult *)calloc(1, sizeof(LiveCardResult));
    if (!result) {
        free(request);
        return;
    }
    request->hwnd = app->hwnd;
    request->result = result;
    result->request_generation = ++app->next_request_generation;
    state->request_generation = result->request_generation;
    request->type = wcsdup_local(state->type);
    request->target = wcsdup_local(state->target);
    if (!request->type || !request->target) {
        free(result);
        free(request->type);
        free(request->target);
        free(request);
        return;
    }
    state->fetching = true;
    thread = CreateThread(NULL, 0, live_card_thread_proc, request, 0, NULL);
    if (!thread) {
        state->fetching = false;
        free(result);
        free(request->type);
        free(request->target);
        free(request);
        return;
    }
    CloseHandle(thread);
}

static bool live_card_state_is_referenced(const AppState *app, const LiveCardState *state) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        const wchar_t *target = entry->command ? entry->command : L"";
        if (entry->card_type && _wcsicmp(entry->card_type, state->type) == 0 &&
            _wcsicmp(target, state->target) == 0) return true;
    }
    return false;
}

static void prune_live_card_states(AppState *app) {
    int i = 0;
    while (i < app->live_card_count) {
        LiveCardState *state = &app->live_cards[i];
        if (live_card_state_is_referenced(app, state)) {
            i++;
            continue;
        }
        free(state->type);
        free(state->target);
        app->live_card_count--;
        if (i < app->live_card_count) {
            memmove(state, state + 1,
                    (size_t)(app->live_card_count - i) * sizeof(LiveCardState));
        }
        memset(&app->live_cards[app->live_card_count], 0, sizeof(LiveCardState));
    }
}

static void sample_live_card_states(AppState *app) {
    int i;
    if (!app) return;
    prune_live_card_states(app);
    for (i = 0; i < app->entries.count; ++i) {
        const Entry *entry = &app->entries.items[i];
        if (card_type_is_live(entry->card_type)) {
            find_live_card_state(app, entry->card_type, entry->command, true);
        }
    }
    for (i = 0; i < app->live_card_count; ++i) {
        LiveCardState *state = &app->live_cards[i];
        if (_wcsicmp(state->type, L"ping") == 0 || _wcsicmp(state->type, L"storage") == 0) {
            int refresh_cycles = _wcsicmp(state->type, L"ping") == 0
                ? PING_REFRESH_CYCLES
                : STORAGE_REFRESH_CYCLES;
            if (!state->fetching && !state->ready) {
                state->cycles_since_refresh = 0;
                start_live_card_fetch(app, state);
            } else if (state->ready && !state->fetching) {
                state->cycles_since_refresh++;
                if (state->cycles_since_refresh >= refresh_cycles) {
                    state->cycles_since_refresh = 0;
                    start_live_card_fetch(app, state);
                }
            }
        } else if (_wcsicmp(state->type, L"battery") == 0) {
            sample_battery_card(state);
        } else if (_wcsicmp(state->type, L"wifi") == 0) {
            sample_wifi_card(state);
        }
    }
}

static void free_live_card_states(AppState *app) {
    int i;
    if (!app) return;
    for (i = 0; i < app->live_card_count; ++i) {
        free(app->live_cards[i].type);
        free(app->live_cards[i].target);
    }
    free(app->live_cards);
    app->live_cards = NULL;
    app->live_card_count = 0;
    app->live_card_capacity = 0;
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

static bool app_has_monitor_cards(const AppState *app) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        if (entry_is_monitor(&app->entries.items[i]) || entry_is_process(&app->entries.items[i]) ||
            entry_is_live_card(&app->entries.items[i]) ||
            entry_is_toggle_process(&app->entries.items[i])) return true;
    }
    return false;
}

static void invalidate_visible_monitor_cards(AppState *app) {
    int i;
    for (i = 0; i < app->entries.count; ++i) {
        int category_index;
        RECT rect;
        if (!entry_is_monitor(&app->entries.items[i]) && !entry_is_process(&app->entries.items[i]) &&
            !entry_is_live_card(&app->entries.items[i]) &&
            !entry_is_toggle_process(&app->entries.items[i])) continue;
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
    initialize_rss_states(app);
    start_all_rss_fetches(app);
    prune_website_states(app);
    start_all_website_fetches(app);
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
        WebsiteState *website = find_website_state(app, entry->command, false);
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
        RssState *rss = is_rss ? find_rss_state(app, entry->rss_url) : NULL;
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

/* Like hit_test_category, but covers a category's whole body (its header plus
   the card grid beneath it, down to the next category's header) rather than
   just the header bar, so a card can be dropped anywhere within a category. */
static int hit_test_category_zone(const AppState *app, int x, int y) {
    int i;
    (void)x;
    if (y < HEADER_H || y >= HEADER_H + app->scroll_h) return -1;
    y = y - HEADER_H + app->scroll_y;
    for (i = 0; i < app->category_count; ++i) {
        int top = app->categories[i].rect.top;
        int bottom = (i + 1 < app->category_count) ? app->categories[i + 1].rect.top : app->grid_content_h;
        if (y >= top && y < bottom) return i;
    }
    return -1;
}

/* Finds the card in the given category whose center is closest to the point
   (in content-space, i.e. matching CardVisual.rect), and reports whether the
   point sits past that card in reading order (so the drop should insert
   after it) or before it. Used to make a dropped card land as close as
   possible to where the mouse actually released, rather than snapping to
   whichever single card the cursor happens to be directly over. */
static int find_nearest_card_in_category(const AppState *app, const wchar_t *category_name, int exclude_index,
                                         int content_x, int content_y, bool *out_insert_after) {
    int i;
    int best = -1;
    long best_dist = -1;
    for (i = 0; i < app->entries.count; ++i) {
        RECT r;
        int cx, cy, card_h;
        long dx, dy, dist;
        if (i == exclude_index) continue;
        if (IsRectEmpty(&app->cards[i].rect)) continue;
        if (wcscmp(entry_category_name(&app->entries.items[i]), category_name) != 0) continue;
        r = app->cards[i].rect;
        cx = (r.left + r.right) / 2;
        cy = (r.top + r.bottom) / 2;
        dx = content_x - cx;
        dy = content_y - cy;
        dist = dx * dx + dy * dy;
        if (best < 0 || dist < best_dist) {
            best = i;
            best_dist = dist;
            card_h = r.bottom - r.top;
            if (out_insert_after) {
                *out_insert_after = (labs(dy) > card_h / 2) ? (dy > 0) : (dx > 0);
            }
        }
    }
    return best;
}

static void update_card_drag_target(AppState *app, int x, int y) {
    int target;
    int target_card = -1;
    bool insert_after = false;
    int hit_y = clamp_i(y, HEADER_H, HEADER_H + app->scroll_h - 1);
    target = hit_test_category_zone(app, x, hit_y);
    if (target >= 0) {
        int content_y = hit_y - HEADER_H + app->scroll_y;
        target_card = find_nearest_card_in_category(app, app->categories[target].name,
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

/* ── Batch-to-PowerShell conversion ──────────────────────────────────────── */
/*
 * Converts a bounded subset of batch syntax to equivalent PowerShell so a
 * dropped .bat becomes a "script" entry backed by a converted .ps1 file in
 * the scripts folder (like a dropped .ps1). This is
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
        BatBlock *grown = (BatBlock *)realloc(
            blocks, (size_t)(block_count + 1) * sizeof(BatBlock));
        if (!grown) {
            free(blocks);
            return false;
        }
        blocks = grown;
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

    if (!convert_batch_to_powershell((const wchar_t **)src_lines, src_count, &ps_lines, &ps_count)) {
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
            HANDLE query_handle = process_target_is_path(target)
                ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process.th32ProcessID)
                : NULL;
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
                state->ready = false;
                wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Checking host...");
                start_live_card_fetch(app, state);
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
        RssState *rss = find_rss_state(app, entry->rss_url);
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
            start_rss_fetch(app, rss);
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
        case WM_MOUSEMOVE: {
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
            if (wParam == DRAG_SCROLL_TIMER_ID) {
                if (!app->card_dragging && !app->category_dragging) {
                    KillTimer(hwnd, DRAG_SCROLL_TIMER_ID);
                } else if (auto_scroll_active_drag(app)) {
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (wParam == RSS_CYCLE_TIMER_ID) {
                int i;
                for (i = 0; i < app->rss_feed_count; ++i) {
                    RssState *rss = &app->rss_feeds[i];
                    if (rss->count > 0) rss->current = (rss->current + 1) % rss->count;
                    rss->cycles_since_refresh++;
                    if (rss->cycles_since_refresh >= RSS_REFRESH_CYCLES) {
                        rss->cycles_since_refresh = 0;
                        start_rss_fetch(app, rss);
                    }
                }
                for (i = 0; i < app->website_count; ++i) {
                    WebsiteState *website = &app->websites[i];
                    website->cycles_since_refresh++;
                    if (website->cycles_since_refresh >= WEBSITE_REFRESH_CYCLES) {
                        website->cycles_since_refresh = 0;
                        start_website_fetch(app, website);
                    }
                }
                start_all_website_fetches(app);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wParam == MONITOR_TIMER_ID) {
                if (app_has_monitor_cards(app)) {
                    sample_monitor_state(app);
                    sample_process_states(app);
                    sample_live_card_states(app);
                    invalidate_visible_monitor_cards(app);
                }
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        case WM_APP_RSS_UPDATED: {
            RssFetchResult *result = (RssFetchResult *)lParam;
            RssState *rss = result ? find_rss_state(app, result->url) : NULL;
            if (rss && rss->request_generation == result->request_generation) {
                rss->fetching = false;
                if (result->count > 0) {
                    int i;
                    clear_rss_articles(rss);
                    for (i = 0; i < result->count; ++i) {
                        rss->titles[i] = result->titles[i];
                        rss->links[i] = result->links[i];
                        result->titles[i] = NULL;
                        result->links[i] = NULL;
                    }
                    rss->count = result->count;
                    rss->current = 0;
                    rss->status[0] = L'\0';
                } else if (rss->count == 0) {
                    wcscpy_s(rss->status, ARRAY_COUNT(rss->status),
                              result->error[0] ? result->error : L"Unable to update the news feed");
                }
                rss->cycles_since_refresh = 0;
            }
            free_rss_result(result);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_WEBSITE_UPDATED: {
            WebsiteResult *result = (WebsiteResult *)lParam;
            WebsiteState *website = result ? find_website_state(app, result->url, false) : NULL;
            if (website && website->request_generation == result->request_generation) {
                website->fetching = false;
                website->checked = true;
                website->online = result->online;
                website->status_code = result->status_code;
                website->response_ms = result->response_ms;
                website->cycles_since_refresh = 0;
                if (result->online) {
                    wcscpy_s(website->status, ARRAY_COUNT(website->status), L"Online");
                } else {
                    wcscpy_s(website->status, ARRAY_COUNT(website->status),
                              result->error[0] ? result->error : L"Offline");
                }
            }
            free_website_result(result);
            InvalidateRect(hwnd, NULL, FALSE);
        } return 0;
        case WM_APP_LIVE_CARD_UPDATED: {
            LiveCardResult *result = (LiveCardResult *)lParam;
            LiveCardState *state = result ? find_live_card_state(app, result->type, result->target, false) : NULL;
            if (state && state->request_generation == result->request_generation) {
                state->fetching = false;
                state->ready = true;
                state->ok = result->ok;
                state->cycles_since_refresh = 0;
                wcscpy_s(state->value, ARRAY_COUNT(state->value), result->value);
                wcscpy_s(state->detail, ARRAY_COUNT(state->detail), result->detail);
            }
            if (result) {
                free(result->type);
                free(result->target);
                free(result);
            }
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
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        case WM_CHAR:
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
            free_rss_states(app);
            free_website_states(app);
            free_process_states(app);
            free_live_card_states(app);
            cleanup_monitor_state(app);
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

static void build_scripts_dir_path(wchar_t *path, size_t count, const wchar_t *config_path) {
    wchar_t dir[MAX_PATH];
    wcscpy_s(dir, ARRAY_COUNT(dir), config_path);
    PathRemoveFileSpecW(dir);
    swprintf(path, count, L"%ls\\scripts", dir);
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
    initialize_rss_states(&g_app);
    initialize_monitor_state(&g_app);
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

    if (!create_category_combo(&g_app, instance)) {
        show_error_box(L"LaunchBox Error", L"Failed to create the category list.");
        DestroyWindow(g_app.hwnd);
        return 1;
    }

    SetTimer(g_app.hwnd, RSS_CYCLE_TIMER_ID, RSS_CYCLE_MS, NULL);
    SetTimer(g_app.hwnd, MONITOR_TIMER_ID, MONITOR_SAMPLE_MS, NULL);
    sample_live_card_states(&g_app);
    start_all_rss_fetches(&g_app);
    start_all_website_fetches(&g_app);

    update_window_size_and_position(&g_app);
    ShowWindow(g_app.hwnd, show_cmd ? show_cmd : SW_SHOWNORMAL);
    UpdateWindow(g_app.hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
