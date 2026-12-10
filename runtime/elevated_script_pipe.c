#include "elevated_script_pipe.h"

#include <objbase.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "ole32.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

HANDLE elevated_script_pipe_create(wchar_t *pipe_name, size_t pipe_name_count) {
    GUID guid;
    wchar_t guid_text[40];
    wchar_t full_name[128];
    if (CoCreateGuid(&guid) != S_OK ||
        StringFromGUID2(&guid, guid_text, ARRAY_COUNT(guid_text)) <= 0) return INVALID_HANDLE_VALUE;
    if (swprintf_s(pipe_name, pipe_name_count, L"lbx-%ls", guid_text) < 0 ||
        swprintf_s(full_name, ARRAY_COUNT(full_name), L"\\\\.\\pipe\\%ls", pipe_name) < 0) {
        return INVALID_HANDLE_VALUE;
    }
    return CreateNamedPipeW(full_name,
                            PIPE_ACCESS_OUTBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                            1, 64 * 1024, 0, 15000, NULL);
}

wchar_t *elevated_script_pipe_build_arguments(const Entry *entry,
                                               const wchar_t *pipe_name) {
    static const wchar_t format[] =
        L"%ls-NoProfile -ExecutionPolicy Bypass -Command \""
        L"$p=[IO.Pipes.NamedPipeClientStream]::new('.','%ls',[IO.Pipes.PipeDirection]::In);"
        L"$p.Connect(15000);$b=[IO.BinaryReader]::new($p);$n=$b.ReadInt32();$d=$b.ReadBytes($n);"
        L"if($d.Length-ne$n){throw 'Incomplete LaunchBox script'};"
        L"& ([ScriptBlock]::Create([Text.Encoding]::UTF8.GetString($d)))\"";
    const wchar_t *no_exit = (!entry->run_hidden && entry->keep_open) ? L"-NoExit " : L"";
    size_t needed = wcslen(format) + wcslen(no_exit) + wcslen(pipe_name) + 1;
    wchar_t *args = (wchar_t *)calloc(needed, sizeof(wchar_t));
    if (!args) return NULL;
    if (swprintf_s(args, needed, format, no_exit, pipe_name) < 0) {
        free(args);
        return NULL;
    }
    return args;
}

static bool write_pipe_bytes(HANDLE pipe, const unsigned char *bytes, size_t length) {
    while (length > 0) {
        OVERLAPPED overlapped;
        DWORD chunk = length > 64 * 1024 ? 64 * 1024 : (DWORD)length;
        DWORD written = 0;
        bool ok;
        memset(&overlapped, 0, sizeof(overlapped));
        overlapped.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (!overlapped.hEvent) return false;
        ok = WriteFile(pipe, bytes, chunk, &written, &overlapped) != FALSE;
        if (!ok && GetLastError() == ERROR_IO_PENDING) {
            ok = GetOverlappedResult(pipe, &overlapped, &written, TRUE) != FALSE;
        }
        CloseHandle(overlapped.hEvent);
        if (!ok || written == 0) return false;
        bytes += written;
        length -= written;
    }
    return true;
}

bool elevated_script_pipe_send(HANDLE pipe, HANDLE process, const wchar_t *script) {
    OVERLAPPED connect;
    HANDLE wait_handles[2];
    DWORD wait_count = 1;
    DWORD wait_result;
    DWORD transferred = 0;
    int utf8_length;
    char *utf8 = NULL;
    bool connected = false;
    bool ok = false;

    memset(&connect, 0, sizeof(connect));
    connect.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!connect.hEvent) return false;
    if (ConnectNamedPipe(pipe, &connect)) {
        connected = true;
    } else {
        DWORD error = GetLastError();
        if (error == ERROR_PIPE_CONNECTED) {
            connected = true;
        } else if (error != ERROR_IO_PENDING) {
            CloseHandle(connect.hEvent);
            return false;
        }
    }
    if (!connected) {
        wait_handles[0] = connect.hEvent;
        if (process) wait_handles[wait_count++] = process;
        wait_result = WaitForMultipleObjects(wait_count, wait_handles, FALSE, 15000);
        if (wait_result != WAIT_OBJECT_0 ||
            !GetOverlappedResult(pipe, &connect, &transferred, FALSE)) {
            CancelIoEx(pipe, &connect);
            CloseHandle(connect.hEvent);
            return false;
        }
    }
    CloseHandle(connect.hEvent);
    utf8_length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, script, -1,
                                      NULL, 0, NULL, NULL);
    if (utf8_length <= 0) goto cleanup;
    utf8 = (char *)malloc((size_t)utf8_length);
    if (!utf8) goto cleanup;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, script, -1,
                            utf8, utf8_length, NULL, NULL) != utf8_length) goto cleanup;
    {
        uint32_t payload_length = (uint32_t)(utf8_length - 1);
        ok = write_pipe_bytes(pipe, (const unsigned char *)&payload_length,
                              sizeof(payload_length)) &&
             write_pipe_bytes(pipe, (const unsigned char *)utf8, payload_length) &&
             FlushFileBuffers(pipe);
    }

cleanup:
    DisconnectNamedPipe(pipe);
    free(utf8);
    return ok;
}
