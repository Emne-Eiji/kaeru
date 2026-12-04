# Kaeru — build the per-user Windows installer after staging the portable app.
# Usage: powershell -ExecutionPolicy Bypass -File scripts/build-installer.ps1
# Requires Inno Setup 6.3+ (6.x or 7.x):
#   winget install JRSoftware.InnoSetup
param(
    [string]$BuildDir = "build-win",
    [string]$QtBin = "",
    [string]$InnoCompiler = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$stage = Join-Path $dist "stage"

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

& (Join-Path $PSScriptRoot "deploy-windows.ps1") -BuildDir $BuildDir -QtBin $QtBin
if ($LASTEXITCODE -ne 0) { throw "Portable deployment failed." }

$cmake = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
$version = [regex]::Match($cmake, 'project\(kaeru VERSION ([0-9.]+)').Groups[1].Value
if (-not $version) { throw "Could not read the project version from CMakeLists.txt." }

$candidates = @()
if ($InnoCompiler) { $candidates += $InnoCompiler }
$candidates += @(
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 7\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 7\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 7\ISCC.exe"),
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
)
$iscc = $candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $iscc) {
    $command = Get-Command iscc.exe -ErrorAction SilentlyContinue
    if ($command) { $iscc = $command.Source }
}
if (-not $iscc) {
    throw "Inno Setup 6.3+ (6.x or 7.x) not found. Install it with 'winget install " +
          "JRSoftware.InnoSetup' or pass -InnoCompiler C:\path\to\ISCC.exe."
}

$script = Join-Path $root "packaging\windows\kaeru.iss"
& $iscc "/DAppVersion=$version" "/DStageDir=$stage" "/DOutputDir=$dist" $script
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed." }

$setup = Join-Path $dist "kaeru-$version-windows-x64-setup.exe"
$zip = Join-Path $dist "kaeru-$version-windows-x64-portable.zip"
$sums = Join-Path $dist "SHA256SUMS.txt"
$lines = @()
foreach ($artifact in @($setup, $zip)) {
    if (-not (Test-Path $artifact)) { throw "Missing artifact: $artifact" }
    $hash = (Get-FileHash -Algorithm SHA256 $artifact).Hash.ToLowerInvariant()
    $lines += "$hash  $(Split-Path -Leaf $artifact)"
}
Set-Content -Path $sums -Value $lines -Encoding ASCII
Write-Host "Installer: $setup"
Write-Host "Sums:      $sums"
