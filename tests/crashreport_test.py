#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Crash HTTraQt through HTTRAQT_CRASH_TEST and check the report it leaves.

Usage: crashreport_test.py APP
"""
import os
import pathlib
import subprocess
import sys
import tempfile
import time

WINDOWS = sys.platform == "win32"
FAILS = []


def check(ok, what, text=""):
    if not ok:
        FAILS.append("FAIL: " + what + ("\n" + text if text else ""))


def run(app, crash_dir, kind=None):
    env = dict(os.environ)
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["HTTRAQT_CRASH_DIR"] = str(crash_dir)
    env.pop("HTTRAQT_CRASH_TEST", None)
    if kind:
        env["HTTRAQT_CRASH_TEST"] = kind
    else:
        env["HTTRAQT_QUIT_AFTER_MS"] = "500"
    p = subprocess.run([app], env=env, capture_output=True, text=True, timeout=120)
    return p.returncode, p.stdout + p.stderr


def crash(app, root, kind, signal, thread):
    rc, out = run(app, root / kind, kind)
    check(rc != 0, "%s: the app must not exit 0" % kind, out)
    reports = sorted((root / kind).glob("crash-*.txt"))
    check(len(reports) == 1, "%s: want one report, got %s" % (kind, reports), out)
    if len(reports) != 1:
        return
    text = reports[0].read_text(errors="replace")
    today = time.strftime("crash-%Y%m%d-", time.gmtime())
    check(
        reports[0].name.startswith(today),
        "%s: the name %s does not start with %s" % (kind, reports[0].name, today),
    )
    lines = text.splitlines()
    check(
        lines[0].startswith("HTTraQt ") and "HTTrack engine" in lines[0],
        "%s: the first line names both versions" % kind,
        text,
    )
    check(any(s in text for s in signal), "%s: want one of %s" % (kind, signal), text)
    check(
        "Thread: " + thread + "\n" in text, "%s: want thread %s" % (kind, thread), text
    )
    stack = text.split("Stack:\n", 1)[-1].split("Modules:\n", 1)[0].splitlines()
    check(len(stack) >= 3, "%s: the stack has under 3 frames" % kind, text)
    check(
        any("httraqt" in f.lower() for f in stack),
        "%s: no stack frame in httraqt" % kind,
        text,
    )
    if kind == "assert":
        check(
            "Engine assertion: crash test at crashreport.cpp:" in text,
            "assert: the engine message is missing",
            text,
        )
    else:
        check(
            "Engine assertion" not in text,
            "%s: an assertion line without an assertion" % kind,
            text,
        )
    if WINDOWS:
        dump = reports[0].with_suffix(".dmp")
        check(
            dump.exists() and dump.read_bytes()[:4] == b"MDMP", "%s: no minidump" % kind
        )
    elif sys.platform.startswith("linux"):
        modules = text.split("Modules:\n", 1)[-1]
        check("httraqt" in modules, "%s: the modules do not list httraqt" % kind, text)


def main():
    app = sys.argv[1]
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        segv = ["Exception: 0xc0000005"] if WINDOWS else ["(SIGSEGV)", "(SIGBUS)"]
        abrt = ["Signal: SIGABRT"] if WINDOWS else ["(SIGABRT)"]
        crash(app, root, "segv", segv, "main")
        crash(app, root, "abort", abrt, "main")
        crash(app, root, "assert", abrt, "main")
        crash(app, root, "thread", segv, "engine")
        if not WINDOWS:
            crash(app, root, "overflow", segv, "main")

        # A clean run writes no report and keeps only the 10 newest.
        clean = root / "clean"
        clean.mkdir()
        for day in range(1, 13):
            for ext in ("txt", "dmp"):
                (clean / ("crash-200001%02d-000000-1.%s" % (day, ext))).write_text("x")
        rc, out = run(app, clean)
        check(rc == 0, "a clean run must exit 0, got %d" % rc, out)
        left = sorted(p.name for p in clean.iterdir())
        want = sorted(
            "crash-200001%02d-000000-1.%s" % (d, e)
            for d in range(3, 13)
            for e in ("txt", "dmp")
        )
        check(left == want, "want the 10 newest reports, got %s" % left)

        # No folder, no handler: the app still runs.
        blocker = root / "file"
        blocker.write_text("x")
        rc, out = run(app, blocker / "crash")
        check(
            rc == 0 and "httraqt: no crash reports" in out,
            "a folder that cannot be made must warn and run",
            out,
        )

    if FAILS:
        sys.exit("\n".join(FAILS))
    print("crash report: all checks passed")


if __name__ == "__main__":
    main()
