#include "../inc/vmm.h"
#include <ntddk.h>

// EPT Definitions
typedef union _EPT_ENTRY {
    ULONG64 All;
    struct {
        ULONG64 Read : 1;
        ULONG64 Write : 1;
        ULONG64 Execute : 1;
        ULONG64 MemoryType : 3;
        ULONG64 IgnorePAT : 1;
        ULONG64 LargePage : 1;
        ULONG64 Accessed : 1;
        ULONG64 Dirty : 1;
        ULONG64 ExecuteForUserMode : 1;
        ULONG64 Ignored2 : 1;
        ULONG64 PFN : 40;
        ULONG64 Ignored3 : 12;
    } Fields;
} EPT_ENTRY, *PEPT_ENTRY;

// Globals (In a real driver, these should be part of a VMM Context structure)
PEPT_ENTRY g_EptPml4 = NULL;
UINT64 g_EptPml4Phys = 0;

// Helper to allocate a zeroed page in NonPagedPool
PEPT_ENTRY AllocPage(UINT64* physOut) {
    UINT64 phys = 0;
    PVOID va = SimpleAlloc(PAGE_SIZE, &phys);
    if (va) {
        // Zero memory manually as we don't have RtlZeroMemory linked sometimes
        unsigned char* p = (unsigned char*)va;
        for(int i=0; i<PAGE_SIZE; i++) p[i] = 0;
        
        if (physOut) *physOut = phys;
    }
    return (PEPT_ENTRY)va;
}

// 1:1 Mapping for the entire physical range (0 -> 512GB)
// Uses 2MB Large Pages for efficiency
void SetupEPT(PVMM_CONTEXT Context) {
    if (!g_EptPml4) {
        // Allocate Top Level (PML4)
        g_EptPml4 = AllocPage(&g_EptPml4Phys);
        
        // Map 512GB (1 PML4 Entry) -> 512 PDPT Entries
        UINT64 pdptPhys = 0;
        PEPT_ENTRY pdpt = AllocPage(&pdptPhys);
        
        g_EptPml4[0].Fields.Read = 1;
        g_EptPml4[0].Fields.Write = 1;
        g_EptPml4[0].Fields.Execute = 1;
        g_EptPml4[0].Fields.PFN = pdptPhys >> 12;

        for (int i = 0; i < 512; i++) {
            // Each PDPT Entry points to a PD (1GB)
            UINT64 pdPhys = 0;
            PEPT_ENTRY pd = AllocPage(&pdPhys);
            
            pdpt[i].Fields.Read = 1;
            pdpt[i].Fields.Write = 1;
            pdpt[i].Fields.Execute = 1;
            pdpt[i].Fields.PFN = pdPhys >> 12;

            // Fill PD with 2MB Large Pages
            for (int j = 0; j < 512; j++) {
                // Address: i (GB) + j (2MB)
                ULONG64 address = ((ULONG64)i << 30) | ((ULONG64)j << 21);
                
                pd[j].Fields.Read = 1;
                pd[j].Fields.Write = 1;
                pd[j].Fields.Execute = 1;
                pd[j].Fields.MemoryType = 6; // Write Back
                pd[j].Fields.LargePage = 1;  // Critical for 2MB mapping
                pd[j].Fields.PFN = address >> 12;
            }
        }
    }

    // Set VMCS Link
    // EPTP: Phys | WB(6) | 4-Level(3)
    ULONG64 eptp = g_EptPml4Phys | 0x1E; 
    __vmx_vmwrite(VMCS_CTRL_EPT_POINTER, eptp);
}

// Split a 2MB Large Page into 4KB Small Pages
// Needed to hook specific 4KB chunks (like VRAM) without trapping the whole 2MB.
void SplitLargePage(PEPT_ENTRY pdEntry) {
    if (!pdEntry->Fields.LargePage) return; // Already split

    // Allocate a Page Table (PT)
    UINT64 ptPhys = 0;
    PEPT_ENTRY pt = AllocPage(&ptPhys);
    
    ULONG64 baseAddress = pdEntry->Fields.PFN << 12;
    ULONG64 flags = pdEntry->All & 0xFFF; // Keep permissions

    // Fill PT with 512 * 4KB entries
    for (int k = 0; k < 512; k++) {
        pt[k].All = flags;
        pt[k].Fields.LargePage = 0;
        pt[k].Fields.PFN = (baseAddress + (k * 4096)) >> 12;
    }

    // Point PD to the new PT
    pdEntry->Fields.LargePage = 0;
    pdEntry->Fields.PFN = ptPhys >> 12;
}

void EptSetPageAccess(ULONG64 PhysicalAddress, BOOLEAN AllowRead) {
    if (!g_EptPml4) return;

    // Walk the Table
    // Indexing: [PML4:9][PDPT:9][PD:9][PT:9][Offset:12]
    
    ULONG64 pml4Idx = (PhysicalAddress >> 39) & 0x1FF;
    ULONG64 pdptIdx = (PhysicalAddress >> 30) & 0x1FF;
    ULONG64 pdIdx   = (PhysicalAddress >> 21) & 0x1FF;
    ULONG64 ptIdx   = (PhysicalAddress >> 12) & 0x1FF;

    PEPT_ENTRY pml4e = &g_EptPml4[pml4Idx];
    if (!pml4e->Fields.Read) return; // Not mapped

    UINT64 pdptPhys = pml4e->Fields.PFN << 12;
    PEPT_ENTRY pdpt = (PEPT_ENTRY)pdptPhys; // Identity Map
    PEPT_ENTRY pdpte = &pdpt[pdptIdx];
    if (!pdpte->Fields.Read) return;

    UINT64 pdPhys = pdpte->Fields.PFN << 12;
    PEPT_ENTRY pd = (PEPT_ENTRY)pdPhys; // Identity Map
    PEPT_ENTRY pde = &pd[pdIdx];

    // If it's a 2MB page, split it first!
    if (pde->Fields.LargePage) {
        SplitLargePage(pde);
    }

    UINT64 ptPhys = pde->Fields.PFN << 12;
    PEPT_ENTRY pt = (PEPT_ENTRY)ptPhys; // Identity Map
    PEPT_ENTRY pte = &pt[ptIdx];

    // Modify Permissions
    pte->Fields.Read = AllowRead ? 1 : 0;
    
    // Invalidate EPT Cache (INVEPT) - Usually done globally or context specific
    // For now, we assume the caller handles or relies on TLB flush on VMExit
}