#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: verify-signature.sh THUMBPRINT FILE...
# Each FILE must carry, as its primary signature, a valid signature by THUMBPRINT with a verified RFC 3161 timestamp.
# Only the Certum root in signing-roots.pem is trusted, for the signature and for the timestamp.
# It needs osslsigncode 2.9 or later, because older versions cannot read every timestamp.
set -euo pipefail

want=$1
shift
[ $# -gt 0 ] || {
    echo "no file to verify" >&2
    exit 2
}
command -v osslsigncode >/dev/null || {
    echo "osslsigncode is not installed" >&2
    exit 2
}
ver=$(osslsigncode --version 2>/dev/null | sed -n '1s/^osslsigncode \([0-9.]*\).*/\1/p' || true)
[ "$(printf '2.9\n%s\n' "$ver" | sort -V | head -1)" = 2.9 ] || {
    echo "osslsigncode ${ver:-of an unknown version} is too old: verify-signature.sh needs 2.9 or later" >&2
    exit 2
}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
roots=$tmp/roots.pem
cat "$(dirname "$0")/signing-roots.pem" >"$roots"
# VERIFY_CAFILE adds a root, for the probe only.
if [ -n "${VERIFY_CAFILE:-}" ]; then
    cat "$VERIFY_CAFILE" >>"$roots"
fi

for f in "$@"; do
    if ! osslsigncode verify -index 0 -CAfile "$roots" -TSA-CAfile "$roots" -require-leaf-hash "sha1:$want" -in "$f" >"$tmp/out" 2>&1; then
        tail -20 "$tmp/out"
        echo "FAIL $f: not signed by $want" >&2
        exit 1
    fi
    # osslsigncode exits 0 even when the timestamp fails to verify.
    grep -q '^Timestamp Server Signature verification: ok' "$tmp/out" || {
        echo "FAIL $f: no verified RFC 3161 timestamp" >&2
        exit 1
    }
    echo "ok $f: signed by $want"
done
