#include "monitor_state.h"

#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <pdhmsg.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "iphlpapi.lib")

static ULONGLONG filetime_value(FILETIME value) {
    ULARGE_INTEGER combined;
    combined.LowPart = value.dwLowDateTime;
    combined.HighPart = value.dwHighDateTime;
    return combined.QuadPart;
}

static bool pdh_value(PDH_HCOUNTER counter, double *value) {
    PDH_FMT_COUNTERVALUE formatted;
    DWORD type = 0;
    PDH_STATUS status = PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, &type, &formatted);
    if (status != ERROR_SUCCESS ||
        (formatted.CStatus != PDH_CSTATUS_VALID_DATA && formatted.CStatus != PDH_CSTATUS_NEW_DATA)) return false;
    *value = formatted.doubleValue > 0.0 ? formatted.doubleValue : 0.0;
    return true;
}

static bool pdh_array_sum(PDH_HCOUNTER counter, double *value) {
    DWORD size = 0;
    DWORD count = 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *items = NULL;
    PDH_STATUS status;
    DWORD i;
    double total = 0.0;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, NULL);
    if (status != PDH_MORE_DATA || size == 0) return false;
    items = (PDH_FMT_COUNTERVALUE_ITEM_W *)malloc(size);
    if (!items) return false;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items);
    if (status != ERROR_SUCCESS) {
        free(items);
        return false;
    }
    for (i = 0; i < count; ++i) {
        if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
            items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) {
            if (items[i].FmtValue.doubleValue > 0.0) total += items[i].FmtValue.doubleValue;
        }
    }
    free(items);
    *value = total;
    return true;
}

static bool pdh_array_max(PDH_HCOUNTER counter, double *value) {
    DWORD size = 0;
    DWORD count = 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *items = NULL;
    PDH_STATUS status;
    DWORD i;
    double maximum = 0.0;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, NULL);
    if (status != PDH_MORE_DATA || size == 0) return false;
    items = (PDH_FMT_COUNTERVALUE_ITEM_W *)malloc(size);
    if (!items) return false;
    status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items);
    if (status != ERROR_SUCCESS) {
        free(items);
        return false;
    }
    for (i = 0; i < count; ++i) {
        if ((items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
             items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) &&
            items[i].FmtValue.doubleValue > maximum) {
            maximum = items[i].FmtValue.doubleValue;
        }
    }
    free(items);
    *value = maximum;
    return true;
}

static void monitor_push(MonitorState *monitor, double cpu, double memory,
                         double disk_read, double disk_write,
                         double network_down, double network_up,
                         double ethernet_down, double ethernet_up,
                         double wifi_down, double wifi_up, double gpu) {
    int index;
    if (monitor->count == MONITOR_HISTORY) {
        memmove(monitor->cpu, monitor->cpu + 1, sizeof(monitor->cpu) - sizeof(monitor->cpu[0]));
        memmove(monitor->memory, monitor->memory + 1, sizeof(monitor->memory) - sizeof(monitor->memory[0]));
        memmove(monitor->disk_read, monitor->disk_read + 1, sizeof(monitor->disk_read) - sizeof(monitor->disk_read[0]));
        memmove(monitor->disk_write, monitor->disk_write + 1, sizeof(monitor->disk_write) - sizeof(monitor->disk_write[0]));
        memmove(monitor->network_down, monitor->network_down + 1, sizeof(monitor->network_down) - sizeof(monitor->network_down[0]));
        memmove(monitor->network_up, monitor->network_up + 1, sizeof(monitor->network_up) - sizeof(monitor->network_up[0]));
        memmove(monitor->ethernet_down, monitor->ethernet_down + 1, sizeof(monitor->ethernet_down) - sizeof(monitor->ethernet_down[0]));
        memmove(monitor->ethernet_up, monitor->ethernet_up + 1, sizeof(monitor->ethernet_up) - sizeof(monitor->ethernet_up[0]));
        memmove(monitor->wifi_down, monitor->wifi_down + 1, sizeof(monitor->wifi_down) - sizeof(monitor->wifi_down[0]));
        memmove(monitor->wifi_up, monitor->wifi_up + 1, sizeof(monitor->wifi_up) - sizeof(monitor->wifi_up[0]));
        memmove(monitor->gpu, monitor->gpu + 1, sizeof(monitor->gpu) - sizeof(monitor->gpu[0]));
        index = MONITOR_HISTORY - 1;
    } else {
        index = monitor->count++;
    }
    monitor->cpu[index] = cpu;
    monitor->memory[index] = memory;
    monitor->disk_read[index] = disk_read;
    monitor->disk_write[index] = disk_write;
    monitor->network_down[index] = network_down;
    monitor->network_up[index] = network_up;
    monitor->ethernet_down[index] = ethernet_down;
    monitor->ethernet_up[index] = ethernet_up;
    monitor->wifi_down[index] = wifi_down;
    monitor->wifi_up[index] = wifi_up;
    monitor->gpu[index] = gpu;
}

static void sample_interface_activity(InterfaceActivityState *activity, ULONG interface_type,
                                      double *down, double *up) {
    PMIB_IF_TABLE2 table = NULL;
    ULONGLONG received = 0;
    ULONGLONG sent = 0;
    ULONGLONG tick = GetTickCount64();
    ULONG i;
    bool connected = false;
    *down = 0.0;
    *up = 0.0;
    if (GetIfTable2(&table) != NO_ERROR) {
        activity->connected = false;
        activity->sample_ready = false;
        return;
    }
    for (i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2 *row = &table->Table[i];
        if (row->Type != interface_type ||
            row->OperStatus != IfOperStatusUp ||
            row->MediaConnectState != MediaConnectStateConnected ||
            !row->InterfaceAndOperStatusFlags.HardwareInterface) continue;
        connected = true;
        received += row->InOctets;
        sent += row->OutOctets;
    }
    FreeMibTable(table);
    activity->connected = connected;
    if (connected && activity->sample_ready && tick > activity->previous_tick &&
        received >= activity->previous_in && sent >= activity->previous_out) {
        double seconds = (tick - activity->previous_tick) / 1000.0;
        *down = (received - activity->previous_in) / seconds;
        *up = (sent - activity->previous_out) / seconds;
    }
    activity->previous_in = received;
    activity->previous_out = sent;
    activity->previous_tick = tick;
    activity->sample_ready = connected;
}

void monitor_state_sample(MonitorState *monitor) {
    FILETIME idle_time;
    FILETIME kernel_time;
    FILETIME user_time;
    MEMORYSTATUSEX memory;
    ULONGLONG idle;
    ULONGLONG kernel;
    ULONGLONG user;
    double cpu = 0.0;
    double memory_percent = 0.0;
    double disk_read = 0.0;
    double disk_write = 0.0;
    double network_down = 0.0;
    double network_up = 0.0;
    double ethernet_down = 0.0;
    double ethernet_up = 0.0;
    double wifi_down = 0.0;
    double wifi_up = 0.0;
    double gpu = 0.0;
    double gpu_memory = 0.0;

    if (GetSystemTimes(&idle_time, &kernel_time, &user_time)) {
        idle = filetime_value(idle_time);
        kernel = filetime_value(kernel_time);
        user = filetime_value(user_time);
        if (monitor->cpu_ready) {
            ULONGLONG idle_delta = idle - monitor->previous_idle;
            ULONGLONG total_delta = (kernel - monitor->previous_kernel) + (user - monitor->previous_user);
            if (total_delta > 0 && idle_delta <= total_delta) {
                cpu = 100.0 * (double)(total_delta - idle_delta) / (double)total_delta;
            }
        }
        monitor->previous_idle = idle;
        monitor->previous_kernel = kernel;
        monitor->previous_user = user;
        monitor->cpu_ready = true;
    }

    memset(&memory, 0, sizeof(memory));
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        monitor->memory_load = memory.dwMemoryLoad;
        monitor->memory_total = memory.ullTotalPhys;
        monitor->memory_used = memory.ullTotalPhys - memory.ullAvailPhys;
        memory_percent = (double)memory.dwMemoryLoad;
    }

    if (monitor->disk_query && PdhCollectQueryData(monitor->disk_query) == ERROR_SUCCESS) {
        if (monitor->disk_ready) {
            pdh_value(monitor->disk_read_counter, &disk_read);
            pdh_value(monitor->disk_write_counter, &disk_write);
        }
        if (monitor->network_ready) {
            pdh_array_sum(monitor->network_down_counter, &network_down);
            pdh_array_sum(monitor->network_up_counter, &network_up);
        }
        if (monitor->gpu_ready) {
            pdh_array_max(monitor->gpu_counter, &gpu);
        }
        if (monitor->gpu_memory_ready) {
            pdh_array_sum(monitor->gpu_memory_counter, &gpu_memory);
            monitor->gpu_memory_used = gpu_memory > 0.0 ? (ULONGLONG)gpu_memory : 0;
        }
        if (gpu > 100.0) gpu = 100.0;
    }

    sample_interface_activity(&monitor->ethernet_activity, IF_TYPE_ETHERNET_CSMACD,
                              &ethernet_down, &ethernet_up);
    sample_interface_activity(&monitor->wifi_activity, IF_TYPE_IEEE80211,
                              &wifi_down, &wifi_up);

    monitor_push(monitor, cpu, memory_percent, disk_read, disk_write, network_down, network_up,
                 ethernet_down, ethernet_up, wifi_down, wifi_up, gpu);
}

void monitor_state_init(MonitorState *monitor) {
    bool disk_read_added = false;
    bool disk_write_added = false;
    bool network_down_added = false;
    bool network_up_added = false;
    bool gpu_added = false;
    bool gpu_memory_added = false;
    memset(monitor, 0, sizeof(*monitor));
    monitor->logical_processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if (PdhOpenQueryW(NULL, 0, &monitor->disk_query) == ERROR_SUCCESS) {
        disk_read_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                 L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", 0,
                                                 &monitor->disk_read_counter) == ERROR_SUCCESS;
        disk_write_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", 0,
                                                  &monitor->disk_write_counter) == ERROR_SUCCESS;
        network_down_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                    L"\\Network Interface(*)\\Bytes Received/sec", 0,
                                                    &monitor->network_down_counter) == ERROR_SUCCESS;
        network_up_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\Network Interface(*)\\Bytes Sent/sec", 0,
                                                  &monitor->network_up_counter) == ERROR_SUCCESS;
        gpu_added = PdhAddEnglishCounterW(monitor->disk_query,
                                           L"\\GPU Engine(*)\\Utilization Percentage", 0,
                                           &monitor->gpu_counter) == ERROR_SUCCESS;
        gpu_memory_added = PdhAddEnglishCounterW(monitor->disk_query,
                                                  L"\\GPU Process Memory(*)\\Dedicated Usage", 0,
                                                  &monitor->gpu_memory_counter) == ERROR_SUCCESS;
        monitor->disk_ready = disk_read_added && disk_write_added;
        monitor->network_ready = network_down_added && network_up_added;
        monitor->gpu_ready = gpu_added;
        monitor->gpu_memory_ready = gpu_memory_added;
        if ((monitor->disk_ready || monitor->network_ready || monitor->gpu_ready ||
             monitor->gpu_memory_ready) &&
            PdhCollectQueryData(monitor->disk_query) == ERROR_SUCCESS) {
            monitor_state_sample(monitor);
            return;
        }
        PdhCloseQuery(monitor->disk_query);
        monitor->disk_query = NULL;
    }
    monitor_state_sample(monitor);
}

void monitor_state_cleanup(MonitorState *monitor) {
    if (!monitor) return;
    if (monitor->disk_query) PdhCloseQuery(monitor->disk_query);
    memset(monitor, 0, sizeof(*monitor));
}


