#include "entry_category.h"

#include <assert.h>
#include <stdlib.h>
#include <wchar.h>

int main(void) {
    Entry items[3] = {0};
    EntryList entries = {items, 3, 3};
    Entry defaults = {0};

    items[0].category = _wcsdup(L"Tools");
    items[1].category = NULL;
    items[2].category = _wcsdup(L"Tools");
    assert(items[0].category && items[2].category);

    assert(wcscmp(entry_category_name(&items[0]), L"Tools") == 0);
    assert(wcscmp(entry_category_name(&items[1]), ENTRY_DEFAULT_CATEGORY) == 0);
    assert(wcscmp(entry_category_name(NULL), ENTRY_DEFAULT_CATEGORY) == 0);

    assert(entry_category_assign(&items[1], L"Work"));
    assert(wcscmp(items[1].category, L"Work") == 0);
    assert(!entry_category_assign(&items[1], L""));

    assert(entry_category_reassign_all(&entries, L"Tools", L"General"));
    assert(wcscmp(items[0].category, L"General") == 0);
    assert(wcscmp(items[1].category, L"Work") == 0);
    assert(wcscmp(items[2].category, L"General") == 0);

    assert(entry_category_build_default(L"New Category", &defaults));
    assert(wcscmp(defaults.category, L"New Category") == 0);
    assert(wcscmp(defaults.title, L"New Command") == 0);
    assert(defaults.keep_open && defaults.sort_order == -1);
    free_entry(&defaults);

    free(items[0].category);
    free(items[1].category);
    free(items[2].category);
    return 0;
}
