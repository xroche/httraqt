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
src_dir=$(cd "$(dirname "$0")/../.." && pwd)
app="$bld/HTTraQt.app"
fw="$app/Contents/Frameworks"

"${MACDEPLOYQT:-macdeployqt}" "$app" -libpath="$libdir" -always-overwrite

# HTTraQt has no SVG icons, and macdeployqt cannot find QtSvg for Homebrew's SVG icon plugin.
if [ ! -e "$fw/QtSvg.framework" ]; then
    rm -f "$app/Contents/PlugIns/iconengines/libqsvgicon.dylib"
fi

# Trim before the signing below. The bundle check after it fails if a remaining file still links what goes.
# The PDF image plugin and the NMEA GPS plugin are all that load QtPdf and QtSerialPort.
rm -f "$app/Contents/PlugIns/imageformats/libqpdf.dylib" "$app/Contents/PlugIns/position/libqtposition_nmea.dylib"
rm -rf "$fw/QtPdf.framework" "$fw/QtSerialPort.framework"
webres="$fw/QtWebEngineCore.framework/Versions/A/Resources"
# The login window has no developer tools.
rm -f "$webres/qtwebengine_devtools_resources.pak"
python3 -I "$src_dir/distribution/prune-locales.py" --lang "$app/Contents/Resources/engine-lang" --pak "$webres/qtwebengine_locales"

# The browser-login backend on WKWebView. It is signed below with the app, so the hardened runtime loads it.
wk="$bld/libhtsbrowserlogin-wk.dylib"
if [ ! -f "$wk" ]; then
    echo "make-app.sh: no $wk, build the htsbrowserlogin-wk target first" >&2
    exit 1
fi
mkdir -p "$app/Contents/PlugIns"
cp "$wk" "$app/Contents/PlugIns/"

machos=()
while IFS= read -r f; do
    if [[ $(file -b "$f") == Mach-O* ]]; then
        machos+=("$f")
    fi
done < <(find "$app" -type f)

# Reach bundled libraries through @rpath, because the WebEngine helper is an executable of its own.
# macdeployqt leaves it linked to the build's Qt, and @executable_path/../Frameworks misses from it.
for f in "${machos[@]}"; do
    changed=""
    while IFS= read -r dep; do
        if [[ $dep == @executable_path/../Frameworks/* ]]; then
            rel=${dep#@executable_path/../Frameworks/}
        elif [[ $dep =~ ([^/]+\.framework/.*)$ ]]; then
            rel=${BASH_REMATCH[1]}
        else
            rel=${dep##*/}
        fi
        if [ -e "$fw/$rel" ]; then
            install_name_tool -change "$dep" "@rpath/$rel" "$f"
            changed=1
        fi
    done < <(otool -L "$f" | awk 'NR > 1 && ($1 ~ /^@executable_path\/\.\.\/Frameworks\// || ($1 ~ /^\// && $1 !~ /^(\/System\/|\/usr\/lib\/)/)) { print $1 }')
    if [ -n "$changed" ]; then
        rp="@loader_path/$(python3 -c 'import os, sys; print(os.path.relpath(sys.argv[1], sys.argv[2]))' "$fw" "$(dirname "$f")")"
        if ! otool -l "$f" | awk '$1 == "path" { print $2 }' | grep -qxF "$rp"; then
            install_name_tool -add_rpath "$rp" "$f"
        fi
    fi
done

# Drop rpaths outside the bundle: our engine prefix, and Homebrew's Cellar, which could load a user's own copies.
for f in "${machos[@]}"; do
    while IFS= read -r rp; do
        install_name_tool -delete_rpath "$rp" "$f"
    done < <(otool -l "$f" | awk '$1 == "path" && $2 !~ /^@/ { print $2 }')
done

bash "$src_dir/distribution/macos/notices.sh" "$app" "$libdir"

codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"
codesign --verify --strict "$app/Contents/PlugIns/libhtsbrowserlogin-wk.dylib"

# Every dependency outside the system must now point into the bundle. A library's own id does not count.
bad=""
for f in "${machos[@]}"; do
    id=$(otool -D "$f" | sed -n 2p)
    out=$(
        otool -L "$f" | awk -v f="$f" -v id="$id" '/^\t/ && $1 != id && $1 !~ /^(@|\/System\/|\/usr\/lib\/)/ { print f ": " $1 }'
        otool -l "$f" | awk -v f="$f" '$1 == "path" && $2 !~ /^@/ { print f ": rpath " $2 }'
        # Every library is in Frameworks, so a relative name with no file behind it cannot load.
        otool -L "$f" | awk -v id="$id" '/^\t/ && $1 != id && $1 ~ /^@/ { print $1 }' | while IFS= read -r dep; do
            target=""
            if [[ $dep == @rpath/* ]]; then
                target="$fw/${dep#@rpath/}"
            elif [[ $dep == @executable_path/../Frameworks/* ]]; then
                target="$fw/${dep#@executable_path/../Frameworks/}"
            elif [[ $dep == @loader_path/* ]]; then
                target="$(dirname "$f")/${dep#@loader_path/}"
            fi
            if [ ! -e "$target" ]; then
                echo "$f: $dep is not in the bundle"
            fi
        done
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

# hdiutil fails now and then with "Resource busy" on CI runners (actions/runner-images#7522).
for try in 1 2 3 4 5; do
    rm -f "$bld/HTTraQt.dmg"
    hdiutil create -volname HTTraQt -srcfolder "$app" -format UDZO "$bld/HTTraQt.dmg" && break
    [ "$try" -lt 5 ] || exit 1
    echo "make-app.sh: hdiutil failed, retrying ($try/5)" >&2
    sleep 5
done
