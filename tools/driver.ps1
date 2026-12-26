# Registers or removes the SteamVR driver. Close SteamVR first.
#   powershell -ExecutionPolicy Bypass -File tools\driver.ps1 install
#   powershell -ExecutionPolicy Bypass -File tools\driver.ps1 uninstall
# SteamVR is found by itself; pass -SteamVR <folder> if that fails.
param(
    [Parameter(Mandatory = $true)][ValidateSet('install', 'uninstall')][string]$Action,
    [string]$SteamVR
)
$ErrorActionPreference = 'Stop'
if (Get-Process vrserver -ErrorAction SilentlyContinue) { throw 'SteamVR is running. Close it first.' }
if (-not $SteamVR) {
    # SteamVR records its own folder here the first time it runs.
    $paths = Join-Path $env:LOCALAPPDATA 'openvr\openvrpaths.vrpath'
    if (-not (Test-Path $paths)) { throw 'SteamVR not found. Run it once, or pass -SteamVR <folder>.' }
    $SteamVR = @((Get-Content $paths -Raw -Encoding UTF8 | ConvertFrom-Json).runtime)[0]
}
$vrpathreg = Join-Path $SteamVR 'bin\win64\vrpathreg.exe'
# A short path outside AppData: SteamVR cannot load a DLL whose path is longer than 260 characters.
$target = Join-Path $env:USERPROFILE 'SwingWand\swingwand'
if ($Action -eq 'install') {
    $source = Join-Path $PSScriptRoot '..\dist\swingwand'
    if (-not (Test-Path $source)) { throw 'Build the driver first: bash tools/build_driver.sh' }
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item (Join-Path $source '*') $target -Recurse -Force
    & $vrpathreg adddriver $target
} else {
    & $vrpathreg removedriver $target
    Write-Output "Unregistered. You can delete $target."
}
& $vrpathreg show
