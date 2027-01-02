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
# Force an encoding that rejects some bytes, as on Windows.
ENV = dict(os.environ, PYTHONIOENCODING="ascii")
HOLDER = (
    "import subprocess, sys; "
    "subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(15)']); "
    "print('PASS summary: 0')"
)

# Prints its helper's PID, then hangs after its last line.
SERVER = (
    "import subprocess, sys, time; "
    "h = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(60)'], "
    "stdout=subprocess.DEVNULL); "
    "print('helper', h.pid); print('PASS summary: 0', flush=True); time.sleep(60)"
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
    (
        "slow before its last line",
        "import time; time.sleep(3); print('PASS summary: 0')",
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

# Signals and process groups exist on POSIX only, crash codes on Windows only.
if os.name == "posix":
    CASES += [
        (
            "crash",
            "import os, signal; os.kill(os.getpid(), signal.SIGABRT)",
            1,
            "signal 6 ended the test",
            10,
        ),
        ("hang kills the helper", SERVER, 1, "did not exit 2 s after", 20),
    ]
else:
    CASES.append(
        (
            "crash code",
            "import ctypes as c; c.windll.kernel32.ExitProcess(c.c_uint(0xC0000005))",
            1,
            "status 0xc0000005",
            10,
        )
    )


def alive(pid):
    """Is PID running? A zombie is not, since a container may not reap it."""
    try:
        with open(f"/proc/{pid}/stat") as f:
            return f.read().rsplit(")", 1)[1].split()[0] != "Z"
    except FileNotFoundError:
        if os.path.isdir("/proc"):
            return False

    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False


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

    if name == "hang kills the helper":
        helper = int(p.stdout.split("helper ")[1].split()[0])
        time.sleep(0.5)

        if alive(helper):
            os.kill(helper, 9)
            text = "the helper outlived the hang"

    if p.returncode != want or text not in p.stdout or took > limit:
        print(f"FAIL {name}: status {p.returncode} (want {want}), {took:.1f} s:")
        print(p.stdout + p.stderr)
        failures += 1
    else:
        print(f"ok {name}")

sys.exit(1 if failures else 0)
