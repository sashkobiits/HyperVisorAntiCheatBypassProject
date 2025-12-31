#pragma once
#include "shared.h"

#define MAX_PROCESSES 16

// A "Process" in our bare-metal OS is just a function pointer with some metadata.
// In the future, this will hold the separate Page Table (CR3) for true isolation.
typedef void (*EntryPoint_t)();

struct Process {
    bool Active;
    char Name[32];
    uint64_t BaseAddress;
    uint32_t Size;
    EntryPoint_t Entry;
    // Context State (for preemptive multitasking later)
    // uint64_t RSP, RIP, RFLAGS...
};

class Scheduler {
private:
    Process m_ProcessTable[MAX_PROCESSES];
    int m_CurrentPid;

public:
    void Init() {
        for(int i=0; i<MAX_PROCESSES; i++) m_ProcessTable[i].Active = false;
        m_CurrentPid = 0;
    }

    bool RegisterProcess(const char* name, void* entryPoint, uint32_t size) {
        for(int i=0; i<MAX_PROCESSES; i++) {
            if (!m_ProcessTable[i].Active) {
                m_ProcessTable[i].Active = true;
                m_ProcessTable[i].Entry = (EntryPoint_t)entryPoint;
                m_ProcessTable[i].Size = size;
                m_ProcessTable[i].BaseAddress = (uint64_t)entryPoint;
                
                // Simple strncpy
                for(int j=0; j<31; j++) {
                    m_ProcessTable[i].Name[j] = name[j];
                    if(name[j] == 0) break;
                }
                m_ProcessTable[i].Name[31] = 0;
                
                return true;
            }
        }
        return false; // Table full
    }

    void RunAll() {
        // Cooperative Scheduler: Run one update tick for every active process
        for(int i=0; i<MAX_PROCESSES; i++) {
            if (m_ProcessTable[i].Active && m_ProcessTable[i].Entry) {
                m_ProcessTable[i].Entry();
            }
        }
    }

    Process* GetProcessTable() { return m_ProcessTable; }
};