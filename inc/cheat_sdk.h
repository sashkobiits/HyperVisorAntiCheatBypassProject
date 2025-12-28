#pragma once

// The Standard Interface for all Bare Metal Cheats
class ICheat {
public:
    virtual const char* GetName() = 0;
    virtual void Init() = 0;
    virtual void Update() = 0; // Called every frame
    virtual void Unload() = 0; // Cleanup
};

// Internal Module Registry
#define MAX_MODULES 16
typedef ICheat* (*CreateCheatFunc)();

struct ModuleEntry {
    const char* Name;
    ICheat* Instance;
    bool IsRunning;
};
