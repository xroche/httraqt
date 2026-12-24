#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Write the third-party notices and LICENSE.txt into <app>. Needs network access to SPDX.
# Usage: notices.sh <app> <libhttrack lib dir>
set -euo pipefail

app=$1
libdir=$2
src_dir=$(cd "$(dirname "$0")/../.." && pwd)
fw="$app/Contents/Frameworks"
res="$app/Contents/Resources"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Fail the build if a bundled library has no notice.
brewp=$(brew --prefix)
qtsbom="$brewp/share/qt/sbom"
engine_notices="$libdir/../share/doc/httrack/THIRD-PARTY-NOTICES.txt"
brewnotes="$tmp/homebrew-notices.txt"
: >"$brewnotes"
qtmods=()
kegs=()
components=()
extras=()
uncovered=()
for f in "$fw"/*; do
    name=${f##*/}
    if [[ $name =~ ^Qt([A-Za-z0-9]+)\.framework$ ]]; then
        qtmods+=(--qt-module "${BASH_REMATCH[1]}")
        if [ "$name" = QtWebEngineCore.framework ]; then
            extras+=(--extra chromium)
        fi
    elif [[ $name == libhttrack* ]]; then
        continue
    elif src=$(compgen -G "$brewp/opt/*/lib/$name" | head -1) && [[ $(realpath "$src") =~ /Cellar/([^/]+)/([^/]+)/ ]]; then
        kegs+=("${BASH_REMATCH[1]}/${BASH_REMATCH[2]}|$name")
    else
        uncovered+=("$name")
    fi
done
# Give each Homebrew formula one section with the license files of its keg.
for keg in $(printf '%s\n' "${kegs[@]%%|*}" | sort -u); do
    formula=${keg%/*}
    version=${keg#*/}
    files=$(printf '%s\n' "${kegs[@]}" | awk -F'|' -v k="$keg" '$1 == k { print $2 }' | paste -sd, - | sed 's/,/, /g')
    license_files=()
    while IFS= read -r l; do
        license_files+=("$l")
    done < <(find "$brewp/Cellar/$keg" -maxdepth 1 -type f -size +0 \( -iname 'licen[cs]e*' -o -iname 'copying*' \) | sort)
    if [ "${#license_files[@]}" -eq 0 ]; then
        # Some kegs, such as glib's, have no license file, so use the formula's SPDX id.
        spdx=$(brew info --json=v2 --formula "$formula" | python3 -c 'import json, sys; l = json.load(sys.stdin)["formulae"][0]["license"]; print(l if isinstance(l, str) else "")')
        if [ -z "$spdx" ]; then
            uncovered+=("$files (Homebrew $formula has no license file or single SPDX license)")
        else
            components+=(--component "$formula ($files)" "$version" "$spdx")
        fi
        continue
    fi
    {
        printf '\n%s\n%s %s (%s)\n%s\n' "$(printf '=%.0s' {1..78})" "$formula" "$version" "$files" "$(printf '=%.0s' {1..78})"
        for l in "${license_files[@]}"; do
            printf '\n'
            cat "$l"
        done
    } >>"$brewnotes"
done
if [ ! -s "$engine_notices" ]; then
    uncovered+=("libhttrack (no $engine_notices)")
fi
if [ "${#uncovered[@]}" -gt 0 ]; then
    printf 'notices.sh: no third-party notice covers %s\n' "${uncovered[@]}" >&2
    exit 1
fi
cp "$src_dir/LICENSE" "$res/LICENSE.txt"
python3 "$src_dir/distribution/third-party-notices.py" --notices "$engine_notices" --notices "$brewnotes" \
    --qt-sbom "$qtsbom" ${qtmods[@]+"${qtmods[@]}"} ${components[@]+"${components[@]}"} ${extras[@]+"${extras[@]}"} \
    -o "$res/THIRD-PARTY-NOTICES.txt"
