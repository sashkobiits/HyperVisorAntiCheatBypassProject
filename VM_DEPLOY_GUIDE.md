# VMware Testing Guide

Since you are running in VMware, you cannot modify the host's EFI partition. You must install the bootkit **inside the Virtual Machine's EFI partition**.

## Prerequisites
1.  **Windows 11 VM** installed and running.
2.  **VMware Tools** installed (to allow Drag & Drop or Shared Folders).
3.  **Secure Boot DISABLED** in the VM Settings (VM -> Settings -> Options -> Advanced -> UEFI -> Uncheck Secure Boot).

## Steps

### 1. Transfer Files
Copy the following files from your host project folder into the VM (e.g., to the Desktop):
*   `BOOTX64.EFI` (The compiled binary)
*   `install_bootkit.ps1` (The installer script)

### 2. Install in VM
1.  Inside the VM, right-click `install_bootkit.ps1` and select **"Run with PowerShell"**.
2.  Accept the UAC prompt (Run as Administrator).
3.  The script will:
    *   Mount the VM's EFI partition to `S:`.
    *   Copy `BOOTX64.EFI` to `S:\EFI\HyperVisor\`.
    *   Create a new Boot Entry.

### 3. Boot
1.  **Restart the VM.**
2.  As it boots, spam the **ESC** key (or F2) to enter the **Boot Manager / BIOS**.
    *   *Note: VMware boots fast. You might need to select "Power On to Firmware" in the VM menu.*
3.  Select **"EFI Internal Shell"** or **"Boot Manager" -> "HyperVisor Bootkit"**.
4.  If successful, you will see the black screen with:
    `[Success] Stolen 128MB RAM`
    `[Input] Press ANY KEY to continue boot...`
5.  Press Enter. Windows will load.

## Verification

Once Windows loads inside the VM:
1.  Open **Task Manager**.
2.  Go to **Performance** -> **Memory**.
3.  Look at **"Hardware reserved"**. It should be significantly larger (~128MB+), confirming the hypervisor stole the memory before Windows started.
