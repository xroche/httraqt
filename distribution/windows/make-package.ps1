# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Stage a self-contained HTTraQt folder in <build dir>\HTTraQt, then pack it as a zip and an Inno Setup installer.
# Usage: make-package.ps1 <build dir> <libhttrack prefix>
param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$Prefix
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$src = (Resolve-Path "$PSScriptRoot\..\..").Path
$stage = Join-Path $Build "HTTraQt"
$version = (Select-String -Path "$src\CMakeLists.txt" -Pattern '^PROJECT\(httraqt VERSION ([0-9.]+)\)').Matches[0].Groups[1].Value

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Sort-Object FullName | Select-Object -Last 1
$crt = Get-ChildItem -Directory "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" | Sort-Object FullName | Select-Object -Last 1
if (-not $dumpbin -or -not $crt) { throw "no dumpbin.exe or MSVC runtime in $vs" }

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory $stage | Out-Null
Copy-Item "$Build\Release\httraqt.exe" $stage
Copy-Item "$Prefix\bin\*.dll" $stage
# The runtime sits next to the .exe, so the zip runs where the Visual C++ redistributable is not installed.
Copy-Item "$($crt.FullName)\*.dll" $stage
& windeployqt --release --no-compiler-runtime "$stage\httraqt.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
# helpRoots() and langRoots() look here first, as WinHTTrack does.
Copy-Item -Recurse "$Prefix\share\doc\httrack\html" "$stage\html"
Copy-Item -Recurse "$Prefix\share\httrack\lang" "$stage\lang"
Copy-Item "$src\LICENSE" "$stage\LICENSE.txt"

# Every DLL a packaged file imports must be in the package or be part of Windows.
$system = "$env:SystemRoot\System32"
$crtNames = Get-ChildItem "$($crt.FullName)\*.dll" | ForEach-Object { $_.Name }
$pe = Get-ChildItem -Recurse -File $stage -Include *.exe, *.dll
$bad = @()
foreach ($f in $pe) {
    $deps = & $dumpbin /nologo /dependents $f.FullName | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim() }
    foreach ($d in $deps) {
        if ($d -match '^(api|ext)-ms-') { continue }
        if (Test-Path (Join-Path $stage $d)) { continue }
        if (Test-Path (Join-Path $f.DirectoryName $d)) { continue }
        # The runner has the runtime in System32, so only the package's own copy counts for it.
        if ($crtNames -notcontains $d -and (Test-Path (Join-Path $system $d))) { continue }
        $bad += "$($f.FullName): $d"
    }
}
if ($bad) { throw "imports found neither in the package nor in Windows:`n$($bad -join "`n")" }
# A scan that saw only a few files proves nothing.
foreach ($need in @("libhttrack.dll", "Qt6Core.dll", "Qt6WebEngineCore.dll", "QtWebEngineProcess.exe", "html\index.html", "lang\English.txt", "platforms\qwindows.dll")) {
    if (-not (Test-Path (Join-Path $stage $need))) { throw "the package has no $need" }
}
Add-Type -Namespace HttraqtPackage -Name Shell -MemberDefinition '[DllImport("shell32.dll", CharSet = CharSet.Unicode)] public static extern uint ExtractIconEx(string file, int index, IntPtr[] large, IntPtr[] small, uint count);'
if ([HttraqtPackage.Shell]::ExtractIconEx("$stage\httraqt.exe", -1, $null, $null, 0) -lt 1) { throw "httraqt.exe carries no icon" }
Write-Output "make-package.ps1: $($pe.Count) PE files checked"

$zip = Join-Path $Build "HTTraQt-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { throw "Inno Setup 6 is not installed" }
& $iscc /Q "/DAppVersion=$version" "/DStageDir=$stage" "/O$Build" "$PSScriptRoot\httraqt.iss"
if ($LASTEXITCODE -ne 0) { throw "iscc failed" }
