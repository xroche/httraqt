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
$arch = & "$PSScriptRoot\pe-arch.ps1" "$stage\httraqt.exe"
if (@("x64", "arm64") -notcontains $arch) { throw "httraqt.exe is built for $arch, not x64 or arm64" }

if ($Thumbprint) {
    $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Recurse -Filter signtool.exe |
        Where-Object FullName -like '*\x64\*' | Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $signtool) { throw "no signtool.exe in the Windows SDK" }
    $signArgs = @("sign", "/sha1", $Thumbprint, "/fd", "sha256", "/tr", "http://time.certum.pl", "/td", "sha256")
    # Inno replaces $q with a quote and $f with the file it signs.
    $innoSign = "/Scertum=`$q$($signtool.FullName)`$q $($signArgs -join ' ') `$f"
    $pe = @(& "$PSScriptRoot\pe-files.ps1" $stage)
    $signed = 0
    foreach ($f in $pe) {
        # Keep a vendor's signature, because signtool would replace it, and check it below.
        if ((Get-AuthenticodeSignature $f.FullName).Status -ne "NotSigned") { continue }
        for ($try = 1; ; $try++) {
            & $signtool.FullName @signArgs $f.FullName
            if ($LASTEXITCODE -eq 0) { break }
            if ($try -ge 3) { throw "signtool failed on $($f.FullName)" }
            Start-Sleep -Seconds 15
        }
        $signed++
    }
    & "$PSScriptRoot\pe-files.ps1" $stage -Thumbprint $Thumbprint | Out-Null
    Write-Output "pack-package.ps1: signed $signed of $($pe.Count) PE files"
}

$zip = Join-Path $Build "HTTraQt-$version-windows-$arch.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { throw "Inno Setup 6 is not installed" }
$isccArgs = @("/Q", "/DAppVersion=$version", "/DStageDir=$stage", "/DArch=$arch", "/O$Build")
if ($Thumbprint) { $isccArgs += "/DSign", $innoSign }
& $iscc @isccArgs "$PSScriptRoot\httraqt.iss"
if ($LASTEXITCODE -ne 0) { throw "iscc failed" }
