#include "../../inc/cheat_sdk.h"
#include "../../inc/dma_api.h"
#include "../../inc/math.h"
#include "../../inc/internal_draw.h"

// No longer using shared memory to talk to overlay.
// We draw directly to VRAM.

// Dummy Entity list for prototype
struct Entity {
    Vector3 pos;
    int health;
    bool valid;
};

Entity g_Entities[64];
int g_EntityCount = 0;

void UpdateEntities() {
    // In a real cheat, we would use DMA::Read() to walk the entity list.
    // For now, we simulate moving targets.
    
    if (g_EntityCount == 0) {
        g_Entities[0] = { {500, 500, 0}, 100, true };
        g_Entities[1] = { {800, 300, 0}, 80, true };
        g_EntityCount = 2;
    }

    // Move them
    static int dir = 1;
    g_Entities[0].pos.x += dir * 2;
    if (g_Entities[0].pos.x > 1000 || g_Entities[0].pos.x < 100) dir *= -1;
}

void RunWallhackLogic() {
    UpdateEntities();
    
    // World to Screen (Simplified for 2D prototype)
    // In 3D, we need ViewMatrix.
    
    for(int i=0; i<g_EntityCount; i++) {
        if (!g_Entities[i].valid) continue;

        // "Project" to screen (Already in screen coords for this test)
        float x = g_Entities[i].pos.x;
        float y = g_Entities[i].pos.y;
        float h = 100; // Fixed height
        float w = 50;  // Fixed width

        // Draw directly to VRAM
        // Red Box
        DrawRect((int)x, (int)y, (int)w, (int)h, 0xFFFF0000);
        
        // Health Bar (Green)
        int hpH = (int)((h * g_Entities[i].health) / 100.0f);
        DrawFillRect((int)x - 10, (int)y + (int)h - hpH, 5, hpH, 0xFF00FF00);
    }
    
    // Debug Text
    // ConsolePrint("ESP Loop");
}