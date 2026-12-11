#include "icon_cache.h"
#include "../text/wide_string.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

struct IconCacheItem {
    wchar_t *key;
    HICON icon;
};

bool icon_cache_find(const IconCache *cache, const wchar_t *key, HICON *out_icon) {
    int index;
    for (index = 0; index < cache->count; ++index) {
        if (wcscmp(cache->items[index].key, key) == 0) {
            *out_icon = cache->items[index].icon;
            return true;
        }
    }
    return false;
}

bool icon_cache_store(IconCache *cache, const wchar_t *key, HICON icon) {
    wchar_t *key_copy;

    if (cache->count == cache->capacity) {
        int capacity = cache->capacity == 0 ? 16 : cache->capacity * 2;
        IconCacheItem *items = (IconCacheItem *)realloc(
            cache->items, (size_t)capacity * sizeof(IconCacheItem));
        if (!items) {
            if (icon) DestroyIcon(icon);
            return false;
        }
        cache->items = items;
        cache->capacity = capacity;
    }

    key_copy = wide_string_duplicate(key);
    if (!key_copy) {
        if (icon) DestroyIcon(icon);
        return false;
    }

    cache->items[cache->count].key = key_copy;
    cache->items[cache->count].icon = icon;
    ++cache->count;
    return true;
}

void icon_cache_cleanup(IconCache *cache) {
    int index;
    for (index = 0; index < cache->count; ++index) {
        if (cache->items[index].icon) DestroyIcon(cache->items[index].icon);
        free(cache->items[index].key);
    }
    free(cache->items);
    memset(cache, 0, sizeof(*cache));
}
