#include "single_instance.h"

#include <assert.h>
#include <stdio.h>
#include <wchar.h>

int main(void) {
    SingleInstance first = {0};
    SingleInstance second = {0};
    wchar_t lower_identity[MAX_PATH];
    wchar_t upper_identity[MAX_PATH];

    swprintf_s(lower_identity, ARRAYSIZE(lower_identity),
               L"C:\\Launcher\\single-instance-test-%lu.exe",
               GetCurrentProcessId());
    swprintf_s(upper_identity, ARRAYSIZE(upper_identity),
               L"C:\\LAUNCHER\\SINGLE-INSTANCE-TEST-%lu.EXE",
               GetCurrentProcessId());

    assert(single_instance_acquire(&first, lower_identity, NULL, NULL) ==
           SINGLE_INSTANCE_ACQUIRED);
    assert(first.mutex != NULL);
    assert(single_instance_acquire(&second, upper_identity, NULL, NULL) ==
           SINGLE_INSTANCE_ALREADY_RUNNING);
    assert(second.mutex == NULL);

    single_instance_release(&first);
    assert(first.mutex == NULL);
    assert(single_instance_acquire(&second, lower_identity, NULL, NULL) ==
           SINGLE_INSTANCE_ACQUIRED);
    single_instance_release(&second);

    assert(single_instance_acquire(NULL, lower_identity, NULL, NULL) ==
           SINGLE_INSTANCE_UNAVAILABLE);
    assert(single_instance_acquire(&first, L"", NULL, NULL) ==
           SINGLE_INSTANCE_UNAVAILABLE);

    puts("single_instance_tests: all tests passed");
    return 0;
}
