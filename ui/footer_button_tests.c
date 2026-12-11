#include "footer_button.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    FooterButton button = {0};

    footer_button_layout(&button, 10, 20, 100, 30, L"Test");
    assert(button.rect.left == 10);
    assert(button.rect.top == 20);
    assert(button.rect.right == 110);
    assert(button.rect.bottom == 50);
    assert(button.label && button.label[0] == L'T');
    assert(footer_button_contains(&button, 10, 20));
    assert(footer_button_contains(&button, 109, 49));
    assert(!footer_button_contains(&button, 110, 49));
    assert(!footer_button_contains(&button, 109, 50));

    puts("footer_button_tests: all tests passed");
    return 0;
}
