# install_bootkit.ps1 - Installs the Hypervisor to the EFI Partition
# Usage: Right Click -> Run with PowerShell

$ErrorActionPreference = "Stop"

# 1. Admin Check
if (!([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Error "Please run this script as Administrator!"
    exit
}

# 2. Check if file exists
if (!(Test-Path "BOOTX64.EFI")) {
    Write-Error "BOOTX64.EFI not found! Did you compile it?"
    exit
}

# 3. Mount EFI Partition (Assumes Drive S:)
Write-Host "Mounting EFI Partition to S:..."
try {
    mountvol S: /S
} catch {
    Write-Host "Drive S: might already be mounted or busy. Continuing..."
}

if (!(Test-Path "S:\EFI")) {
    Write-Error "Could not access S:\EFI. Please mount your System Partition manually to S:"
    exit
}

# 4. Create Directory
$TargetDir = "S:\EFI\HyperVisor"
if (!(Test-Path $TargetDir)) {
    New-Item -ItemType Directory -Force -Path $TargetDir | Out-Null
    Write-Host "Created $TargetDir"
}

# 5. Copy File
Copy-Item "BOOTX64.EFI" -Destination "$TargetDir\BOOTX64.EFI" -Force
Write-Host "Copied BOOTX64.EFI to $TargetDir"

# 6. Add Boot Entry
Write-Host "Adding Boot Entry..."
$desc = "HyperVisor Bootkit"
$path = "\EFI\HyperVisor\BOOTX64.EFI"

# Check if already exists to avoid duplicates (Simple check)
$existing = bcdedit /enum firmware | Select-String $desc
if ($existing) {
    Write-Host "Boot entry already likely exists. Please check BIOS."
} else {
    # Create new entry
    $id = (bcdedit /copy "{bootmgr}" /d $desc).Split(" ")[2].Replace("}","").Replace("{","")
    
    # Set Path
    bcdedit /set "{$id}" path $path
    
    # Set as First Boot Option (Optional, risky if buggy)
    # bcdedit /set "{fwbootmgr}" displayorder "{$id}" /addfirst
    
    Write-Host "Boot Entry Created! ID: {$id}"
    Write-Host "You can now reboot and select '$desc' from your Boot Menu (F11/F12)."
}

Write-Host "Done."
