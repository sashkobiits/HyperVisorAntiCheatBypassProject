#pragma once
#include "shared.h"

// Standard PCI Configuration Space Offsets
#define PCI_VENDOR_ID           0x00
#define PCI_DEVICE_ID           0x02
#define PCI_COMMAND             0x04
#define PCI_STATUS              0x06
#define PCI_CLASS_REVISION      0x08
#define PCI_HEADER_TYPE         0x0E
#define PCI_BAR0                0x10
#define PCI_BAR1                0x14
#define PCI_BAR2                0x18
#define PCI_BAR3                0x1C
#define PCI_BAR4                0x20
#define PCI_BAR5                0x24

// PCI Class Codes
#define PCI_CLASS_DISPLAY       0x03

// Helper to read PCI Config Space via I/O Ports (0xCF8 / 0xCFC)
// Note: This must be run from Ring 0 (Kernel) or our Hidden Core
class Pci {
public:
    static void Out32(uint16_t port, uint32_t val) {
        __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
    }

    static uint32_t In32(uint16_t port) {
        uint32_t ret;
        __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
        return ret;
    }

    static uint32_t Read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
        uint32_t address = (1 << 31) | (bus << 16) | (device << 11) | (function << 8) | (offset & 0xFC);
        Out32(0xCF8, address);
        return In32(0xCFC);
    }

    static uint16_t Read16(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
        uint32_t address = (1 << 31) | (bus << 16) | (device << 11) | (function << 8) | (offset & 0xFC);
        Out32(0xCF8, address);
        return (uint16_t)((In32(0xCFC) >> ((offset & 2) * 8)) & 0xFFFF);
    }

    static uint64_t GetBarPhysical(uint8_t bus, uint8_t device, uint8_t func, uint8_t barIndex) {
        // Read the BAR (32-bit)
        // Note: 64-bit BARs consume two slots (BARn and BARn+1)
        // For simplicity, we assume the VRAM BAR is often 64-bit prefetchable.
        
        uint32_t barLow = Read32(bus, device, func, PCI_BAR0 + (barIndex * 4));
        uint32_t barHigh = 0;
        
        // Check if 64-bit memory space (Type 0x2 in bottom 4 bits)
        if ((barLow & 0x06) == 0x04) {
            barHigh = Read32(bus, device, func, PCI_BAR0 + ((barIndex + 1) * 4));
        }

        // Mask out the flag bits (bottom 4 bits) to get pure address
        uint64_t physAddr = ((uint64_t)barHigh << 32) | (barLow & ~0xF);
        return physAddr;
    }

    struct GraphicsDevice {
        uint64_t physicalAddress;
        uint64_t size;
        bool found;
    };

    struct PciLocation {
        uint8_t bus;
        uint8_t dev;
        uint8_t func;
        uint8_t barIndex;
        bool found;
    };

    // Scans all PCI devices to find which one owns the given Physical Address
    static PciLocation FindPciDeviceByAddress(uint64_t targetAddr) {
        for (uint16_t bus = 0; bus < 256; bus++) {
            for (uint8_t dev = 0; dev < 32; dev++) {
                if (Read16((uint8_t)bus, dev, 0, PCI_VENDOR_ID) == 0xFFFF) continue;

                // Check all functions (multi-function devices)
                // Simplified: checking function 0 for now, ideally check Header Type bit 7
                
                for (int bar = 0; bar < 6; bar++) {
                    uint64_t barAddr = GetBarPhysical((uint8_t)bus, dev, 0, bar);
                    if (barAddr == 0) continue;

                    // We don't know the size securely without writing to it (dangerous).
                    // But usually VRAM BARs are large (>= 16MB) and aligned.
                    // If the Target Address (GOP) matches the BAR Start exactly, it's a match.
                    // Or if Target is within [BAR, BAR + 256MB] (Assuming typical VRAM).
                    
                    // Exact match or close enough (GOP often points to start of VRAM)
                    if (targetAddr >= barAddr && targetAddr < (barAddr + 0x10000000)) { 
                        return { (uint8_t)bus, dev, 0, (uint8_t)bar, true };
                    }
                }
            }
        }
        return { 0, 0, 0, 0, false };
    }

    static uint64_t GetBarSize(uint8_t bus, uint8_t dev, uint8_t func, uint8_t barIndex) {
        // To get size, we typically write 0xFFFFFFFF to BAR, read back, then restore.
        // This is dangerous on a live system.
        // For this "Product Grade" implementation, we will rely on the PREFETCHABLE bit.
        // VRAM is almost always "Prefetchable" (Bit 3 set in BAR).
        // MMIO registers are "Non-Prefetchable".
        
        uint32_t barLow = Read32(bus, dev, func, PCI_BAR0 + (barIndex * 4));
        
        // Bit 3 = Prefetchable?
        if (barLow & 0x08) return 1; // Mark as "Big/VRAM" candidate
        return 0; // Mark as "Small/MMIO"
    }

    static GraphicsDevice FindPrimaryGPU() {
        for (uint16_t bus = 0; bus < 256; bus++) {
            for (uint8_t dev = 0; dev < 32; dev++) {
                if (Read16((uint8_t)bus, dev, 0, PCI_VENDOR_ID) == 0xFFFF) continue;

                uint32_t classRev = Read32((uint8_t)bus, dev, 0, PCI_CLASS_REVISION);
                uint8_t baseClass = (classRev >> 24) & 0xFF;

                if (baseClass == PCI_CLASS_DISPLAY) {
                    // Found GPU. Identify VRAM BAR.
                    uint64_t bar0 = GetBarPhysical((uint8_t)bus, dev, 0, 0);
                    uint64_t bar1 = GetBarPhysical((uint8_t)bus, dev, 0, 1);
                    
                    // Heuristic: NVIDIA Pascal/Turing+ usually uses BAR1 for VRAM.
                    // Intel/AMD might use BAR0.
                    // We check the "Prefetchable" bit.
                    
                    bool bar0_prefetch = (Read32((uint8_t)bus, dev, 0, PCI_BAR0) & 0x08);
                    bool bar1_prefetch = (Read32((uint8_t)bus, dev, 0, PCI_BAR1) & 0x08);
                    
                    if (bar1_prefetch && bar1 > 0) {
                         return { bar1, 0, true }; // Use BAR1 (Likely NVIDIA VRAM)
                    }
                    if (bar0_prefetch && bar0 > 0) {
                         return { bar0, 0, true }; // Use BAR0
                    }
                    
                    // Fallback: If neither is prefetchable, assume BAR0 if it's not 0
                    if (bar0 > 0) return { bar0, 0, true };
                    if (bar1 > 0) return { bar1, 0, true };
                }
            }
        }
        return { 0, 0, false };
    }
};
