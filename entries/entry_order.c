#include "entry_order.h"
#include <stdlib.h>
#include <wchar.h>

static const wchar_t *entry_category_name(const Entry *entry) {
    return (entry->category && entry->category[0]) ? entry->category : L"General";
}

static int compare_entries(const Entry *left, const Entry *right) {
    if (left->sort_order != right->sort_order) {
        if (left->sort_order < 0) return 1;
        if (right->sort_order < 0) return -1;
        return left->sort_order < right->sort_order ? -1 : 1;
    }
    return _wcsicmp(left->title ? left->title : L"",
                    right->title ? right->title : L"");
}

int entry_order_collect_category_indices(const EntryList *entries,
                                         const wchar_t *category_name,
                                         int *out_indices) {
    int count = 0;
    int index;

    for (index = 0; index < entries->count; ++index) {
        int position;
        int entry_index;

        if (wcscmp(entry_category_name(&entries->items[index]), category_name) != 0) {
            continue;
        }

        entry_index = index;
        position = count;
        while (position > 0 &&
               compare_entries(&entries->items[entry_index],
                               &entries->items[out_indices[position - 1]]) < 0) {
            out_indices[position] = out_indices[position - 1];
            --position;
        }
        out_indices[position] = entry_index;
        ++count;
    }

    return count;
}

bool entry_order_move_within_category(EntryList *entries, int dragged_index,
                                      int target_index, bool insert_after) {
    const wchar_t *category_name;
    int *order;
    int count;
    int insert_position = -1;
    int index;

    if (!entries || dragged_index < 0 || dragged_index >= entries->count ||
        target_index < 0 || target_index >= entries->count ||
        target_index == dragged_index) {
        return false;
    }

    category_name = entry_category_name(&entries->items[dragged_index]);
    if (wcscmp(entry_category_name(&entries->items[target_index]), category_name) != 0) {
        return false;
    }

    order = (int *)malloc((size_t)entries->count * sizeof(int));
    if (!order) return false;
    count = entry_order_collect_category_indices(entries, category_name, order);

    {
        int write_index = 0;
        for (index = 0; index < count; ++index) {
            if (order[index] != dragged_index) order[write_index++] = order[index];
        }
        count = write_index;
    }

    for (index = 0; index < count; ++index) {
        if (order[index] == target_index) {
            insert_position = insert_after ? index + 1 : index;
            break;
        }
    }
    if (insert_position < 0) {
        free(order);
        return false;
    }

    for (index = count; index > insert_position; --index) {
        order[index] = order[index - 1];
    }
    order[insert_position] = dragged_index;
    ++count;

    for (index = 0; index < count; ++index) {
        entries->items[order[index]].sort_order = index * 10;
    }
    free(order);
    return true;
}
