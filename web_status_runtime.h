#ifndef LAUNCHER_WEB_STATUS_RUNTIME_H
#define LAUNCHER_WEB_STATUS_RUNTIME_H

#include <stdbool.h>
#include <windows.h>

#include "entry.h"

#define RSS_MAX_ITEMS 20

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
    HWND owner;
    UINT rss_updated_message;
    UINT website_updated_message;
    RssState *rss_feeds;
    int rss_feed_count;
    int rss_feed_capacity;
    WebsiteState *websites;
    int website_count;
    int website_capacity;
    ULONGLONG next_request_generation;
} WebStatusRuntime;

void web_status_runtime_init(WebStatusRuntime *runtime, HWND owner,
                             UINT rss_updated_message, UINT website_updated_message);
void web_status_runtime_sync(WebStatusRuntime *runtime, const EntryList *entries);
RssState *web_status_runtime_find_rss(WebStatusRuntime *runtime, const wchar_t *url);
WebsiteState *web_status_runtime_find_website(WebStatusRuntime *runtime,
                                               const wchar_t *url);
void web_status_runtime_start_rss(WebStatusRuntime *runtime, RssState *rss);
void web_status_runtime_start_all(WebStatusRuntime *runtime, const EntryList *entries);
void web_status_runtime_tick(WebStatusRuntime *runtime, const EntryList *entries,
                             int rss_refresh_cycles, int website_refresh_cycles);
void web_status_runtime_apply_rss_update(WebStatusRuntime *runtime, void *update);
void web_status_runtime_apply_website_update(WebStatusRuntime *runtime, void *update);
void web_status_runtime_cleanup(WebStatusRuntime *runtime);

#endif
