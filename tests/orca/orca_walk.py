#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Walk HTTraQt with the keyboard under Orca and check what Orca says.

Run it inside dbus-run-session: orca_walk.py APP REPORT_DIR.
"""
import argparse
import builtins
import os
import re
import runpy
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SERVE = os.path.join(HERE, "..", "..", "tools", "screenshots", "serve.py")
DISPLAY = ":99"
SPEECH = re.compile(r"SPEECH OUTPUT: '(.*?)' \{", re.S)
LOCUS = re.compile(r"Changing locus of focus from .*? to (None|\[.*?\])\. Notify", re.S)
OBJECT = re.compile(r"\[([a-z ]+)(?:: '(.*)')?\]", re.S)
KEY_ECHO = {"tab", "space", "return", "escape", "down", "up", "left", "right"}
# Words Orca adds around a name: a control saying only these has no name.
STATES = re.compile(
    r"\b(not |un)?(selected|checked|pressed|expanded|collapsed|editable|unavailable)\b"
)
# Orca names the containers around a new focus first: that context is no name.
CONTEXT = re.compile(
    r"\b(panel|layered pane|page tab list|split pane|scroll pane|filler|frame|dialog)"
    r"\.?$"
)
# Controls a11ynames_test.cpp lists in nameGaps, as (role, name): reported, not failed.
NAME_GAPS = {("tree", "")}


def orca_shim(log):
    """Run Orca with a line-buffered debug file, so the walk can read it live.

    The file gets only INFO messages, because full logging slows Orca to seconds a key.
    """
    from orca import debug

    real_open = builtins.open

    def line_open(file, mode="r", *args, **kwargs):
        if file == log and "w" in mode:
            debug.debugLevel = debug.LEVEL_INFO
            return real_open(file, mode, buffering=1, encoding="utf-8")
        return real_open(file, mode, *args, **kwargs)

    builtins.open = line_open
    sys.argv = ["orca", "--replace", "--debug-file=" + log]
    runpy.run_path(shutil.which("orca"), run_name="__main__")


class OrcaLog:
    """Reads Orca's debug log as it grows, one whole line at a time."""

    def __init__(self, path):
        self.path = path
        self.pos = 0
        self.rest = ""

    def lines(self):
        try:
            with open(self.path, "rb") as f:
                f.seek(self.pos)
                data = f.read()
        except FileNotFoundError:
            return []
        self.pos += len(data)
        self.rest += data.decode("utf-8", "replace")
        *done, self.rest = self.rest.split("\n")
        return done


def spoken(text):
    return [s for s in SPEECH.findall(text) if s.lower() not in KEY_ECHO]


class Walk:
    def __init__(self, orca, report):
        self.orca = orca
        self.report = report
        self.failures = []
        self.page = "?"
        self.locus = ("none", "")
        self.quick = False

    def log(self, text):
        print(text, flush=True)
        self.report.write(text + "\n")
        self.report.flush()

    def fail(self, text):
        self.failures.append(f"{self.page}: {text}")
        self.log("  FAIL " + text)

    def xdo(self, *args):
        subprocess.run(["xdotool", *args], check=True)

    def track(self, text):
        """Follow the focus changes Orca logs in TEXT."""
        for locus in LOCUS.findall(text):
            m = OBJECT.fullmatch(locus)
            self.locus = (m.group(1), m.group(2) or "") if m else ("none", "")

    def listen(self, seconds):
        """Return what Orca says in the next SECONDS, when no key causes it."""
        text = ""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            text += "".join(line + "\n" for line in self.orca.lines())
            time.sleep(0.1)
        self.track(text)
        return spoken(text)

    def drain(self, quiet=2.0, limit=30.0):
        """Wait until Orca has written nothing for QUIET seconds."""
        text = ""
        start = last = time.monotonic()
        while time.monotonic() - start < limit:
            new = self.orca.lines()
            text += "".join(line + "\n" for line in new)
            if new:
                last = time.monotonic()
            elif time.monotonic() - last > quiet:
                break
            time.sleep(0.05)
        if "SPEECH: Not available" in text:
            raise RuntimeError("Orca has no speech server, so it can say nothing")
        self.track(text)

    def press(self, key, quiet=0.6, idle=4.0, busy_quiet=2.5, limit=20.0):
        """Press KEY, wait until Orca has handled what it caused, return its speech.

        Orca is done when its queue is empty for QUIET seconds after a focus event.
        A progress bar keeps the queue busy, so BUSY_QUIET after the focus also ends.
        With no event at all, IDLE seconds after the key end the wait.
        """
        self.drain(quiet=0.0, limit=0.0)
        self.xdo("key", key)
        text = ""
        released = busy = empty = False
        focus = None
        start = last = time.monotonic()
        while time.monotonic() - start < limit:
            now = time.monotonic()
            for line in self.orca.lines():
                text += line + "\n"
                if line.startswith("^^^^^ PROCESS ATSPI_KEY_RELEASED"):
                    released, last = True, now
                elif released and line.startswith("vvvvv PROCESS OBJECT EVENT"):
                    busy, empty = True, "(queue size: 0)" in line
                    if focus is None and "focus" in line:
                        focus = now
                elif released and line.startswith("^^^^^ PROCESS OBJECT EVENT"):
                    busy, last = False, now
            if focus is not None and now - focus > busy_quiet + quiet:
                if now - last > quiet or now - focus > limit / 2:
                    break
            if released and not busy:
                if (focus and empty and now - last > quiet) or now - last > idle:
                    break
            time.sleep(0.05)
        self.track(text)
        return spoken(text)

    def check(self, said):
        """Fail when Orca says nothing, or says the role of the focus with no name."""
        role, name = self.locus
        if not said:
            self.fail(f"silent focus stop on [{role}: {name!r}]")
            return
        mention = re.compile(r"\b" + re.escape(role) + r"\b")
        # The last line the role ends names the control: "Login: text.", not "Text off."
        at = 0
        for i, s in enumerate(said):
            for m in mention.finditer(s.lower()):
                tail = s.lower()[m.end():]  # fmt: skip
                if not re.search(r"\w", STATES.sub("", tail)):
                    at = i
        before = [s for s in said[:at] if not CONTEXT.search(s.lower().strip())]
        line = " ".join(before + [said[at]])
        rest = STATES.sub("", mention.sub("", line.lower()))
        if re.search(r"\w", rest):
            return
        if self.locus in NAME_GAPS:
            self.log(f"  NOTE known name gap: Orca says {line!r}")
            return
        self.fail(f"no name: Orca says {line!r} for [{role}: {name!r}]")

    def tab(self):
        """Tab once and check the new focus stop."""
        before = self.locus
        said = self.press("Tab")
        self.log(f"  [{self.locus[0]}: {self.locus[1]!r}] -> {' | '.join(said)}")
        if self.locus == before:
            self.fail(f"Tab did not move the focus from {before}")
        self.check(said)
        return said

    def cycle(self, page, until=None, limit=40):
        """Tab once round the page and check every focus stop.

        The round ends back at its first stop, or at a stop for which UNTIL is true.
        """
        self.page = page
        self.log(f"== {page}")
        first = None
        for _ in range(limit):
            self.tab()
            if until is not None and until(self.locus):
                return
            if first is None:
                first = self.locus
            elif self.locus == first:
                return
        self.fail("Tab never came back to the first stop")

    def tab_to(self, name, limit=40):
        """Tab until the focus is on NAME, as Orca records it or says it."""
        said = []
        for _ in range(limit):
            if self.locus[1] == name or any(s.startswith(name + " ") for s in said):
                return
            said = self.press("Tab")
        raise RuntimeError(f"{self.page}: no focus stop named {name!r}")

    def expect(self, said, pattern):
        """Fail unless Orca said something matching PATTERN."""
        if not any(re.search(pattern, s) for s in said):
            self.fail(f"expected {pattern!r}, Orca said {said!r}")


# (focus, what Orca said, is it named?) for --self-test.
SELF_TEST = [
    (("text", "Headers:"), ["Text unselected.", "Headers: text."], True),
    (
        ("text", "Base path:"),
        ["/tmp/w", "selected", "Base path: text.", "/tmp/w selected."],
        True,
    ),
    (
        ("radio button", "Adjust"),
        ["Adjust connection,\n then click", "selected radio button"],
        True,
    ),
    (("check box", "Images"), ["Images check box not checked.", "Add or remove"], True),
    (("combo box", "HTTP"), ["Proxy type: combo box.", "Choose"], True),
    (("tree", ""), ["tree."], True),  # a known name gap
    (("text", ""), ["On hold panel.", "text."], False),
    (("combo box", "Category:"), ["editable combo box."], False),
    (("radio button", ""), ["selected radio button"], False),
    (("push button", "Help"), [], False),
]


def self_test():
    walk = Walk(None, open(os.devnull, "w"))
    bad = 0
    for locus, said, named in SELF_TEST:
        walk.failures, walk.locus = [], locus
        walk.check(said)
        if (not walk.failures) != named:
            print(
                f"self-test: {locus} {said!r} should be",
                "named" if named else "refused",
            )
            bad += 1
    return 1 if bad else 0


def start(cmd, log):
    out = open(log, "w")
    return subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT)


def wait_for(what, ready, limit):
    end = time.monotonic() + limit
    while time.monotonic() < end:
        if ready():
            return
        time.sleep(0.2)
    raise RuntimeError(f"timed out waiting for {what}")


def run(args):
    os.makedirs(args.report, exist_ok=True)
    conf = os.path.join(os.environ["HOME"], ".config", "HTTrack")
    os.makedirs(conf, exist_ok=True)
    with open(os.path.join(conf, "HTTraQt.conf"), "w") as f:
        f.write("[General]\nLANGUAGE=English\n")
    os.environ.update(DISPLAY=DISPLAY, QT_LINUX_ACCESSIBILITY_ALWAYS_ON="1")

    def report(name):
        return os.path.join(args.report, name)

    procs = [
        start(["Xvfb", DISPLAY, "-screen", "0", "1280x1024x24"], report("xvfb.log"))
    ]
    try:
        time.sleep(1)
        procs.append(start(["openbox"], report("openbox.log")))
        bus = "/usr/libexec/at-spi-bus-launcher"
        procs.append(start([bus, "--launch-immediately"], report("atspi.log")))
        procs.append(
            start([sys.executable, "-I", SERVE, "8099", "3"], report("serve.log"))
        )
        orca_log = report("orca-debug.log")
        if os.path.exists(orca_log):
            os.remove(orca_log)  # a reader past its end would miss what Orca writes
        shim = [sys.executable, os.path.abspath(__file__), "--orca-shim", orca_log]
        procs.append(start(shim, report("orca.log")))
        orca = OrcaLog(orca_log)
        text = []
        wait_for(
            "Orca",
            lambda: text.extend(orca.lines())
            or "Screen reader on." in spoken("\n".join(text)),
            30,
        )
        procs.append(start([args.app], report("httraqt.log")))
        subprocess.run(
            [
                "xdotool",
                "search",
                "--sync",
                "--name",
                "HTTraQt",
                "windowactivate",
                "--sync",
            ]
        )
        with open(report("speech.txt"), "w") as out:
            walk = Walk(orca, out)
            walk.quick = args.quick
            walk.drain()
            return script(walk)
    finally:
        for p in reversed(procs):
            p.terminate()
        for p in procs:
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()


def script(w):
    w.cycle("start page")
    w.tab_to("Next")
    w.press("space")
    w.cycle("new project page")
    w.tab_to("Project name:")
    w.xdo("type", "orca-walk")
    w.tab_to("Next")
    w.press("space")

    w.cycle("options page")
    if w.quick:
        w.tab_to("Action:")
        w.log("  Down on Action: " + " | ".join(w.press("Down")))
        return w.failures
    w.tab_to("Action:")
    w.log("  Down on Action: " + " | ".join(w.press("Down")))
    w.tab_to("Web Addresses: (URL)")
    w.xdo("type", "http://127.0.0.1:8099/")
    w.tab_to("Modify options...")
    w.press("space")
    w.tab_to("Project options")
    said = w.press("Home")
    seen = set()
    while True:
        name = said[0].rstrip(".") if said else "first page"
        if name in seen:
            break
        seen.add(name)
        w.cycle(
            f"options: {name}", until=lambda locus: locus == ("list", "Project options")
        )
        said = w.press("Down")
        if not said:
            break
    w.press("Escape")

    w.tab_to("Next")
    w.press("space")
    w.cycle("confirm page")
    w.tab_to("Start")
    w.log("  Start: " + " | ".join(w.press("space")))
    w.cycle("progress page")
    w.page = "end of the mirror"
    w.tab_to("View log file", limit=60)
    w.cycle("final page")
    return w.failures


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--orca-shim":
        orca_shim(sys.argv[2])
        return 0
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app")
    parser.add_argument("report")
    parser.add_argument(
        "--quick", action="store_true", help="stop after the options page"
    )
    failures = run(parser.parse_args())
    for f in failures:
        print(f"::error::{f}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
