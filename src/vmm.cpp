#include "../inc/vmm.h"
#include "../inc/ntddk.h"

// Minimal Heap for VMX Structures
static uint8_t g_VmmHeap[1024 * 1024];
static UINT64 g_VmmHeapPtr = 0;

// Simple Bump Allocator (Alignment 4KB)
void* SimpleAlloc(size_t size, UINT64* physAddr) {
    // Align to 4KB
    if (g_VmmHeapPtr % 4096 != 0) {
        g_VmmHeapPtr += 4096 - (g_VmmHeapPtr % 4096);
    }
    
    if (g_VmmHeapPtr + size > sizeof(g_VmmHeap)) return nullptr;
    
    void* ptr = &g_VmmHeap[g_VmmHeapPtr];
    
    // In Identity Mapped EFI, Virtual = Physical
    if (physAddr) *physAddr = (UINT64)ptr; 
    
    g_VmmHeapPtr += size;
    return ptr;
}

BOOLEAN IsVmxSupported() {
    int cpuInfo[4];
    CpuId(cpuInfo, 1);
    // Check ECX bit 5 (VMX)
    if (!(cpuInfo[2] & (1 << 5))) return FALSE;
    return TRUE;
}

// Enable VMX in CR4 and IA32_FEATURE_CONTROL
void EnableVmxOperation() {
    UINT64 cr4 = __readcr4();
    __writecr4(cr4 | 0x2000); // CR4.VMXE
}

// Adjust Control Register based on MSR capability
UINT64 AdjustControlRegister(UINT64 ControlValue, UINT32 Msr) {
    UINT64 MsrValue = __readmsr(Msr);
    UINT32 Low = (UINT32)MsrValue;
    UINT32 High = (UINT32)(MsrValue >> 32);
    
    ControlValue &= High; // Clear bits not allowed to be 1
    ControlValue |= Low;  // Set bits required to be 1
    return ControlValue;
}

BOOLEAN VmmInitialize(PVMM_CONTEXT Context) {
    if (!IsVmxSupported()) {
        return FALSE;
    }

    // 1. Allocate VMXON Region
    Context->VmxonVirtual = SimpleAlloc(VMXON_SIZE, &Context->VmxonPhysical);
    if (!Context->VmxonVirtual) return FALSE;
    // memset not available, use loop
    for(int i=0; i<VMXON_SIZE; i++) ((char*)Context->VmxonVirtual)[i] = 0;

    // 2. Allocate VMCS Region
    Context->VmcsVirtual = SimpleAlloc(VMCS_SIZE, &Context->VmcsPhysical);
    if (!Context->VmcsVirtual) return FALSE;
    for(int i=0; i<VMCS_SIZE; i++) ((char*)Context->VmcsVirtual)[i] = 0;

    // 3. Allocate Host Stack
    Context->VmmStack = SimpleAlloc(VMM_STACK_SIZE, NULL);
    if (!Context->VmmStack) return FALSE;
    for(int i=0; i<VMM_STACK_SIZE; i++) ((char*)Context->VmmStack)[i] = 0;
    
    Context->VmmStackLimit = (UINT64)Context->VmmStack + VMM_STACK_SIZE - 0x100;

    // 4. Set Revision ID in VMXON/VMCS
    UINT64 BasicMsr = __readmsr(MSR_IA32_VMX_BASIC);
    ULONG RevisionId = (ULONG)(BasicMsr & 0xFFFFFFFF);
    
    *(ULONG*)Context->VmxonVirtual = RevisionId;
    *(ULONG*)Context->VmcsVirtual = RevisionId;

    // 5. Enable VMX Operation
    EnableVmxOperation();

    // 6. Execute VMXON
    int status = __vmx_vmxon(&Context->VmxonPhysical);
    if (status != 0) {
        return FALSE;
    }
    
    Context->VmxEnabled = TRUE;
    
    // 7. Load VMCS
    status = __vmx_vmptrld(&Context->VmcsPhysical);
    if (status != 0) {
         return FALSE;
    }

    // 8. Setup VMCS Fields
    SetupVMCS(Context, (PVOID)Context->VmmStackLimit);

    // 9. Launch
    int ret = __vmx_vmlaunch();
    
    if (ret != 0) {
        return FALSE;
    }

    return TRUE;
}



