#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
# Runs a test on the xcb platform under a virtual X server, or skips it (77) without xvfb-run.
set -eu
if ! command -v xvfb-run >/dev/null 2>&1; then
    echo "SKIP: no xvfb-run"
    exit 77
fi
QT_QPA_PLATFORM=xcb exec xvfb-run -a "$@"
