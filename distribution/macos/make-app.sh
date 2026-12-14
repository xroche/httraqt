#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Make <build dir>/HTTraQt.app self-contained, then pack it as <build dir>/HTTraQt.dmg.
# Usage: make-app.sh <build dir> <libhttrack lib dir>. Set MACDEPLOYQT if it is not in PATH.
set -eu

bld=$1
libdir=$2
app="$bld/HTTraQt.app"
bin="$app/Contents/MacOS/HTTraQt"

"${MACDEPLOYQT:-macdeployqt}" "$app" -libpath="$libdir" -always-overwrite

# The build rpath names the private engine prefix, which a user does not have.
install_name_tool -delete_rpath "$libdir" "$bin"
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

# Every library outside the system must now come from the bundle.
bad=$(find "$app" -type f -print | while IFS= read -r f; do
    if file "$f" | grep -q Mach-O; then
        otool -L "$f" | awk -v f="$f" '/^\t/ && $1 !~ /^(@|\/System\/|\/usr\/lib\/)/ { print f ": " $1 }'
    fi
done)
if [ -n "$bad" ]; then
    echo "make-app.sh: libraries outside the bundle:" >&2
    echo "$bad" >&2
    exit 1
fi

rm -f "$bld/HTTraQt.dmg"
hdiutil create -volname HTTraQt -srcfolder "$app" -format UDZO "$bld/HTTraQt.dmg"
