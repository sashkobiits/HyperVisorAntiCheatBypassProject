#include <windows.h>
#include <iostream>
#include "inc/shared.h"

// --- Global Instance ---
// The Hidden Core will find this in memory by scanning for MAGIC_SIGNATURE
volatile BridgeData g_Data;

// --- MAIN LOOP ---

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // 1. Initialize Magic
    g_Data.Magic = MAGIC_SIGNATURE;
    g_Data.Keyboard.Head = 0;
    g_Data.Keyboard.Tail = 0;
    g_Data.ShowMenu = true;
    
    // Get Screen Resolution
    g_Data.ScreenWidth = GetSystemMetrics(SM_CXSCREEN);
    g_Data.ScreenHeight = GetSystemMetrics(SM_CYSCREEN);

    while (true) {
        // --- MOUSE INPUT ---
        POINT pt;
        if (GetCursorPos(&pt)) {
            g_Data.MouseX = pt.x;
            g_Data.MouseY = pt.y;
        }
        g_Data.LeftMouseDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

        // --- KEYBOARD INPUT ---
        
        // 1. Toggle Menu (INSERT)
        if (GetAsyncKeyState(VK_INSERT) & 1) {
            g_Data.ShowMenu = !g_Data.ShowMenu;
        }

        // 2. Kill Switch (END)
        if (GetAsyncKeyState(VK_END) & 1) {
            break; 
        }

        // 3. Typing Capture (A-Z, 0-9, Special)
        for (int k = 8; k <= 190; k++) {
            // Skip Mouse Buttons
            if (k == VK_LBUTTON || k == VK_RBUTTON || k == VK_MBUTTON) continue;
            
            // Check if Key was pressed since last call
            if (GetAsyncKeyState(k) & 1) {
                // Add to Ring Buffer
                int nextHead = (g_Data.Keyboard.Head + 1) % 32;
                if (nextHead != g_Data.Keyboard.Tail) { // Check Full
                    g_Data.Keyboard.Buffer[g_Data.Keyboard.Head] = (unsigned char)k;
                    g_Data.Keyboard.Head = nextHead;
                }
            }
        }

        // --- GAME PID DETECTION (Helper) ---
        // Example: Find CS2 or Notepad
        HWND hGame = FindWindowA("Valve001", NULL); 
        if (hGame) {
            DWORD pid;
            GetWindowThreadProcessId(hGame, &pid);
            g_Data.TargetPID = pid;
        }

        Sleep(10); // ~100Hz Polling Rate
    }

    // Clear Magic on exit so cheat knows bridge is gone
    g_Data.Magic = 0;
    return 0;
}