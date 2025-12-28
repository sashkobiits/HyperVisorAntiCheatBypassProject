# install_compiler.ps1
# Automatically downloads MinGW (w64devkit) and compiles InputBridge.exe

$ErrorActionPreference = "Stop"
# Reliable w64devkit release
$Url = "https://github.com/skeeto/w64devkit/releases/download/v1.21.0/w64devkit-1.21.0.zip"
$ZipPath = "compiler.zip"
$ExtractPath = "compiler"

Write-Host "[1/4] Downloading Compiler (w64devkit)..." -ForegroundColor Cyan
try {
    Invoke-WebRequest -Uri $Url -OutFile $ZipPath -UseBasicParsing
} catch {
    Write-Error "Download Failed. Check your internet or the URL."
    exit
}

Write-Host "[2/4] Extracting..." -ForegroundColor Cyan
if (Test-Path $ExtractPath) { Remove-Item $ExtractPath -Recurse -Force }
Expand-Archive -Path $ZipPath -DestinationPath $ExtractPath -Force

# Locate g++.exe
$Gpp = Get-ChildItem -Path $ExtractPath -Filter "g++.exe" -Recurse | Select-Object -First 1 -ExpandProperty FullName

if (-not $Gpp) {
    Write-Error "Compiler not found in extracted folder."
    exit
}

Write-Host "[3/4] Compiling InputBridge.cpp..." -ForegroundColor Cyan
& $Gpp InputBridge.cpp -o InputBridge.exe -lgdi32 -luser32 -static

if (Test-Path "InputBridge.exe") {
    Write-Host "[4/4] SUCCESS! InputBridge.exe created." -ForegroundColor Green
    Write-Host "Cleanup: You can delete 'compiler' and 'compiler.zip'."
} else {
    Write-Error "Compilation Failed."
}