#include "../../inc/dma_api.h"
#include "../../inc/ntddk.h"

// Globals
uint64_t g_TargetCR3 = 0;
volatile BridgeData* g_InputBridge = nullptr;

namespace DMA {

    void Init() {
        // In VMX Root Mode (Host), we are typically Identity Mapped (1:1).
        // Accessing (void*)0x1000 reads Physical Address 0x1000.
    }

    // Direct Physical Memory Read (Assumes Identity Mapping in Host)
    template <typename T>
    T ReadPhys(uint64_t physAddr) {
        return *(volatile T*)(physAddr);
    }

    void SetTargetProcess(uint64_t cr3) {
        g_TargetCR3 = cr3;
    }

    // Bare Metal Page Walker
    uint64_t VirtualToPhysical(uint64_t virtualAddress) {
        if (!g_TargetCR3) return 0;

        uint64_t pml4_index = (virtualAddress >> 39) & 0x1FF;
        uint64_t pdpt_index = (virtualAddress >> 30) & 0x1FF;
        uint64_t pd_index   = (virtualAddress >> 21) & 0x1FF;
        uint64_t pt_index   = (virtualAddress >> 12) & 0x1FF;

        // 1. Read PML4 Entry
        uint64_t pml4e = ReadPhys<uint64_t>((g_TargetCR3 & ~0xFFF) + (pml4_index * 8));
        if (!(pml4e & 1)) return 0; // Not Present

        // 2. Read PDPT Entry
        uint64_t pdpte = ReadPhys<uint64_t>((pml4e & 0x000FFFFFFFFFF000ull) + (pdpt_index * 8));
        if (!(pdpte & 1)) return 0;

        // Check for 1GB Page
        if (pdpte & 0x80) { 
            return (pdpte & 0x000FFFFFC0000000ull) + (virtualAddress & 0x3FFFFFFF);
        }

        // 3. Read PD Entry
        uint64_t pde = ReadPhys<uint64_t>((pdpte & 0x000FFFFFFFFFF000ull) + (pd_index * 8));
        if (!(pde & 1)) return 0;

        // Check for 2MB Page
        if (pde & 0x80) {
            return (pde & 0x000FFFFFFFE00000ull) + (virtualAddress & 0x1FFFFF);
        }

        // 4. Read PT Entry
        uint64_t pte = ReadPhys<uint64_t>((pde & 0x000FFFFFFFFFF000ull) + (pt_index * 8));
        if (!(pte & 1)) return 0;

        // 5. Final Physical Address
        return (pte & 0x000FFFFFFFFFF000ull) + (virtualAddress & 0xFFF);
    }

    bool ReadBuffer(uint64_t address, void* buffer, size_t size) {
        if (!address || !buffer) return false;
        
        uint64_t physAddr = VirtualToPhysical(address);
        if (!physAddr) return false;

        // memcpy is not available in bare metal usually, use a loop
        char* src = (char*)physAddr;
        char* dst = (char*)buffer;
        for(size_t i=0; i<size; i++) {
            dst[i] = src[i];
        }
        return true;
    }

    // --- SCANNER ---
    // Scans Physical RAM for the "Input Bridge" signature.
    bool FindInputBridge() {
        if (g_InputBridge) {
            // Validate it's still there
             if (g_InputBridge->Magic == MAGIC_SIGNATURE) return true;
             g_InputBridge = nullptr; // Lost connection
        }

        // Brute force scan first 4GB of RAM (Physical)
        // Optimization: Scan every 4KB (Page Alignment)
        
        for (uint64_t phys = 0x1000; phys < 0x200000000ULL; phys += 0x1000) {
            // Check first 512 bytes of page for signature
            for (int offset = 0; offset < 512; offset += 8) {
                 uint64_t val = ReadPhys<uint64_t>(phys + offset);
                 if (val == MAGIC_SIGNATURE) {
                     g_InputBridge = (volatile BridgeData*)(phys + offset);
                     return true;
                 }
            }
        }
        return false;
    }
    
    volatile BridgeData* GetBridge() {
        return g_InputBridge;
    }
}


