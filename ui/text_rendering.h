#ifndef LAUNCHER_TEXT_RENDERING_H
#define LAUNCHER_TEXT_RENDERING_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

int measure_text_height(HDC hdc, const wchar_t *text, HFONT font, int width, UINT format);
int measure_line_height(HDC hdc, HFONT font);
void draw_text_line(HDC hdc, const wchar_t *text, RECT rect, HFONT font,
                    COLORREF color, UINT format);
bool text_fits_rect(HDC hdc, const wchar_t *text, RECT rect, HFONT font, UINT format);
void trim_text_to_rect(HDC hdc, const wchar_t *source, wchar_t *destination,
                       size_t destination_count, RECT rect, HFONT font, UINT format);
int draw_text_block_clipped(HDC hdc, const wchar_t *text, RECT rect, HFONT font,
                            COLORREF color, UINT format);
void trim_display_text(wchar_t *destination, size_t destination_count,
                       const wchar_t *source, size_t max_characters, bool keep_tail);

#endif
