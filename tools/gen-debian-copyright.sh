#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Write debian/copyright as COPYRIGHT plus debian/copyright.debian.
# Usage: bash tools/gen-debian-copyright.sh [SOURCE_TREE]   (default: this repository)
set -euo pipefail

root=${1:-$(cd "$(dirname "$0")/.." && pwd)}
awk -v extra="$root/debian/copyright.debian" '
    prev == "" && /^License:/ && !done {
        n = 0
        while ((r = (getline line < extra)) > 0) { print line; n++; last = line }
        if (r < 0 || n == 0) { print "cannot read " extra > "/dev/stderr"; failed = 1; exit 1 }
        # A missing blank line would merge the debian/* stanza into the next paragraph.
        if (last != "") print ""
        done = 1
    }
    { print; prev = $0 }
    END { if (!done && !failed) { print "no standalone License paragraph in COPYRIGHT" > "/dev/stderr"; exit 1 } }
' "$root/COPYRIGHT" >"$root/debian/copyright.tmp" || {
    rm -f -- "$root/debian/copyright.tmp"
    exit 1
}
mv -- "$root/debian/copyright.tmp" "$root/debian/copyright"
