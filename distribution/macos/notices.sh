#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Write <app>/Contents/Resources/THIRD-PARTY-NOTICES.txt and LICENSE.txt, fetching license texts from SPDX.
# Usage: notices.sh <app> <libhttrack lib dir>
# Set QT_SBOM when Qt's SBOM files are not in $(brew --prefix)/share/qt/sbom.
set -euo pipefail

app=$1
libdir=$2
src_dir=$(cd "$(dirname "$0")/../.." && pwd)
fw="$app/Contents/Frameworks"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Every library in Frameworks needs a notice: Qt's from its SBOM, the engine's from its prefix, the rest from Homebrew.
res="$app/Contents/Resources"
brewp=$(brew --prefix)
qtsbom=${QT_SBOM:-$brewp/share/qt/sbom}
engine="$libdir/../share/doc/httrack/THIRD-PARTY-NOTICES.txt"
brewnotes="$tmp/homebrew-notices.txt"
: >"$brewnotes"
qtmods=()
kegs=()
uncovered=()
for f in "$fw"/*; do
    name=${f##*/}
    if [[ $name =~ ^Qt([A-Za-z0-9]+)\.framework$ ]]; then
        qtmods+=(--qt-module "${BASH_REMATCH[1]}")
    elif [[ $name == libhttrack* ]]; then
        continue
    elif src=$(compgen -G "$brewp/opt/*/lib/$name" | head -1) && [[ $(realpath "$src") =~ /Cellar/([^/]+)/([^/]+)/ ]]; then
        kegs+=("${BASH_REMATCH[1]}/${BASH_REMATCH[2]}|$name")
    else
        uncovered+=("$name")
    fi
done
# One section per Homebrew formula, with the license files Homebrew installs in its keg.
for keg in $(printf '%s\n' "${kegs[@]%%|*}" | sort -u); do
    files=$(printf '%s\n' "${kegs[@]}" | awk -F'|' -v k="$keg" '$1 == k { print $2 }' | paste -sd, - | sed 's/,/, /g')
    licenses=()
    while IFS= read -r l; do
        licenses+=("$l")
    done < <(find "$brewp/Cellar/$keg" -maxdepth 1 -type f \( -iname 'licen[cs]e*' -o -iname 'copying*' -o -iname 'notice*' \) | sort)
    if [ "${#licenses[@]}" -eq 0 ]; then
        uncovered+=("$files (Homebrew ${keg%/*} has no license file)")
        continue
    fi
    {
        printf '\n%s\n%s %s (%s)\n%s\n' "$(printf '=%.0s' {1..78})" "${keg%/*}" "${keg#*/}" "$files" "$(printf '=%.0s' {1..78})"
        for l in "${licenses[@]}"; do
            printf '\n'
            cat "$l"
        done
    } >>"$brewnotes"
done
if ! compgen -G "$qtsbom/*.spdx.json" >/dev/null; then
    uncovered+=("Qt (no SBOM in $qtsbom)")
fi
if [ ! -f "$engine" ]; then
    uncovered+=("libhttrack (no $engine)")
fi
if [ "${#uncovered[@]}" -gt 0 ]; then
    printf 'notices.sh: no third-party notice covers %s\n' "${uncovered[@]}" >&2
    exit 1
fi
cp "$src_dir/LICENSE" "$res/LICENSE.txt"
python3 "$src_dir/distribution/third-party-notices.py" --notices "$engine" --notices "$brewnotes" \
    --qt-sbom "$qtsbom" "${qtmods[@]}" --extra chromium -o "$res/THIRD-PARTY-NOTICES.txt"
