#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build unsigned Debian packages from committed HEAD, then run lintian as a gate.
# Usage: tools/mkdeb.sh [OUTDIR]   (default: <repo>/dist)
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
outdir=${1:-$repo/dist}
mkdir -p "$outdir"
outdir=$(cd "$outdir" && pwd)

fullver=$(cd "$repo" && dpkg-parsechangelog -S Version)
ver=${fullver%-*}
# A random folder makes the compiler cache miss, so CI sets MKDEB_SCRATCH to a fixed absolute path that must not exist yet.
if [ -n "${MKDEB_SCRATCH:-}" ]; then
    scratch=$MKDEB_SCRATCH
    mkdir -- "$scratch"
else
    scratch=$(mktemp -d "${TMPDIR:-/tmp}/httraqt-mkdeb.XXXXXX")
fi
trap 'rm -rf -- "$scratch"' EXIT

# 3.0 (quilt) wants an orig tarball without debian/, which dpkg-source overlays.
git -C "$repo" archive --format=tar.gz --prefix="httraqt-$ver/" \
    -o "$scratch/httraqt_$ver.orig.tar.gz" HEAD -- . ':(exclude)debian'
tar -xf "$scratch/httraqt_$ver.orig.tar.gz" -C "$scratch"
git -C "$repo" archive --format=tar HEAD debian | tar -x -C "$scratch/httraqt-$ver"
# Ship a debian/copyright that matches COPYRIGHT, even if the committed copy is stale.
bash "$scratch/httraqt-$ver/tools/gen-debian-copyright.sh" "$scratch/httraqt-$ver"

(cd "$scratch/httraqt-$ver" && dpkg-buildpackage -us -uc)

# debuild would run lintian but drop its exit status. Info tags show but do not fail.
changes=("$scratch"/*.changes)
lintian --profile debian --pedantic -I -i --fail-on=error,warning "${changes[@]}"
dcmd cp -- "${changes[@]}" "$outdir/"
ls -1 "$outdir"
