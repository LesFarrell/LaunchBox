#include "live_card_runtime.h"

#include "entry_kind.h"

#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <wlanapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wlanapi.lib")
#pragma comment(lib, "user32.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define PING_REFRESH_CYCLES 30
#define STORAGE_REFRESH_CYCLES 30

typedef struct {
    wchar_t *type;
    wchar_t *target;
    bool ok;
    ULONGLONG request_generation;
    wchar_t value[192];
    wchar_t detail[256];
} LiveCardResult;

typedef struct {
    HWND hwnd;
    UINT update_message;
    wchar_t *type;
    wchar_t *target;
    LiveCardResult *result;
} LiveCardRequest;

static wchar_t *live_wcsdup(const wchar_t *source) {
    size_t length;
    wchar_t *copy;
    if (!source) return NULL;
    length = wcslen(source);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) wcscpy_s(copy, length + 1, source);
    return copy;
}

LiveCardState *live_card_runtime_find(LiveCardRuntime *runtime, const wchar_t *type,
                                      const wchar_t *target, bool create) {
    int i;
    LiveCardState *state;
    if (!runtime || !card_type_is_live(type)) return NULL;
    if (!target) target = L"";
    for (i = 0; i < runtime->count; ++i) {
        state = &runtime->items[i];
        if (_wcsicmp(state->type, type) == 0 && _wcsicmp(state->target, target) == 0) return state;
    }
    if (!create) return NULL;
    if (runtime->count == runtime->capacity) {
        int capacity = runtime->capacity == 0 ? 8 : runtime->capacity * 2;
        LiveCardState *states = (LiveCardState *)realloc(runtime->items,
                                                         (size_t)capacity * sizeof(LiveCardState));
        if (!states) return NULL;
        runtime->items = states;
        runtime->capacity = capacity;
    }
    state = &runtime->items[runtime->count];
    memset(state, 0, sizeof(*state));
    state->type = live_wcsdup(type);
    state->target = live_wcsdup(target);
    if (!state->type || !state->target) {
        free(state->type);
        free(state->target);
        memset(state, 0, sizeof(*state));
        return NULL;
    }
    wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Waiting for update...");
    runtime->count++;
    return state;
}

static void sample_battery_card(LiveCardState *state) {
    SYSTEM_POWER_STATUS power;
    memset(&power, 0, sizeof(power));
    state->ready = true;
    if (!GetSystemPowerStatus(&power)) {
        state->ok = false;
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Battery unavailable");
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail), L"Windows could not read power status");
        return;
    }
    if (power.BatteryFlag == 128) {
        state->ok = false;
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"No battery detected");
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail),
                  power.ACLineStatus == 1 ? L"Connected to mains power" : L"Desktop or battery not present");
        return;
    }
    state->ok = true;
    if (power.BatteryLifePercent == 255) {
        wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Battery level unknown");
    } else {
        swprintf_s(state->value, ARRAY_COUNT(state->value), L"%u%%  \x00B7  %ls",
                   (unsigned)power.BatteryLifePercent,
                   power.ACLineStatus == 1 ? L"plugged in" : L"on battery");
    }
    if (power.BatteryLifeTime != (DWORD)-1 && power.ACLineStatus != 1) {
        swprintf_s(state->detail, ARRAY_COUNT(state->detail), L"Estimated %luh %lum remaining",
                   (unsigned long)(power.BatteryLifeTime / 3600),
                   (unsigned long)((power.BatteryLifeTime / 60) % 60));
    } else {
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail),
                  power.ACLineStatus == 1 ? L"Charging or fully charged" : L"Runtime estimate unavailable");
    }
}

static void copy_wifi_ssid(const DOT11_SSID *ssid, wchar_t *out, size_t out_count) {
    int needed;
    if (!ssid || ssid->uSSIDLength == 0) {
        wcscpy_s(out, out_count, L"Unknown network");
        return;
    }
    needed = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)ssid->ucSSID,
                                 (int)ssid->uSSIDLength, out, (int)out_count - 1);
    if (needed <= 0) {
        needed = MultiByteToWideChar(CP_ACP, 0, (const char *)ssid->ucSSID,
                                     (int)ssid->uSSIDLength, out, (int)out_count - 1);
    }
    if (needed < 0) needed = 0;
    out[needed] = L'\0';
}

static void sample_wifi_card(LiveCardState *state) {
    HANDLE client = NULL;
    DWORD negotiated = 0;
    PWLAN_INTERFACE_INFO_LIST interfaces = NULL;
    DWORD i;
    state->ready = true;
    state->ok = false;
    wcscpy_s(state->value, ARRAY_COUNT(state->value), L"Wi-Fi disconnected");
    wcscpy_s(state->detail, ARRAY_COUNT(state->detail), L"No connected wireless interface");
    if (WlanOpenHandle(2, NULL, &negotiated, &client) != ERROR_SUCCESS) return;
    if (WlanEnumInterfaces(client, NULL, &interfaces) != ERROR_SUCCESS) goto cleanup;
    for (i = 0; i < interfaces->dwNumberOfItems; ++i) {
        WLAN_INTERFACE_INFO *info = &interfaces->InterfaceInfo[i];
        WLAN_CONNECTION_ATTRIBUTES *connection = NULL;
        DWORD size = 0;
        WLAN_OPCODE_VALUE_TYPE opcode;
        wchar_t ssid[DOT11_SSID_MAX_LENGTH + 1];
        if (info->isState != wlan_interface_state_connected) continue;
        if (WlanQueryInterface(client, &info->InterfaceGuid, wlan_intf_opcode_current_connection,
                               NULL, &size, (PVOID *)&connection, &opcode) != ERROR_SUCCESS) continue;
        copy_wifi_ssid(&connection->wlanAssociationAttributes.dot11Ssid, ssid, ARRAY_COUNT(ssid));
        swprintf_s(state->value, ARRAY_COUNT(state->value), L"%ls  \x00B7  %lu%% signal",
                   ssid, (unsigned long)connection->wlanAssociationAttributes.wlanSignalQuality);
        swprintf_s(state->detail, ARRAY_COUNT(state->detail), L"Receive %.1f  \x00B7  transmit %.1f Mbps",
                   connection->wlanAssociationAttributes.ulRxRate / 1000.0,
                   connection->wlanAssociationAttributes.ulTxRate / 1000.0);
        state->ok = true;
        WlanFreeMemory(connection);
        break;
    }
cleanup:
    if (interfaces) WlanFreeMemory(interfaces);
    WlanCloseHandle(client, NULL);
}

static void run_storage_check(LiveCardResult *result) {
    ULARGE_INTEGER available;
    ULARGE_INTEGER total;
    ULARGE_INTEGER free_total;
    const wchar_t *path = result->target[0] ? result->target : L"C:\\";
    if (!GetDiskFreeSpaceExW(path, &available, &total, &free_total) || total.QuadPart == 0) {
        result->ok = false;
        wcscpy_s(result->value, ARRAY_COUNT(result->value), L"Storage unavailable");
        swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Could not read %ls", path);
        return;
    }
    result->ok = true;
    swprintf_s(result->value, ARRAY_COUNT(result->value), L"%.1f GB free  \x00B7  %.0f%% used",
               free_total.QuadPart / (1024.0 * 1024.0 * 1024.0),
               100.0 * (double)(total.QuadPart - free_total.QuadPart) / (double)total.QuadPart);
    swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls  \x00B7  %.1f GB total",
               path, total.QuadPart / (1024.0 * 1024.0 * 1024.0));
}

static void run_ping_check(LiveCardResult *result) {
    WSADATA wsa;
    ADDRINFOW hints;
    PADDRINFOW addresses = NULL;
    HANDLE icmp = INVALID_HANDLE_VALUE;
    unsigned char reply[sizeof(ICMP_ECHO_REPLY) + 64];
    static const char payload[] = "LaunchBox";
    DWORD replies;
    const wchar_t *target = result->target[0] ? result->target : L"1.1.1.1";
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) goto failed;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    if (GetAddrInfoW(target, NULL, &hints, &addresses) != 0 || !addresses) goto cleanup;
    icmp = IcmpCreateFile();
    if (icmp == INVALID_HANDLE_VALUE) goto cleanup;
    memset(reply, 0, sizeof(reply));
    replies = IcmpSendEcho(icmp, ((struct sockaddr_in *)addresses->ai_addr)->sin_addr.S_un.S_addr,
                           (LPVOID)payload, (WORD)(sizeof(payload) - 1), NULL,
                           reply, sizeof(reply), 1200);
    if (replies > 0) {
        PICMP_ECHO_REPLY echo = (PICMP_ECHO_REPLY)reply;
        if (echo->Status == IP_SUCCESS) {
            result->ok = true;
            swprintf_s(result->value, ARRAY_COUNT(result->value), L"Online  \x00B7  %lums",
                       (unsigned long)echo->RoundTripTime);
            swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Ping reply from %ls", target);
        } else {
            result->ok = false;
            wcscpy_s(result->value, ARRAY_COUNT(result->value), L"No ping reply");
            swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls returned ICMP status %lu",
                       target, (unsigned long)echo->Status);
        }
    } else {
        wcscpy_s(result->value, ARRAY_COUNT(result->value), L"No ping reply");
        swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"%ls did not respond", target);
    }
cleanup:
    if (icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(icmp);
    if (addresses) FreeAddrInfoW(addresses);
    WSACleanup();
    if (result->value[0]) return;
failed:
    wcscpy_s(result->value, ARRAY_COUNT(result->value), L"Ping unavailable");
    swprintf_s(result->detail, ARRAY_COUNT(result->detail), L"Could not resolve or ping %ls", target);
}

static DWORD WINAPI live_card_thread_proc(LPVOID parameter) {
    LiveCardRequest *request = (LiveCardRequest *)parameter;
    LiveCardResult *result = request->result;
    result->type = request->type;
    result->target = request->target;
    request->type = NULL;
    request->target = NULL;
    if (_wcsicmp(result->type, L"ping") == 0) run_ping_check(result);
    else run_storage_check(result);
    if (!PostMessageW(request->hwnd, request->update_message, 0, (LPARAM)result)) {
        free(result->type);
        free(result->target);
        free(result);
    }
    free(request->type);
    free(request->target);
    free(request);
    return 0;
}

static void start_live_card_fetch(LiveCardRuntime *runtime, LiveCardState *state) {
    LiveCardRequest *request;
    LiveCardResult *result;
    HANDLE thread;
    if (!runtime || !runtime->window || !runtime->update_message || !state || state->fetching) return;
    request = (LiveCardRequest *)calloc(1, sizeof(LiveCardRequest));
    if (!request) return;
    result = (LiveCardResult *)calloc(1, sizeof(LiveCardResult));
    if (!result) {
        free(request);
        return;
    }
    request->hwnd = runtime->window;
    request->update_message = runtime->update_message;
    request->result = result;
    result->request_generation = ++runtime->next_request_generation;
    state->request_generation = result->request_generation;
    request->type = live_wcsdup(state->type);
    request->target = live_wcsdup(state->target);
    if (!request->type || !request->target) {
        free(result);
        free(request->type);
        free(request->target);
        free(request);
        return;
    }
    state->fetching = true;
    thread = CreateThread(NULL, 0, live_card_thread_proc, request, 0, NULL);
    if (!thread) {
        state->fetching = false;
        free(result);
        free(request->type);
        free(request->target);
        free(request);
        return;
    }
    CloseHandle(thread);
}

static bool live_card_state_is_referenced(const EntryList *entries, const LiveCardState *state) {
    int i;
    for (i = 0; i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        const wchar_t *target = entry->command ? entry->command : L"";
        if (entry->card_type && _wcsicmp(entry->card_type, state->type) == 0 &&
            _wcsicmp(target, state->target) == 0) return true;
    }
    return false;
}

static void prune_live_card_states(LiveCardRuntime *runtime, const EntryList *entries) {
    int i = 0;
    while (i < runtime->count) {
        LiveCardState *state = &runtime->items[i];
        if (live_card_state_is_referenced(entries, state)) {
            i++;
            continue;
        }
        free(state->type);
        free(state->target);
        runtime->count--;
        if (i < runtime->count) {
            memmove(state, state + 1,
                    (size_t)(runtime->count - i) * sizeof(LiveCardState));
        }
        memset(&runtime->items[runtime->count], 0, sizeof(LiveCardState));
    }
}

void live_card_runtime_sample_all(LiveCardRuntime *runtime, const EntryList *entries) {
    int i;
    if (!runtime || !entries) return;
    prune_live_card_states(runtime, entries);
    for (i = 0; i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        if (card_type_is_live(entry->card_type)) {
            live_card_runtime_find(runtime, entry->card_type, entry->command, true);
        }
    }
    for (i = 0; i < runtime->count; ++i) {
        LiveCardState *state = &runtime->items[i];
        if (_wcsicmp(state->type, L"ping") == 0 || _wcsicmp(state->type, L"storage") == 0) {
            int refresh_cycles = _wcsicmp(state->type, L"ping") == 0
                ? PING_REFRESH_CYCLES
                : STORAGE_REFRESH_CYCLES;
            if (!state->fetching && !state->ready) {
                state->cycles_since_refresh = 0;
                start_live_card_fetch(runtime, state);
            } else if (state->ready && !state->fetching) {
                state->cycles_since_refresh++;
                if (state->cycles_since_refresh >= refresh_cycles) {
                    state->cycles_since_refresh = 0;
                    start_live_card_fetch(runtime, state);
                }
            }
        } else if (_wcsicmp(state->type, L"battery") == 0) {
            sample_battery_card(state);
        } else if (_wcsicmp(state->type, L"wifi") == 0) {
            sample_wifi_card(state);
        }
    }
}

void live_card_runtime_cleanup(LiveCardRuntime *runtime) {
    int i;
    if (!runtime) return;
    for (i = 0; i < runtime->count; ++i) {
        free(runtime->items[i].type);
        free(runtime->items[i].target);
    }
    free(runtime->items);
    runtime->items = NULL;
    runtime->count = 0;
    runtime->capacity = 0;
}


void live_card_runtime_init(LiveCardRuntime *runtime, HWND window,
                            UINT update_message) {
    if (!runtime) return;
    runtime->window = window;
    runtime->update_message = update_message;
}

void live_card_runtime_refresh(LiveCardRuntime *runtime, LiveCardState *state) {
    if (!runtime || !state || state->fetching) return;
    state->cycles_since_refresh = 0;
    if (_wcsicmp(state->type, L"ping") == 0 ||
        _wcsicmp(state->type, L"storage") == 0) {
        state->ready = false;
        wcscpy_s(state->value, ARRAY_COUNT(state->value),
                  _wcsicmp(state->type, L"ping") == 0
                      ? L"Checking host..." : L"Checking storage...");
        start_live_card_fetch(runtime, state);
    } else if (_wcsicmp(state->type, L"battery") == 0) {
        sample_battery_card(state);
    } else if (_wcsicmp(state->type, L"wifi") == 0) {
        sample_wifi_card(state);
    }
}

void live_card_runtime_apply_update(LiveCardRuntime *runtime, void *update) {
    LiveCardResult *result = (LiveCardResult *)update;
    LiveCardState *state = result
        ? live_card_runtime_find(runtime, result->type, result->target, false)
        : NULL;
    if (state && state->request_generation == result->request_generation) {
        state->fetching = false;
        state->ready = true;
        state->ok = result->ok;
        state->cycles_since_refresh = 0;
        wcscpy_s(state->value, ARRAY_COUNT(state->value), result->value);
        wcscpy_s(state->detail, ARRAY_COUNT(state->detail), result->detail);
    }
    if (result) {
        free(result->type);
        free(result->target);
        free(result);
    }
}

