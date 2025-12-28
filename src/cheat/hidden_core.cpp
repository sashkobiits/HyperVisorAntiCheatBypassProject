#include "../../inc/scheduler.h"
#include "../../inc/dma_api.h"
#include "../../inc/shared.h"
#include "../../inc/pci.h"
#include "../../inc/internal_draw.h"
#include "../../inc/cheat_sdk.h"
#include "../../inc/ntddk.h" 

// --- GLOBAL CONTEXT ---
Scheduler g_Scheduler;
volatile uint32_t* g_VRAM = nullptr;
uint64_t g_VramSize = 0;
volatile bool g_ShouldHideOverlay = false;
volatile bool g_OverlayVisible = false;

// --- MODULE REGISTRY ---
ModuleEntry g_Modules[MAX_MODULES];
int g_ModuleCount = 0;
bool g_ConsoleOpen = false;

// --- EXTERNALS ---
extern void DrawConsole();
extern void ExecuteCommand(const char* input);
extern void ConsolePrint(const char* msg);
extern char MapVkToAscii(int vk);
extern bool StrEq(const char* a, const char* b); 
extern char g_InputBuffer[];
extern int g_InputIndex;

// --- PIXEL ENGINE ---
struct PixelBackup { uint32_t offset; uint32_t color; };
#define MAX_BACKUP 50000
PixelBackup g_BackupBuffer[MAX_BACKUP];
int g_BackupCount = 0;

void InitGraphics() {
    Pci::GraphicsDevice gpu = Pci::FindPrimaryGPU();
    if (gpu.found) g_VRAM = (volatile uint32_t*)gpu.physicalAddress;
}

void RestoreOverlay() {
    if (!g_VRAM) return;
    for (int i = 0; i < g_BackupCount; i++) {
        if (g_BackupBuffer[i].offset < (1920 * 1080))
            g_VRAM[g_BackupBuffer[i].offset] = g_BackupBuffer[i].color;
    }
    g_BackupCount = 0;
    g_OverlayVisible = false;
    _mm_sfence();
}

void Plot(int x, int y, uint32_t color) {
    if (x < 0 || x >= 1920 || y < 0 || y >= 1080) return;
    int offset = y * 1920 + x;
    if (g_BackupCount < MAX_BACKUP) {
        g_BackupBuffer[g_BackupCount].offset = offset;
        g_BackupBuffer[g_BackupCount].color = g_VRAM[offset];
        g_BackupCount++;
    }
    g_VRAM[offset] = color;
}

void DrawRect(int x, int y, int w, int h, uint32_t color) {
    for (int i = 0; i < w; i++) { Plot(x + i, y, color); Plot(x + i, y + h - 1, color); }
    for (int i = 0; i < h; i++) { Plot(x, y + i, color); Plot(x + w - 1, y + i, color); }
}

void DrawFillRect(int x, int y, int w, int h, uint32_t color) {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) Plot(x + i, y + j, color);
    }
}

// Cursor Drawer
void DrawCursor(int x, int y) {
    DrawFillRect(x, y, 10, 10, 0xFF00FF00); // Green Square Cursor
}

// --- MODULES ---
extern void RunWallhackLogic(); 

class WallhackModule : public ICheat {
public:
    const char* GetName() override { return "wallhack"; }
    void Init() override { ConsolePrint("Wallhack Started."); }
    void Update() override { RunWallhackLogic(); }
    void Unload() override { ConsolePrint("Wallhack Stopped."); }
};
WallhackModule g_Wallhack;

class AimbotModule : public ICheat {
public:
    const char* GetName() override { return "aimbot"; }
    void Init() override { ConsolePrint("Aimbot Initialized (Safe Mode)."); }
    void Update() override { }
    void Unload() override { ConsolePrint("Aimbot Unloaded."); }
};
AimbotModule g_Aimbot;

// --- MAIN LOOP ---

void ProcessInput() {
    volatile BridgeData* bridge = DMA::GetBridge();
    if (!bridge) return;

    // Drain Keyboard Queue
    int head = bridge->Keyboard.Head;
    int tail = bridge->Keyboard.Tail;

    while (tail != head) {
        unsigned char vk = bridge->Keyboard.Buffer[tail];
        tail = (tail + 1) % 32;

        if (vk == 0x2E) { // DELETE Key
            g_ConsoleOpen = !g_ConsoleOpen;
            if (g_ConsoleOpen) ConsolePrint("Console Opened.");
        }
        else if (g_ConsoleOpen) {
            if (vk == 0x0D) { // ENTER
                if (g_InputIndex > 0) {
                    ConsolePrint(g_InputBuffer); 
                    ExecuteCommand(g_InputBuffer);
                    for(int i=0; i<128; i++) g_InputBuffer[i] = 0;
                    g_InputIndex = 0;
                }
            }
            else if (vk == 0x08) { // BACKSPACE
                if (g_InputIndex > 0) {
                    g_InputBuffer[--g_InputIndex] = 0;
                }
            }
            else {
                char c = MapVkToAscii(vk);
                if (c && g_InputIndex < 127) {
                    g_InputBuffer[g_InputIndex++] = c;
                    g_InputBuffer[g_InputIndex] = 0;
                }
            }
        }
    }
    
    // Write back new Tail to signal we consumed input
    // Note: Writing to bridge requires us to verify we can write to that physical address.
    // If it's read-only mapped by OS, this might fail, but since we are bare metal writing physical RAM, it works.
    // However, the OS process might have it cached? No, volatile helps.
    // For now, we assume we can write.
    // const_cast because GetBridge returns volatile BridgeData* (usually implies read access logically but here it's R/W).
    ((BridgeData*)bridge)->Keyboard.Tail = tail;
}

void DrawScene() {
    if (!g_VRAM) return;
    
    // Check EPT protection flag
    if (g_ShouldHideOverlay) {
        if (g_OverlayVisible) RestoreOverlay();
        return;
    }
    if (g_OverlayVisible) RestoreOverlay();

    // 1. Draw Modules
    for (int i = 0; i < g_ModuleCount; i++) {
        if (g_Modules[i].IsRunning) {
            g_Modules[i].Instance->Update();
            // Note: Modules now must draw themselves via internal functions, 
            // they cannot rely on shared mem boxes.
        }
    }

    // 2. Draw Cursor (Input Test)
    volatile BridgeData* bridge = DMA::GetBridge();
    if (bridge) {
        DrawCursor(bridge->MouseX, bridge->MouseY);
    } else {
        // Draw "No Bridge" Warning
        DrawFillRect(10, 10, 20, 20, 0xFFFF0000); // Red square = No Input
    }

    // 3. Draw Console
    if (g_ConsoleOpen) {
        DrawConsole();
    }
    
    g_OverlayVisible = true;
    _mm_sfence();
}

extern "C" void CheatLoop() {
    InitGraphics();
    g_Scheduler.Init();

    g_Modules[g_ModuleCount++] = { "wallhack", &g_Wallhack, false };
    g_Modules[g_ModuleCount++] = { "aimbot", &g_Aimbot, false };

    ConsolePrint("Hypervisor Core Online.");
    ConsolePrint("Waiting for Input Bridge...");

    // Add Job to Scan for Bridge periodically
    g_Scheduler.AddJob([](){ DMA::FindInputBridge(); }, 1000, true); // Every 1 sec
    g_Scheduler.AddJob(ProcessInput, 16, true);
    g_Scheduler.AddJob(DrawScene, 16, true);

    while (true) {
        g_Scheduler.Update();
        _mm_pause();
    }
}