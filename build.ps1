# Usage: .\build.ps1 [-Config Debug|Release]
param([ValidateSet('Debug', 'Release')][string]$Config = 'Release')
$ErrorActionPreference = 'Stop'

# CMake: use PATH first, then the copy bundled with Visual Studio.
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        $cmake = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    }
}
if (-not $cmake -or -not (Test-Path $cmake)) {
    throw 'CMake not found. Install Visual Studio 2022 with the "Desktop development with C++" workload.'
}

Push-Location $PSScriptRoot
try {
    & $cmake --preset windows
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & $cmake --build --preset $Config.ToLower()
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Write-Host "built build\$Config\Kurage.exe"
} finally {
    Pop-Location
}
