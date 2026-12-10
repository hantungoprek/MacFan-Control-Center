$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Resolve-Path (Join-Path $scriptDir "..\..\..")
$outDir = Join-Path $repoRoot "build\driver"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) {
    throw "vcvars64.bat not found at $vcvars"
}

$kitRoot = "C:\Program Files (x86)\Windows Kits\10"
$sdkVer = "10.0.26100.0"
$kmdfVer = "1.31"

$kmInc = "$kitRoot\Include\$sdkVer\km"
$kmCrtInc = "$kitRoot\Include\$sdkVer\km\crt"
$sharedInc = "$kitRoot\Include\$sdkVer\shared"
$wdfInc = "$kitRoot\Include\wdf\kmdf\$kmdfVer"

$kmLib = "$kitRoot\Lib\$sdkVer\km\x64"
$wdfLib = "$kitRoot\Lib\wdf\kmdf\x64\$kmdfVer"

$driverC = Join-Path $scriptDir "Driver.c"
$objFile = Join-Path $outDir "Driver.obj"
$sysFile = Join-Path $outDir "MbfccSmcBridge.sys"
$batFile = Join-Path $outDir "build_step.cmd"

$batContent = @"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b %errorlevel%
cl.exe /nologo /c /kernel /D_AMD64_ /D_WIN64 /DKMDF_VERSION_MAJOR=1 /DKMDF_VERSION_MINOR=31 /W4 /O2 /Zi /GS /I"$kmInc" /I"$kmCrtInc" /I"$sharedInc" /I"$wdfInc" /Fo"$objFile" "$driverC"
if errorlevel 1 exit /b %errorlevel%
link.exe /nologo /DRIVER /SUBSYSTEM:NATIVE /NODEFAULTLIB /ENTRY:FxDriverEntry /OUT:"$sysFile" "$objFile" "$wdfLib\WdfDriverEntry.lib" "$wdfLib\WdfLdr.lib" "$kmLib\ntoskrnl.lib" "$kmLib\hal.lib" "$kmLib\BufferOverflowFastFailK.lib"
if errorlevel 1 exit /b %errorlevel%
"@

Set-Content -Path $batFile -Value $batContent -Encoding Ascii
cmd.exe /c "`"$batFile`""
if ($LASTEXITCODE -ne 0) {
    throw "Driver build failed with exit code $LASTEXITCODE"
}

if (-not (Test-Path $sysFile)) {
    throw "Expected output $sysFile was not produced."
}

Copy-Item (Join-Path $scriptDir "MbfccSmcBridge.inf") (Join-Path $outDir "MbfccSmcBridge.inf") -Force

$inf2cat = "$kitRoot\bin\$sdkVer\x86\Inf2Cat.exe"
if (Test-Path $inf2cat) {
    & $inf2cat /driver:"$outDir" /os:10_X64
    if ($LASTEXITCODE -ne 0) {
        throw "Inf2Cat failed with exit code $LASTEXITCODE"
    }
}

Write-Output "Built successfully: $sysFile"
