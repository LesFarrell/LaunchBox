#include "web_client.h"

#include "feed_parser.h"

#include <stdlib.h>
#include <string.h>
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")

/* Not declared in some SDK headers; value per Microsoft documentation. */
#ifndef WINHTTP_FLAG_REDIRECT_AUTH
#define WINHTTP_FLAG_REDIRECT_AUTH 0x00001000
#endif

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static bool crack_http_url(const wchar_t *url, URL_COMPONENTSW *parts,
                           wchar_t *host, size_t host_count,
                           wchar_t *object_name, size_t object_name_count) {
    wchar_t path[2048] = L"";
    wchar_t extra[1024] = L"";
    memset(parts, 0, sizeof(*parts));
    parts->dwStructSize = sizeof(*parts);
    parts->lpszHostName = host;
    parts->dwHostNameLength = (DWORD)host_count;
    parts->lpszUrlPath = path;
    parts->dwUrlPathLength = ARRAY_COUNT(path);
    parts->lpszExtraInfo = extra;
    parts->dwExtraInfoLength = ARRAY_COUNT(extra);
    if (!url || !WinHttpCrackUrl(url, 0, 0, parts) ||
        (parts->nScheme != INTERNET_SCHEME_HTTP &&
         parts->nScheme != INTERNET_SCHEME_HTTPS)) return false;
    return swprintf_s(object_name, object_name_count, L"%ls%ls",
                      path[0] ? path : L"/", extra) >= 0;
}

wchar_t *web_download_feed_document(const wchar_t *url, wchar_t *error,
                                    size_t error_count) {
    URL_COMPONENTSW parts;
    wchar_t host[256] = L"";
    wchar_t object_name[3072];
    HINTERNET session = NULL;
    HINTERNET connection = NULL;
    HINTERNET request = NULL;
    char *bytes = NULL;
    size_t length = 0;
    wchar_t *xml = NULL;
    DWORD status = 0;
    DWORD status_size = sizeof(status);

    if (!crack_http_url(url, &parts, host, ARRAY_COUNT(host),
                        object_name, ARRAY_COUNT(object_name))) goto failed;
    session = WinHttpOpen(L"LaunchBox RSS/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto failed;
    WinHttpSetTimeouts(session, 5000, 5000, 5000, 10000);
    connection = WinHttpConnect(session, host, parts.nPort, 0);
    if (!connection) goto failed;
    request = WinHttpOpenRequest(connection, L"GET", object_name, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 (parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) |
                                 WINHTTP_FLAG_REDIRECT_AUTH);
    if (!request ||
        !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX) || status < 200 || status >= 300) goto failed;
    for (;;) {
        DWORD available = 0;
        DWORD read = 0;
        char *grown;
        if (!WinHttpQueryDataAvailable(request, &available)) goto failed;
        if (available == 0) break;
        if (length + available > 2 * 1024 * 1024) goto failed;
        grown = (char *)realloc(bytes, length + available + 1);
        if (!grown) goto failed;
        bytes = grown;
        if (!WinHttpReadData(request, bytes + length, available, &read)) goto failed;
        length += read;
    }
    if (!bytes || length == 0) goto failed;
    xml = decode_feed_document((const unsigned char *)bytes, length);
    if (!xml) goto failed;
    free(bytes);
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return xml;

failed:
    if (error && error_count > 0) wcscpy_s(error, error_count, L"Unable to update the news feed");
    free(bytes);
    free(xml);
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    return NULL;
}

bool web_probe_website(const wchar_t *url, DWORD *status_code,
                       ULONGLONG *response_ms, wchar_t *error, size_t error_count) {
    URL_COMPONENTSW parts;
    wchar_t host[256] = L"";
    wchar_t object_name[3072];
    HINTERNET session = NULL;
    HINTERNET connection = NULL;
    HINTERNET request = NULL;
    DWORD status = 0;
    DWORD status_size = sizeof(status);
    ULONGLONG started = GetTickCount64();
    bool ok = false;

    if (!crack_http_url(url, &parts, host, ARRAY_COUNT(host),
                        object_name, ARRAY_COUNT(object_name))) goto cleanup;
    session = WinHttpOpen(L"LaunchBox Website Monitor/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto cleanup;
    WinHttpSetTimeouts(session, 5000, 5000, 5000, 10000);
    connection = WinHttpConnect(session, host, parts.nPort, 0);
    if (!connection) goto cleanup;
    request = WinHttpOpenRequest(connection, L"GET", object_name, NULL, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 (parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) |
                                 WINHTTP_FLAG_REDIRECT_AUTH);
    if (!request ||
        !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request, NULL) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX)) goto cleanup;
    ok = status >= 200 && status < 400;

cleanup:
    if (status_code) *status_code = status;
    if (response_ms) *response_ms = GetTickCount64() - started;
    if (!ok && error && error_count > 0) {
        wcscpy_s(error, error_count,
                  status ? L"Website returned an error" : L"Website could not be reached");
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    return ok;
}
