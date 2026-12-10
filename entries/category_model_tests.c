#include "category_model.h"

#include <assert.h>
#include <stdlib.h>
#include <wchar.h>

int main(void) {
    Entry items[4] = {0};
    EntryList entries = {items, 4, 4};
    CategoryVisual *categories = (CategoryVisual *)calloc(2, sizeof(CategoryVisual));
    CategoryVisual *clone = NULL;
    int category_count = 2;
    int clone_count = 0;
    int saved_orders[3] = {2, 0, 1};

    assert(categories);
    categories[0].name = _wcsdup(L"Work");
    categories[0].collapsed = true;
    categories[1].name = _wcsdup(L"Tools");
    categories[1].has_color = true;
    categories[1].color = RGB(1, 2, 3);
    assert(categories[0].name && categories[1].name);

    items[0].category = L"Tools";
    items[1].category = NULL;
    items[2].category = L"Work";
    items[3].category = L"Tools";

    assert(category_model_sync(&categories, &category_count, &entries));
    assert(category_count == 3);
    assert(wcscmp(categories[0].name, L"Work") == 0);
    assert(wcscmp(categories[1].name, L"Tools") == 0);
    assert(wcscmp(categories[2].name, L"General") == 0);
    assert(categories[0].collapsed);
    assert(categories[1].has_color && categories[1].color == RGB(1, 2, 3));
    assert(category_model_find(categories, category_count, L"General") == 2);
    assert(category_model_find(categories, category_count, L"Missing") == -1);

    assert(category_model_clone(&clone, &clone_count, categories, category_count));
    assert(clone_count == category_count && clone[0].name != categories[0].name);

    assert(category_model_reorder_saved(categories, category_count, saved_orders));
    assert(wcscmp(categories[0].name, L"Tools") == 0);
    assert(wcscmp(categories[1].name, L"General") == 0);
    assert(wcscmp(categories[2].name, L"Work") == 0);
    assert(category_model_move(categories, category_count, 0, 1) == 1);
    assert(wcscmp(categories[0].name, L"General") == 0);
    assert(category_model_move(categories, category_count, 0, -1) == 0);

    category_model_cleanup(&clone, &clone_count);
    category_model_cleanup(&categories, &category_count);
    assert(!clone && clone_count == 0 && !categories && category_count == 0);
    return 0;
}
