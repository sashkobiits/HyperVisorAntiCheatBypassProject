# setup.ps1 - Hides the last core from Windows
$ErrorActionPreference = "Stop"
if (!([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Error "Run as Admin!"
    exit
}

$cores = (Get-WmiObject Win32_Processor).NumberOfLogicalProcessors
$windowsCores = $cores - 1
Write-Host "Detected $cores Cores. Limiting Windows to $windowsCores."

bcdedit /set numproc $windowsCores
Write-Host "Done. Please REBOOT via the EFI Bootkit."
