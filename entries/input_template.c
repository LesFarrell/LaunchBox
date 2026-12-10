#include "input_template.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

wchar_t *input_template_expand(const wchar_t *source, const wchar_t *input) {
    static const wchar_t token[] = L"{input}";
    const wchar_t *cursor;
    size_t source_len;
    size_t input_len;
    size_t token_len = (sizeof(token) / sizeof(token[0])) - 1;
    size_t count = 0;
    size_t result_len;
    wchar_t *result;
    wchar_t *out;
    if (!source) source = L"";
    if (!input) input = L"";
    source_len = wcslen(source);
    input_len = wcslen(input);
    cursor = source;
    while ((cursor = wcsstr(cursor, token)) != NULL) {
        count++;
        cursor += token_len;
    }
    result_len = source_len + count * input_len - count * token_len;
    result = (wchar_t *)calloc(result_len + 1, sizeof(wchar_t));
    if (!result) return NULL;
    cursor = source;
    out = result;
    while (true) {
        const wchar_t *match = wcsstr(cursor, token);
        size_t prefix = match ? (size_t)(match - cursor) : wcslen(cursor);
        memcpy(out, cursor, prefix * sizeof(wchar_t));
        out += prefix;
        if (!match) break;
        memcpy(out, input, input_len * sizeof(wchar_t));
        out += input_len;
        cursor = match + token_len;
    }
    *out = L'\0';
    return result;
}
