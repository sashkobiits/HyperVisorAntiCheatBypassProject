# restore.ps1 - Unhides all cores
$ErrorActionPreference = "Stop"
if (!([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Error "Run as Admin!"
    exit
}

bcdedit /deletevalue numproc
Write-Host "Restored. Reboot to see all cores."
