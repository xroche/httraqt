# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Pack the folder make-package.ps1 staged in <build dir>\HTTraQt as a zip and an Inno Setup installer.
# With -Thumbprint, sign the staged binaries first, then the installer and its uninstaller.
# Signing needs the Windows SDK and a certificate store holding the thumbprint's key.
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

if ($Thumbprint) {
    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Recurse -Filter signtool.exe |
        Where-Object FullName -like '*\x64\*' | Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $signtool) { throw "no signtool.exe in the Windows SDK" }
    $signArgs = @("sign", "/sha1", $Thumbprint, "/fd", "sha256", "/tr", "http://time.certum.pl", "/td", "sha256")
    # Inno replaces $q with a quote and $f with the file it signs.
    $innoSign = "/Scertum=`$q$($signtool.FullName)`$q $($signArgs -join ' ') `$f"
    $pe = @(Get-ChildItem -Recurse -File $stage -Include *.exe, *.dll)
    $signed = 0
    foreach ($f in $pe) {
        $sig = Get-AuthenticodeSignature $f.FullName
        if ($sig.Status -eq "NotSigned") {
            for ($try = 1; ; $try++) {
                & $signtool.FullName @signArgs $f.FullName
                if ($LASTEXITCODE -eq 0) { break }
                if ($try -ge 3) { throw "signtool failed on $($f.FullName)" }
                Start-Sleep -Seconds 15
            }
            $signed++
            continue
        }
        # Keep a vendor's valid signature, because signtool would replace it.
        $org = $null
        if ($sig.Status -eq "Valid" -and $sig.SignatureType -eq "Authenticode" -and $sig.TimeStamperCertificate) {
            $org = $sig.SignerCertificate.SubjectName.EnumerateRelativeDistinguishedNames() |
                Where-Object { $_.GetSingleElementType().Value -eq "2.5.4.10" } | ForEach-Object { $_.GetSingleElementValue() } | Select-Object -First 1
        }
        if ($org -notin "The Qt Company Oy", "Microsoft Corporation") {
            throw "$($f.FullName) has a $($sig.Status) signature by '$($sig.SignerCertificate?.Subject)', and only timestamped Qt or Microsoft signatures are kept"
        }
        Write-Output "kept $($f.Name): $($sig.SignerCertificate.Subject)"
    }
    Write-Output "pack-package.ps1: signed $signed of $($pe.Count) PE files"
}

$zip = Join-Path $Build "HTTraQt-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { throw "Inno Setup 6 is not installed" }
$isccArgs = @("/Q", "/DAppVersion=$version", "/DStageDir=$stage", "/O$Build")
if ($Thumbprint) { $isccArgs += "/DSign", $innoSign }
& $iscc @isccArgs "$PSScriptRoot\httraqt.iss"
if ($LASTEXITCODE -ne 0) { throw "iscc failed" }
