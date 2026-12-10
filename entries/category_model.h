#ifndef LAUNCHER_ENTRIES_CATEGORY_MODEL_H
#define LAUNCHER_ENTRIES_CATEGORY_MODEL_H

#include "../entry.h"

#include <stdbool.h>
#include <windows.h>

typedef struct {
    wchar_t *name;
    RECT rect;
    bool collapsed;
    bool has_color;
    COLORREF color;
} CategoryVisual;

int category_model_find(const CategoryVisual *categories, int count,
                        const wchar_t *name);
bool category_model_clone(CategoryVisual **out_categories, int *out_count,
                          const CategoryVisual *categories, int count);
bool category_model_sync(CategoryVisual **categories, int *count,
                         const EntryList *entries);
bool category_model_reorder_saved(CategoryVisual *categories, int count,
                                  const int *saved_orders);
int category_model_move(CategoryVisual *categories, int count, int index,
                        int direction);
void category_model_cleanup(CategoryVisual **categories, int *count);

#endif
