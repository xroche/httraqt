# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# List every PE file under -Path by its MZ header, whatever its name, hidden files included.
param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

Get-ChildItem -LiteralPath $Path -Recurse -File -Force | Where-Object {
    $s = [System.IO.File]::OpenRead($_.FullName)
    try {
        $b = [byte[]]::new(2)
        $s.Read($b, 0, 2) -eq 2 -and $b[0] -eq 0x4D -and $b[1] -eq 0x5A
    } finally { $s.Dispose() }
}
