#include "text_rendering.h"

#include <stdlib.h>
#include <wchar.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

int measure_text_height(HDC hdc, const wchar_t *text, HFONT font, int width, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    RECT rect = {0, 0, width, 0};
    DrawTextW(hdc, text, -1, &rect, format | DT_CALCRECT);
    SelectObject(hdc, old_font);
    return rect.bottom - rect.top;
}

int measure_line_height(HDC hdc, HFONT font) {
    return measure_text_height(hdc, L"Ag", font, 512,
                               DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
}

void draw_text_line(HDC hdc, const wchar_t *text, RECT rect, HFONT font,
                    COLORREF color, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    COLORREF old_color = SetTextColor(hdc, color);
    int old_mode = SetBkMode(hdc, TRANSPARENT);
    DrawTextW(hdc, text, -1, &rect, format);
    SetBkMode(hdc, old_mode);
    SetTextColor(hdc, old_color);
    SelectObject(hdc, old_font);
}

bool text_fits_rect(HDC hdc, const wchar_t *text, RECT rect, HFONT font, UINT format) {
    HFONT old_font = (HFONT)SelectObject(hdc, font);
    RECT calculated = {0, 0, rect.right - rect.left, 0};
    bool fits;
    DrawTextW(hdc, text, -1, &calculated, format | DT_CALCRECT);
    fits = calculated.bottom <= rect.bottom - rect.top;
    SelectObject(hdc, old_font);
    return fits;
}

void trim_text_to_rect(HDC hdc, const wchar_t *source, wchar_t *destination,
                       size_t destination_count, RECT rect, HFONT font, UINT format) {
    size_t length;
    size_t low;
    size_t high;
    size_t best = 0;
    if (destination_count == 0) return;
    destination[0] = L'\0';
    if (!source) return;
    length = wcslen(source);
    if (length + 1 <= destination_count) {
        wcscpy_s(destination, destination_count, source);
        if (text_fits_rect(hdc, destination, rect, font, format)) return;
    }
    if (destination_count <= 4) {
        wcscpy_s(destination, destination_count, L"...");
        return;
    }
    low = 0;
    high = length;
    while (low <= high) {
        size_t middle = low + (high - low) / 2;
        size_t keep = middle < destination_count - 4 ? middle : destination_count - 4;
        if (keep > 0 && keep < length &&
            source[keep] >= 0xDC00 && source[keep] <= 0xDFFF &&
            source[keep - 1] >= 0xD800 && source[keep - 1] <= 0xDBFF) {
            keep--;
        }
        wcsncpy_s(destination, destination_count, source, keep);
        wcscat_s(destination, destination_count, L"...");
        if (text_fits_rect(hdc, destination, rect, font, format)) {
            best = keep;
            low = middle + 1;
        } else {
            if (middle == 0) break;
            high = middle - 1;
        }
    }
    wcsncpy_s(destination, destination_count, source, best);
    wcscat_s(destination, destination_count, L"...");
}

int draw_text_block_clipped(HDC hdc, const wchar_t *text, RECT rect, HFONT font,
                            COLORREF color, UINT format) {
    wchar_t stack_buffer[1024];
    wchar_t *draw_buffer = stack_buffer;
    size_t needed = (text ? wcslen(text) : 0) + 4;
    if (needed > ARRAY_COUNT(stack_buffer)) {
        draw_buffer = (wchar_t *)calloc(needed, sizeof(wchar_t));
        if (!draw_buffer) return rect.bottom;
    }
    trim_text_to_rect(hdc, text ? text : L"", draw_buffer,
                      draw_buffer == stack_buffer ? ARRAY_COUNT(stack_buffer) : needed,
                      rect, font, format);
    draw_text_line(hdc, draw_buffer, rect, font, color, format);
    if (draw_buffer != stack_buffer) free(draw_buffer);
    return rect.bottom;
}

void trim_display_text(wchar_t *destination, size_t destination_count,
                       const wchar_t *source, size_t max_characters, bool keep_tail) {
    size_t length = wcslen(source);
    size_t keep;
    if (destination_count == 0) return;
    if (length <= max_characters) {
        wcsncpy_s(destination, destination_count, source, _TRUNCATE);
        return;
    }
    keep = max_characters > 1 ? max_characters - 1 : 0;
    if (!keep_tail) {
        if (keep >= destination_count) keep = destination_count - 1;
        wcsncpy_s(destination, destination_count, source, keep);
        destination[keep] = L'\0';
        wcscat_s(destination, destination_count, L"\x2026");
        return;
    }
    if (destination_count < 2) {
        destination[0] = L'\0';
        return;
    }
    if (keep > destination_count - 2) keep = destination_count - 2;
    destination[0] = L'\x2026';
    wcsncpy_s(destination + 1, destination_count - 1,
              source + (length - keep), keep);
    destination[keep + 1] = L'\0';
}
