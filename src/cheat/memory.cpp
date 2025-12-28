#include <ntddk.h>
#include "../../inc/game_config.h"

// --- Kernel Safe Memory Reader ---
// In the Hypervisor "Service Core", we have direct physical memory access.
// However, for this prototype logic, we simulate standard Virtual Memory reading
// which is what you would do if you mapped the CR3 of the game process.

// Helper to read virtual memory (Mockup for Prototype)
// In a real Hypervisor, you would walk the EPT or Guest Page Tables.
template <typename T>
T ReadVirtual(ULONG64 Address) {
    // SECURITY WARNING: In a real driver, blindly reading pointers causes BSOD
    // if the address is invalid/paged out.
    // You must use MmIsAddressValid or safe copy functions.
    
    if (!Address) return T{};
    
    // Check if address is essentially valid (Kernel vs User range)
    // Simplified check
    if (Address < 0x10000) return T{};

    // For PROTOTYPE PURPOSES: We cast the address directly.
    // In the "Service Core", you are in Root Mode and can physically read this
    // if you translated the address correctly.
    // NOTE: On bare metal, bad read = crash.
    return *(T*)(Address);
}

// Follows a pointer chain: Base -> Offset1 -> Offset2 -> Final Address
ULONG64 ResolveChain(ULONG64 Base, ULONG64* Offsets, int Count) {
    ULONG64 Current = Base;
    for (int i = 0; i < Count - 1; i++) {
        Current = ReadVirtual<ULONG64>(Current + Offsets[i]);
        if (!Current) return 0;
    }
    return Current + Offsets[Count - 1];
}
