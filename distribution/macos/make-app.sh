#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Make <build dir>/HTTraQt.app self-contained, then pack it as <build dir>/HTTraQt.dmg.
# Usage: make-app.sh <build dir> <libhttrack lib dir>
# Set MACDEPLOYQT when macdeployqt is not in PATH.
set -euo pipefail

bld=$1
libdir=$2
app="$bld/HTTraQt.app"

"${MACDEPLOYQT:-macdeployqt}" "$app" -libpath="$libdir" -always-overwrite

machos=()
while IFS= read -r f; do
    if [[ $(file -b "$f") == Mach-O* ]]; then
        machos+=("$f")
    fi
done < <(find "$app" -type f)

# Drop rpaths outside the bundle: our engine prefix, and Homebrew's Cellar, which could load a user's own copies.
for f in "${machos[@]}"; do
    while IFS= read -r rp; do
        install_name_tool -delete_rpath "$rp" "$f"
    done < <(otool -l "$f" | awk '$1 == "path" && $2 !~ /^@/ { print $2 }')
done
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

# Every dependency outside the system must now point into the bundle. A library's own id does not count.
bad=""
for f in "${machos[@]}"; do
    id=$(otool -D "$f" | sed -n 2p)
    out=$(
        otool -L "$f" | awk -v f="$f" -v id="$id" '/^\t/ && $1 != id && $1 !~ /^(@|\/System\/|\/usr\/lib\/)/ { print f ": " $1 }'
        otool -l "$f" | awk -v f="$f" '$1 == "path" && $2 !~ /^@/ { print f ": rpath " $2 }'
    )
    if [ -n "$out" ]; then
        bad+="$out"$'\n'
    fi
done
if [ -n "$bad" ]; then
    echo "make-app.sh: references outside the bundle:" >&2
    printf '%s' "$bad" >&2
    exit 1
fi
# A scan that saw only the executable proves nothing.
if [ "${#machos[@]}" -lt 3 ] || ! compgen -G "$app/Contents/Frameworks/libhttrack*.dylib" >/dev/null; then
    echo "make-app.sh: only ${#machos[@]} Mach-O files, or no libhttrack in Frameworks" >&2
    exit 1
fi
echo "make-app.sh: ${#machos[@]} Mach-O files checked"

rm -f "$bld/HTTraQt.dmg"
hdiutil create -volname HTTraQt -srcfolder "$app" -format UDZO "$bld/HTTraQt.dmg"
