#ifndef LAUNCHER_CONFIG_WINDOW_STATE_H
#define LAUNCHER_CONFIG_WINDOW_STATE_H

#include <stdbool.h>
#include <windows.h>

bool window_state_prepare_file(const wchar_t *path);

int window_state_load_window_width(const wchar_t *path, int default_value);
int window_state_load_window_height(const wchar_t *path, int default_value);
int window_state_load_category_font_height(const wchar_t *path, int default_value);
bool window_state_load_sounds_muted(const wchar_t *path);
bool window_state_load_category_collapsed(const wchar_t *path, const wchar_t *name,
                                          bool default_value);
int window_state_load_category_order(const wchar_t *path, const wchar_t *name);
bool window_state_load_category_color(const wchar_t *path, const wchar_t *name,
                                      COLORREF *out_color);

void window_state_save_window_size(const wchar_t *path, int width, int height);
void window_state_save_category_font_height(const wchar_t *path, int height);
void window_state_save_sounds_muted(const wchar_t *path, bool muted);
void window_state_save_category_collapsed(const wchar_t *path, const wchar_t *name,
                                          bool collapsed);
void window_state_save_category_order(const wchar_t *path, const wchar_t *name, int order);
void window_state_save_category_color(const wchar_t *path, const wchar_t *name,
                                      bool has_color, COLORREF color);

#endif
