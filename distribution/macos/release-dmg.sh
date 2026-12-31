#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Sign with the hardened runtime, notarize and pack make-app.sh's HTTraQt.app into a DMG.
# --identity - --skip-notarize runs everything but the calls to Apple.
# Adapted from httrack's tools/macos-release.sh.
set -euo pipefail

usage() {
    echo "usage: $0 --app DIR --identity ID [--out DIR] [--label NAME]" >&2
    echo "       [--notary-key FILE --notary-key-id ID --notary-issuer ID | --skip-notarize]" >&2
    exit 2
}

fail() {
    echo "release-dmg.sh: $*" >&2
    exit 1
}

app=""
identity=""
out=""
label=""
notary_key=""
notary_key_id=""
notary_issuer=""
skip_notarize=0
while [ $# -gt 0 ]; do
    case "$1" in
    --app | --identity | --out | --label | --notary-key | --notary-key-id | --notary-issuer)
        [ $# -ge 2 ] || usage
        case "$1" in
        --app) app=$2 ;;
        --identity) identity=$2 ;;
        --out) out=$2 ;;
        --label) label=$2 ;;
        --notary-key) notary_key=$2 ;;
        --notary-key-id) notary_key_id=$2 ;;
        --notary-issuer) notary_issuer=$2 ;;
        esac
        shift 2
        ;;
    --skip-notarize)
        skip_notarize=1
        shift
        ;;
    *) usage ;;
    esac
done
if [ -z "$app" ] || [ -z "$identity" ]; then usage; fi
# Check the label before a typo costs a notarization submission.
case "$label" in
*[!A-Za-z0-9._-]*) fail "--label $label is not usable in a filename" ;;
esac
[ -d "$app" ] || fail "no bundle at $app, run make-app.sh first"
app=$(cd "$app" && pwd -P)
out=${out:-$(dirname "$app")}
[ -d "$out" ] || fail "no output directory at $out"
out=$(cd "$out" && pwd -P)
if [ "$skip_notarize" -eq 1 ]; then
    [ "$identity" = "-" ] || fail "--skip-notarize is for --identity - only, a Developer ID DMG must be notarized"
else
    if [ -z "$notary_key" ] || [ -z "$notary_key_id" ] || [ -z "$notary_issuer" ]; then
        fail "notarization needs --notary-key, --notary-key-id and --notary-issuer"
    fi
    [ -r "$notary_key" ] || fail "no App Store Connect key at $notary_key"
fi
for t in codesign xcrun hdiutil ditto file lipo python3; do
    command -v "$t" >/dev/null 2>&1 || fail "$t not found, this needs the Xcode command line tools"
done

src_dir=$(cd "$(dirname "$0")/../.." && pwd)
helper_ent="$src_dir/distribution/macos/QtWebEngineProcess.entitlements"
cli_ent="$src_dir/distribution/macos/httrack.entitlements"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

plist_value() {
    /usr/libexec/PlistBuddy -c "Print :$2" "$1" 2>/dev/null || true
}

# Ad-hoc signatures cannot carry a timestamp. The ${a[@]+...} form survives set -u on macOS's bash 3.2.
ts=()
[ "$identity" = "-" ] || ts=(--timestamp)

sign() {
    codesign --force ${ts[@]+"${ts[@]}"} --options runtime -s "$identity" "$@"
}

# A bundle's own executable is signed with its bundle, so it is left out of the file list.
mainexe="$app/Contents/MacOS/$(plist_value "$app/Contents/Info.plist" CFBundleExecutable)"
[ -f "$mainexe" ] || fail "no main executable at $mainexe"
cli="$app/Contents/MacOS/httrack"
[ -f "$cli" ] || fail "no httrack command line in $app, run the current make-app.sh"
bundles=()
while IFS= read -r -d '' b; do
    bundles+=("$b")
done < <(find "$app/Contents" -type d \( -name '*.framework' -o -name '*.app' \) -print0)
is_bundle_exe() {
    local b
    for b in "${bundles[@]}"; do
        case "$b" in
        *.app) [ "$1" = "$b/Contents/MacOS/$(plist_value "$b/Contents/Info.plist" CFBundleExecutable)" ] && return 0 ;;
        *.framework) [[ $1 == "$b"/Versions/*/"$(basename "$b" .framework)" ]] && return 0 ;;
        esac
    done
    return 1
}
# find -depth lists a directory after its contents, so each bundle is sealed after them.
to_sign=()
machos=()
while IFS= read -r -d '' f; do
    if [ -d "$f" ]; then
        to_sign+=("$f")
        continue
    fi
    [[ $(file -b "$f") == Mach-O* ]] || continue
    machos+=("$f")
    if [ "$f" != "$mainexe" ] && ! is_bundle_exe "$f"; then
        to_sign+=("$f")
    fi
done < <(find "$app/Contents" -depth \( -type d \( -name '*.framework' -o -name '*.app' \) -o -type f \) -print0)
[ "${#machos[@]}" -ge 3 ] || fail "only ${#machos[@]} Mach-O files in the bundle, the signing below would prove nothing"

helper=""
for b in "${bundles[@]}"; do
    [ "$(basename "$b")" != QtWebEngineProcess.app ] || helper=$b
done
[ -n "$helper" ] || fail "no QtWebEngineProcess.app in $app"
# Qt documents its own list as the minimum, so a key added by a Qt update must reach ours.
qt_ent="$helper/Contents/Resources/QtWebEngineProcess.entitlements"
[ -f "$qt_ent" ] || fail "Qt's helper ships no $qt_ent to compare our entitlements with"
python3 - "$qt_ent" "$helper_ent" <<'PY' || fail "$helper_ent lacks an entitlement Qt asks for"
import plistlib, sys
with open(sys.argv[1], "rb") as a, open(sys.argv[2], "rb") as b:
    qt, ours = plistlib.load(a), plistlib.load(b)
missing = [k for k, v in qt.items() if ours.get(k) != v]
if missing:
    print("\n".join(missing), file=sys.stderr)
sys.exit(1 if missing else 0)
PY

# Verify first, because --force would hide the damage.
for i in "${to_sign[@]}"; do
    codesign --verify --strict "$i" || fail "$i arrived with a broken signature"
done
codesign --verify --strict "$app" || fail "$app arrived with a broken signature"

for i in "${to_sign[@]}"; do
    if [ "$i" = "$helper" ]; then
        sign --entitlements "$helper_ent" "$i"
    elif [ "$i" = "$cli" ]; then
        sign --entitlements "$cli_ent" "$i"
    else
        sign "$i"
    fi
done
sign "$app"
codesign --verify --deep --strict --verbose=2 "$app"
# A re-sign that dropped the runtime or the entitlements still verifies, so check both.
for c in "${machos[@]}"; do
    # Capture first, because grep -q quitting early would fail codesign under pipefail.
    d=$(codesign -d --verbose=2 "$c" 2>&1) || fail "$c is not signed"
    [[ $d == *flags=*runtime* ]] || fail "$c has no hardened runtime"
done
d=$(codesign -d --entitlements :- "$helper" 2>/dev/null) || fail "$helper is not signed"
[[ $d == *com.apple.security.cs.allow-jit* ]] || fail "$helper lost its entitlements"
d=$(codesign -d --entitlements :- "$cli" 2>/dev/null) || fail "$cli is not signed"
[[ $d == *com.apple.security.cs.disable-library-validation* ]] || fail "$cli lost its entitlements"

notarize() {
    local st=0 id
    xcrun notarytool submit "$1" --key "$notary_key" --key-id "$notary_key_id" \
        --issuer "$notary_issuer" --wait --timeout 2h >"$tmp/notary.log" 2>&1 || st=$?
    cat "$tmp/notary.log"
    # A rejected submission can exit 0, so check the verdict too.
    if [ "$st" -ne 0 ] || ! grep -q "status: Accepted" "$tmp/notary.log"; then
        id=$(sed -n 's/^ *id: \([0-9a-fA-F][0-9a-fA-F-]*\)$/\1/p' "$tmp/notary.log" | head -1)
        # The rejection reason is only in this log.
        [ -z "$id" ] || xcrun notarytool log "$id" --key "$notary_key" \
            --key-id "$notary_key_id" --issuer "$notary_issuer" >&2 || true
        fail "notarization of $1 was not accepted"
    fi
}

if [ "$skip_notarize" -eq 0 ]; then
    ditto -c -k --keepParent "$app" "$tmp/HTTraQt.zip"
    notarize "$tmp/HTTraQt.zip"
    # Staple, so a copy dragged out of the DMG opens offline.
    xcrun stapler staple "$app"
fi

version=$(plist_value "$app/Contents/Info.plist" CFBundleShortVersionString)
[ -n "$version" ] || fail "no CFBundleShortVersionString in $app/Contents/Info.plist"
name=${label:-$version}

arch=$(lipo -archs "$mainexe")
[[ $arch =~ ^[a-z0-9_]+$ ]] || fail "$mainexe is built for \"$arch\", one architecture is expected"

dmg="$out/HTTraQt-$name-macos-$arch.dmg"
mkdir "$tmp/stage"
# ditto, not cp, keeps the bundle's metadata and symlinks.
ditto "$app" "$tmp/stage/HTTraQt.app"
ln -s /Applications "$tmp/stage/Applications"
python3 "$src_dir/distribution/whatsnew.py" "$src_dir/NEWS.md" -o "$tmp/stage/whatsnew.txt"
# hdiutil fails now and then with "Resource busy" on CI runners (actions/runner-images#7522).
for try in 1 2 3 4 5; do
    rm -f "$dmg"
    hdiutil create -volname "HTTraQt $name" -srcfolder "$tmp/stage" -fs HFS+ -format UDZO "$dmg" && break
    [ "$try" -lt 5 ] || fail "hdiutil could not create $dmg"
    echo "release-dmg.sh: hdiutil failed, retrying ($try/5)" >&2
    sleep 5
done
codesign --force ${ts[@]+"${ts[@]}"} -s "$identity" "$dmg"

if [ "$skip_notarize" -eq 0 ]; then
    notarize "$dmg"
    xcrun stapler staple "$dmg"
fi

echo "built $dmg (version $version)"
