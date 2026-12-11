#ifndef LAUNCHER_WIDE_STRING_H
#define LAUNCHER_WIDE_STRING_H

#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static inline wchar_t *wide_string_duplicate(const wchar_t *source) {
    size_t length;
    wchar_t *copy;
    if (!source) return NULL;
    length = wcslen(source);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) memcpy(copy, source, (length + 1) * sizeof(wchar_t));
    return copy;
}

static inline wchar_t *wide_string_duplicate_or_empty(const wchar_t *source) {
    return wide_string_duplicate(source ? source : L"");
}

#endif
