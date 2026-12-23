# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Stage a self-contained HTTraQt folder in <build dir>\HTTraQt, then pack it as a zip and an Inno Setup installer.
# Usage: make-package.ps1 <build dir> <libhttrack prefix>
# windeployqt and Python 3 must be in PATH, and Inno Setup 6 installed.
# third-party-notices.py downloads license texts from SPDX's GitHub repository.
param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$HttrackPrefix
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$src = (Resolve-Path "$PSScriptRoot\..\..").Path
$stage = Join-Path $Build "HTTraQt"
$version = (Select-String -Path "$src\CMakeLists.txt" -Pattern '^PROJECT\(httraqt VERSION ([0-9.]+)\)').Matches[0].Groups[1].Value

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Sort-Object FullName | Select-Object -Last 1
$crtDir = Get-ChildItem -Directory "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" | Sort-Object FullName | Select-Object -Last 1
if (-not $dumpbin -or -not $crtDir) { throw "no dumpbin.exe or MSVC runtime in $vs" }

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory $stage | Out-Null
Copy-Item "$Build\Release\httraqt.exe" $stage
Copy-Item "$HttrackPrefix\bin\*.dll" $stage
# The runtime sits next to the .exe, so the zip runs where the Visual C++ redistributable is not installed.
Copy-Item "$($crtDir.FullName)\*.dll" $stage
# The NMEA GPS plugin needs Qt6SerialPort, which the package does not ship.
& windeployqt --release --no-compiler-runtime --exclude-plugins qtposition_nmea "$stage\httraqt.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
# helpRoots() and langRoots() look here first.
Copy-Item -Recurse "$HttrackPrefix\share\doc\httrack\html" "$stage\html"
Copy-Item -Recurse "$HttrackPrefix\share\httrack\lang" "$stage\lang"
# The engine looks for templates\ beside the .exe, else it uses built-in copies.
Copy-Item -Recurse "$HttrackPrefix\share\httrack\templates" "$stage\templates"
Copy-Item "$src\LICENSE" "$stage\LICENSE.txt"

# Every DLL beside the .exe needs a notice: Qt's from its SBOM, the engine's from the prefix, the rest from an --extra.
$crtNames = Get-ChildItem "$($crtDir.FullName)\*.dll" | ForEach-Object { $_.Name }
$engineNames = Get-ChildItem "$HttrackPrefix\bin\*.dll" | ForEach-Object { $_.Name }
$covered = @($engineNames) + @($crtNames) + @("opengl32sw.dll", "D3Dcompiler_47.dll")
$qtModules = @()
$uncovered = @()
foreach ($f in Get-ChildItem "$stage\*.dll") {
    if ($f.Name -match '^Qt6(\w+)\.dll$') { $qtModules += "--qt-module", $Matches[1] }
    elseif ($covered -notcontains $f.Name) { $uncovered += $f.Name }
}
if ($uncovered) { throw "no third-party notice covers $($uncovered -join ', ')" }
$qtSbom = Join-Path (Split-Path (Split-Path (Get-Command windeployqt).Source)) "sbom"
& python "$src\distribution\third-party-notices.py" --notices "$HttrackPrefix\share\doc\httrack\THIRD-PARTY-NOTICES.txt" --qt-sbom $qtSbom @qtModules `
    --extra chromium --extra mesa --extra msvc -o "$stage\THIRD-PARTY-NOTICES.txt"
if ($LASTEXITCODE -ne 0) { throw "third-party-notices.py failed" }

# Every DLL a packaged file imports must be in the package or be part of Windows.
$system = "$env:SystemRoot\System32"
$pe = Get-ChildItem -Recurse -File $stage -Include *.exe, *.dll
$unresolved = @()
$exeDeps = @()
foreach ($f in $pe) {
    $deps = @(& $dumpbin /nologo /dependents $f.FullName | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim() })
    if ($LASTEXITCODE -ne 0) { throw "dumpbin failed on $($f.FullName)" }
    if ($f.Name -eq "httraqt.exe") { $exeDeps = $deps }
    foreach ($d in $deps) {
        if ($d -match '^(api|ext)-ms-') { continue }
        if (Test-Path (Join-Path $stage $d)) { continue }
        # The runner has the runtime in System32, so only the package's own copy counts for it.
        if ($crtNames -notcontains $d -and (Test-Path (Join-Path $system $d))) { continue }
        $unresolved += "$($f.FullName): $d"
    }
}
if ($unresolved) { throw "imports found neither in the package nor in Windows:`n$($unresolved -join "`n")" }

# A parse that read no imports, or a partial package, would pass that scan.
if ($exeDeps -notcontains "libhttrack.dll") { throw "dumpbin found no libhttrack.dll import in httraqt.exe" }

# No import table names these files.
$need = @("html\index.html", "lang\English.txt", "platforms\qwindows.dll", "THIRD-PARTY-NOTICES.txt", "templates\index-header.html")
if ($exeDeps -contains "Qt6WebEngineWidgets.dll") { $need += "QtWebEngineProcess.exe" }
foreach ($n in $need) {
    if (-not (Test-Path (Join-Path $stage $n))) { throw "the package has no $n" }
}

if (-not (& $dumpbin /nologo /headers "$stage\httraqt.exe" | Select-String -SimpleMatch -Quiet "(Windows GUI)")) { throw "httraqt.exe is not a GUI program" }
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
