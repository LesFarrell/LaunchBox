#include "web_status_runtime.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        failures++; \
    } \
} while (0)

static void test_sync_deduplicates_and_prunes_states(void) {
    Entry initial_items[3];
    Entry updated_items[2];
    EntryList entries;
    WebStatusRuntime runtime;

    memset(initial_items, 0, sizeof(initial_items));
    initial_items[0].rss_url = L"https://example.test/feed";
    initial_items[1].rss_url = L"https://example.test/feed";
    initial_items[2].card_type = L"website";
    initial_items[2].command = L"https://example.test";
    entries.items = initial_items;
    entries.count = 3;
    entries.capacity = 3;

    web_status_runtime_init(&runtime, NULL, 0, 0);
    web_status_runtime_sync(&runtime, &entries);
    CHECK(runtime.rss_feed_count == 1);
    CHECK(runtime.website_count == 1);
    CHECK(web_status_runtime_find_rss(&runtime, L"https://example.test/feed") != NULL);
    CHECK(web_status_runtime_find_website(&runtime, L"HTTPS://EXAMPLE.TEST") != NULL);

    memset(updated_items, 0, sizeof(updated_items));
    updated_items[0].rss_url = L"https://example.test/other-feed";
    updated_items[1].card_type = L"website";
    updated_items[1].command = L"https://status.example.test";
    entries.items = updated_items;
    entries.count = 2;
    entries.capacity = 2;
    web_status_runtime_sync(&runtime, &entries);

    CHECK(runtime.rss_feed_count == 1);
    CHECK(runtime.website_count == 1);
    CHECK(web_status_runtime_find_rss(&runtime, L"https://example.test/feed") == NULL);
    CHECK(web_status_runtime_find_rss(&runtime, L"https://example.test/other-feed") != NULL);
    CHECK(web_status_runtime_find_website(&runtime, L"https://example.test") == NULL);
    CHECK(web_status_runtime_find_website(&runtime, L"https://status.example.test") != NULL);
    web_status_runtime_cleanup(&runtime);
}

static void test_tick_rotates_feed_articles(void) {
    Entry item;
    EntryList entries;
    WebStatusRuntime runtime;
    RssState *rss;

    memset(&item, 0, sizeof(item));
    item.rss_url = L"https://example.test/feed";
    entries.items = &item;
    entries.count = 1;
    entries.capacity = 1;
    web_status_runtime_init(&runtime, NULL, 0, 0);
    web_status_runtime_sync(&runtime, &entries);
    rss = web_status_runtime_find_rss(&runtime, item.rss_url);
    CHECK(rss != NULL);
    if (rss) {
        rss->count = 3;
        rss->current = 2;
        web_status_runtime_tick(&runtime, &entries, 120, 1);
        CHECK(rss->current == 0);
        CHECK(rss->cycles_since_refresh == 1);
    }
    web_status_runtime_cleanup(&runtime);
}

int main(void) {
    test_sync_deduplicates_and_prunes_states();
    test_tick_rotates_feed_articles();
    if (failures) {
        fprintf(stderr, "%d web status runtime test(s) failed\n", failures);
        return 1;
    }
    puts("Web status runtime tests passed");
    return 0;
}
