#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Crash HTTraQt through HTTRAQT_CRASH_TEST and check the report it leaves.

Usage: crashreport_test.py APP
"""
import os
import pathlib
import signal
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


# A whole stack ends in one of these frames, listed in Symbols: (in Stack: on Windows).
if WINDOWS:
    BASE_FRAMES = ["kernel32.dll"]
elif sys.platform == "darwin":
    BASE_FRAMES = ["dyld", "thread_start", "_pthread_start"]
else:
    BASE_FRAMES = [
        "__libc_start_main",
        "__libc_start_call_main",
        "start_thread",
        "clone",
    ]


def crash(app, root, kind, signals, thread, codes):
    rc, out = run(app, root / kind, kind)
    # Under ASan the handler chains to ASan's, which exits 1.
    codes = codes + [1] if "AddressSanitizer" in out else codes
    check(rc in codes, "%s: want exit code in %s, got %d" % (kind, codes, rc), out)
    report(root / kind, kind, signals, thread, kind != "overflow", out)


def report(crash_dir, kind, signals, thread, whole_stack=True, out=""):
    reports = sorted(crash_dir.glob("crash-*.txt"))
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
    check(any(s in text for s in signals), "%s: want one of %s" % (kind, signals), text)
    check(
        "Thread: " + thread + "\n" in text, "%s: want thread %s" % (kind, thread), text
    )
    sections = ["Stack:\n"] if WINDOWS else ["Modules:\n", "Stack:\n", "Symbols:\n"]
    for section in sections:
        check(section in text, "%s: no %s section" % (kind, section.strip()), text)
    if any(section not in text for section in sections):
        return
    stack = text.split("Stack:\n", 1)[1].split("Symbols:\n", 1)[0].splitlines()
    names = stack if WINDOWS else text.split("Symbols:\n", 1)[1].splitlines()
    check(len(stack) >= 3, "%s: the stack has under 3 frames" % kind, text)
    check(
        any("httraqt" in f.lower() for f in names),
        "%s: no stack frame in httraqt" % kind,
        text,
    )
    if whole_stack:
        # glibc exports no name for start_thread, so its frame reads libc.so.6(+0x...).
        reached = any(b in f for f in names for b in BASE_FRAMES) or (
            sys.platform.startswith("linux") and names and "libc.so" in names[-1]
        )
        check(reached, "%s: the stack does not reach its first frame" % kind, text)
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
        modules = text.split("Modules:\n", 1)[1].split("Stack:\n", 1)[0]
        check("httraqt" in modules, "%s: the modules do not list httraqt" % kind, text)


def start(app, crash_dir, **kw):
    """Start the app for a kill, and wait until it has made its crash folder."""
    env = dict(os.environ)
    env.pop("HTTRAQT_CRASH_TEST", None)
    env.update(
        QT_QPA_PLATFORM="offscreen",
        HTTRAQT_CRASH_DIR=str(crash_dir),
        HTTRAQT_QUIT_AFTER_MS="5000",
    )
    p = subprocess.Popen(
        [app], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **kw
    )
    for _ in range(300):
        if crash_dir.exists():
            break
        time.sleep(0.1)
    time.sleep(0.5)
    return p


def killed(app, root):
    """A SIGSEGV sent by kill is reported with no fault address, and still kills."""
    p = start(app, root / "kill")
    p.send_signal(signal.SIGSEGV)
    out = p.communicate(timeout=60)[0].decode(errors="replace")
    codes = [-signal.SIGSEGV, 1] if "AddressSanitizer" in out else [-signal.SIGSEGV]
    check(p.returncode in codes, "kill: got exit code %d" % p.returncode, out)
    report(root / "kill", "kill", ["(SIGSEGV)"], "main")
    reports = sorted((root / "kill").glob("crash-*.txt"))
    if reports:
        text = reports[0].read_text(errors="replace")
        check("address" not in text, "kill: a sent signal has no address", text)
        if sys.platform.startswith("linux"):
            check("(SIGSEGV), code 0\n" in text, "kill: want code 0 (SI_USER)", text)


def ignored(app, root):
    """A signal the parent ignores stays ignored, so a kill does not crash the app."""
    # ASan catches SIGFPE even when it is ignored, unless told not to.
    asan = os.environ.get("ASAN_OPTIONS", "")
    os.environ["ASAN_OPTIONS"] = asan + ":handle_sigfpe=0"
    p = start(
        app,
        root / "ignored",
        preexec_fn=lambda: signal.signal(signal.SIGFPE, signal.SIG_IGN),
    )
    p.send_signal(signal.SIGFPE)
    out = p.communicate(timeout=60)[0].decode(errors="replace")
    os.environ["ASAN_OPTIONS"] = asan
    check(p.returncode == 0, "ignored: got exit code %d" % p.returncode, out)
    left = list((root / "ignored").glob("crash-*"))
    check(not left, "ignored: want no report, got %s" % left)


def main():
    app = sys.argv[1]
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        segv = ["Exception: 0xc0000005"] if WINDOWS else ["(SIGSEGV)", "(SIGBUS)"]
        abrt = ["Signal: SIGABRT"] if WINDOWS else ["(SIGABRT)"]
        if WINDOWS:
            segv_rc = [0xC0000005, 0xC0000005 - (1 << 32)]
            abrt_rc = [3]
        else:
            segv_rc = [-signal.SIGSEGV, -signal.SIGBUS]
            abrt_rc = [-signal.SIGABRT]
        crash(app, root, "segv", segv, "main", codes=segv_rc)
        crash(app, root, "abort", abrt, "main", codes=abrt_rc)
        crash(app, root, "assert", abrt, "main", codes=abrt_rc)
        crash(app, root, "thread", segv, "engine", codes=segv_rc)
        if not WINDOWS:
            crash(app, root, "overflow", segv, "main", codes=segv_rc)
            killed(app, root)
            ignored(app, root)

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

        # Without a folder there is no handler, but the app still runs.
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
