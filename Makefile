# Makefile for EFI Bootkit (Hypervisor + Cheat + Overlay)

CC = gcc
CXX = g++
LD = ld
OBJCOPY = objcopy

# Paths (Adjust if needed for your distro)
EFI_INC = /usr/include/efi
EFI_INC_ARCH = /usr/include/efi/x86_64
EFI_LIB = /usr/lib
EFI_CRT0 = /usr/lib/crt0-efi-x86_64.o
EFI_LDS = /usr/lib/elf_x86_64_efi.lds

CFLAGS = -I. -Iinc -I$(EFI_INC) -I$(EFI_INC_ARCH) \
         -fno-stack-protector -fpic -fshort-wchar -mno-red-zone \
         -DEFI_FUNCTION_WRAPPER -DGNU_EFI_USE_MS_ABI -O2

CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti -std=c++17 -fpermissive

LDFLAGS = -nostdlib -znocombreloc -T $(EFI_LDS) -shared \
          -Bsymbolic -L$(EFI_LIB) $(EFI_CRT0)

# Source Files
# 1. Bootloader Entry (Now C++)
SRCS_CXX_BOOT = src/boot/efi_main.cpp

# 2. Hypervisor Core (VMM)
SRCS_CXX_VMM = src/vmm.cpp src/vmexit.cpp src/ept.cpp src/vmcs.cpp src/apic.cpp

# 3. Cheat Logic (Hidden Core)
SRCS_CXX_CHEAT = src/cheat/hidden_core.cpp src/cheat/dma_api.cpp \
                 src/cheat/memory.cpp src/cheat/console.cpp

# Combine all sources
SRCS_CXX = $(SRCS_CXX_BOOT) $(SRCS_CXX_VMM) $(SRCS_CXX_CHEAT)

# Object Files
OBJS = $(SRCS_CXX:.cpp=.o)

TARGET = BOOTX64.EFI
SO_TARGET = main.so

all: $(TARGET)

$(TARGET): $(SO_TARGET)
	$(OBJCOPY) -j .text -j .sdata -j .data -j .dynamic -j .dynsym  -j .rel -j .rela -j .reloc \
	           --target=efi-app-x86_64 $^ $@

$(SO_TARGET): $(OBJS)
	$(LD) $(LDFLAGS) $(OBJS) -o $@ -lgnuefi -lefi

# Removed C rule
# %.o: %.c
# 	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f src/boot/*.o src/cheat/*.o src/*.o $(TARGET) $(SO_TARGET)

