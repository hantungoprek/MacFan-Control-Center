# Run in Administrator PowerShell after sign_test_driver.ps1
$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Resolve-Path (Join-Path $scriptDir "..\..\..")
$infPath = Join-Path $repoRoot "build\driver\MbfccSmcBridge.inf"
$devcon = "C:\Program Files (x86)\Windows Kits\10\Tools\10.0.26100.0\x64\devcon.exe"

if (-not (Test-Path $devcon)) {
    throw "devcon.exe not found at $devcon"
}
if (-not (Test-Path $infPath)) {
    throw "INF not found at $infPath"
}

& $devcon remove "Root\MbfccSmcBridge" | Out-Null
& $devcon install "$infPath" "Root\MbfccSmcBridge"
Write-Output "devcon exit code: $LASTEXITCODE"
sc.exe query MbfccSmcBridge
