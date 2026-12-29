# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Print the architecture of a PE file from its header: x64, arm64, or the machine number in hex.
param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

# Linkers put the PE header in the first page, and Qt's DLLs are too big to read whole.
$s = [System.IO.File]::OpenRead($Path)
try {
    $b = [byte[]]::new(4096)
    $n = $s.Read($b, 0, $b.Length)
} finally { $s.Dispose() }
if ($n -lt 64 -or $b[0] -ne 0x4D -or $b[1] -ne 0x5A) { throw "$Path is not a PE file" }
$pe = [BitConverter]::ToInt32($b, 0x3C)
if ($pe -lt 0 -or $pe -gt $n - 6 -or [BitConverter]::ToUInt32($b, $pe) -ne 0x4550) { throw "$Path has no PE header" }
switch ([BitConverter]::ToUInt16($b, $pe + 4)) {
    0x8664 { "x64" }
    0xAA64 { "arm64" }
    default { "0x{0:X4}" -f $_ }
}
