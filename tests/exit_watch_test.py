#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Run tests/exit_watch.py on children that exit, hang after their last line,
or leave a child holding their output."""
import os
import pathlib
import subprocess
import sys
import time

WATCH = pathlib.Path(__file__).resolve().parent / "exit_watch.py"
LAST = "^PASS summary:"
PY = sys.executable
# A console encoding that cannot print every byte, as on Windows.
ENV = dict(os.environ, PYTHONIOENCODING="ascii")
HOLDER = (
    "import subprocess, sys; "
    "subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(15)']); "
    "print('PASS summary: 0')"
)

CASES = [
    # name, child script, expected status, expected text, at most this many seconds
    ("clean exit", "print('PASS summary: 0')", 0, "PASS summary: 0", 10),
    (
        "bytes the console cannot encode",
        "import sys; sys.stdout.buffer.write(b'\\xff\\nPASS summary: 0\\n')",
        0,
        "PASS summary: 0",
        10,
    ),
    ("status kept", "print('PASS summary: 0'); raise SystemExit(3)", 3, "", 10),
    ("no last line", "raise SystemExit(5)", 5, "", 10),
    (
        "hang at exit",
        "import time; print('PASS summary: 0', flush=True); time.sleep(60)",
        1,
        "did not exit 2 s after",
        20,
    ),
    ("child holds the output", HOLDER, 1, "a child held its output", 20),
]

failures = 0

for name, script, want, text, limit in CASES:
    start = time.monotonic()
    p = subprocess.run(
        [PY, str(WATCH), "--grace", "2", LAST, "--", PY, "-c", script],
        capture_output=True,
        text=True,
        errors="replace",
        env=ENV,
        timeout=60,
    )
    took = time.monotonic() - start

    if p.returncode != want or text not in p.stdout or took > limit:
        print(f"FAIL {name}: status {p.returncode} (want {want}), {took:.1f} s:")
        print(p.stdout + p.stderr)
        failures += 1
    else:
        print(f"ok {name}")

sys.exit(1 if failures else 0)
