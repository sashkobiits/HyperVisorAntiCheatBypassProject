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
    static uint32_t Read32(uint8_t bus, uint8_t device, uint8_t func, uint8_t offset) {
        uint32_t address = (uint32_t)((1 << 31) | (bus << 16) | (device << 11) | (func << 8) | (offset & 0xFC));
        __outdword(0xCF8, address);
        return __indword(0xCFC);
    }

    static uint16_t Read16(uint8_t bus, uint8_t device, uint8_t func, uint8_t offset) {
        uint32_t address = (uint32_t)((1 << 31) | (bus << 16) | (device << 11) | (func << 8) | (offset & 0xFC));
        __outdword(0xCF8, address);
        return (uint16_t)((__indword(0xCFC) >> ((offset & 2) * 8)) & 0xFFFF);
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
        bool found;
    };

    static GraphicsDevice FindPrimaryGPU() {
        for (uint16_t bus = 0; bus < 256; bus++) {
            for (uint8_t dev = 0; dev < 32; dev++) {
                // Check if device exists (Vendor ID != 0xFFFF)
                if (Read16((uint8_t)bus, dev, 0, PCI_VENDOR_ID) == 0xFFFF) continue;

                // Check Class Code (High byte of offset 0x08 is Class, next is Subclass)
                // We read 32 bits at 0x08: [Revision][ProgIF][SubClass][Class]
                uint32_t classRev = Read32((uint8_t)bus, dev, 0, PCI_CLASS_REVISION);
                uint8_t baseClass = (classRev >> 24) & 0xFF;

                if (baseClass == PCI_CLASS_DISPLAY) {
                    // FOUND A GPU!
                    // Usually BAR0 is the Framebuffer (MMIO)
                    // Sometimes it's BAR2. We'll grab BAR0 for now (VRAM Aperture)
                    return { GetBarPhysical((uint8_t)bus, dev, 0, 0), true };
                }
            }
        }
        return { 0, false };
    }
};
