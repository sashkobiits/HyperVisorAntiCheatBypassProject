#pragma once
#include <ntddk.h>
#include "math.h"

// --- Configuration ---
// This file simulates the dynamic "paths" to memory addresses.
// In a real scenario, you would update these offsets when the game updates.

typedef struct _GAME_OFFSETS {
    // Global Pointers
    ULONG64 LocalPlayerPtr;   // Offset from Base Address to LocalPlayer
    ULONG64 EntityListPtr;    // Offset from Base Address to EntityList
    ULONG64 ViewMatrixPtr;    // Offset from Base Address to ViewMatrix

    // Player Class Offsets
    ULONG64 Off_TeamID;       // offsetof(Player, Team)
    ULONG64 Off_Health;       // offsetof(Player, Health)
    ULONG64 Off_Origin;       // offsetof(Player, Pos)
    ULONG64 Off_Rot;          // offsetof(Player, Rot)
    
    // Entity List Structure
    ULONG64 Off_EntityCount;  // How many players?
    ULONG64 Off_EntityArray;  // Pointer to the array of pointers
    ULONG64 Stride;           // Distance between entities (if flat array) or pointer size
} GAME_OFFSETS, *PGAME_OFFSETS;

// Global instance to be populated
extern GAME_OFFSETS g_GameOffsets;

// --- Simulating Game Memory Structure (What we read) ---

// Represents a Player Object in Game Memory
typedef struct _GAME_PLAYER_ENTITY {
    // Padding to simulate real memory layout
    char _pad1[0x40]; 
    int TeamID;           // 0x40
    int Health;           // 0x44
    char _pad2[0x8];
    Vector3 Position;     // 0x50
    Vector4 Rotation;     // 0x5C (Quaternion)
} GAME_PLAYER_ENTITY;

// Represents the View Matrix (Camera)
typedef struct _GAME_RENDERER {
    char _pad1[0x100];
    Matrix4x4 ViewMatrix; // 0x100
} GAME_RENDERER;
