# Assembles a portable Windows x64 distribution package for MacBook Fan Control Center.
$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Resolve-Path (Join-Path $scriptDir "..\..")
$releaseDir = Join-Path $repoRoot "build\Release"
$driverDir = Join-Path $repoRoot "build\driver"
$distDir = Join-Path $repoRoot "dist\MacBookFanControlCenter-win64-portable"

if (-not (Test-Path (Join-Path $releaseDir "MacBookFanControlCenter.exe"))) {
    throw "Release executable not found. Build with CMake Release first."
}

if (Test-Path $distDir) {
    Remove-Item $distDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $distDir | Out-Null

# Copy application binaries and deployed Qt 6 runtime
Copy-Item (Join-Path $releaseDir "MacBookFanControlCenter.exe") $distDir -Force
Copy-Item (Join-Path $releaseDir "mbfcc_diag.exe") $distDir -Force

Get-ChildItem $releaseDir -Filter "*.dll" | Copy-Item -Destination $distDir -Force
foreach ($pluginDir in @("generic", "iconengines", "imageformats", "networkinformation", "platforms", "styles", "tls")) {
    $src = Join-Path $releaseDir $pluginDir
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $distDir $pluginDir) -Recurse -Force
    }
}

# Copy driver artifacts and helper scripts if built
if (Test-Path (Join-Path $driverDir "MbfccSmcBridge.sys")) {
    $outDriver = Join-Path $distDir "driver"
    New-Item -ItemType Directory -Force -Path $outDriver | Out-Null
    foreach ($f in @("MbfccSmcBridge.sys", "MbfccSmcBridge.inf", "MbfccSmcBridge.cat")) {
        $src = Join-Path $driverDir $f
        if (Test-Path $src) {
            Copy-Item $src $outDriver -Force
        }
    }
}

Copy-Item (Join-Path $repoRoot "README.md") $distDir -Force
Copy-Item (Join-Path $repoRoot "LICENSE") $distDir -Force
Copy-Item (Join-Path $repoRoot "Documentation\HardwareCompatibility.md") $distDir -Force
Copy-Item (Join-Path $repoRoot "Documentation\SafetyDesign.md") $distDir -Force

Write-Output "Portable package created at: $distDir"
