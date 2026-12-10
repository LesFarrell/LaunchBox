#ifndef LAUNCHER_ENTRIES_ENTRY_TRANSACTION_H
#define LAUNCHER_ENTRIES_ENTRY_TRANSACTION_H

#include "category_model.h"

#include <stdbool.h>

typedef struct {
    EntryList entries;
    CategoryVisual *categories;
    int category_count;
} EntryTransaction;

bool entry_transaction_begin(EntryTransaction *transaction,
                             const EntryList *entries,
                             const CategoryVisual *categories,
                             int category_count);
void entry_transaction_restore(EntryTransaction *transaction,
                               EntryList *entries,
                               CategoryVisual **categories,
                               int *category_count);
void entry_transaction_cleanup(EntryTransaction *transaction);

#endif
