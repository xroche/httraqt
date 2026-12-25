# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Pack the folder make-package.ps1 staged in <build dir>\HTTraQt as a zip and an Inno Setup installer.
# With -Thumbprint, sign the staged binaries first, then the installer and its uninstaller.
# Signing needs signtool.exe in PATH and a certificate store holding the thumbprint's key.
param(
    [Parameter(Mandatory)][string]$Build,
    [ValidatePattern('^[0-9A-Fa-f]{40}$')][string]$Thumbprint
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$src = (Resolve-Path "$PSScriptRoot\..\..").Path
$stage = Join-Path $Build "HTTraQt"
$version = (Select-String -Path "$src\CMakeLists.txt" -Pattern '^PROJECT\(httraqt VERSION ([0-9.]+)\)').Matches[0].Groups[1].Value
if (-not (Test-Path "$stage\httraqt.exe")) { throw "no staged package in $stage" }

$signArgs = @("sign", "/sha1", $Thumbprint, "/fd", "sha256", "/tr", "http://time.certum.pl", "/td", "sha256")
if ($Thumbprint) {
    if (-not (Get-Command signtool.exe -ErrorAction SilentlyContinue)) { throw "signtool.exe is not in PATH" }
    $pe = @(Get-ChildItem -Recurse -File $stage -Include *.exe, *.dll)
    $signed = 0
    foreach ($f in $pe) {
        $sig = Get-AuthenticodeSignature $f.FullName
        # signtool replaces a signature, so a vendor's (Microsoft's runtime) stays, and a broken one stops the run.
        if ($sig.Status -eq "Valid") { Write-Output "kept $($f.Name): $($sig.SignerCertificate.Subject)"; continue }
        if ($sig.Status -ne "NotSigned") { throw "$($f.FullName) has a $($sig.Status) signature" }
        for ($try = 1; ; $try++) {
            & signtool.exe @signArgs $f.FullName
            if ($LASTEXITCODE -eq 0) { break }
            if ($try -ge 3) { throw "signtool failed on $($f.FullName)" }
            Start-Sleep -Seconds 15
        }
        $sig = Get-AuthenticodeSignature $f.FullName
        if ($sig.SignerCertificate.Thumbprint -ne $Thumbprint) { throw "$($f.Name) is signed by $($sig.SignerCertificate.Thumbprint)" }
        if (-not $sig.TimeStamperCertificate) { throw "$($f.Name) has no RFC 3161 timestamp" }
        $signed++
    }
    foreach ($n in "httraqt.exe", "libhttrack.dll") {
        if ((Get-AuthenticodeSignature "$stage\$n").SignerCertificate.Thumbprint -ne $Thumbprint) { throw "$n is not signed with $Thumbprint" }
    }
    Write-Output "pack-package.ps1: signed $signed of $($pe.Count) PE files"
}

$zip = Join-Path $Build "HTTraQt-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { throw "Inno Setup 6 is not installed" }
$isccArgs = @("/Q", "/DAppVersion=$version", "/DStageDir=$stage", "/O$Build")
# $f is Inno's placeholder for the file it signs.
if ($Thumbprint) { $isccArgs += "/DSign", ("/Scertum=signtool.exe $($signArgs -join ' ') " + '$f') }
& $iscc @isccArgs "$PSScriptRoot\httraqt.iss"
if ($LASTEXITCODE -ne 0) { throw "iscc failed" }
