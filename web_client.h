#ifndef LAUNCHER_WEB_CLIENT_H
#define LAUNCHER_WEB_CLIENT_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

wchar_t *web_download_feed_document(const wchar_t *url, wchar_t *error,
                                    size_t error_count);
bool web_probe_website(const wchar_t *url, DWORD *status_code,
                       ULONGLONG *response_ms, wchar_t *error, size_t error_count);

#endif
