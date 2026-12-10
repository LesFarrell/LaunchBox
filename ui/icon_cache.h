#ifndef LAUNCHER_UI_ICON_CACHE_H
#define LAUNCHER_UI_ICON_CACHE_H

#include <stdbool.h>
#include <windows.h>

typedef struct IconCacheItem IconCacheItem;

typedef struct {
    IconCacheItem *items;
    int count;
    int capacity;
} IconCache;

bool icon_cache_find(const IconCache *cache, const wchar_t *key, HICON *out_icon);
bool icon_cache_store(IconCache *cache, const wchar_t *key, HICON icon);
void icon_cache_cleanup(IconCache *cache);

#endif
