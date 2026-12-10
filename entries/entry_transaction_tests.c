#include "entry_transaction.h"

#include <assert.h>
#include <stdlib.h>
#include <wchar.h>

static wchar_t *duplicate_text(const wchar_t *text) {
    return _wcsdup(text);
}

int main(void) {
    EntryList entries = {0};
    CategoryVisual *categories = (CategoryVisual *)calloc(1, sizeof(CategoryVisual));
    EntryTransaction transaction = {0};
    Entry entry = {0};
    int category_count = 1;

    assert(categories);
    categories[0].name = duplicate_text(L"Tools");
    entry.category = duplicate_text(L"Tools");
    entry.title = duplicate_text(L"Original");
    assert(categories[0].name && entry.category && entry.title);
    assert(entry_list_append(&entries, &entry));

    assert(entry_transaction_begin(&transaction, &entries, categories,
                                   category_count));
    free(entries.items[0].title);
    entries.items[0].title = duplicate_text(L"Changed");
    free(categories[0].name);
    categories[0].name = duplicate_text(L"Changed Category");
    assert(entries.items[0].title && categories[0].name);

    entry_transaction_restore(&transaction, &entries, &categories,
                              &category_count);
    assert(wcscmp(entries.items[0].title, L"Original") == 0);
    assert(category_count == 1);
    assert(wcscmp(categories[0].name, L"Tools") == 0);
    assert(transaction.entries.count == 0);
    assert(!transaction.categories && transaction.category_count == 0);

    entry_transaction_cleanup(&transaction);
    free_entries(&entries);
    category_model_cleanup(&categories, &category_count);
    return 0;
}
