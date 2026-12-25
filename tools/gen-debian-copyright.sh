#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Write debian/copyright as COPYRIGHT plus debian/copyright.debian, placed after the last Files paragraph.
# Usage: tools/gen-debian-copyright.sh [SOURCE_TREE]   (default: this repository)
set -euo pipefail

root=${1:-$(cd "$(dirname "$0")/.." && pwd)}
awk -v extra="$root/debian/copyright.debian" '
    prev == "" && /^License:/ && !done {
        while ((getline line < extra) > 0) print line
        done = 1
    }
    { print; prev = $0 }
    END { if (!done) { print "no standalone License paragraph in COPYRIGHT" > "/dev/stderr"; exit 1 } }
' "$root/COPYRIGHT" >"$root/debian/copyright.tmp" || {
    rm -f -- "$root/debian/copyright.tmp"
    exit 1
}
mv -- "$root/debian/copyright.tmp" "$root/debian/copyright"
