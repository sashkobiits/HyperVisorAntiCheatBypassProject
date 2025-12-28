#include "../inc/vmm.h"
#include "../inc/ntddk.h"

// Forward declarations for helper functions (assumed to be in driver or helper)
ULONG64 AdjustControlRegister(ULONG64 ControlValue, ULONG Msr);

// Helper to get Segment Base (Simplified for 64-bit)
ULONG64 GetSegmentBase(UINT16 Selector) {
    if (Selector == 0) return 0;
    // In a real driver, we need to read the GDT base and parse the descriptor.
    // However, __segmentlimit and access rights intrinsics exist.
    // Base is trickier in x64 (FS/GS/KernelGS).
    // For CS, SS, DS, ES, the base is always 0 in Long Mode.
    return 0;
}

// Minimal VMCS Setup
void SetupVMCS(PVMM_CONTEXT Context, PVOID HostStack) {
    UNREFERENCED_PARAMETER(Context);

    // --- 1. Control Fields ---
    
    // Pin-Based
    // Enable VMX Preemption Timer (Bit 6) to run cheat logic periodically
    ULONG64 PinBased = AdjustControlRegister(
        (1 << 6), // VMX Preemption Timer
        MSR_IA32_VMX_PINBASED_CTLS
    );
    __vmx_vmwrite(VMCS_CTRL_PIN_BASED_VM_EXECUTION_CONTROLS, PinBased);
    
    // Set Timer Value (e.g., 10000 ticks)
    // Rate depends on TSC frequency, but this is roughly a few milliseconds
    __vmx_vmwrite(0x0000482E, 0x10000); // VMCS_GUEST_VMX_PREEMPTION_TIMER_VALUE

    // CPU-Based (Primary)
    // Enable MSR Bitmaps, Secondary Controls if available
    ULONG64 CpuBased = AdjustControlRegister(
        (1 << 31), // Activate Secondary Controls
        MSR_IA32_VMX_PROCBASED_CTLS
    );
    __vmx_vmwrite(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, CpuBased);

    // Secondary CPU-Based
    // Enable EPT, VPID, RDTSCP
    ULONG64 CpuBased2 = AdjustControlRegister(
        (1 << 1) | // Enable EPT
        (1 << 3) | // Enable RDTSCP
        (1 << 5),  // Enable VPID
        MSR_IA32_VMX_PROCBASED_CTLS2
    );
    __vmx_vmwrite(VMCS_CTRL_SECONDARY_VM_EXECUTION_CONTROLS, CpuBased2);

    // VM Exit Controls
    // Must save debug controls, run in 64-bit host mode
    ULONG64 ExitControls = AdjustControlRegister(
        (1 << 9) | // Host Address Space Size (1 = 64-bit)
        (1 << 15), // Acknowledge Interrupt on Exit
        MSR_IA32_VMX_EXIT_CTLS
    );
    __vmx_vmwrite(VMCS_CTRL_VM_EXIT_CONTROLS, ExitControls);

    // VM Entry Controls
    // Must enter 64-bit guest
    ULONG64 EntryControls = AdjustControlRegister(
        (1 << 9), // IA-32e Mode Guest
        MSR_IA32_VMX_ENTRY_CTLS
    );
    __vmx_vmwrite(VMCS_CTRL_VM_ENTRY_CONTROLS, EntryControls);


    // --- 2. Host State ---
    // The state we return to when a VM Exit happens (Our Hypervisor)
    
    __vmx_vmwrite(VMCS_HOST_CR0, __readcr0());
    __vmx_vmwrite(VMCS_HOST_CR3, __readcr3()); // We share the System Page Table initially
    __vmx_vmwrite(VMCS_HOST_CR4, __readcr4());

    __vmx_vmwrite(VMCS_HOST_CS_SELECTOR, __readgsqword(0) & 0xFFFF); // Placeholder, need valid selector
    __vmx_vmwrite(VMCS_HOST_SS_SELECTOR, __readgsqword(0) & 0xFFFF); 
    // ... Set TR, FS, GS Selectors ...

    // The critical part: The Stack and The Handler
    __vmx_vmwrite(VMCS_HOST_RSP, (ULONG64)HostStack);
    // HOST_RIP is set to our assembly stub
    // __vmx_vmwrite(VMCS_HOST_RIP, (ULONG64)VmExitHandlerStub); 


    // --- 3. Guest State ---
    // The state of the currently running Windows OS
    
    __vmx_vmwrite(VMCS_GUEST_CR0, __readcr0());
    __vmx_vmwrite(VMCS_GUEST_CR3, __readcr3());
    __vmx_vmwrite(VMCS_GUEST_CR4, __readcr4());
    
    __vmx_vmwrite(VMCS_GUEST_DR7, __readdr(7));
    
    // GDT / IDT
    #pragma pack(push, 1)
    struct { USHORT Limit; ULONG64 Base; } Gdt, Idt;
    #pragma pack(pop)
    
    __sgdt((void*)&Gdt);
    __sidt((void*)&Idt);
    __vmx_vmwrite(VMCS_GUEST_GDTR_BASE, Gdt.Base);
    __vmx_vmwrite(VMCS_GUEST_GDTR_LIMIT, Gdt.Limit);
    __vmx_vmwrite(VMCS_GUEST_IDTR_BASE, Idt.Base);
    __vmx_vmwrite(VMCS_GUEST_IDTR_LIMIT, Idt.Limit);

    // Registers (Current execution point)
    // In a real implementation, we capture these in the assembly stub before calling this C++ function
    // __vmx_vmwrite(VMCS_GUEST_RSP, GuestStackPointer);
    // __vmx_vmwrite(VMCS_GUEST_RIP, GuestInstructionPointer);
    __vmx_vmwrite(VMCS_GUEST_RFLAGS, __readeflags());

    // Segments (ES, CS, SS, DS, FS, GS, TR, LDTR)
    // We must read the current selectors and fill in Base, Limit, and Access Rights
    // ... Implementation Omitted for brevity (Requires ~200 lines of selector parsing) ...
    // Example:
    // __vmx_vmwrite(VMCS_GUEST_CS_SELECTOR, CurrentCS);
    // __vmx_vmwrite(VMCS_GUEST_CS_BASE, 0);
    // __vmx_vmwrite(VMCS_GUEST_CS_LIMIT, 0xFFFFFFFF);
    // __vmx_vmwrite(VMCS_GUEST_CS_AR_BYTES, 0xA09B); 

    // --- 4. Launch ---
    // Since we are "Blue Pilling", we don't return.
    // The __vmx_vmlaunch() is called by the assembly wrapper after restoring general purpose registers.
}
