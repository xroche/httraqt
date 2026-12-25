#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Sign with the hardened runtime, notarize and pack make-app.sh's HTTraQt.app into a DMG.
# --identity - --skip-notarize runs everything but the calls to Apple.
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
if [ "$skip_notarize" -eq 0 ]; then
    if [ -z "$notary_key" ] || [ -z "$notary_key_id" ] || [ -z "$notary_issuer" ]; then
        fail "notarization needs --notary-key, --notary-key-id and --notary-issuer"
    fi
    [ -r "$notary_key" ] || fail "no App Store Connect key at $notary_key"
fi
for t in codesign xcrun hdiutil ditto file spctl lipo python3; do
    command -v "$t" >/dev/null 2>&1 || fail "$t not found, this needs the Xcode command line tools"
done

src_dir=$(cd "$(dirname "$0")/../.." && pwd)
helper_ent="$src_dir/distribution/macos/QtWebEngineProcess.entitlements"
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

# Code to sign one by one: loose Mach-O files, then nested frameworks and apps as bundles.
# A bundle's own executable is signed with its bundle, so it is left out of the file list.
mainexe="$app/Contents/MacOS/$(plist_value "$app/Contents/Info.plist" CFBundleExecutable)"
[ -f "$mainexe" ] || fail "no main executable at $mainexe"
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
items=()
nmacho=0
while IFS= read -r -d '' f; do
    [[ $(file -b "$f") == Mach-O* ]] || continue
    nmacho=$((nmacho + 1))
    echo "$f" >>"$tmp/machos"
    if [ "$f" != "$mainexe" ] && ! is_bundle_exe "$f"; then
        items+=("$f")
    fi
done < <(find "$app/Contents" -type f -print0)
items+=("${bundles[@]}")
[ "$nmacho" -ge 3 ] || fail "only $nmacho Mach-O files in the bundle, the signing below would prove nothing"
# Deepest path first, so each bundle is sealed after everything inside it.
sorted=()
while IFS= read -r line; do
    sorted+=("${line#*$'\t'}")
done < <(for i in "${items[@]}"; do
    d=${i//[^\/]/}
    printf '%d\t%s\n' "${#d}" "$i"
done | sort -t $'\t' -k1,1nr -k2)

helper=""
for b in "${bundles[@]}"; do
    [ "$(basename "$b")" != QtWebEngineProcess.app ] || helper=$b
done
[ -n "$helper" ] || fail "no QtWebEngineProcess.app in $app"
# Qt documents its own list as the minimum, so a key added by a Qt update must reach ours.
qt_ent="$helper/Contents/Resources/QtWebEngineProcess.entitlements"
if [ -f "$qt_ent" ]; then
    python3 - "$qt_ent" "$helper_ent" <<'EOF' || fail "$helper_ent lacks an entitlement Qt asks for"
import plistlib, sys
with open(sys.argv[1], "rb") as a, open(sys.argv[2], "rb") as b:
    qt, ours = plistlib.load(a), plistlib.load(b)
missing = [k for k, v in qt.items() if ours.get(k) != v]
print("\n".join(missing), file=sys.stderr)
sys.exit(1 if missing else 0)
EOF
fi

# Before --force, which would re-sign away the damage this is meant to catch.
for i in "${sorted[@]}"; do
    codesign --verify --strict "$i" || fail "$i arrived with a broken signature"
done
codesign --verify --strict "$app" || fail "$app arrived with a broken signature"

for i in "${sorted[@]}"; do
    if [ "$i" = "$helper" ]; then
        sign --entitlements "$helper_ent" "$i"
    else
        sign "$i"
    fi
done
sign "$app"
codesign --verify --deep --strict --verbose=2 "$app"
# A re-sign that dropped the runtime or the entitlements still verifies, so check both.
for c in "$app" "$helper"; do
    codesign -d --verbose=2 "$c" 2>&1 | grep -q 'flags=.*runtime' || fail "$c has no hardened runtime"
done
codesign -d --entitlements :- "$helper" 2>/dev/null | grep -qF com.apple.security.cs.allow-jit ||
    fail "$helper lost its entitlements"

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
    # Stapled, so a copy dragged out of the DMG still opens on a machine that is offline.
    xcrun stapler staple "$app"
fi

version=$(plist_value "$app/Contents/Info.plist" CFBundleShortVersionString)
[ -n "$version" ] || fail "no CFBundleShortVersionString in $app/Contents/Info.plist"
name=${label:-$version}

# An arch counts only if every Mach-O file carries it.
arch=$(while IFS= read -r f; do lipo -archs "$f" | tr ' ' '\n'; done <"$tmp/machos" |
    grep -v '^$' | sort | uniq -c | awk -v n="$nmacho" '$1 == n { print $2 }' | sort | paste -sd- -)
[ -n "$arch" ] || fail "the bundle's Mach-O files share no architecture"
case "$arch" in
*-*) arch=universal ;;
esac

dmg="$out/HTTraQt-$name-macos-$arch.dmg"
mkdir "$tmp/stage"
# ditto, not cp, keeps the bundle's metadata and symlinks.
ditto "$app" "$tmp/stage/HTTraQt.app"
ln -s /Applications "$tmp/stage/Applications"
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
    xcrun stapler validate "$app"
    xcrun stapler validate "$dmg"
    # A valid but unnotarized Developer ID signature also assesses, so match the source too.
    spctl --assess --type exec -vv "$app" >"$tmp/spctl.log" 2>&1 || {
        cat "$tmp/spctl.log" >&2
        fail "Gatekeeper rejected $app"
    }
    cat "$tmp/spctl.log"
    grep -q "source=Notarized Developer ID" "$tmp/spctl.log" ||
        fail "$app assessed, but not as a notarized Developer ID app"
    spctl --assess --type open --context context:primary-signature -vv "$dmg" >"$tmp/spctl.log" 2>&1 || {
        cat "$tmp/spctl.log" >&2
        fail "Gatekeeper rejected $dmg"
    }
    cat "$tmp/spctl.log"
fi

echo "built $dmg (version $version)"
