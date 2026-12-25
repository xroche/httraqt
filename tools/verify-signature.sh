#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: verify-signature.sh [--vendors] THUMBPRINT FILE...
# The script fails unless each FILE carries a valid signature by THUMBPRINT with an RFC 3161 timestamp.
# With --vendors, a FILE may instead keep an intact, timestamped signature by The Qt Company Oy or Microsoft Corporation.
# Linux lacks the Microsoft roots, so the Windows install test checks the vendor chains.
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
# VERIFY_CAFILE replaces the trusted roots, for the probe only.
ca=()
[ -z "${VERIFY_CAFILE:-}" ] || ca=(-CAfile "$VERIFY_CAFILE")
out=$(mktemp)
trap 'rm -f "$out"' EXIT

for f in "$@"; do
    if osslsigncode verify "${ca[@]}" -require-leaf-hash "sha1:$want" -in "$f" >"$out" 2>&1; then
        who="signed by $want"
    else
        leaf=$(awk '/^Signer.s certificate:/ { s = 1 } s && /Subject:/ { print; exit }' "$out")
        if [ -z "$vendors" ] || ! awk '/^Current message digest/ { c = $NF } /^Calculated message digest/ { n++; if ($NF != c) bad = 1 } END { exit !(n && !bad) }' "$out" ||
            ! grep -Eq '(^|[^\\])/O=(The Qt Company Oy|Microsoft Corporation)(/|$)' <<<"$leaf"; then
            tail -20 "$out"
            echo "FAIL $f: not signed by $want${vendors:+, nor intact and signed by Qt or Microsoft}" >&2
            exit 1
        fi
        who="kept ${leaf#*Subject: }"
    fi
    grep -q 'Timestamp time:' "$out" || {
        echo "FAIL $f: no RFC 3161 timestamp" >&2
        exit 1
    }
    echo "ok $f: $who"
done
