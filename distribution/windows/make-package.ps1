# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Stage a self-contained HTTraQt folder in <build dir>\HTTraQt, then pack it with pack-package.ps1.
# Usage: make-package.ps1 <build dir> <libhttrack prefix> <WhttBrowserLogin.dll>
# windeployqt and Python 3 must be in PATH.
# third-party-notices.py reads license texts from distribution\licenses.
param(
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$HttrackPrefix,
    [Parameter(Mandatory)][string]$LoginLibrary
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$src = (Resolve-Path "$PSScriptRoot\..\..").Path
$stage = Join-Path $Build "HTTraQt"
$arch = & "$PSScriptRoot\pe-arch.ps1" "$Build\Release\httraqt.exe"
if (@("x64", "arm64") -notcontains $arch) { throw "httraqt.exe is built for $arch, not x64 or arm64" }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
# dumpbin reads both architectures, so take the one native to this machine.
$hostDir = if ($env:PROCESSOR_ARCHITECTURE -eq "ARM64") { "Hostarm64\arm64" } else { "Hostx64\x64" }
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\$hostDir\dumpbin.exe" | Sort-Object FullName | Select-Object -Last 1
$crtDir = Get-ChildItem -Directory "$vs\VC\Redist\MSVC\*\$arch\Microsoft.VC*.CRT" | Sort-Object FullName | Select-Object -Last 1
if (-not $dumpbin -or -not $crtDir) { throw "no dumpbin.exe or MSVC runtime in $vs" }

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory $stage | Out-Null
Copy-Item "$Build\Release\httraqt.exe" $stage
Copy-Item "$HttrackPrefix\bin\*.dll" $stage
# systemLoginLibrary() looks for it beside the .exe.
Copy-Item $LoginLibrary "$stage\WhttBrowserLogin.dll"
# The runtime sits next to the .exe, so the zip runs where the Visual C++ redistributable is not installed.
# The ARM64 runtime folder also holds an x64 vcruntime140_1.dll, which ARM64 code never imports.
Get-ChildItem "$($crtDir.FullName)\*.dll" | Where-Object { (& "$PSScriptRoot\pe-arch.ps1" $_.FullName) -eq $arch } | Copy-Item -Destination $stage
# The NMEA GPS plugin needs Qt6SerialPort, which the package does not ship.
# Qt Quick and Chromium draw with Direct3D, and Windows 10 ships its own D3Dcompiler_47.dll.
& windeployqt --release --no-compiler-runtime --exclude-plugins qtposition_nmea --no-opengl-sw --no-system-d3d-compiler `
    --skip-plugin-types qmltooling "$stage\httraqt.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
# Qt has no WebEngine for Windows ARM64, so the ARM64 package logs in only through WhttBrowserLogin.dll.
$webEngine = Test-Path "$stage\Qt6WebEngineCore.dll"
if ($webEngine) {
    # The login window has no developer tools.
    Remove-Item "$stage\resources\qtwebengine_devtools_resources.pak"
}
# helpRoots() and langRoots() look here first.
Copy-Item -Recurse "$HttrackPrefix\share\doc\httrack\html" "$stage\html"
Copy-Item -Recurse "$HttrackPrefix\share\httrack\lang" "$stage\lang"
$pak = if ($webEngine) { @("--pak", "$stage\translations\qtwebengine_locales") } else { @() }
& python "$src\distribution\prune-locales.py" --lang "$stage\lang" @pak --qm "$stage\translations"
if ($LASTEXITCODE -ne 0) { throw "prune-locales.py failed" }
# The engine looks for templates\ beside the .exe, else it uses built-in copies.
Copy-Item -Recurse "$HttrackPrefix\share\httrack\templates" "$stage\templates"
Copy-Item "$src\LICENSE" "$stage\LICENSE.txt"
& python "$src\distribution\whatsnew.py" --crlf "$src\NEWS.md" -o "$stage\whatsnew.txt"
if ($LASTEXITCODE -ne 0) { throw "whatsnew.py failed" }

# Every DLL beside the .exe needs a notice: Qt's from its SBOM, the engine's from the prefix, the rest from an --extra.
$crtNames = Get-ChildItem "$($crtDir.FullName)\*.dll" | ForEach-Object { $_.Name }
$engineNames = Get-ChildItem "$HttrackPrefix\bin\*.dll" | ForEach-Object { $_.Name }
$covered = @($engineNames) + @($crtNames) + @("WhttBrowserLogin.dll")
$qtModules = @()
$uncovered = @()
foreach ($f in Get-ChildItem "$stage\*.dll") {
    if ($f.Name -match '^Qt6(\w+)\.dll$') { $qtModules += "--qt-module", $Matches[1] }
    elseif ($covered -notcontains $f.Name) { $uncovered += $f.Name }
}
if ($uncovered) { throw "no third-party notice covers $($uncovered -join ', ')" }
$qtSbom = Join-Path (Split-Path (Split-Path (Get-Command windeployqt).Source)) "sbom"
$chromium = if ($webEngine) { @("--extra", "chromium") } else { @() }
& python "$src\distribution\third-party-notices.py" --notices "$HttrackPrefix\share\doc\httrack\THIRD-PARTY-NOTICES.txt" --qt-sbom $qtSbom @qtModules `
    @chromium --extra msvc --extra webview2 --extra whttbrowserlogin -o "$stage\THIRD-PARTY-NOTICES.txt"
if ($LASTEXITCODE -ne 0) { throw "third-party-notices.py failed" }

# Every DLL a packaged file imports must be in the package or be part of Windows.
$system = "$env:SystemRoot\System32"
$pe = & "$PSScriptRoot\pe-files.ps1" $stage
$unresolved = @()
$wrongArch = @()
$exeDeps = @()
foreach ($f in $pe) {
    # A file of the other architecture would fail to load only when something needs it.
    $fileArch = & "$PSScriptRoot\pe-arch.ps1" $f.FullName
    if ($fileArch -ne $arch) { $wrongArch += "$($f.FullName): $fileArch" }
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
if ($wrongArch) { throw "files not built for $($arch):`n$($wrongArch -join "`n")" }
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
Write-Output "make-package.ps1: $($pe.Count) $arch PE files checked"

& "$PSScriptRoot\pack-package.ps1" -Build $Build
