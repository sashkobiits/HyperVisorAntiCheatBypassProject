# Hypervisor DMA Emulation System (Windows 11 x64)

This is a portfolio-grade project implementing a software-based DMA (Direct Memory Access) emulation using **System Partitioning** and an **EFI Bootkit**.

## ⚠️ WINDOWS 11 REQUIREMENTS (CRITICAL)
Windows 11 enables **VBS (Virtualization Based Security)** by default. This occupies the hardware virtualization slot, preventing this project from loading.

**Before running, you MUST disable VBS:**
1.  Go to **Settings** -> **Privacy & security** -> **Windows Security**.
2.  Click **Device security** -> **Core isolation details**.
3.  Turn **OFF** "Memory integrity".
4.  Reboot.

## Architecture: The "Two-Brain" System
1.  **Host (Windows):** Cores 0-6 run the OS and the Game (Virtual Machine Guest).
2.  **Device (Hidden Core):** Core 7 is isolated from the OS and runs a custom bare-metal payload.

## Method of Entry: EFI Bootkit (FaceIT Evasion)
To bypass "Driver Signature Enforcement" and hiding startup traces, this project does **not** use a standard `.sys` driver.
Instead, it boots **before Windows**.

### Phase 1: Memory Theft (BIOS Level)
*   The `bootx64.efi` payload loads immediately after BIOS POST.
*   It calls `AllocatePages` to steal 128MB of Physical RAM.
*   **Result:** Windows boots detecting `Total RAM - 128MB`. The OS is physically incapable of addressing our cheat memory.

### Phase 2: The Blue Pill
*   Before launching Windows, the EFI application enables VMX (Virtualization) on all cores.
*   It moves the CPU into VMX Root Mode.
*   It effectively traps the Windows Bootloader (`bootmgfw.efi`) inside a Virtual Machine.

### Phase 3: Stealth Features
*   **EPT Screenshot Protection:** If the Anti-Cheat attempts to read VRAM (Take a screenshot), the Hypervisor traps the access, hides the overlay, allows the photo, and immediately restores the overlay.
*   **DMA Emulation:** The Hidden Core accesses memory directly via Physical Addresses, bypassing all Windows APIs.

## Core Features

### 1. The Hidden Core OS (`src/cheat/hidden_core.cpp`)
The hidden core does NOT run Windows code. It runs a custom `CheatLoop` that acts like a Game Engine.
*   **Ghost Overlay:** Renders visuals directly to the GPU Framebuffer (VRAM), bypassing DirectX and the OS Composer.
*   **Cooperative Scheduler:** Manages tasks like Wallhack Logic and Drawing.

### 2. DMA Namespace (`inc/dma_api.h`)
*   **Manual Page Walking:** Translates Virtual Addresses (CR3) to Physical RAM without OS assistance.

## File Structure
- `src/boot/efi_main.c`: **Entry Point.** The EFI Bootloader that sets up the environment.
- `src/cheat/hidden_core.cpp`: The isolated core logic (Rendering, ESP).
- `src/vmexit.cpp`: The Hypervisor Trap Handler (EPT Logic).
- `src/ept.cpp`: Memory Virtualization Setup.
- `inc/dma_api.h`: Memory reading tools.

## Setup Instructions
1.  **Compile:** Build the project as a UEFI Application (`.efi`).
2.  **Install:**
    *   Format a USB Drive as FAT32.
    *   Copy `HyperVisor.efi` to `USB:\EFI\BOOT\BOOTX64.EFI`.
3.  **Boot:**
    *   Boot from USB.
    *   The Cheat loads, then automatically chainloads Windows.
    *   **Success:** The Cheat is running undetectable.
