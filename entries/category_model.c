#include "category_model.h"

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static wchar_t *duplicate_name(const wchar_t *name) {
    size_t length = wcslen(name);
    wchar_t *copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, name, (length + 1) * sizeof(wchar_t));
    return copy;
}

int category_model_find(const CategoryVisual *categories, int count,
                        const wchar_t *name) {
    int index;
    if (!name) return -1;
    for (index = 0; index < count; ++index) {
        if (wcscmp(categories[index].name, name) == 0) return index;
    }
    return -1;
}

void category_model_cleanup(CategoryVisual **categories, int *count) {
    int index;
    if (!categories || !count) return;
    for (index = 0; index < *count; ++index) free((*categories)[index].name);
    free(*categories);
    *categories = NULL;
    *count = 0;
}

bool category_model_clone(CategoryVisual **out_categories, int *out_count,
                          const CategoryVisual *categories, int count) {
    CategoryVisual *clone = NULL;
    int cloned_count = 0;
    int index;

    if (!out_categories || !out_count || count < 0 || (count > 0 && !categories)) {
        return false;
    }
    *out_categories = NULL;
    *out_count = 0;
    if (count == 0) return true;

    clone = (CategoryVisual *)calloc((size_t)count, sizeof(CategoryVisual));
    if (!clone) return false;
    for (index = 0; index < count; ++index) {
        clone[index] = categories[index];
        clone[index].name = duplicate_name(categories[index].name);
        if (!clone[index].name) {
            category_model_cleanup(&clone, &cloned_count);
            return false;
        }
        ++cloned_count;
    }
    *out_categories = clone;
    *out_count = cloned_count;
    return true;
}

static bool reorder_like_existing(const CategoryVisual *existing, int existing_count,
                                  CategoryVisual *categories, int count) {
    CategoryVisual *ordered;
    bool *used;
    int output = 0;
    int index;

    if (!existing || existing_count <= 0 || count <= 1) return true;
    ordered = (CategoryVisual *)calloc((size_t)count, sizeof(CategoryVisual));
    used = (bool *)calloc((size_t)count, sizeof(bool));
    if (!ordered || !used) {
        free(ordered);
        free(used);
        return false;
    }
    for (index = 0; index < existing_count; ++index) {
        int candidate;
        for (candidate = 0; candidate < count; ++candidate) {
            if (used[candidate] ||
                wcscmp(existing[index].name, categories[candidate].name) != 0) continue;
            ordered[output++] = categories[candidate];
            used[candidate] = true;
            break;
        }
    }
    for (index = 0; index < count; ++index) {
        if (!used[index]) ordered[output++] = categories[index];
    }
    memcpy(categories, ordered, (size_t)count * sizeof(CategoryVisual));
    free(ordered);
    free(used);
    return true;
}

bool category_model_sync(CategoryVisual **categories, int *count,
                         const EntryList *entries) {
    CategoryVisual *updated = NULL;
    int updated_count = 0;
    int entry_index;

    if (!categories || !count || !entries) return false;
    for (entry_index = 0; entry_index < entries->count; ++entry_index) {
        const wchar_t *name = entry_category_name(&entries->items[entry_index]);
        CategoryVisual category = {0};
        CategoryVisual *grown;
        int old_index;

        if (category_model_find(updated, updated_count, name) >= 0) continue;
        old_index = category_model_find(*categories, *count, name);
        category.name = duplicate_name(name);
        if (!category.name) goto fail;
        if (old_index >= 0) {
            category.collapsed = (*categories)[old_index].collapsed;
            category.has_color = (*categories)[old_index].has_color;
            category.color = (*categories)[old_index].color;
        }
        grown = (CategoryVisual *)realloc(
            updated, (size_t)(updated_count + 1) * sizeof(CategoryVisual));
        if (!grown) {
            free(category.name);
            goto fail;
        }
        updated = grown;
        updated[updated_count++] = category;
    }

    if (!reorder_like_existing(*categories, *count, updated, updated_count)) goto fail;
    category_model_cleanup(categories, count);
    *categories = updated;
    *count = updated_count;
    return true;

fail:
    category_model_cleanup(&updated, &updated_count);
    return false;
}

bool category_model_reorder_saved(CategoryVisual *categories, int count,
                                  const int *saved_orders) {
    CategoryVisual *ordered;
    bool *used;
    int output = 0;
    int position;

    if (count <= 1) return true;
    if (!categories || !saved_orders) return false;
    ordered = (CategoryVisual *)calloc((size_t)count, sizeof(CategoryVisual));
    used = (bool *)calloc((size_t)count, sizeof(bool));
    if (!ordered || !used) {
        free(ordered);
        free(used);
        return false;
    }
    for (position = 0; position < count; ++position) {
        int index;
        for (index = 0; index < count; ++index) {
            if (used[index] || saved_orders[index] != position) continue;
            ordered[output++] = categories[index];
            used[index] = true;
            break;
        }
    }
    for (position = 0; position < count; ++position) {
        if (!used[position]) ordered[output++] = categories[position];
    }
    memcpy(categories, ordered, (size_t)count * sizeof(CategoryVisual));
    free(ordered);
    free(used);
    return true;
}

int category_model_move(CategoryVisual *categories, int count, int index,
                        int direction) {
    int target = index + direction;
    CategoryVisual temporary;
    if (!categories || index < 0 || index >= count || target < 0 || target >= count) {
        return index;
    }
    temporary = categories[index];
    categories[index] = categories[target];
    categories[target] = temporary;
    return target;
}
