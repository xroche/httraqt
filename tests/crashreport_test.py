#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Crash HTTraQt through HTTRAQT_CRASH_TEST and check the report it leaves.

Usage: crashreport_test.py APP
"""
import os
import pathlib
import re
import signal
import subprocess
import sys
import tempfile
import time

WINDOWS = sys.platform == "win32"
ASAN = False
START = (0, 0)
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


# A whole stack holds one of these frames, in Symbols: or on Windows in Stack:.
if WINDOWS:
    BASE_FRAMES = ["kernel32.dll"]  # compared in lower case
elif sys.platform == "darwin":
    BASE_FRAMES = ["dyld", "thread_start", "_pthread_start"]
else:
    BASE_FRAMES = [
        "__libc_start_main",
        "__libc_start_call_main",
        "start_thread",
        "clone",
    ]


def is_asan(app):
    with open(app, "rb") as f:
        return b"__asan_init" in f.read()


def start_offset(app):
    """Returns the range of _start, which every main-thread stack reaches on Linux."""
    nm = subprocess.run(["nm", "-S", app], capture_output=True, text=True, check=True)
    for line in nm.stdout.splitlines():
        fields = line.split()
        if fields[-1] == "_start" and len(fields) == 4:
            return int(fields[0], 16), int(fields[0], 16) + int(fields[1], 16)
    sys.exit("no _start in %s" % app)


def check_chained(kind, rc, codes, out):
    """ASan's handler runs only if ours passes the fault on, and then it exits 1."""
    if ASAN:
        check(
            rc == 1 and "AddressSanitizer" in out,
            "%s: the fault did not reach ASan (exit code %d)" % (kind, rc),
            out,
        )
    else:
        check(rc in codes, "%s: want exit code in %s, got %d" % (kind, codes, rc), out)


def crash(app, root, kind, signals, thread, codes, fault=True):
    rc, out = run(app, root / kind, kind)
    if fault:
        check_chained(kind, rc, codes, out)
    else:
        check(rc in codes, "%s: want exit code in %s, got %d" % (kind, codes, rc), out)
    report(root / kind, kind, signals, thread, kind != "overflow", out)
    reports = sorted((root / kind).glob("crash-*.txt"))
    if fault and not WINDOWS and reports:
        text = reports[0].read_text(errors="replace")
        check(
            re.search(r"\), code [1-9][0-9]*, address 0x", text) is not None,
            "%s: a fault has a positive code and an address" % kind,
            text,
        )


def reaches_base(names, thread):
    if not sys.platform.startswith("linux"):
        return any(b in f.lower() for f in names for b in BASE_FRAMES)
    if thread != "main":
        # glibc exports no name for its thread start, so its frame reads libc.so.6(+0x...).
        return bool(names) and "libc.so" in names[-1]
    last = re.search(r"httraqt\(\+0x([0-9a-f]+)\)", names[-1]) if names else None
    return last is not None and START[0] < int(last.group(1), 16) <= START[1]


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
    # A hang while listing modules or names must not lose the raw stack above them.
    check(
        sorted(sections, key=text.index) == ["Stack:\n", "Modules:\n", "Symbols:\n"]
        or WINDOWS,
        "%s: want Stack:, then Modules:, then Symbols:" % kind,
        text,
    )
    stack = text.split("Stack:\n", 1)[1].split("Modules:\n", 1)[0].splitlines()
    names = stack if WINDOWS else text.split("Symbols:\n", 1)[1].splitlines()
    check(len(stack) >= 3, "%s: the stack has under 3 frames" % kind, text)
    check(
        any("httraqt" in f.lower() for f in names),
        "%s: no stack frame in httraqt" % kind,
        text,
    )
    if whole_stack:
        check(
            reaches_base(names, thread),
            "%s: the stack does not reach its first frame" % kind,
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
        modules = text.split("Modules:\n", 1)[1].split("Symbols:\n", 1)[0]
        check("httraqt" in modules, "%s: the modules do not list httraqt" % kind, text)
        # The stack starts where the signal struck, below the handler's own frames.
        if kind == "abort":
            check("libc" in names[0], "abort: want the first frame in libc", text)
        if kind == "segv":
            # Left in, the handler's frames would come before glibc's unnamed trampoline.
            first = next((i for i, n in enumerate(names) if "libc.so" in n), len(names))
            check(
                0 < first and all("libc.so" in n for n in names[first:-1]),
                "segv: want httraqt frames, then only glibc's start frames",
                text,
            )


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
    check_chained("kill", p.returncode, [-signal.SIGSEGV], out)
    report(root / "kill", "kill", ["(SIGSEGV)"], "main")
    reports = sorted((root / "kill").glob("crash-*.txt"))
    if reports:
        text = reports[0].read_text(errors="replace")
        # macOS gives a sent SIGSEGV a fault's code and address.
        if sys.platform.startswith("linux"):
            check("address" not in text, "kill: a sent signal has no address", text)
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


def hung(app, root):
    """The alarm ends a hung handler, even with SIGALRM blocked and ignored."""

    def no_alarm():
        signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGALRM})
        signal.signal(signal.SIGALRM, signal.SIG_IGN)

    env = dict(os.environ)
    env.update(
        QT_QPA_PLATFORM="offscreen",
        HTTRAQT_CRASH_DIR=str(root / "hang"),
        HTTRAQT_CRASH_TEST="hang",
    )
    began = time.monotonic()
    p = subprocess.Popen(
        [app],
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        preexec_fn=no_alarm,
    )
    try:
        out = p.communicate(timeout=60)[0].decode(errors="replace")
    except subprocess.TimeoutExpired:
        p.kill()
        out = p.communicate()[0].decode(errors="replace")
    took = time.monotonic() - began
    # The alarm is 10 s.
    check(
        p.returncode == -signal.SIGALRM and took < 40,
        "hang: want death by SIGALRM within 40 s, got %d after %.0f s"
        % (p.returncode, took),
        out,
    )
    reports = sorted((root / "hang").glob("crash-*.txt"))
    text = reports[0].read_text(errors="replace") if reports else ""
    check(
        text.endswith("Symbols:\n") and "Stack:\n0x" in text,
        "hang: the report must keep its stack and stop at Symbols:",
        text,
    )


def main():
    global ASAN, START
    app = sys.argv[1]
    ASAN = is_asan(app)
    if sys.platform.startswith("linux"):
        START = start_offset(app)
    with tempfile.TemporaryDirectory() as tmp:
        root = pathlib.Path(tmp)
        segv = ["Exception: 0xc0000005"] if WINDOWS else ["(SIGSEGV)", "(SIGBUS)"]
        abrt = ["Signal: SIGABRT"] if WINDOWS else ["(SIGABRT)"]
        if WINDOWS:
            segv_rc = [0xC0000005, 0xC0000005 - (1 << 32)]
            # abort() fast-fails with 0xC0000409 unless its fault report is turned off.
            abrt_rc = [3, 0xC0000409, 0xC0000409 - (1 << 32)]
        else:
            segv_rc = [-signal.SIGSEGV, -signal.SIGBUS]
            abrt_rc = [-signal.SIGABRT]
        crash(app, root, "segv", segv, "main", codes=segv_rc)
        crash(app, root, "abort", abrt, "main", codes=abrt_rc, fault=False)
        crash(app, root, "assert", abrt, "main", codes=abrt_rc, fault=False)
        crash(app, root, "thread", segv, "engine", codes=segv_rc)
        if WINDOWS:
            overflow = ["Exception: 0xc00000fd"]
            overflow_rc = [0xC00000FD, 0xC00000FD - (1 << 32)]
            crash(app, root, "overflow", overflow, "main", codes=overflow_rc)
        else:
            crash(app, root, "overflow", segv, "main", codes=segv_rc)
            killed(app, root)
            ignored(app, root)
            hung(app, root)

        # A clean run writes no report, keeps 10, and marks the newest.
        clean = root / "clean"
        clean.mkdir()
        for day in range(1, 13):
            for ext in ("txt", "dmp"):
                (clean / ("crash-200001%02d-000000-1.%s" % (day, ext))).write_text("x")
        rc, out = run(app, clean)
        check(rc == 0, "a clean run must exit 0, got %d" % rc, out)
        check("quit hook in CrashDialog" in out, "the start must show the new report", out)
        left = sorted(p.name for p in clean.iterdir())
        want = sorted(
            ["shown"]
            + [
                "crash-200001%02d-000000-1.%s" % (d, e)
                for d in range(3, 13)
                for e in ("txt", "dmp")
            ]
        )
        check(left == want, "want the 10 newest reports, got %s" % left)
        shown = clean / "shown"
        check(
            shown.exists()
            and shown.read_text() == "crash-20000112-000000-1.txt",
            "the next start must mark the newest report shown",
        )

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
