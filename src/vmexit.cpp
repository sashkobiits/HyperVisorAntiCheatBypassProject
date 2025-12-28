#include "../inc/vmm.h"
#include "../inc/config.h" // Access to g_Config
#include "../inc/shared.h" // Access to g_ShouldHideOverlay
#include "../inc/ntddk.h"

// Import Cheat Logic
extern void RunWallhackLogic();
extern void EptSetPageAccess(ULONG64 PhysicalAddress, bool AllowRead);

// Globals for EPT State Tracking
static ULONG64 g_LastTrappedPage = 0;

// VRAM Globals (Populated by Driver/Loader)
extern volatile unsigned long long g_VramPhysStart;
extern volatile unsigned long long g_VramPhysEnd;

// Helper to advance RIP after an instruction that caused a trap (not fault)
void AdvanceRip() {
    ULONG64 ExitLen = 0;
    __vmx_vmread(VMCS_CTRL_VM_ENTRY_INSTRUCTION_LENGTH, &ExitLen);
    ULONG64 GuestRip = 0;
    __vmx_vmread(VMCS_GUEST_RIP, &GuestRip);
    __vmx_vmwrite(VMCS_GUEST_RIP, GuestRip + ExitLen);
}

// The Main Handler called from Assembly
extern "C" void VmExitHandler(PGUEST_REGS GuestRegs) {
    ULONG64 ExitReason = 0;
    __vmx_vmread(VMCS_EXIT_REASON, &ExitReason);
    
    // Mask off the "Entry Failure" bit (31) to see the pure reason
    ExitReason &= 0xFFFF;

    switch (ExitReason) {
        case EXIT_REASON_EPT_VIOLATION:
        {
            ULONG64 GuestPhysicalAddress = 0;
            __vmx_vmread(VMCS_GUEST_PHYSICAL_ADDRESS, &GuestPhysicalAddress);
            
            // Check if it's our VRAM (Screenshot attempt)
            if (GuestPhysicalAddress >= g_VramPhysStart && GuestPhysicalAddress < g_VramPhysEnd) {
                
                // 1. Signal Hidden Core to hide
                g_ShouldHideOverlay = true;

                // 2. Wait for confirmation (Timeout 1ms approx)
                int timeout = 100000; 
                while (g_OverlayVisible && timeout > 0) {
                    _mm_pause();
                    timeout--;
                }

                // 3. Grant Temporary Access (Allow Read)
                // We align to 4KB page
                g_LastTrappedPage = GuestPhysicalAddress & ~0xFFF;
                EptSetPageAccess(g_LastTrappedPage, true);

                // 4. Enable Single Step (Monitor Trap Flag) to execute the read instruction
                ULONG64 Controls = 0;
                __vmx_vmread(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, &Controls);
                __vmx_vmwrite(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, Controls | 0x08000000); // Bit 27 = MTF

                // Do NOT Advance RIP. We want to RETRY the instruction now that it's allowed.
            } else {
                // Real Page Fault? Inject #PF or handle MMIO.
                // For prototype, we panic/ignore.
                AdvanceRip(); 
            }
            break;
        }

        case EXIT_REASON_MONITOR_TRAP_FLAG:
        {
            // We just executed the Screenshot Instruction.
            // 1. Disable MTF
            ULONG64 Controls = 0;
            __vmx_vmread(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, &Controls);
            __vmx_vmwrite(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, Controls & ~0x08000000);

            // 2. Re-Block Access (Restore Trap)
            if (g_LastTrappedPage) {
                EptSetPageAccess(g_LastTrappedPage, false);
                g_LastTrappedPage = 0;
            }

            // 3. Signal Hidden Core to resume
            g_ShouldHideOverlay = false;

            // Resume execution
            break;
        }

        case EXIT_REASON_VMX_PREEMPTION_TIMER:
        {
            // --- ZERO JITTER RATE LIMITER ---
            // A standard 3GHz CPU does ~3,000,000 cycles per millisecond.
            // 60 FPS = 16ms per frame = ~48,000,000 cycles.
            // We only run the heavy cheat logic once per frame to prevent FPS drops.
            
            static ULONG64 LastRunCycles = 0;
            ULONG64 CurrentCycles = __rdtsc();
            const ULONG64 CyclesPerFrame = 50000000; // Adjust based on CPU speed (~16ms)

            if ((CurrentCycles - LastRunCycles) > CyclesPerFrame) {
                // Time to update cheat (Heavy Logic)
                RunWallhackLogic();
                LastRunCycles = CurrentCycles;
            }
            
            // If it's not time yet, we return IMMEDIATELY.
            // This takes only a few nanoseconds, so the Game (Windows) doesn't feel it.

            // 2. Reset Timer (Important! Otherwise it exits immediately again)
            // The value is decremented by the CPU, so we must reload it if we want a constant interval.
            // However, for the Preemption Timer, the VMCS value is loaded from the Setup field on Entry.
            // We just ensure we continue.
            
            break;
        }

        case EXIT_REASON_EXTERNAL_INTERRUPT:
        {
            // Critical for Mouse/Keyboard!
            // When hardware interrupts (IRQ), the CPU exits VMX.
            // We must Acknowledge it and Inject it back into the Guest.
            
            ULONG64 IntInfo = 0;
            __vmx_vmread(VMCS_VM_EXIT_INTR_INFO, &IntInfo);
            
            if (IntInfo & 0x80000000) { // Valid Bit
                ULONG Vector = IntInfo & 0xFF;
                // Inject back
                // VM_ENTRY_INTR_INFO_FIELD = Vector | Valid (1<<31) | Type (0=ExtInt)
                __vmx_vmwrite(VMCS_CTRL_VM_ENTRY_INTR_INFO_FIELD, Vector | 0x80000000);
            }
            
            // Do NOT AdvanceRip
            break;
        }

        case EXIT_REASON_CPUID:
        {
            // [ANTI-CHEAT BYPASS] Timing Attack Mitigation
            // We measure how long we take, and we "rewind" the guest clock
            // so it looks like this instruction took ~200 cycles (Native Speed).
            ULONG64 startTsc = __rdtsc();

            // Execute the REAL CPUID on the hardware first
            int cpuInfo[4];
            __cpuidex(cpuInfo, (int)GuestRegs->Rax, (int)GuestRegs->Rcx);

            // --- SPOOFING LOGIC ---
            // Goal: Hide the core we isolated.
            
            // Leaf 1: Basic Information
            if (GuestRegs->Rax == 1) {
                int logicalCount = (cpuInfo[1] >> 16) & 0xFF;
                if (logicalCount > 1) {
                    logicalCount--; // Hide one core
                    cpuInfo[1] &= 0xFF00FFFF;
                    cpuInfo[1] |= (logicalCount << 16);
                }
            }

            // Leaf 0xB: Extended Topology
            if (GuestRegs->Rax == 0xB) {
                int logicalCount = cpuInfo[1] & 0xFFFF;
                if (logicalCount > 1) {
                    logicalCount--; // Hide one core
                    cpuInfo[1] &= 0xFFFF0000;
                    cpuInfo[1] |= logicalCount;
                }
            }

            // Return spoofed values
            GuestRegs->Rax = cpuInfo[0];
            GuestRegs->Rbx = cpuInfo[1];
            GuestRegs->Rcx = cpuInfo[2];
            GuestRegs->Rdx = cpuInfo[3];
            
            AdvanceRip();

            // [TIME WARP]
            ULONG64 endTsc = __rdtsc();
            ULONG64 overhead = endTsc - startTsc;
            ULONG64 targetLatency = 200; // The "Golden Ratio" you requested

            if (overhead > targetLatency) {
                ULONG64 wasted = overhead - targetLatency;
                
                // Read current offset
                ULONG64 currentOffset = 0;
                __vmx_vmread(VMCS_TSC_OFFSET, &currentOffset);
                
                // Subtract the wasted time so the clock "lags" for the guest
                // making this specific instruction appear instant.
                __vmx_vmwrite(VMCS_TSC_OFFSET, currentOffset - wasted);
            }
            break;
        }

        case EXIT_REASON_VMCALL:
        {
            // Hypercall interface
            if (GuestRegs->Rcx == 0x1337) {
                // Command from Cheat Client
                // e.g. "Hide this process ID"
            }
            AdvanceRip();
            break;
        }

        default:
            // Unhandled Exit - CRITICAL FAILURE
            // In a production hypervisor, this MUST handle:
            // - MSR Access (Read/Write)
            // - IO Instructions (IN/OUT)
            // - EPT Violations (Page Faults)
            // - CR Access (MOV CR3, etc.)
            
            // For now, we just attempt to skip it (Likely crashes Guest)
            // DbgPrint("Unhandled VM Exit: %lld\n", ExitReason);
            AdvanceRip(); 
            break;
    }

    // Return to Guest
    // The Assembly stub will restore registers and execute VMRESUME
}
