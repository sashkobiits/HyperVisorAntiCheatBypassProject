extern "C" {
#include <efi.h>
#include <efilib.h>
}

#include "../../inc/internal_draw.h"
#include "../../inc/pci.h"
#include "../../inc/io_ports.h" // Audio Diags

// --- MP SERVICES PROTOCOL DEFINITIONS ---
#define EFI_MP_SERVICES_PROTOCOL_GUID \
  { 0x3fdda605, 0xa76e, 0x4f46, { 0xad, 0x29, 0x12, 0xf4, 0x53, 0x13, 0x3d, 0x01 } }

typedef struct _EFI_MP_SERVICES_PROTOCOL EFI_MP_SERVICES_PROTOCOL;

typedef void (EFIAPI *EFI_AP_PROCEDURE)(IN void *ProcedureArgument);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_GET_NUMBER_OF_PROCESSORS)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    OUT UINTN *NumberOfProcessors,
    OUT UINTN *NumberOfEnabledProcessors
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_GET_PROCESSOR_INFO)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    IN UINTN ProcessorNumber,
    OUT void *ProcessorInfoBuffer
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_STARTUP_ALL_APS)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    IN EFI_AP_PROCEDURE Procedure,
    IN BOOLEAN SingleThread,
    IN EFI_EVENT WaitEvent OPTIONAL,
    IN UINTN TimeoutInMicroseconds OPTIONAL,
    IN void *ProcedureArgument OPTIONAL,
    OUT EFI_STATUS *FailedCpuList OPTIONAL
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_STARTUP_THIS_AP)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    IN EFI_AP_PROCEDURE Procedure,
    IN UINTN ProcessorNumber,
    IN EFI_EVENT WaitEvent OPTIONAL,
    IN UINTN TimeoutInMicroseconds OPTIONAL,
    IN void *ProcedureArgument OPTIONAL,
    OUT BOOLEAN *Finished OPTIONAL
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_SWITCH_BSP)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    IN UINTN ProcessorNumber,
    IN BOOLEAN EnableOldBSP
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_ENABLE_DISABLE_AP)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    IN UINTN ProcessorNumber,
    IN BOOLEAN EnableAP,
    IN UINTN *HealthFlag OPTIONAL
);

typedef EFI_STATUS (EFIAPI *EFI_MP_SERVICES_WHOAMI)(
    IN EFI_MP_SERVICES_PROTOCOL *This,
    OUT UINTN *ProcessorNumber
);

struct _EFI_MP_SERVICES_PROTOCOL {
    EFI_MP_SERVICES_GET_NUMBER_OF_PROCESSORS GetNumberOfProcessors;
    EFI_MP_SERVICES_GET_PROCESSOR_INFO       GetProcessorInfo;
    EFI_MP_SERVICES_STARTUP_ALL_APS          StartupAllAPs;
    EFI_MP_SERVICES_STARTUP_THIS_AP          StartupThisAP;
    EFI_MP_SERVICES_SWITCH_BSP               SwitchBSP;
    EFI_MP_SERVICES_ENABLE_DISABLE_AP        EnableDisableAP;
    EFI_MP_SERVICES_WHOAMI                   WhoAmI;
};

static EFI_GUID gEfiMpServiceProtocolGuid = EFI_MP_SERVICES_PROTOCOL_GUID;

// --- Hypervisor Payload ---
// In a real build, we link the compiled 'src/vmm.cpp' and 'src/cheat/hidden_core.cpp' here.
// For now, we define the memory layout.

// External Entry Point for Hidden Core (C++ linkage)
extern "C" void CheatLoop(); 

extern "C"
EFI_STATUS
EFIAPI
efi_main (
  EFI_HANDLE        ImageHandle,
  EFI_SYSTEM_TABLE  *SystemTable
  )
{
    EFI_STATUS Status;

    InitializeLib(ImageHandle, SystemTable);
    
    // BEEP 1: ALIVE
    Beep(500, 200); 
    
    // 1. Clear Screen
    uefi_call_wrapper(SystemTable->ConOut->ClearScreen, 1, SystemTable->ConOut);
    Print(L"[HyperVisor] EFI Bootkit Loaded.\n");

    // 2. Allocate RAM for the Hidden Core (High Stealth)
    // We steal 128MB from the top of RAM so Windows never sees it.
    // EfiReservedMemoryType means "Hardware Reserved" - Windows will ignore this range completely.
    EFI_PHYSICAL_ADDRESS HypervisorMem = 0;
    
    // AllocateAnyPages asks for any location.
    Status = uefi_call_wrapper(BS->AllocatePages, 4,
        AllocateAnyPages,
        EfiReservedMemoryType, 
        128 * 256, // 128MB in 4KB pages
        &HypervisorMem
    );

    if (EFI_ERROR(Status)) {
        Print(L"[Error] Failed to allocate Memory: %r\n", Status);
        uefi_call_wrapper(BS->Stall, 1, 5000000);
        return Status;
    }
    
    Print(L"[Success] Stolen 128MB RAM at 0x%llx (Reserved)\n", HypervisorMem);

    // 3. Setup Hooks
    // We need to intercept the OS Bootloader (bootmgfw.efi).
    Print(L"[HyperVisor] Ready to Blue Pill. Loading Windows...\n");
    
    // --- DIAGNOSTIC START ---
    Print(L"[Diag] Checking Graphics...\n");
    
    // 1. Get GOP (Graphics Output Protocol)
    EFI_GRAPHICS_OUTPUT_PROTOCOL* Gop = NULL;
    Status = uefi_call_wrapper(BS->LocateProtocol, 3, &gEfiGraphicsOutputProtocolGuid, NULL, (void**)&Gop);
    if (!EFI_ERROR(Status) && Gop) {
        g_GopFramebufferBase = Gop->Mode->FrameBufferBase;
        g_GopFramebufferSize = Gop->Mode->FrameBufferSize;
        Print(L"[Diag] GOP Found! Framebuffer at 0x%llx (Size: %llu)\n", g_GopFramebufferBase, g_GopFramebufferSize);
    } else {
        Print(L"[Diag] GOP Protocol NOT Found. Falling back to PCI...\n");
    }

    InitGraphics(); // Uses GOP if available, else PCI
    if (g_VRAM) {
        Beep(1000, 100); // BEEP 2: GRAPHICS OK
        Print(L"[Diag] VRAM Found at 0x%llx. Drawing RED Square...\n", (uint64_t)g_VRAM);
        
        // --- PROOF OF HARDWARE ---
        // Scan for the device that owns this memory to be 100% sure.
        Pci::PciLocation loc = Pci::FindPciDeviceByAddress((uint64_t)g_VRAM);
        if (loc.found) {
            Print(L"[Diag] CONFIRMED: VRAM belongs to PCI Bus %d, Dev %d, Func %d (BAR %d)\n", 
                  loc.bus, loc.dev, loc.func, loc.barIndex);
        } else {
             Print(L"[Diag] WARNING: VRAM address not found in any PCI BAR! (SW Rendering?)\n");
        }
        
        // Draw RED Square (200x200) at top left
        for(int y=0; y<200; y++)
            for(int x=0; x<200; x++) 
                g_VRAM[y*1920 + x] = 0xFFFF0000; // RED
    } else {
        Print(L"[Diag] ERROR: VRAM NOT FOUND! Both GOP and PCI Failed.\n");
    }

    // --- MULTI-CORE WAKEUP ---
    EFI_MP_SERVICES_PROTOCOL* MpService = NULL;
    Status = uefi_call_wrapper(BS->LocateProtocol, 3, &gEfiMpServiceProtocolGuid, NULL, (void**)&MpService);
    
    if (!EFI_ERROR(Status)) {
        UINTN NumProcessors = 0;
        UINTN NumEnabledProcessors = 0;
        uefi_call_wrapper(MpService->GetNumberOfProcessors, 3, MpService, &NumProcessors, &NumEnabledProcessors);
        
        Print(L"[HyperVisor] Detected %d Cores (%d Enabled).\n", NumProcessors, NumEnabledProcessors);
        
        if (NumProcessors > 1) {
            // Wake up the last core (Index = Num - 1)
            UINTN CheatCoreIndex = NumProcessors - 1;
            Print(L"[HyperVisor] Waking up Core %d...\n", CheatCoreIndex);
            
            Status = uefi_call_wrapper(MpService->StartupThisAP, 7,
                MpService,
                (EFI_AP_PROCEDURE)CheatLoop,
                CheatCoreIndex,
                NULL, // WaitEvent
                0,    // Timeout (0 = infinite)
                NULL, // ProcedureArgument
                NULL  // Finished
            );
            
            if (EFI_ERROR(Status)) {
                Print(L"[Error] Failed to start Core %d: %r\n", CheatCoreIndex, Status);
            } else {
                 Beep(2000, 300); // BEEP 3: CORE WAKEUP OK
                 Print(L"[Success] Core %d Sent 'CheatLoop' Payload.\n", CheatCoreIndex);
                 Print(L"[Diag] Watch for BLUE Square (Core is running).\n");
            }
        } else {
             Print(L"[Warning] Only 1 Core detected! VM Settings Issue?\n");
        }
    } else {
        Print(L"[Error] MP Services Protocol NOT found.\n");
    }

    Print(L"[Diag] Pausing 5 seconds to read logs...\n");
    uefi_call_wrapper(BS->Stall, 1, 5000000); // 5 Seconds Delay
    Print(L"[Input] Press ANY KEY to continue boot...\n");
    
    EFI_INPUT_KEY Key;
    uefi_call_wrapper(SystemTable->ConIn->Reset, 2, SystemTable->ConIn, FALSE);
    while (uefi_call_wrapper(SystemTable->ConIn->ReadKeyStroke, 2, SystemTable->ConIn, &Key) == EFI_NOT_READY);

    // 4. Enter VMX Root Mode (The Blue Pill)
    // For this prototype, we just launch the CheatLoop directly to prove it runs.
    // In production, we would VMXON and then Boot Windows.
    // CheatLoop(); // WARNING: This is an infinite loop, so Windows won't boot if we call it here.
    
    // 5. Chainload Windows
    Print(L"[HyperVisor] Searching for Windows Bootloader...\n");

    EFI_HANDLE* HandleBuffer;
    UINTN HandleCount;
    
    // Locate all handles that support the File System Protocol
    Status = uefi_call_wrapper(BS->LocateHandleBuffer, 5,
        ByProtocol,
        &gEfiSimpleFileSystemProtocolGuid,
        NULL,
        &HandleCount,
        &HandleBuffer
    );

    if (EFI_ERROR(Status)) {
        Print(L"[Error] Failed to Locate File System Handles: %r\n", Status);
        uefi_call_wrapper(BS->Stall, 1, 5000000); // 5 sec
        return Status;
    }

    EFI_FILE_HANDLE Root;
    EFI_FILE_HANDLE Token;
    EFI_DEVICE_PATH* LoaderDevicePath;
    BOOLEAN FoundWindows = FALSE;

    for (UINTN i = 0; i < HandleCount; i++) {
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL* Fs;
        
        Status = uefi_call_wrapper(BS->HandleProtocol, 3,
            HandleBuffer[i],
            &gEfiSimpleFileSystemProtocolGuid,
            (void**)&Fs
        );

        if (EFI_ERROR(Status)) continue;

        // Open Volume
        Status = uefi_call_wrapper(Fs->OpenVolume, 2, Fs, &Root);
        if (EFI_ERROR(Status)) continue;

        // Check for bootmgfw.efi
        Status = uefi_call_wrapper(Root->Open, 5, 
            Root, 
            &Token, 
            L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi", 
            EFI_FILE_MODE_READ, 
            0
        );

        if (!EFI_ERROR(Status)) {
            Print(L"[Success] Found Windows at Handle Index %d\n", i);
            uefi_call_wrapper(Root->Close, 1, Token);
            uefi_call_wrapper(Root->Close, 1, Root);
            
            // Construct File Device Path: VolumePath + "\EFI\..."
            LoaderDevicePath = FileDevicePath(HandleBuffer[i], L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi");
            
            EFI_HANDLE WindowsImage;
            Status = uefi_call_wrapper(BS->LoadImage, 6,
                FALSE,
                ImageHandle,
                LoaderDevicePath,
                NULL,
                0,
                &WindowsImage
            );
            
            if (!EFI_ERROR(Status)) {
                Print(L"[HyperVisor] Starting Windows...\n");
                uefi_call_wrapper(BS->StartImage, 3, WindowsImage, NULL, NULL);
                FoundWindows = TRUE;
                break; 
            } else {
                Print(L"[Error] LoadImage Failed: %r\n", Status);
            }
        }
        uefi_call_wrapper(Root->Close, 1, Root);
    }

    if (!FoundWindows) {
        Print(L"[Critical] Windows Bootloader NOT found!\n");
        Print(L"Check if \\EFI\\Microsoft\\Boot\\bootmgfw.efi exists.\n");
        uefi_call_wrapper(BS->Stall, 1, 10000000); // 10 sec
    }

    return EFI_SUCCESS;
}
