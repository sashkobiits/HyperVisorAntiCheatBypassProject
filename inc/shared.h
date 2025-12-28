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

#define MAGIC_SIGNATURE 0x1337BEEFCAFE7331

#pragma pack(push, 1)
struct InputRingBuffer {
    uint8_t Buffer[32];
    int32_t Head; // Write Index (Overlay)
    int32_t Tail; // Read Index (Hidden Core)
};

struct BridgeData {
    uint64_t Magic;         // Signature for the Hidden Core to find: 0x1337BEEFCAFE7331
    int32_t MouseX;
    int32_t MouseY;
    bool_t LeftMouseDown;
    bool_t ShowMenu;        // Toggled by INSERT
    
    InputRingBuffer Keyboard;
    
    uint32_t TargetPID;     // PID of the game process (set by Overlay)
    uint32_t ScreenWidth;   // Info from Windows
    uint32_t ScreenHeight;
};
#pragma pack(pop)

// --- EPT Screenshot Protection Globals ---
extern volatile unsigned long long g_VramPhysStart;
extern volatile unsigned long long g_VramPhysEnd;
extern volatile bool g_ShouldHideOverlay;
extern volatile bool g_OverlayVisible;

