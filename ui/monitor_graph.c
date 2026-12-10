#include "monitor_graph.h"

#include "../runtime/monitor_history.h"

#include <wchar.h>

#pragma comment(lib, "gdi32.lib")

void format_rate(double bytes_per_second, wchar_t *text, size_t count) {
    if (bytes_per_second >= 1024.0 * 1024.0 * 1024.0) {
        swprintf(text, count, L"%.1f GB/s", bytes_per_second / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes_per_second >= 1024.0 * 1024.0) {
        swprintf(text, count, L"%.1f MB/s", bytes_per_second / (1024.0 * 1024.0));
    } else if (bytes_per_second >= 1024.0) {
        swprintf(text, count, L"%.1f KB/s", bytes_per_second / 1024.0);
    } else {
        swprintf(text, count, L"%.0f B/s", bytes_per_second);
    }
}

double monitor_graph_max(const double *first, const double *second,
                         int count, double fixed_maximum) {
    double maximum = fixed_maximum;
    int i;
    if (maximum > 0.0) return maximum;
    for (i = 0; i < count; ++i) {
        if (first && first[i] > maximum) maximum = first[i];
        if (second && second[i] > maximum) maximum = second[i];
    }
    return maximum > 0.0 ? maximum * 1.1 : 1.0;
}

void draw_monitor_series(HDC hdc, RECT rect, const double *values, int count,
                         double maximum, COLORREF color) {
    POINT points[MONITOR_HISTORY];
    HPEN pen;
    HPEN old_pen;
    int width = rect.right - rect.left - 2;
    int height = rect.bottom - rect.top - 2;
    int i;
    if (!values || count <= 0 || maximum <= 0.0) return;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (count > MONITOR_HISTORY) count = MONITOR_HISTORY;
    for (i = 0; i < count; ++i) {
        double value = values[i] < maximum ? values[i] : maximum;
        points[i].x = rect.left + 1 + (count > 1 ? (i * width) / (count - 1) : width);
        points[i].y = rect.bottom - 2 - (int)((value / maximum) * height);
    }
    pen = CreatePen(PS_SOLID, 2, color);
    old_pen = (HPEN)SelectObject(hdc, pen);
    if (count == 1) SetPixel(hdc, points[0].x, points[0].y, color);
    else Polyline(hdc, points, count);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

void draw_monitor_graph(HDC hdc, const Palette *colors, RECT rect,
                        const double *first, const double *second,
                        int count, double fixed_maximum, bool ghosted) {
    double maximum = monitor_graph_max(first, second, count, fixed_maximum);
    HPEN grid_pen = CreatePen(PS_DOT, 1, colors->interface_border);
    HPEN old_pen = (HPEN)SelectObject(hdc, grid_pen);
    HBRUSH old_brush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    int middle = rect.top + (rect.bottom - rect.top) / 2;
    Rectangle(hdc, rect.left, rect.top, rect.right, rect.bottom);
    MoveToEx(hdc, rect.left + 1, middle, NULL);
    LineTo(hdc, rect.right - 1, middle);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(grid_pen);
    draw_monitor_series(hdc, rect, first, count, maximum,
                        ghosted ? colors->interface_border : colors->graph_primary_line);
    if (second) {
        draw_monitor_series(hdc, rect, second, count, maximum,
                            ghosted ? colors->muted_text : colors->graph_secondary_line);
    }
}
