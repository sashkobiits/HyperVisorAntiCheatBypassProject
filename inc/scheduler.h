#pragma once
#include <ntddk.h>

// --- Cooperative Scheduler for Hidden Core ---

// High-resolution time function (RDTSC Wrapper)
inline ULONG64 GetTime() {
    return __rdtsc();
}

// Convert Milliseconds to CPU Cycles (Approximate for 3GHz)
// 1 ms = ~3,000,000 cycles
#define MS_TO_CYCLES(ms) ((ms) * 3000000ULL)

// Generic Job Interface
struct Job {
    bool IsActive;
    ULONG64 NextRunTime;
    ULONG64 IntervalCycles; // "DeltaTime" / Wait time
    void (*Execute)(void);  // Function Pointer to logic
};

// The Scheduler Class (Simple C-style for Kernel)
class Scheduler {
public:
    static const int MAX_JOBS = 16;
    Job Jobs[MAX_JOBS];
    int JobCount;

    void Init() {
        JobCount = 0;
        RtlZeroMemory(Jobs, sizeof(Jobs));
    }

    // Add a task to the loop
    // intervalMs: How often to run (e.g., 16ms for 60Hz)
    void AddJob(void (*func)(void), int intervalMs, bool startActive = false) {
        if (JobCount >= MAX_JOBS) return;
        Jobs[JobCount].Execute = func;
        Jobs[JobCount].IntervalCycles = MS_TO_CYCLES(intervalMs);
        Jobs[JobCount].IsActive = startActive;
        Jobs[JobCount].NextRunTime = 0;
        JobCount++;
    }

    // Call this inside the Hidden Core's infinite loop
    void Update() {
        ULONG64 current = GetTime();
        
        for (int i = 0; i < JobCount; i++) {
            if (!Jobs[i].IsActive) continue;

            if (current >= Jobs[i].NextRunTime) {
                // Execute the Logic
                Jobs[i].Execute();
                
                // Schedule next run (Non-blocking wait)
                Jobs[i].NextRunTime = current + Jobs[i].IntervalCycles;
            }
        }
    }
};

extern Scheduler g_Scheduler;
