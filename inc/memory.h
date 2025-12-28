#pragma once
#include "ntddk.h"

// Helper to read virtual memory (Mockup for Prototype)
template <typename T>
T ReadVirtual(ULONG64 Address) {
    if (!Address) return T{};
    if (Address < 0x10000) return T{};
    return *(T*)(Address);
}
