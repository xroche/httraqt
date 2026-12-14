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
bin="$app/Contents/MacOS/HTTraQt"

"${MACDEPLOYQT:-macdeployqt}" "$app" -libpath="$libdir" -always-overwrite

# The build rpath names the private engine prefix, which a user does not have.
if otool -l "$bin" | grep -qF "path $libdir "; then
    install_name_tool -delete_rpath "$libdir" "$bin"
fi
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

# Every library and rpath outside the system must now point into the bundle.
scanned=0
bad=""
while IFS= read -r f; do
    [[ $(file -b "$f") == Mach-O* ]] || continue
    scanned=$((scanned + 1))
    deps=$(otool -L "$f")
    rpaths=$(otool -l "$f")
    bad+=$(
        awk -v f="$f" '/^\t/ && $1 !~ /^(@|\/System\/|\/usr\/lib\/)/ { print f ": " $1 }' <<<"$deps"
        awk -v f="$f" '$1 == "path" && $2 !~ /^@/ { print f ": rpath " $2 }' <<<"$rpaths"
    )
done < <(find "$app" -type f)
if [ -n "$bad" ]; then
    echo "make-app.sh: references outside the bundle:" >&2
    echo "$bad" >&2
    exit 1
fi
# A scan that saw only the executable proves nothing.
if [ "$scanned" -lt 3 ] || ! compgen -G "$app/Contents/Frameworks/libhttrack*.dylib" >/dev/null; then
    echo "make-app.sh: only $scanned Mach-O files, or no libhttrack in Frameworks" >&2
    exit 1
fi
echo "make-app.sh: $scanned Mach-O files checked"

rm -f "$bld/HTTraQt.dmg"
hdiutil create -volname HTTraQt -srcfolder "$app" -format UDZO "$bld/HTTraQt.dmg"
