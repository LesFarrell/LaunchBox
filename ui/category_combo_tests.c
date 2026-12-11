#include "category_combo.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(category_combo_item_to_category_index(CB_ERR) == -1);
    assert(category_combo_item_to_category_index(0) == -1);
    assert(category_combo_item_to_category_index(1) == 0);
    assert(category_combo_item_to_category_index(4) == 3);
    puts("category_combo_tests: all tests passed");
    return 0;
}
