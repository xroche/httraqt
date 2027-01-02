# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
#
# Print the path of dumpbin.exe in the newest Visual Studio.
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
# dumpbin reads both architectures, so take the one native to this machine.
$hostDir = if ($env:PROCESSOR_ARCHITECTURE -eq "ARM64") { "Hostarm64\arm64" } else { "Hostx64\x64" }
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\$hostDir\dumpbin.exe" | Sort-Object FullName | Select-Object -Last 1
if (-not $dumpbin) { throw "no dumpbin.exe in $vs" }
$dumpbin.FullName
