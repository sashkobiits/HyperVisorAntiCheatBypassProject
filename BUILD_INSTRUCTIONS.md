# How to Build and Test the EFI Bootkit

Since this is a specialized UEFI Bootkit, it requires the **EDK2 (EFI Development Kit II)** to compile. You cannot compile this with standard Visual Studio C++.

## Prerequisites
1.  **Visual Studio 2022** (Desktop Development with C++).
2.  **NASM** (Netwide Assembler).
3.  **Python 3** (for build scripts).

## Step 1: Set up EDK2 (The Hard Part)
1.  Clone the EDK2 repo: `git clone --recursive https://github.com/tianocore/edk2`
2.  Follow the [EDK2 Windows Setup Guide](https://github.com/tianocore/tianocore.github.io/wiki/Windows-systems).
3.  Copy our `src` folder into `edk2/HyperVisorPkg/`.

## Step 2: Compile
Run the following command in your EDK2 shell:
```cmd
build -p HyperVisorPkg/HyperVisorPkg.dsc -a X64 -t VS2019 -b RELEASE
```
*This will generate `HyperVisor.efi`.*

## Step 3: Deploy to VM (The Red Square Test)
1.  **Mount the VM Disk:**
    *   Open your VM Settings. Add a new **Floppy Drive** or **USB Controller**.
    *   Or, simply create a FAT32 `.img` file and mount it.
2.  **Copy the File:**
    *   Rename `HyperVisor.efi` to `BOOTX64.EFI`.
    *   Place it in `\EFI\BOOT\` folder on the drive.
3.  **Boot:**
    *   Start the VM.
    *   Enter BIOS (F2).
    *   Select "Boot from File" or the USB Drive.

## Expected Result
1.  You will see text: `[HyperVisor] Stolen 128MB RAM.`
2.  Windows will start booting.
3.  **THE RED SQUARE:** Once Windows initializes the graphics driver, you should see a **Red Box** bouncing or fixed on the screen (drawn by the Hidden Core).
4.  **Screenshot Test:** Try taking a screenshot. The box should disappear in the image.

## Troubleshooting
*   **Secure Boot:** MUST be disabled in the VM BIOS.
*   **VBS:** MUST be disabled in Windows (see README).
