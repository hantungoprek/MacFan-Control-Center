# Run this script in an elevated (Administrator) PowerShell after enabling test-signing:
#   bcdedit /set testsigning on   (and reboot)
$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Resolve-Path (Join-Path $scriptDir "..\..\..")
$driverDir = Join-Path $repoRoot "build\driver"
$sysFile = Join-Path $driverDir "MbfccSmcBridge.sys"
$catFile = Join-Path $driverDir "MbfccSmcBridge.cat"
$signtool = "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\signtool.exe"

if (-not (Test-Path $sysFile) -or -not (Test-Path $catFile)) {
    throw "Run build_driver.ps1 first to generate MbfccSmcBridge.sys and MbfccSmcBridge.cat."
}

$cert = Get-ChildItem Cert:\LocalMachine\My | Where-Object { $_.Subject -eq "CN=MBFCC Test Driver Cert" } | Select-Object -First 1
if (-not $cert) {
    $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=MBFCC Test Driver Cert" -CertStoreLocation "Cert:\LocalMachine\My"
    $tmpCer = Join-Path $driverDir "mbfcc_test.cer"
    Export-Certificate -Cert $cert -FilePath $tmpCer | Out-Null
    Import-Certificate -FilePath $tmpCer -CertStoreLocation "Cert:\LocalMachine\Root" | Out-Null
    Import-Certificate -FilePath $tmpCer -CertStoreLocation "Cert:\LocalMachine\TrustedPublisher" | Out-Null
}

& $signtool sign /fd SHA256 /sm /s My /sha1 $($cert.Thumbprint) "$sysFile"
if ($LASTEXITCODE -ne 0) { throw "signtool failed on .sys" }

& $signtool sign /fd SHA256 /sm /s My /sha1 $($cert.Thumbprint) "$catFile"
if ($LASTEXITCODE -ne 0) { throw "signtool failed on .cat" }

Write-Output "Signed $sysFile and $catFile successfully."
