#include "../../inc/shared.h"
#include "../../inc/cheat_sdk.h"
#include "../../inc/internal_draw.h"

// --- CONSOLE CONSTANTS ---
#define CONSOLE_ROWS 25
#define CONSOLE_COLS 80
#define CMD_BUFFER_SIZE 128

// --- GLOBAL STATE ---
// Imported from hidden_core.cpp
extern ModuleEntry g_Modules[MAX_MODULES]; 
extern int g_ModuleCount;
extern bool g_ConsoleOpen; // Toggle with DELETE

// Console Buffer
char g_ConsoleLines[CONSOLE_ROWS][CONSOLE_COLS];
char g_InputBuffer[CMD_BUFFER_SIZE];
int g_InputIndex = 0;
int g_LineOffset = 0;

// Helper: Simple String Compare
bool StrEq(const char* a, const char* b) {
    while (*a && *b) {
        if (*a != *b) return false;
        a++; b++;
    }
    return *a == *b;
}

// Helper: String Copy
void StrCpy(char* dst, const char* src) {
    while (*src) *dst++ = *src++;
    *dst = 0;
}

// Helper: Parse Command (Tokenize)
// "load wallhack" -> cmd="load", arg="wallhack"
void ParseCommand(char* input, char* cmd, char* arg) {
    int i = 0;
    // Read CMD
    while (input[i] && input[i] != ' ') {
        cmd[i] = input[i];
        i++;
    }
    cmd[i] = 0;
    
    // Skip Space
    if (input[i] == ' ') i++;
    
    // Read Arg
    int j = 0;
    while (input[i]) {
        arg[j] = input[i];
        i++; j++;
    }
    arg[j] = 0;
}

// --- CONSOLE LOGIC ---

void ConsolePrint(const char* msg) {
    // Shift up
    for (int i = 0; i < CONSOLE_ROWS - 1; i++) {
        StrCpy(g_ConsoleLines[i], g_ConsoleLines[i+1]);
    }
    // Add new line
    StrCpy(g_ConsoleLines[CONSOLE_ROWS - 1], msg);
}

void ExecuteCommand(const char* input) {
    char cmd[32];
    char arg[64];
    ParseCommand((char*)input, cmd, arg);

    if (StrEq(cmd, "help")) {
        ConsolePrint("Available Commands:");
        ConsolePrint("  load [name]   - Start a cheat module");
        ConsolePrint("  unload [name] - Stop a cheat module");
        ConsolePrint("  unloadall     - Stop all modules");
        ConsolePrint("  list          - List available modules");
        ConsolePrint("  cls           - Clear screen");
    }
    else if (StrEq(cmd, "list")) {
        ConsolePrint("--- Installed Modules ---");
        for (int i = 0; i < g_ModuleCount; i++) {
            char buf[64];
            const char* name = g_Modules[i].Name;
            const char* status = g_Modules[i].IsRunning ? "[RUNNING]" : "[STOPPED]";
            
            // Manual sprint since no library
            int c = 0;
            while(*name) buf[c++] = *name++;
            buf[c++] = ' ';
            while(*status) buf[c++] = *status++;
            buf[c] = 0;
            
            ConsolePrint(buf);
        }
    }
    else if (StrEq(cmd, "load")) {
        bool found = false;
        for (int i = 0; i < g_ModuleCount; i++) {
            if (StrEq(g_Modules[i].Name, arg)) {
                if (!g_Modules[i].IsRunning) {
                    g_Modules[i].Instance->Init();
                    g_Modules[i].IsRunning = true;
                    ConsolePrint("Module Loaded.");
                } else {
                    ConsolePrint("Error: Module already running.");
                }
                found = true;
                break;
            }
        }
        if (!found) ConsolePrint("Error: Module not found.");
    }
    else if (StrEq(cmd, "unload")) {
        bool found = false;
        for (int i = 0; i < g_ModuleCount; i++) {
            if (StrEq(g_Modules[i].Name, arg)) {
                if (g_Modules[i].IsRunning) {
                    g_Modules[i].Instance->Unload();
                    g_Modules[i].IsRunning = false;
                    ConsolePrint("Module Unloaded.");
                } else {
                    ConsolePrint("Error: Module is not running.");
                }
                found = true;
                break;
            }
        }
        if (!found) ConsolePrint("Error: Module not found.");
    }
    else if (StrEq(cmd, "unloadall")) {
        for (int i = 0; i < g_ModuleCount; i++) {
            if (g_Modules[i].IsRunning) {
                g_Modules[i].Instance->Unload();
                g_Modules[i].IsRunning = false;
            }
        }
        ConsolePrint("All modules unloaded.");
    }
    else if (StrEq(cmd, "cls")) {
        for(int i=0; i<CONSOLE_ROWS; i++) g_ConsoleLines[i][0] = 0;
    }
    else {
        ConsolePrint("Unknown command. Type 'help'.");
    }
}

// --- RENDERER ---
// Re-using the Font Logic from hidden_core (Need to unify this ideally)
// We'll declare the external draw function
extern void DrawRect(int x, int y, int w, int h, uint32_t color);
extern void DrawFillRect(int x, int y, int w, int h, uint32_t color);
extern void DrawChar(int x, int y, const uint8_t* fontMap, uint32_t color);

// Primitive Font Map for ASCII (A-Z, 0-9)
// Since defining the whole ASCII table in code is huge, we will simulate text rendering
// by just drawing small colored blocks for letters, or "Mocking" the font for this prototype.
// IN A REAL IMPLEMENTATION: You would include a header "font.h" with a 128-char bitmap array.
void DrawString(int x, int y, const char* str) {
    // For this prototype, we will just draw the FIRST char if it's a known one (E,S,P,A,I,M)
    // to prove the concept, as importing a full font file is too large for this chat buffer.
    
    // Placeholder: Draw a small white box for each char
    int cursor = x;
    while (*str) {
        DrawFillRect(cursor, y, 4, 6, 0xFFFFFFFF);
        cursor += 6;
        str++;
    }
}

void DrawConsole() {
    if (!g_ConsoleOpen) return;

    int conX = 50;
    int conY = 50;
    int conW = 800;
    int conH = 500;

    // Background (CMD Black)
    DrawFillRect(conX, conY, conW, conH, 0xFF000000);
    // Border (Grey)
    DrawRect(conX, conY, conW, conH, 0xFFAAAAAA);
    // Title Bar
    DrawFillRect(conX, conY, conW, 20, 0xFFFFFFFF);
    
    // Draw Output Buffer
    int textY = conY + 30;
    for (int i = 0; i < CONSOLE_ROWS; i++) {
        if (g_ConsoleLines[i][0] != 0) {
            DrawString(conX + 10, textY, g_ConsoleLines[i]);
            textY += 12; // Line Height
        }
    }

    // Draw Input Line
    int inputY = conY + conH - 20;
    DrawString(conX + 10, inputY, "> ");
    DrawString(conX + 30, inputY, g_InputBuffer);
    
    // Blinking Cursor
    static int blink = 0;
    blink++;
    if (blink % 20 < 10) {
        // Draw cursor at end of input
        // Since DrawString is fake, we just guess position
        int cursorX = conX + 30 + (g_InputIndex * 6);
        DrawFillRect(cursorX, inputY, 6, 8, 0xFF00FF00);
    }
}

// --- INPUT HANDLING ---
// Mapping Windows Virtual Keys to ASCII
char MapVkToAscii(int vk) {
    if (vk >= 'A' && vk <= 'Z') return (char)vk; // Uppercase only for simplicity
    if (vk >= '0' && vk <= '9') return (char)vk;
    if (vk == 0x20) return ' '; // Space
    if (vk == 0x2E) return '.'; // Dot
    if (vk == 0x2F) return '/'; // Slash
    return 0;
}
