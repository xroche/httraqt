#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: verify-signature.sh [--vendors] THUMBPRINT FILE...
# The script fails unless each FILE carries a valid signature by THUMBPRINT with an RFC 3161 timestamp.
# With --vendors, a FILE may instead keep a verified, timestamped signature by The Qt Company Oy or Microsoft Corporation.
# Only the primary signature counts, as on Windows, and only the roots in signing-roots.pem are trusted.
# It needs osslsigncode 2.9 or later, because 2.8 cannot read Microsoft's timestamps.
set -euo pipefail

vendors=
if [ "${1:-}" = --vendors ]; then
    vendors=1
    shift
fi
want=$1
shift
[ $# -gt 0 ] || {
    echo "no file to verify" >&2
    exit 2
}
ver=$(osslsigncode --version 2>/dev/null | sed -n '1s/^osslsigncode \([0-9.]*\).*/\1/p')
[ "$(printf '2.9\n%s\n' "$ver" | sort -V | head -1)" = 2.9 ] || {
    echo "osslsigncode ${ver:-(not found)} is too old: verify-signature.sh needs 2.9 or later" >&2
    exit 2
}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
out=$tmp/out
roots=$tmp/roots.pem
cat "$(dirname "$0")/signing-roots.pem" >"$roots"
# VERIFY_CAFILE adds a root, for the probe only.
if [ -n "${VERIFY_CAFILE:-}" ]; then
    cat "$VERIFY_CAFILE" >>"$roots"
fi
ca=(-index 0 -CAfile "$roots" -TSA-CAfile "$roots")

# Does the cert $1 carry the codeSigning EKU, or no EKU at all when $2 is "or-none"?
code_signing() {
    local eku
    eku=$(openssl x509 -in "$1" -noout -ext extendedKeyUsage 2>/dev/null | tail -n +2)
    if [ -z "$eku" ]; then
        [ "${2:-}" = or-none ]
    else
        grep -Eq '(^|[ ,])Code Signing(,|$)' <<<"$eku"
    fi
}

# Do the signer of $1 and every CA above it in the signature allow code signing, as Windows requires?
eku_chain_ok() {
    local serial d c i n=0 leaf=
    serial=$(awk '/^Signer.s certificate:/ { s = 1 } s && /Serial :/ { print $3; exit }' "$out" | sed 's/^0*//')
    [ -n "$serial" ] || return 1
    d=$tmp/certs
    rm -rf "$d"
    mkdir "$d"
    osslsigncode extract-signature -pem -in "$1" -out "$d/sig.pem" >/dev/null 2>&1 || return 1
    openssl pkcs7 -in "$d/sig.pem" -print_certs | awk -v d="$d" '/BEGIN/ { n++ } n { print >(d "/" n ".crt") }'
    for c in "$d"/*.crt; do
        [ -e "$c" ] || return 1
        openssl x509 -in "$c" -noout -subject -nameopt RFC2253 | sed 's/^subject=//' >"${c%.crt}.subj"
        openssl x509 -in "$c" -noout -issuer -nameopt RFC2253 | sed 's/^issuer=//' >"${c%.crt}.iss"
        if [ "$(openssl x509 -in "$c" -noout -serial | sed 's/^serial=//; s/^0*//')" = "$serial" ]; then
            leaf=$c
            n=$((n + 1))
        fi
    done
    [ "$n" = 1 ] && code_signing "$leaf" || return 1
    # Check every cert whose subject is the issuer of a cert already reached.
    local todo=("$leaf") seen=" $leaf "
    while [ ${#todo[@]} -gt 0 ]; do
        c=${todo[0]}
        todo=("${todo[@]:1}")
        if cmp -s "${c%.crt}.subj" "${c%.crt}.iss"; then
            continue
        fi
        for i in "$d"/*.crt; do
            case $seen in *" $i "*) continue ;; esac
            cmp -s "${i%.crt}.subj" "${c%.crt}.iss" || continue
            code_signing "$i" or-none || return 1
            seen="$seen$i "
            todo+=("$i")
        done
    done
}

for f in "$@"; do
    if osslsigncode verify "${ca[@]}" -require-leaf-hash "sha1:$want" -in "$f" >"$out" 2>&1; then
        who="signed by $want"
    else
        # osslsigncode refuses the type of Microsoft's CRLs. Get-AuthenticodeSignature checks revocation online, and passes when offline.
        if [ -z "$vendors" ] || ! osslsigncode verify -ignore-crl "${ca[@]}" -in "$f" >"$out" 2>&1; then
            tail -20 "$out"
            echo "FAIL $f: not signed by $want${vendors:+, nor carrying a verified vendor signature}" >&2
            exit 1
        fi
        leaf=$(awk '/^Signer.s certificate:/ { s = 1 } s && /Subject:/ { print; exit }' "$out")
        grep -Eq '(^|[^\\])/O=(The Qt Company Oy|Microsoft Corporation)(/|$)' <<<"$leaf" || {
            echo "FAIL $f: signed by ${leaf#*Subject: }, which is neither Qt nor Microsoft" >&2
            exit 1
        }
        who="kept ${leaf#*Subject: }"
    fi
    eku_chain_ok "$f" || {
        echo "FAIL $f: the signer or a CA above it may not sign code" >&2
        exit 1
    }
    grep -Eq '^[[:space:]]*Timestamp time:' "$out" || {
        echo "FAIL $f: no RFC 3161 timestamp" >&2
        exit 1
    }
    echo "ok $f: $who"
done
