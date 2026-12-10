#include "icon_cache.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

struct IconCacheItem {
    wchar_t *key;
    HICON icon;
};

static wchar_t *duplicate_key(const wchar_t *source) {
    size_t length = wcslen(source);
    wchar_t *copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, source, (length + 1) * sizeof(wchar_t));
    return copy;
}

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

    key_copy = duplicate_key(key);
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
