# How to Set Up a "Safe" Testing Environment (VMware Workstation)

This guide will help you create a Virtual Machine (VM) to test the Hypervisor project safely.

## Phase 1: Preparation
1.  **Download VMware Workstation Pro:**
    *   It is now **Free for Personal Use**.
    *   Download from the [Broadcom/VMware Support Portal](https://support.broadcom.com/group/ecx/productdownloads?subfamily=VMware+Workstation+Pro).
2.  **Download Windows 11 ISO:**
    *   Go to the [Microsoft Software Download](https://www.microsoft.com/software-download/windows11) page.
    *   Select "Download Windows 11 Disk Image (ISO)".

## Phase 2: Create the VM
1.  Open VMware Workstation.
2.  Click **"Create a New Virtual Machine"**.
3.  Select **"Typical"** -> Next.
4.  Select **"Installer disc image file (iso)"** and browse to the Windows 11 ISO you downloaded.
5.  Follow the prompts (enter a name, select disk size - 60GB is fine).
6.  **IMPORTANT:** Before clicking Finish, click **"Customize Hardware"**.

## Phase 3: The Critical "Nested" Setting
*If you skip this, the project will NOT work.*

1.  In the Hardware settings, click on **Processors**.
2.  **Number of processors:** 1
3.  **Number of cores per processor:** 4 (or more).
4.  **Virtualization engine:** Check the box: **"Virtualize Intel VT-x/EPT or AMD-V/RVI"**.
    *   *This allows the VM to act like a real physical CPU, letting our Hypervisor load inside it.*
5.  Close and Finish.

## Phase 4: Installing Windows
1.  Power on the VM.
2.  Click through the Windows installer just like a new PC.
3.  **Note:** If Windows 11 complains about "TPM 2.0", you may need to add a "Trusted Platform Module" in the VMware Hardware settings (Click Add -> Trusted Platform Module).

## Phase 5: Testing the Project
1.  Once the VM is at the Desktop:
    *   **Disable VBS:** Settings -> Privacy -> Windows Security -> Device Security -> Core Isolation -> **OFF**.
    *   **Reboot** the VM.
2.  **Transfer Files:** Drag and drop the `setup.exe`, `HyperVisor.sys`, and `overlay.exe` from your main PC into the VM window.
3.  **Run:** Right-click `setup.exe` -> **Run as Administrator**.
4.  **Reboot VM:** When it comes back up, run `overlay.exe`.

If the VM crashes, your real PC is safe. Just reinstall the VM.
