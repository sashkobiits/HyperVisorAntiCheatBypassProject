#include "../../inc/scheduler.h"
#include "../../inc/dma_api.h"
#include "../../inc/shared.h"
#include "../../inc/pci.h"
#include "../../inc/internal_draw.h"
#include "../../inc/cheat_sdk.h"
#include "../../inc/ntddk.h" 
#include "../../inc/font.h" // New Font
#include "../../inc/io_ports.h"

// --- GLOBAL CONTEXT ---
// Scheduler g_Scheduler; // Removed in favor of Game Engine Loop
volatile uint32_t* g_VRAM = nullptr;
uint64_t g_GopFramebufferBase = 0; // Set by Bootloader
uint64_t g_GopFramebufferSize = 0;

// Live PCI Tracking
Pci::PciLocation g_GpuLocation = {0};

uint64_t g_VramSize = 0;
volatile bool g_ShouldHideOverlay = false;
volatile bool g_OverlayVisible = false;

// --- MODULE REGISTRY ---
// Kept for global access if needed by console, but managed by LogicSystem now
ModuleEntry g_Modules[MAX_MODULES]; 
int g_ModuleCount = 0;
bool g_ConsoleOpen = true; 

// --- EXTERNALS ---
extern void DrawConsole();
extern void ExecuteCommand(const char* input);
extern void ConsolePrint(const char* msg);
extern char MapVkToAscii(int vk);
extern bool StrEq(const char* a, const char* b); 
extern char g_InputBuffer[];
extern int g_InputIndex;

// --- LOW LEVEL GRAPHICS (DRIVER LAYER) ---
struct PixelBackup { uint32_t offset; uint32_t color; };
#define MAX_BACKUP 50000
PixelBackup g_BackupBuffer[MAX_BACKUP];
int g_BackupCount = 0;

void InitGraphics() {
    // 1. Try GOP (Reliable)
    if (g_GopFramebufferBase != 0) {
        g_VRAM = (volatile uint32_t*)g_GopFramebufferBase;
        
        // RESOLVE: Find the Physical PCI Device that owns this address
        // This makes it "Beyond Doubt" and allows tracking if Windows moves it.
        g_GpuLocation = Pci::FindPciDeviceByAddress(g_GopFramebufferBase);
        
        return;
    }

    // 2. Try PCI (Fallback for Bare Metal)
    Pci::GraphicsDevice gpu = Pci::FindPrimaryGPU();
    if (gpu.found) g_VRAM = (volatile uint32_t*)gpu.physicalAddress;
}

// Helper to keep VRAM address valid even if OS rebalances PCI
void UpdateLiveVram() {
    if (g_GpuLocation.found) {
        uint64_t currentPhys = Pci::GetBarPhysical(g_GpuLocation.bus, g_GpuLocation.dev, g_GpuLocation.func, g_GpuLocation.barIndex);
        if (currentPhys != 0 && currentPhys != (uint64_t)g_VRAM) {
             g_VRAM = (volatile uint32_t*)currentPhys;
        }
    }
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
    
    // Only backup if not already backed up? 
    // For simplicity, we just backup every write in this frame.
    // In a real engine, we'd check a dirty bitmask.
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

void DrawCursor(int x, int y) {
    DrawFillRect(x, y, 10, 10, 0xFF00FF00); // Green Square Cursor
}

// --- ENGINE ARCHITECTURE ---

// Global Scheduler Instance
Scheduler g_Scheduler;

// Simple Heap for storing loaded modules (since we can't malloc)
// 10MB Heap for Modules
#define HEAP_SIZE (10 * 1024 * 1024) 
uint8_t g_ModuleHeap[HEAP_SIZE]; 
uint32_t g_HeapOffset = 0;

void* AllocateModuleMemory(uint32_t size) {
    if (g_HeapOffset + size > HEAP_SIZE) return nullptr;
    void* ptr = &g_ModuleHeap[g_HeapOffset];
    g_HeapOffset += size;
    return ptr;
}

// --- ENGINE CLASSES ---

class ISystem {
public:
    virtual void Start() = 0;
    virtual void Update() = 0;
};

// 1. INPUT SYSTEM
class InputSystem : public ISystem {
public:
    void Start() override {
        ConsolePrint("Input System Initialized.");
    }

    void Update() override {
        // 1. Bridge Discovery (Handshake)
        // Now Incremental: Call every frame until found
        if (!DMA::GetBridge()) {
             if (DMA::FindInputBridge()) {
                 volatile BridgeData* bridge = DMA::GetBridge();
                 if (bridge) ((BridgeData*)bridge)->IsConnected = 1;
             }
        }

        volatile BridgeData* bridge = DMA::GetBridge();
        if (!bridge) return;

        int head = bridge->Keyboard.Head;
        int tail = bridge->Keyboard.Tail;

        while (tail != head) {
            unsigned char vk = bridge->Keyboard.Buffer[tail];
            tail = (tail + 1) % 32;
            HandleKey(vk);
        }
        ((BridgeData*)bridge)->Keyboard.Tail = tail;
    }

private:
    void HandleKey(unsigned char vk) {
        if (vk == 0x2E) { // DELETE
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
                if (g_InputIndex > 0) g_InputBuffer[--g_InputIndex] = 0;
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
};

class RenderSystem : public ISystem {
public:
    void Start() override {
        InitGraphics();
        ConsolePrint("Render System Initialized (Direct VRAM).");
    }

    void Update() override {
        UpdateLiveVram(); // Ensure pointer is valid before drawing

        if (!g_VRAM) return;
        if (g_ShouldHideOverlay) {
            if (g_OverlayVisible) RestoreOverlay();
            return;
        }
        if (g_OverlayVisible) RestoreOverlay();

        volatile BridgeData* bridge = DMA::GetBridge();
        if (!bridge) {
            // Yellow (Searching)
            DrawString(10, 10, "SCANNING", 0xFFFFFF00, g_VRAM);
        } else {
            // Green (Connected)
            DrawString(10, 10, "ACTIVE", 0xFF00FF00, g_VRAM); 
            ((BridgeData*)bridge)->DebugVramAddr = (uint64_t)g_VRAM;
        }

        // Draw Loaded Modules Debug Info
        // (Future: Iterate g_Scheduler process list and draw names)

        if (bridge) DrawCursor(bridge->MouseX, bridge->MouseY);
        if (g_ConsoleOpen) DrawConsole();
        
        g_OverlayVisible = true;
        _mm_sfence();
    }
};

// Internal "System" Wrapper to match new Process Signature
void InternalInputUpdate() {
    // We can keep the old class logic, just wrapped in a C function
    static bool init = false;
    static InputSystem sys; 
    if(!init) { sys.Start(); init = true; }
    sys.Update();
}

void InternalRenderUpdate() {
    static bool init = false;
    static RenderSystem sys;
    if(!init) { sys.Start(); init = true; }
    sys.Update();
}

// --- MAIN ENTRY POINT ---

extern "C" void CheatLoop() {
    // 1. Initialize
    g_Scheduler.Init();
    ConsolePrint("Kernel Started. Scheduler Active.");

    // 2. Register Internal "Drivers" (Input, Render) as System Processes
    g_Scheduler.RegisterProcess("InputDriver", (void*)InternalInputUpdate, 0);
    g_Scheduler.RegisterProcess("RenderDriver", (void*)InternalRenderUpdate, 0);
    
    // 3. (REMOVED) No Default Wallhack. Waiting for dynamic injection.

    // 4. Game Loop
    while (true) {
        // A. Check for Loader Commands from Windows
        volatile BridgeData* bridge = DMA::GetBridge();
        if (bridge && bridge->Command == 1) { // 1 = LoadModule
            ConsolePrint("Loader: New Module Received!");
            
            uint32_t size = bridge->PayloadSize;
            if (size > 0 && size < 1024*1024) {
                // 1. Allocate executable memory
                void* mem = AllocateModuleMemory(size);
                if (mem) {
                    // 2. Copy Payload
                    // Use a manual copy loop (bare metal)
                    uint8_t* src = (uint8_t*)bridge->PayloadBuffer;
                    uint8_t* dst = (uint8_t*)mem;
                    for(uint32_t i=0; i<size; i++) dst[i] = src[i];
                    
                    // 3. Register
                    // WARNING: This assumes the payload is RAW SHELLCODE that starts executing at offset 0.
                    // If it's a PE/EFI file, we need a PE Loader here.
                    g_Scheduler.RegisterProcess("ExternalMod", mem, size);
                    ConsolePrint("Loader: Module Loaded & Running.");
                } else {
                    ConsolePrint("Loader: Out of Memory!");
                }
            }
            
            // Ack
            ((BridgeData*)bridge)->Command = 0; 
        }

        // B. Run All Processes
        g_Scheduler.RunAll();

        // HEARTBEAT
        static int hb = 0;
        if (hb++ % 60 == 0) {
            Beep(4000, 10); // Chirp
        }

        // C. Sync
        _mm_pause();
    }
}