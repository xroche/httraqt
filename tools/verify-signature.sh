#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: verify-signature.sh THUMBPRINT FILE...
# Fails unless each FILE carries a valid Authenticode signature by THUMBPRINT with an RFC 3161 timestamp.
set -euo pipefail

want=$(tr 'a-f' 'A-F' <<<"$1")
shift
[ $# -gt 0 ] || {
    echo "no file to verify" >&2
    exit 2
}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

for f in "$@"; do
    if ! osslsigncode verify -in "$f" >"$tmp/out" 2>&1; then
        tail -20 "$tmp/out"
        echo "FAIL $f: no valid signature" >&2
        exit 1
    fi
    grep -q '^Signature verification: ok' "$tmp/out" || {
        echo "FAIL $f: verification not ok" >&2
        exit 1
    }
    grep -q 'Timestamp time:' "$tmp/out" || {
        echo "FAIL $f: no RFC 3161 timestamp" >&2
        exit 1
    }
    rm -f "$tmp/sig.der"
    osslsigncode extract-signature -in "$f" -out "$tmp/sig.der" >/dev/null
    rm -f "$tmp"/c*.pem
    openssl pkcs7 -inform DER -in "$tmp/sig.der" -print_certs |
        awk -v d="$tmp" '/BEGIN CERT/ { n++ } n { print > (d "/c" n ".pem") }'
    # The chain's CAs travel in the same signature, so match the signer by its serial too.
    serial=$(awk '/^Signer.s certificate:/ { s = 1 } s && /Serial :/ { print $3; exit }' "$tmp/out")
    found=
    for c in "$tmp"/c*.pem; do
        fp=$(openssl x509 -in "$c" -noout -fingerprint -sha1 | sed 's/.*=//; s/://g')
        sn=$(openssl x509 -in "$c" -noout -serial | sed 's/.*=//')
        if [ "$fp" = "$want" ] && [ -n "$serial" ] && [ "$sn" = "$serial" ]; then
            found=1
        fi
    done
    [ -n "$found" ] || {
        echo "FAIL $f: not signed by $want" >&2
        exit 1
    }
    echo "ok $f"
done
