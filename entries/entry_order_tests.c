#include "entry_order.h"
#include <assert.h>
#include <wchar.h>

int main(void) {
    Entry items[5] = {0};
    EntryList entries = {items, 5, 5};
    int indices[5] = {0};
    int count;

    items[0].category = L"Tools";
    items[0].title = L"Zulu";
    items[0].sort_order = 20;
    items[1].category = L"Tools";
    items[1].title = L"Alpha";
    items[1].sort_order = 10;
    items[2].category = L"Other";
    items[2].title = L"Ignored";
    items[2].sort_order = 0;
    items[3].category = L"Tools";
    items[3].title = L"Beta";
    items[3].sort_order = -1;
    items[4].category = NULL;
    items[4].title = L"Default";
    items[4].sort_order = 0;

    count = entry_order_collect_category_indices(&entries, L"Tools", indices);
    assert(count == 3);
    assert(indices[0] == 1);
    assert(indices[1] == 0);
    assert(indices[2] == 3);

    count = entry_order_collect_category_indices(&entries, L"General", indices);
    assert(count == 1);
    assert(indices[0] == 4);

    items[0].sort_order = 10;
    count = entry_order_collect_category_indices(&entries, L"Tools", indices);
    assert(count == 3);
    assert(wcscmp(items[indices[0]].title, L"Alpha") == 0);
    assert(wcscmp(items[indices[1]].title, L"Zulu") == 0);

    assert(entry_order_move_within_category(&entries, 1, 0, true));
    count = entry_order_collect_category_indices(&entries, L"Tools", indices);
    assert(count == 3);
    assert(indices[0] == 0);
    assert(indices[1] == 1);
    assert(indices[2] == 3);
    assert(items[0].sort_order == 0);
    assert(items[1].sort_order == 10);
    assert(items[3].sort_order == 20);

    assert(!entry_order_move_within_category(&entries, 0, 2, false));
    assert(!entry_order_move_within_category(&entries, 0, 0, false));
    return 0;
}
