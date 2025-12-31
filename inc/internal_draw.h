#pragma once
#include "math.h"
#include <stdint.h>

#define MAX_DEBUG_ENEMIES 64

struct DebugEnemy {
    bool active;
    int x, y;
    int w, h;
    int health;
};

// Global shared list between Logic (Wallhack) and Renderer (Overlay)
extern DebugEnemy g_DebugEnemies[MAX_DEBUG_ENEMIES];

// Direct VRAM Drawing functions (implemented in hidden_core.cpp)
extern volatile uint32_t* g_VRAM;
extern uint64_t g_GopFramebufferBase; // New: Set by EFI Main, Read by Hidden Core
extern uint64_t g_GopFramebufferSize;
extern void InitGraphics();
extern void DrawRect(int x, int y, int w, int h, uint32_t color);
extern void DrawFillRect(int x, int y, int w, int h, uint32_t color);
extern void ConsolePrint(const char* msg);
