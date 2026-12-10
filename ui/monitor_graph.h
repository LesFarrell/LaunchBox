#ifndef LAUNCHER_MONITOR_GRAPH_H
#define LAUNCHER_MONITOR_GRAPH_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

#include "../palette.h"

void format_rate(double bytes_per_second, wchar_t *text, size_t count);
double monitor_graph_max(const double *first, const double *second,
                         int count, double fixed_maximum);
void draw_monitor_series(HDC hdc, RECT rect, const double *values, int count,
                         double maximum, COLORREF color);
void draw_monitor_graph(HDC hdc, const Palette *colors, RECT rect,
                        const double *first, const double *second,
                        int count, double fixed_maximum, bool ghosted);

#endif
