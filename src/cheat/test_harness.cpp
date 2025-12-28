#include <ntddk.h>
#include "../../inc/game_config.h"

// External references
extern void RunWallhackLogic();
extern ULONG64 g_GameBaseAddress;

// Dummy Data Structures for Simulation
GAME_PLAYER_ENTITY LocalPlayerSim;
GAME_PLAYER_ENTITY EnemySim[5];
GAME_RENDERER RendererSim;
ULONG64 EntityListSim[10];

// Setup the fake game environment so the cheat has something to read
void SetupFakeGame() {
    DbgPrint("[Test] Setting up Fake Game Memory...\n");

    // 1. Setup Local Player
    LocalPlayerSim.TeamID = 1;
    LocalPlayerSim.Health = 100;
    LocalPlayerSim.Position = { 100.0f, 0.0f, 0.0f };

    // 2. Setup Enemy (Visible)
    EnemySim[0].TeamID = 2; // Different team
    EnemySim[0].Health = 100;
    EnemySim[0].Position = { 200.0f, 0.0f, 50.0f }; // In front of us

    // 3. Setup Teammate (Should be ignored)
    EnemySim[1].TeamID = 1; // Same team
    EnemySim[1].Health = 100;
    EnemySim[1].Position = { 150.0f, 0.0f, 50.0f };

    // 4. Setup Renderer (View Matrix)
    // Identity matrix for simplicity (Camera looking at 0,0,0)
    // Actually, let's make a simple LookAt matrix looking down +Z
    RtlZeroMemory(&RendererSim.ViewMatrix, sizeof(Matrix4x4));
    RendererSim.ViewMatrix.m[0] = 1.0f; 
    RendererSim.ViewMatrix.m[5] = 1.0f;
    RendererSim.ViewMatrix.m[10] = 1.0f;
    RendererSim.ViewMatrix.m[15] = 1.0f;

    // 5. Link Pointers (The "Game Base" logic)
    // We treat 'g_GameBaseAddress' as a buffer we allocate to hold the pointers
    g_GameBaseAddress = (ULONG64)ExAllocatePoolWithTag(NonPagedPool, 0x200000, 'GAME');
    if (!g_GameBaseAddress) return;

    // Write pointers into the "Game Base"
    ULONG64* pLocalPlayer = (ULONG64*)(g_GameBaseAddress + g_GameOffsets.LocalPlayerPtr);
    *pLocalPlayer = (ULONG64)&LocalPlayerSim;

    ULONG64* pRenderer = (ULONG64*)(g_GameBaseAddress + g_GameOffsets.ViewMatrixPtr);
    *pRenderer = (ULONG64)&RendererSim;

    ULONG64* pEntityListPtr = (ULONG64*)(g_GameBaseAddress + g_GameOffsets.EntityListPtr);
    *pEntityListPtr = (ULONG64)&EntityListSim;

    // Populate Entity List Array
    EntityListSim[0] = (ULONG64)&EnemySim[0]; // Enemy
    EntityListSim[1] = (ULONG64)&EnemySim[1]; // Teammate
}

void RunTest() {
    SetupFakeGame();
    DbgPrint("[Test] Running Cheat Logic...\n");
    RunWallhackLogic();
    DbgPrint("[Test] Done.\n");
}
