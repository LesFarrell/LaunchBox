#ifndef LAUNCHER_MONITOR_STATE_H
#define LAUNCHER_MONITOR_STATE_H

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x06010000
#endif

#include <stdbool.h>
#include <winsock2.h>
#include <windows.h>
#include <pdh.h>

#include "runtime/monitor_history.h"

typedef struct {
    bool connected;
    bool sample_ready;
    ULONGLONG previous_in;
    ULONGLONG previous_out;
    ULONGLONG previous_tick;
} InterfaceActivityState;

typedef struct {
    double cpu[MONITOR_HISTORY];
    double memory[MONITOR_HISTORY];
    double disk_read[MONITOR_HISTORY];
    double disk_write[MONITOR_HISTORY];
    double network_down[MONITOR_HISTORY];
    double network_up[MONITOR_HISTORY];
    double ethernet_down[MONITOR_HISTORY];
    double ethernet_up[MONITOR_HISTORY];
    double wifi_down[MONITOR_HISTORY];
    double wifi_up[MONITOR_HISTORY];
    double gpu[MONITOR_HISTORY];
    int count;
    ULONGLONG previous_idle;
    ULONGLONG previous_kernel;
    ULONGLONG previous_user;
    bool cpu_ready;
    DWORD logical_processors;
    DWORD memory_load;
    ULONGLONG memory_total;
    ULONGLONG memory_used;
    PDH_HQUERY disk_query;
    PDH_HCOUNTER disk_read_counter;
    PDH_HCOUNTER disk_write_counter;
    PDH_HCOUNTER network_down_counter;
    PDH_HCOUNTER network_up_counter;
    PDH_HCOUNTER gpu_counter;
    PDH_HCOUNTER gpu_memory_counter;
    bool disk_ready;
    bool network_ready;
    InterfaceActivityState ethernet_activity;
    InterfaceActivityState wifi_activity;
    bool gpu_ready;
    bool gpu_memory_ready;
    ULONGLONG gpu_memory_used;
} MonitorState;

void monitor_state_init(MonitorState *monitor);
void monitor_state_sample(MonitorState *monitor);
void monitor_state_cleanup(MonitorState *monitor);

#endif
