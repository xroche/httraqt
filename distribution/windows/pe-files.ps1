# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# List every PE file under -Path by its MZ header, whatever its name, hidden files included.
# With -Thumbprint, throw unless each one has a valid, timestamped Authenticode signature by that thumbprint, The Qt Company Oy or Microsoft Corporation.
param([Parameter(Mandatory)][string]$Path, [string]$Thumbprint)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$pe = @(Get-ChildItem -LiteralPath $Path -Recurse -File -Force | Where-Object {
    $s = [System.IO.File]::OpenRead($_.FullName)
    try {
        $b = [byte[]]::new(2)
        $s.Read($b, 0, 2) -eq 2 -and $b[0] -eq 0x4D -and $b[1] -eq 0x5A
    } finally { $s.Dispose() }
})
if ($Thumbprint) {
    foreach ($f in $pe) {
        $sig = Get-AuthenticodeSignature $f.FullName
        $ok = $sig.Status -eq "Valid" -and $sig.SignatureType -eq "Authenticode" -and $sig.TimeStamperCertificate
        # Windows accepts a signer with no EKU, so require the code signing one.
        $eku = @($sig.SignerCertificate?.Extensions | Where-Object { $_ -is [System.Security.Cryptography.X509Certificates.X509EnhancedKeyUsageExtension] })
        $ok = $ok -and $eku.Count -eq 1 -and $eku[0].EnhancedKeyUsages["1.3.6.1.5.5.7.3.3"]
        if ($ok -and $sig.SignerCertificate.Thumbprint -ne $Thumbprint) {
            # Windows checks the chain and the usages of the CAs, so only the organization is left to check.
            $org = @($sig.SignerCertificate.SubjectName.EnumerateRelativeDistinguishedNames() |
                Where-Object { $_.GetSingleElementType().Value -eq "2.5.4.10" } | ForEach-Object { $_.GetSingleElementValue() })
            $ok = $org.Count -eq 1 -and @("The Qt Company Oy", "Microsoft Corporation").Contains($org[0])
        }
        if (-not $ok) {
            throw "$($f.FullName) has a $($sig.Status) signature by '$($sig.SignerCertificate?.Subject)', and only timestamped Qt, Microsoft or our own signatures are allowed"
        }
    }
}
$pe
