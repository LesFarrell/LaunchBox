#include "entry_transaction.h"

#include <string.h>

void entry_transaction_cleanup(EntryTransaction *transaction) {
    if (!transaction) return;
    free_entries(&transaction->entries);
    category_model_cleanup(&transaction->categories,
                           &transaction->category_count);
}

bool entry_transaction_begin(EntryTransaction *transaction,
                             const EntryList *entries,
                             const CategoryVisual *categories,
                             int category_count) {
    if (!transaction || !entries || category_count < 0 ||
        (category_count > 0 && !categories)) {
        return false;
    }
    memset(transaction, 0, sizeof(*transaction));
    if (!entry_list_clone(&transaction->entries, entries)) goto failed;
    if (!category_model_clone(&transaction->categories,
                              &transaction->category_count,
                              categories, category_count)) goto failed;
    return true;

failed:
    entry_transaction_cleanup(transaction);
    return false;
}

void entry_transaction_restore(EntryTransaction *transaction,
                               EntryList *entries,
                               CategoryVisual **categories,
                               int *category_count) {
    if (!transaction || !entries || !categories || !category_count) return;
    free_entries(entries);
    *entries = transaction->entries;
    memset(&transaction->entries, 0, sizeof(transaction->entries));
    category_model_cleanup(categories, category_count);
    *categories = transaction->categories;
    *category_count = transaction->category_count;
    transaction->categories = NULL;
    transaction->category_count = 0;
}
