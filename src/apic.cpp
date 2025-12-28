#include "../inc/ntddk.h"
#include "../inc/config.h"

// Local APIC Registers (Memory Mapped)
#define LAPIC_ICR_LOW  0xFEE00300
#define LAPIC_ICR_HIGH 0xFEE00310

// APIC Command Constants
#define APIC_INIT       0x00000500
#define APIC_STARTUP    0x00000600
#define APIC_ASSERT     0x00004000
#define APIC_LEVEL      0x00004000
#define APIC_DEST_FIELD 0x00000000 // Physical Destination Mode

// Helper to write to physical memory (APIC Registers are MMIO)
// In Identity Mapped EFI, we just write to the address.
void WritePhysical(UINT64 PhysicalAddress, UINT32 Value) {
    *(volatile UINT32*)PhysicalAddress = Value;
}

// Simple Busy Loop Delay
void DelayLoops(UINT64 loops) {
    for (volatile UINT64 i = 0; i < loops; i++) {
        _mm_pause();
    }
}

// ---------------------------------------------------------
// The Magic Sequence: INIT -> SIPI -> SIPI
// ---------------------------------------------------------
void WakeUpHiddenCore(int HiddenCoreHardwareID, UINT64 TrampolinePhysicalAddress) {
    // 1. Calculate the Vector
    UINT32 Vector = (UINT32)(TrampolinePhysicalAddress >> 12);
    
    if (Vector > 0xFF) {
        return;
    }

    // 2. Send INIT IPI (Reset the core)
    WritePhysical(LAPIC_ICR_HIGH, (HiddenCoreHardwareID << 24));
    WritePhysical(LAPIC_ICR_LOW, APIC_INIT | APIC_LEVEL | APIC_ASSERT);
    
    // Wait ~10ms
    DelayLoops(1000000);

    // 3. Send SIPI (Start-up IPI) - Attempt 1
    WritePhysical(LAPIC_ICR_HIGH, (HiddenCoreHardwareID << 24));
    WritePhysical(LAPIC_ICR_LOW, APIC_STARTUP | APIC_ASSERT | Vector);

    // Wait ~200us
    DelayLoops(10000);

    // 4. Send SIPI (Start-up IPI) - Attempt 2
    WritePhysical(LAPIC_ICR_HIGH, (HiddenCoreHardwareID << 24));
    WritePhysical(LAPIC_ICR_LOW, APIC_STARTUP | APIC_ASSERT | Vector);
}
