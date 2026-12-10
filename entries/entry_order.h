#ifndef LAUNCHER_ENTRIES_ENTRY_ORDER_H
#define LAUNCHER_ENTRIES_ENTRY_ORDER_H

#include "../entry.h"
#include <stdbool.h>

int entry_order_collect_category_indices(const EntryList *entries,
                                         const wchar_t *category_name,
                                         int *out_indices);

/* Moves an entry relative to another entry in the same category and
   normalizes that category's sort orders to 0, 10, 20, ... . */
bool entry_order_move_within_category(EntryList *entries, int dragged_index,
                                      int target_index, bool insert_after);

#endif
