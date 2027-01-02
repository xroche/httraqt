# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
#
# Move the PDB files of a package's binaries into <out dir>\pdb, check each one matches, and zip them as <out dir>\<zip>.
# Usage: collect-symbols.ps1 <package folder> <out dir> <zip> <pdb>...
param(
    [Parameter(Mandatory)][string]$Package,
    [Parameter(Mandatory)][string]$Out,
    [Parameter(Mandatory)][string]$Zip,
    [Parameter(Mandatory)][string[]]$Pdb
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$dumpbin = & "$PSScriptRoot\find-dumpbin.ps1"
$leaked = @(Get-ChildItem -LiteralPath $Package -Recurse -Filter *.pdb)
if ($leaked) { throw "the package ships $($leaked.Name -join ', ')" }

$dir = (New-Item -ItemType Directory -Force (Join-Path $Out "pdb")).FullName
# Moved, not copied, because dumpbin looks first at the path the binary names.
foreach ($p in $Pdb) { Move-Item -LiteralPath $p -Destination $dir }

foreach ($p in $Pdb) {
    $name = [IO.Path]::GetFileNameWithoutExtension($p)
    $bin = @(Get-ChildItem -LiteralPath $Package -File | Where-Object { $_.BaseName -eq $name -and $_.Extension -in ".exe", ".dll" })
    if ($bin.Count -ne 1) { throw "no single $name.exe or $name.dll in $Package" }
    # Control: without the moved PDB beside it, the binary must find none.
    $found = & $dumpbin /nologo /pdbpath:verbose $bin[0].FullName | Out-String
    if ($found -match "PDB file found") { $found; throw "$($bin[0].Name) found a PDB outside $dir" }
    $copy = Join-Path $dir $bin[0].Name
    Copy-Item -LiteralPath $bin[0].FullName $copy
    $found = & $dumpbin /nologo /pdbpath:verbose $copy | Out-String
    Remove-Item -LiteralPath $copy
    if ($found -notmatch "PDB file found at '$([regex]::Escape($dir))\\") { $found; throw "$name.pdb does not match $($bin[0].Name)" }
}
Compress-Archive -Path "$dir\*.pdb" -DestinationPath (Join-Path $Out $Zip) -Force
