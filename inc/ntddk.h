#pragma once

// Minimal emulation of Windows Kernel headers for Linux/GCC build

#ifdef __GNUC__
#include <x86intrin.h>      // GCC intrinsics
#include <stdint.h>         // Standard types
#include <cpuid.h>

#define __stdcall __attribute__((stdcall))

// --- MSVC Intrinsic Shims for GCC ---

static inline unsigned long long __readcr4(void) {
    unsigned long long val;
    __asm__ volatile("mov %%cr4, %0" : "=r"(val));
    return val;
}

static inline void __writecr4(unsigned long long val) {
    __asm__ volatile("mov %0, %%cr4" : : "r"(val));
}

static inline unsigned long long __readmsr(unsigned int msr) {
    unsigned int lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((unsigned long long)hi << 32) | lo;
}

static inline void __writemsr(unsigned int msr, unsigned long long val) {
    __asm__ volatile("wrmsr" : : "a"((unsigned int)val), "d"((unsigned int)(val >> 32)), "c"(msr));
}

static inline unsigned long long __readcr3(void) {
    unsigned long long val;
    __asm__ volatile("mov %%cr3, %0" : "=r"(val));
    return val;
}

static inline void __writecr3(unsigned long long val) {
    __asm__ volatile("mov %0, %%cr3" : : "r"(val));
}

static inline unsigned long long __readcr0(void) {
    unsigned long long val;
    __asm__ volatile("mov %%cr0, %0" : "=r"(val));
    return val;
}

static inline void __writecr0(unsigned long long val) {
    __asm__ volatile("mov %0, %%cr0" : : "r"(val));
}

static inline unsigned long long __readcr2(void) {
    unsigned long long val;
    __asm__ volatile("mov %%cr2, %0" : "=r"(val));
    return val;
}

static inline unsigned long long __readgsqword(unsigned long offset) {
    unsigned long long val;
    __asm__ volatile("movq %%gs:%1, %0" : "=r" (val) : "m" (*((unsigned long long *) (uintptr_t) offset)));
    return val;
}

static inline unsigned long long __readdr(unsigned int reg) {
    unsigned long long val;
    switch (reg) {
        case 0: __asm__ volatile("mov %%dr0, %0" : "=r"(val)); break;
        case 1: __asm__ volatile("mov %%dr1, %0" : "=r"(val)); break;
        case 2: __asm__ volatile("mov %%dr2, %0" : "=r"(val)); break;
        case 3: __asm__ volatile("mov %%dr3, %0" : "=r"(val)); break;
        case 6: __asm__ volatile("mov %%dr6, %0" : "=r"(val)); break;
        case 7: __asm__ volatile("mov %%dr7, %0" : "=r"(val)); break;
        default: val = 0; break;
    }
    return val;
}

#ifndef __INTELLISENSE__
static inline void __sgdt(void* dest) {
    __asm__ volatile("sgdt %0" : "=m"(*(char*)dest));
}

static inline void __sidt(void* dest) {
    __asm__ volatile("sidt %0" : "=m"(*(char*)dest));
}

// __readeflags is already defined in <x86intrin.h> for GCC
#endif

// --- VMX Intrinsics ---

static inline int __vmx_vmxon(unsigned long long *addr) {
    unsigned char error;
    __asm__ volatile("vmxon %1; setna %0" : "=q"(error) : "m"(*addr) : "cc", "memory");
    return error;
}

static inline int __vmx_vmptrld(unsigned long long *addr) {
    unsigned char error;
    __asm__ volatile("vmptrld %1; setna %0" : "=q"(error) : "m"(*addr) : "cc", "memory");
    return error;
}

static inline int __vmx_vmlaunch(void) {
    unsigned char error;
    __asm__ volatile("vmlaunch; setna %0" : "=q"(error) : : "cc", "memory");
    return error;
}

static inline int __vmx_vmread(unsigned long long field, unsigned long long *value) {
    unsigned char error;
    __asm__ volatile("vmread %2, %1; setna %0" 
                     : "=q"(error), "=m"(*value) 
                     : "r"(field) 
                     : "cc");
    return error;
}

static inline int __vmx_vmwrite(unsigned long long field, unsigned long long value) {
    unsigned char error;
    __asm__ volatile("vmwrite %1, %2; setna %0" 
                     : "=q"(error) 
                     : "r"(value), "r"(field) 
                     : "cc");
    return error;
}

static inline void __vmx_off(void) {
    __asm__ volatile("vmxoff" : : : "cc", "memory");
}

#else
#include <intrin.h>         // MSVC intrinsics
#endif

// --- Basic Types ---
typedef unsigned char      UINT8;
typedef unsigned short     UINT16;
typedef unsigned int       UINT32;
typedef unsigned long long UINT64;
typedef unsigned long long ULONG64;
typedef unsigned long      ULONG;
typedef unsigned char      UCHAR;
typedef unsigned short     USHORT;
typedef void*              PVOID;
typedef void*              HANDLE;
typedef unsigned long long SIZE_T;
typedef int                BOOL;
typedef unsigned char      BOOLEAN;
typedef int                NTSTATUS;

typedef struct _PHYSICAL_ADDRESS {
    union {
        struct {
            ULONG LowPart;
            long HighPart;
        };
        struct {
            ULONG LowPart;
            long HighPart;
        } u;
        long long QuadPart;
    };
} PHYSICAL_ADDRESS, *PPHYSICAL_ADDRESS;

#define FALSE 0
#define TRUE  1
#define STATUS_SUCCESS 0

#define UNREFERENCED_PARAMETER(P) (void)(P)

// --- WDK Specifics (Stubbed) ---
typedef struct _DRIVER_OBJECT {
    void* DriverUnload;
    void* MajorFunction[28];
    void* DeviceObject;
} DRIVER_OBJECT, *PDRIVER_OBJECT;

typedef struct _UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    wchar_t* Buffer;
} UNICODE_STRING, *PUNICODE_STRING;

typedef struct _DEVICE_OBJECT {
    int Flags;
} DEVICE_OBJECT, *PDEVICE_OBJECT;

typedef struct _IRP {
    struct {
        int Status;
        int Information;
    } IoStatus;
} IRP, *PIRP;

#define DbgPrint(fmt, ...) 

// Stub for MmMapIoSpace (used in dma_api.h inline template)
// In bare metal/EFI, we assume 1:1 mapping or Identity, so we just return the PA casted.
static inline PVOID MmMapIoSpace(PHYSICAL_ADDRESS PA, size_t Size, int CacheType) {
    (void)Size; (void)CacheType;
    return (PVOID)(uintptr_t)PA.QuadPart;
}

static inline void MmUnmapIoSpace(PVOID BaseAddress, size_t NumberOfBytes) {
    (void)BaseAddress; (void)NumberOfBytes;
}

#define KeSetSystemAffinityThread(x)
#define RtlCopyMemory(dst, src, len) __builtin_memcpy(dst, src, len)
#define RtlZeroMemory(dst, len) __builtin_memset(dst, 0, len)

// Memory Mapping (EFI has no MmMapIoSpace, we use raw pointers or Identity Map)
#define MmNonCached 0
#define MmWriteCombined 1

// IOCTL Definitions (Not used in EFI)
#define CTL_CODE( DeviceType, Function, Method, Access ) ( ((DeviceType) << 16) | ((Access) << 14) | ((Function) << 2) | (Method) )
#define FILE_DEVICE_UNKNOWN 0x00000022
#define METHOD_BUFFERED 0
#define FILE_ANY_ACCESS 0

// Intrinsics Shim

// Port IO implementation for Linux/MinGW
static inline void __outl(unsigned short port, unsigned int val) {
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned int __inl(unsigned short port) {
    unsigned int ret;
    __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

#ifndef __outdword
#define __outdword(port, val) __outl(port, val)
#endif

#ifndef __indword
#define __indword(port) __inl(port)
#endif

// --- Portable CPUID Wrapper ---
static inline void CpuId(int* cpuInfo, int functionId) {
#ifdef __GNUC__
    unsigned int eax, ebx, ecx, edx;
    __cpuid(functionId, eax, ebx, ecx, edx);
    cpuInfo[0] = eax;
    cpuInfo[1] = ebx;
    cpuInfo[2] = ecx;
    cpuInfo[3] = edx;
#else
    __cpuid(cpuInfo, functionId);
#endif
}

// --- Intellisense Helpers (Fix Red Lines in IDE) ---
#ifdef __INTELLISENSE__
#ifndef __GNUC__
// Provide signatures if MSVC Intellisense misses them
extern "C" {
    unsigned char __vmx_vmxon(unsigned long long*);
    unsigned char __vmx_vmptrld(unsigned long long*);
    unsigned char __vmx_vmlaunch(void);
    unsigned char __vmx_vmread(size_t, size_t*);
    unsigned char __vmx_vmwrite(size_t, size_t);
    void __vmx_off(void);
    unsigned long long __readcr0(void);
    unsigned long long __readcr2(void);
    unsigned long long __readcr3(void);
    unsigned long long __readcr4(void);
    unsigned long long __readmsr(unsigned long);
    void __writemsr(unsigned long, unsigned long long);
    void __writecr0(unsigned long long);
    void __writecr3(unsigned long long);
    void __writecr4(unsigned long long);
    void __sgdt(void*);
    void __sidt(void*);
    unsigned long long __readeflags(void);
}
#endif
#endif
