#include "web_client.h"

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(void) {
    wchar_t error[160] = L"";
    DWORD status = 123;
    ULONGLONG elapsed = 0;
    wchar_t *document;

    if (web_probe_website(L"not-a-url", &status, &elapsed, error, ARRAY_COUNT(error))) return 1;
    if (status != 0 || wcscmp(error, L"Website could not be reached") != 0) return 1;
    error[0] = L'\0';
    document = web_download_feed_document(L"not-a-url", error, ARRAY_COUNT(error));
    if (document) {
        free(document);
        return 1;
    }
    if (wcscmp(error, L"Unable to update the news feed") != 0) return 1;
    puts("Web client tests passed");
    return 0;
}
