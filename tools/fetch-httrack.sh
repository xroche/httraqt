#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
#
# Fetch httrack at a branch, tag or commit into DIR, and record the commit in CI.
set -euo pipefail

[ $# -eq 2 ] || {
    echo "usage: $0 REF DIR" >&2
    exit 2
}
ref=$1
dir=$2
[ -n "$ref" ] || {
    echo "$0: empty REF" >&2
    exit 2
}
git init -q "$dir"
git -C "$dir" fetch -q --depth 1 https://github.com/xroche/httrack.git -- "$ref"
git -C "$dir" checkout -q --detach FETCH_HEAD
git -C "$dir" submodule update -q --init --recursive --depth 1
sha=$(git -C "$dir" rev-parse HEAD)
if [[ $ref =~ ^[0-9a-f]{40}$ ]] && [ "$sha" != "$ref" ]; then
    echo "$0: asked for $ref, got $sha" >&2
    exit 1
fi
git -C "$dir" log --oneline -1
if [ -n "${GITHUB_ENV:-}" ]; then
    echo "HTTRACK_SHA=$sha" >>"$GITHUB_ENV"
fi
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    echo "httrack $ref is commit \`$sha\` (${GITHUB_JOB:-})." >>"$GITHUB_STEP_SUMMARY"
fi
