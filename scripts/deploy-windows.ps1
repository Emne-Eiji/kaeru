# Kaeru — Windows portable deployment
# Usage: powershell -ExecutionPolicy Bypass -File scripts/deploy-windows.ps1 [-BuildDir build-win]
param(
    [string]$BuildDir = "build-win",
    [string]$QtBin = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root $BuildDir

if (-not $QtBin) {
    $command = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($command) {
        $QtBin = Split-Path -Parent $command.Source
    } else {
        $QtBin = "C:\Qt\6.8.3\mingw_64\bin"
    }
}
if (-not (Test-Path (Join-Path $QtBin "windeployqt.exe"))) {
    throw "windeployqt.exe not found in '$QtBin'. Pass -QtBin C:\path\to\Qt\6.8.3\mingw_64\bin."
}
$cmake = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
$version = [regex]::Match($cmake, 'project\(kaeru VERSION ([0-9.]+)').Groups[1].Value
if (-not $version) { throw "Could not read the project version from CMakeLists.txt." }

$stage = Join-Path $root "dist\stage"
$zip = Join-Path $root "dist\kaeru-$version-windows-x64-portable.zip"

if (-not (Test-Path (Join-Path $build "kaeru.exe"))) {
    throw "Build first: $build\kaeru.exe is missing."
}
if (-not (Test-Path (Join-Path $build "kaeru-cli.exe"))) {
    throw "Build first: $build\kaeru-cli.exe is missing."
}

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
New-Item -ItemType Directory -Force (Join-Path $root "dist") | Out-Null

Copy-Item (Join-Path $build "kaeru.exe") $stage
Copy-Item (Join-Path $build "kaeru-cli.exe") $stage
Copy-Item (Join-Path $root "README-Windows.md") $stage
Copy-Item (Join-Path $root "README.md") $stage
Copy-Item (Join-Path $root "LICENSE") $stage
Copy-Item (Join-Path $root "THIRD_PARTY_NOTICES.md") $stage

$env:Path = "$QtBin;" + $env:Path
& (Join-Path $QtBin "windeployqt.exe") --release --compiler-runtime --no-translations `
    (Join-Path $stage "kaeru.exe") (Join-Path $stage "kaeru-cli.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed." }

if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
Write-Host "Staged:  $stage"
Write-Host "Archive: $zip"
