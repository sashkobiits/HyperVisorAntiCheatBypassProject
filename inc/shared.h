#pragma once

#if defined(__GNUC__) || defined(_MSC_VER)
#include <stdint.h>
#else
// Fallback if no stdint (rare)
typedef unsigned long long uint64_t;
typedef unsigned int       uint32_t;
typedef int                int32_t;
typedef unsigned char      uint8_t;
#endif

typedef unsigned char      bool_t; // 'bool' size can vary

#define MAGIC_SIGNATURE 0x8A29F1E0D4C3B7A5

#pragma pack(push, 1)
struct InputRingBuffer {
    uint8_t Buffer[32];
    int32_t Head; // Write Index (Overlay)
    int32_t Tail; // Read Index (Hidden Core)
};

struct BridgeData {
    uint64_t Magic;         // Signature for the Hidden Core to find: 0x8A29F1E0D4C3B7A5
    int32_t MouseX;
    int32_t MouseY;
    bool_t LeftMouseDown;
    bool_t ShowMenu;        // Toggled by INSERT
    
    InputRingBuffer Keyboard;
    
    uint32_t TargetPID;     // PID of the game process (set by Overlay)
    uint32_t ScreenWidth;   // Info from Windows
    uint32_t ScreenHeight;
    uint32_t IsConnected;   // Handshake: 0 = Waiting, 1 = Connected (Set by Hypervisor)
    uint64_t DebugVramAddr; // Debug: Address the core is writing to

    // --- COMMAND CHANNEL (Loader) ---
    uint32_t Command;       // 0=None, 1=LoadModule
    uint32_t PayloadSize;   // Size of data in the buffer
    uint8_t  PayloadBuffer[1024 * 1024]; // 1MB Transfer Buffer for .EFI files
};
#pragma pack(pop)

// --- EPT Screenshot Protection Globals ---
extern volatile unsigned long long g_VramPhysStart;
extern volatile unsigned long long g_VramPhysEnd;
extern volatile bool g_ShouldHideOverlay;
extern volatile bool g_OverlayVisible;

