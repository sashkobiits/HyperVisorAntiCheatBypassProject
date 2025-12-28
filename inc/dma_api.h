#pragma once
#include <stddef.h>
#include "shared.h" 

// --- DMA Namespace: Memory Access API ---
namespace DMA {
    
    // Initialize (e.g., find system CR3)
    void Init();

    // Set the target process Directory Table Base (CR3)
    void SetTargetProcess(uint64_t cr3);

    // Read Virtual Memory (by walking Page Tables)
    // T must be a POD type
    template <typename T>
    T Read(uint64_t address);

    // Write Virtual Memory
    template <typename T>
    void Write(uint64_t address, T value);

    // Read raw bytes (for structs)
    bool ReadBuffer(uint64_t address, void* buffer, size_t size);
    
    // Helper: Convert Virtual Address to Physical Address using current CR3
    uint64_t VirtualToPhysical(uint64_t virtualAddress);

    // --- Input Bridge Scanner ---
    bool FindInputBridge();
    volatile BridgeData* GetBridge();
}

// Implementation of Templates
template <typename T>
T DMA::Read(uint64_t address) {
    T buffer;
    if (ReadBuffer(address, &buffer, sizeof(T))) {
        return buffer;
    }
    return T(); // Return zeroed if fail
}

template <typename T>
void DMA::Write(uint64_t address, T value) {
    // Write logic implemented in .cpp
}

