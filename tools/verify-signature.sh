#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: verify-signature.sh [--vendors] THUMBPRINT FILE...
# The script fails unless each FILE carries a valid signature by THUMBPRINT with an RFC 3161 timestamp.
# With --vendors, a FILE may instead keep a verified, timestamped signature by The Qt Company Oy or Microsoft Corporation.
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
out=$(mktemp)
roots=$(mktemp)
trap 'rm -f "$out" "$roots"' EXIT
# VERIFY_CAFILE replaces the trusted roots, for the probe only.
ca=()
if [ -n "${VERIFY_CAFILE:-}" ]; then
    ca=(-CAfile "$VERIFY_CAFILE")
    cp "$VERIFY_CAFILE" "$roots"
else
    cat /etc/ssl/certs/ca-certificates.crt "$(dirname "$0")/microsoft-roots.pem" >"$roots"
fi

for f in "$@"; do
    if osslsigncode verify "${ca[@]}" -require-leaf-hash "sha1:$want" -in "$f" >"$out" 2>&1; then
        who="signed by $want"
    else
        # Microsoft serves its CRLs with a type osslsigncode refuses, so the Windows install test checks revocation.
        if [ -z "$vendors" ] || ! osslsigncode verify -ignore-crl -CAfile "$roots" -TSA-CAfile "$roots" -in "$f" >"$out" 2>&1; then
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
    grep -Eq '^[[:space:]]*Timestamp time:' "$out" || {
        echo "FAIL $f: no RFC 3161 timestamp" >&2
        exit 1
    }
    echo "ok $f: $who"
done
