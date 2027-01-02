#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build RPMs from committed HEAD with distribution/fedora/httraqt.spec, then run rpmlint.
# Usage: tools/mkrpm.sh [OUTDIR]   (default: <repo>/dist)
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
outdir=${1:-$repo/dist}
mkdir -p "$outdir"
outdir=$(cd "$outdir" && pwd)

spec=$repo/distribution/fedora/httraqt.spec
ver=$(sed -n 's/^PROJECT(httraqt VERSION \([0-9.]*\))$/\1/p' "$repo/CMakeLists.txt")
specver=$(rpmspec -q --srpm --qf '%{version}' "$spec")
[ "$ver" = "$specver" ] || {
    echo "$0: CMakeLists.txt says $ver, the spec says $specver" >&2
    exit 1
}
# A random folder makes the compiler cache miss, so CI sets MKRPM_TOPDIR to a fixed absolute path that must not exist yet.
if [ -n "${MKRPM_TOPDIR:-}" ]; then
    top=$MKRPM_TOPDIR
    mkdir -- "$top"
else
    top=$(mktemp -d "${TMPDIR:-/tmp}/httraqt-mkrpm.XXXXXX")
fi
trap 'rm -rf -- "$top"' EXIT
mkdir -p "$top/SOURCES"

# A release tarball has neither debian/ nor .github/.
git -C "$repo" archive --format=tar.gz --prefix="httraqt-$ver/" \
    -o "$top/SOURCES/httraqt-$ver.tar.gz" HEAD -- . ':(exclude)debian' ':(exclude).github'

# rpm counts the host's CPUs, not the slot's, so use nproc.
rpmbuild -ba --define "_topdir $top" --define "_smp_build_ncpus $(nproc)" "$spec"

rpms=("$top"/RPMS/*/*.rpm "$top"/SRPMS/*.rpm)
# Warnings show but do not fail.
rpmlint "$spec" "${rpms[@]}"
cp -- "${rpms[@]}" "$outdir/"
ls -1 "$outdir"
