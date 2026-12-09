#include "web_status_runtime.h"

#include "feed_parser.h"
#include "web_client.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "user32.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    wchar_t *url;
    wchar_t *titles[RSS_MAX_ITEMS];
    wchar_t *links[RSS_MAX_ITEMS];
    int count;
    ULONGLONG request_generation;
    wchar_t error[160];
} RssFetchResult;

typedef struct {
    HWND owner;
    UINT message;
    wchar_t *url;
    RssFetchResult *result;
} RssFetchRequest;

typedef struct {
    wchar_t *url;
    bool online;
    DWORD status_code;
    ULONGLONG response_ms;
    ULONGLONG request_generation;
    wchar_t error[160];
} WebsiteResult;

typedef struct {
    HWND owner;
    UINT message;
    wchar_t *url;
    WebsiteResult *result;
} WebsiteRequest;

static wchar_t *duplicate_wide_string(const wchar_t *source) {
    size_t length;
    wchar_t *copy;
    if (!source) return NULL;
    length = wcslen(source);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, source, (length + 1) * sizeof(wchar_t));
    return copy;
}

static bool entry_is_website_card(const Entry *entry) {
    return entry && entry->card_type &&
           _wcsicmp(entry->card_type, L"website") == 0;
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

static void free_website_result(WebsiteResult *result) {
    if (!result) return;
    free(result->url);
    free(result);
}

static DWORD WINAPI rss_fetch_thread_proc(LPVOID parameter) {
    RssFetchRequest *request = (RssFetchRequest *)parameter;
    RssFetchResult *result = request->result;
    wchar_t *xml;
    result->url = request->url;
    request->url = NULL;
    xml = web_download_feed_document(result->url, result->error,
                                     ARRAY_COUNT(result->error));
    if (xml) {
        result->count = parse_feed_items(xml, result->titles, result->links,
                                         RSS_MAX_ITEMS);
        if (result->count == 0 && !result->error[0]) {
            wcscpy_s(result->error, ARRAY_COUNT(result->error),
                      L"No news articles were found");
        }
    }
    free(xml);
    if (!PostMessageW(request->owner, request->message, 0, (LPARAM)result)) {
        free_rss_result(result);
    }
    free(request->url);
    free(request);
    return 0;
}

static DWORD WINAPI website_fetch_thread_proc(LPVOID parameter) {
    WebsiteRequest *request = (WebsiteRequest *)parameter;
    WebsiteResult *result = request->result;
    result->url = request->url;
    request->url = NULL;
    result->online = web_probe_website(result->url, &result->status_code,
                                       &result->response_ms, result->error,
                                       ARRAY_COUNT(result->error));
    if (!PostMessageW(request->owner, request->message, 0, (LPARAM)result)) {
        free_website_result(result);
    }
    free(request->url);
    free(request);
    return 0;
}

void web_status_runtime_init(WebStatusRuntime *runtime, HWND owner,
                             UINT rss_updated_message, UINT website_updated_message) {
    if (!runtime) return;
    memset(runtime, 0, sizeof(*runtime));
    runtime->owner = owner;
    runtime->rss_updated_message = rss_updated_message;
    runtime->website_updated_message = website_updated_message;
}

RssState *web_status_runtime_find_rss(WebStatusRuntime *runtime, const wchar_t *url) {
    int i;
    if (!runtime || !url || !url[0]) return NULL;
    for (i = 0; i < runtime->rss_feed_count; ++i) {
        if (runtime->rss_feeds[i].url && wcscmp(runtime->rss_feeds[i].url, url) == 0) {
            return &runtime->rss_feeds[i];
        }
    }
    return NULL;
}

WebsiteState *web_status_runtime_find_website(WebStatusRuntime *runtime,
                                               const wchar_t *url) {
    int i;
    if (!runtime || !url || !url[0]) return NULL;
    for (i = 0; i < runtime->website_count; ++i) {
        if (runtime->websites[i].url &&
            _wcsicmp(runtime->websites[i].url, url) == 0) {
            return &runtime->websites[i];
        }
    }
    return NULL;
}

static WebsiteState *find_or_add_website(WebStatusRuntime *runtime,
                                          const wchar_t *url) {
    WebsiteState *state = web_status_runtime_find_website(runtime, url);
    if (state || !runtime || !url || !url[0]) return state;
    if (runtime->website_count == runtime->website_capacity) {
        int capacity = runtime->website_capacity == 0 ? 4 : runtime->website_capacity * 2;
        WebsiteState *states = (WebsiteState *)realloc(
            runtime->websites, (size_t)capacity * sizeof(WebsiteState));
        if (!states) return NULL;
        runtime->websites = states;
        runtime->website_capacity = capacity;
    }
    state = &runtime->websites[runtime->website_count];
    memset(state, 0, sizeof(*state));
    state->url = duplicate_wide_string(url);
    if (!state->url) return NULL;
    wcscpy_s(state->status, ARRAY_COUNT(state->status), L"Checking website...");
    runtime->website_count++;
    return state;
}

static bool rss_is_referenced(const EntryList *entries, const RssState *rss) {
    int i;
    for (i = 0; i < entries->count; ++i) {
        const wchar_t *url = entries->items[i].rss_url;
        if (url && url[0] && wcscmp(url, rss->url) == 0) return true;
    }
    return false;
}

static bool website_is_referenced(const EntryList *entries,
                                  const WebsiteState *website) {
    int i;
    for (i = 0; i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        if (entry_is_website_card(entry) && entry->command &&
            _wcsicmp(entry->command, website->url) == 0) return true;
    }
    return false;
}

void web_status_runtime_sync(WebStatusRuntime *runtime, const EntryList *entries) {
    int i = 0;
    if (!runtime || !entries) return;
    while (i < runtime->rss_feed_count) {
        if (rss_is_referenced(entries, &runtime->rss_feeds[i])) {
            i++;
        } else {
            free_rss_state(&runtime->rss_feeds[i]);
            runtime->rss_feed_count--;
            if (i < runtime->rss_feed_count) {
                memmove(&runtime->rss_feeds[i], &runtime->rss_feeds[i + 1],
                        (size_t)(runtime->rss_feed_count - i) * sizeof(RssState));
            }
            memset(&runtime->rss_feeds[runtime->rss_feed_count], 0,
                   sizeof(RssState));
        }
    }
    for (i = 0; i < entries->count; ++i) {
        const wchar_t *url = entries->items[i].rss_url;
        RssState *rss;
        if (!url || !url[0] || web_status_runtime_find_rss(runtime, url)) continue;
        if (runtime->rss_feed_count == runtime->rss_feed_capacity) {
            int capacity = runtime->rss_feed_capacity == 0 ? 8 :
                           runtime->rss_feed_capacity * 2;
            RssState *states = (RssState *)realloc(
                runtime->rss_feeds, (size_t)capacity * sizeof(RssState));
            if (!states) break;
            runtime->rss_feeds = states;
            runtime->rss_feed_capacity = capacity;
        }
        rss = &runtime->rss_feeds[runtime->rss_feed_count];
        memset(rss, 0, sizeof(*rss));
        rss->url = duplicate_wide_string(url);
        if (!rss->url) continue;
        wcscpy_s(rss->status, ARRAY_COUNT(rss->status), L"Loading news feed...");
        runtime->rss_feed_count++;
    }

    i = 0;
    while (i < runtime->website_count) {
        if (website_is_referenced(entries, &runtime->websites[i])) {
            i++;
        } else {
            free(runtime->websites[i].url);
            runtime->website_count--;
            if (i < runtime->website_count) {
                memmove(&runtime->websites[i], &runtime->websites[i + 1],
                        (size_t)(runtime->website_count - i) * sizeof(WebsiteState));
            }
            memset(&runtime->websites[runtime->website_count], 0,
                   sizeof(WebsiteState));
        }
    }
    for (i = 0; i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        if (entry_is_website_card(entry)) find_or_add_website(runtime, entry->command);
    }
}

void web_status_runtime_start_rss(WebStatusRuntime *runtime, RssState *rss) {
    RssFetchRequest *request;
    RssFetchResult *result;
    HANDLE thread;
    if (!runtime || !runtime->owner || !rss || !rss->url || rss->fetching) return;
    request = (RssFetchRequest *)calloc(1, sizeof(*request));
    result = (RssFetchResult *)calloc(1, sizeof(*result));
    if (!request || !result) {
        free(request);
        free(result);
        return;
    }
    request->owner = runtime->owner;
    request->message = runtime->rss_updated_message;
    request->result = result;
    result->request_generation = ++runtime->next_request_generation;
    rss->request_generation = result->request_generation;
    request->url = duplicate_wide_string(rss->url);
    if (!request->url) {
        free(result);
        free(request);
        return;
    }
    rss->fetching = true;
    if (rss->count == 0) {
        wcscpy_s(rss->status, ARRAY_COUNT(rss->status), L"Loading news feed...");
    }
    thread = CreateThread(NULL, 0, rss_fetch_thread_proc, request, 0, NULL);
    if (!thread) {
        rss->fetching = false;
        wcscpy_s(rss->status, ARRAY_COUNT(rss->status),
                  L"Unable to start the news update");
        free(result);
        free(request->url);
        free(request);
        return;
    }
    CloseHandle(thread);
}

static void start_website(WebStatusRuntime *runtime, WebsiteState *website) {
    WebsiteRequest *request;
    WebsiteResult *result;
    HANDLE thread;
    if (!runtime || !runtime->owner || !website || !website->url ||
        website->fetching) return;
    request = (WebsiteRequest *)calloc(1, sizeof(*request));
    result = (WebsiteResult *)calloc(1, sizeof(*result));
    if (!request || !result) {
        free(request);
        free(result);
        return;
    }
    request->owner = runtime->owner;
    request->message = runtime->website_updated_message;
    request->result = result;
    result->request_generation = ++runtime->next_request_generation;
    website->request_generation = result->request_generation;
    request->url = duplicate_wide_string(website->url);
    if (!request->url) {
        free(result);
        free(request);
        return;
    }
    website->fetching = true;
    thread = CreateThread(NULL, 0, website_fetch_thread_proc, request, 0, NULL);
    if (!thread) {
        website->fetching = false;
        wcscpy_s(website->status, ARRAY_COUNT(website->status),
                  L"Unable to start website check");
        free(result);
        free(request->url);
        free(request);
        return;
    }
    CloseHandle(thread);
}

void web_status_runtime_start_all(WebStatusRuntime *runtime, const EntryList *entries) {
    int i;
    if (!runtime || !entries) return;
    for (i = 0; i < runtime->rss_feed_count; ++i) {
        RssState *rss = &runtime->rss_feeds[i];
        if (rss->count == 0 && !rss->fetching) web_status_runtime_start_rss(runtime, rss);
    }
    for (i = 0; i < runtime->website_count; ++i) {
        WebsiteState *website = &runtime->websites[i];
        if (!website->checked && !website->fetching) start_website(runtime, website);
    }
}

void web_status_runtime_tick(WebStatusRuntime *runtime, const EntryList *entries,
                             int rss_refresh_cycles, int website_refresh_cycles) {
    int i;
    if (!runtime || !entries) return;
    for (i = 0; i < runtime->rss_feed_count; ++i) {
        RssState *rss = &runtime->rss_feeds[i];
        if (rss->count > 0) rss->current = (rss->current + 1) % rss->count;
        rss->cycles_since_refresh++;
        if (rss->cycles_since_refresh >= rss_refresh_cycles) {
            rss->cycles_since_refresh = 0;
            web_status_runtime_start_rss(runtime, rss);
        }
    }
    for (i = 0; i < runtime->website_count; ++i) {
        WebsiteState *website = &runtime->websites[i];
        website->cycles_since_refresh++;
        if (website->cycles_since_refresh >= website_refresh_cycles) {
            website->cycles_since_refresh = 0;
            start_website(runtime, website);
        }
    }
    web_status_runtime_start_all(runtime, entries);
}

void web_status_runtime_apply_rss_update(WebStatusRuntime *runtime, void *update) {
    RssFetchResult *result = (RssFetchResult *)update;
    RssState *rss = result ? web_status_runtime_find_rss(runtime, result->url) : NULL;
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
                      result->error[0] ? result->error :
                      L"Unable to update the news feed");
        }
        rss->cycles_since_refresh = 0;
    }
    free_rss_result(result);
}

void web_status_runtime_apply_website_update(WebStatusRuntime *runtime, void *update) {
    WebsiteResult *result = (WebsiteResult *)update;
    WebsiteState *website = result ?
        web_status_runtime_find_website(runtime, result->url) : NULL;
    if (website && website->request_generation == result->request_generation) {
        website->fetching = false;
        website->checked = true;
        website->online = result->online;
        website->status_code = result->status_code;
        website->response_ms = result->response_ms;
        website->cycles_since_refresh = 0;
        wcscpy_s(website->status, ARRAY_COUNT(website->status),
                  result->online ? L"Online" :
                  (result->error[0] ? result->error : L"Offline"));
    }
    free_website_result(result);
}

void web_status_runtime_cleanup(WebStatusRuntime *runtime) {
    int i;
    if (!runtime) return;
    for (i = 0; i < runtime->rss_feed_count; ++i) {
        free_rss_state(&runtime->rss_feeds[i]);
    }
    for (i = 0; i < runtime->website_count; ++i) free(runtime->websites[i].url);
    free(runtime->rss_feeds);
    free(runtime->websites);
    memset(runtime, 0, sizeof(*runtime));
}
