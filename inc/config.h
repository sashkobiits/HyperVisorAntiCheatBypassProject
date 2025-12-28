#pragma once
#include <ntddk.h>

// Configuration for the Hypervisor
typedef struct _HYPERVISOR_CONFIG {
    int TotalCores;        // Total physical cores available
    int CheatCoreID;       // The specific core ID to hijack for the "Service Core"
    UINT64 CheatMemory;    // Physical address reserved for the cheat logic
} HYPERVISOR_CONFIG, *PHYPERVISOR_CONFIG;

// Global configuration instance
extern HYPERVISOR_CONFIG g_Config;
