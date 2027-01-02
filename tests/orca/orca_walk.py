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
# Orca's state words are not part of a name.
STATES = re.compile(
    r"\b(not |un)?(selected|checked|pressed|expanded|collapsed|editable|unavailable)\b"
)
# Orca names the containers first, and they are not the control's name.
CONTEXT = re.compile(
    r"\b(panel|layered pane|page tab list|split pane|scroll pane|filler|frame|dialog)"
    r"\.?$"
)
# Unnamed roles that a11ynames_test.cpp excuses: reported, and failed once unused.
NAME_GAPS = set()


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
        self.gaps_met = set()
        self.said = []

    def log(self, text):
        print(text, flush=True)
        self.report.write(text + "\n")
        self.report.flush()

    def fail(self, text):
        self.failures.append(f"{self.page}: {text}")
        self.log("  FAIL " + text)

    def xdo(self, *args):
        subprocess.run(["xdotool", *args], check=True, timeout=60)

    def track(self, text):
        for locus in LOCUS.findall(text):
            m = OBJECT.fullmatch(locus)
            self.locus = (m.group(1), m.group(2) or "") if m else ("none", "")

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

        The wait ends when, with no event for QUIET seconds, the queue is empty after
        a focus event. It also ends after IDLE seconds with no event, and after
        BUSY_QUIET + QUIET seconds from the focus, because a progress bar keeps the
        queue busy.
        """
        # Speech from before the key belongs to the previous stop.
        self.track("\n".join(self.orca.lines()))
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
            waiting = released and not busy
            settled = waiting and focus is not None and empty and now - last > quiet
            idle_out = waiting and now - last > idle
            progress_bar = (
                focus is not None
                and now - focus > busy_quiet + quiet
                and (now - last > quiet or now - focus > limit / 2)
            )
            if settled or idle_out or progress_bar:
                break
            time.sleep(0.05)
        self.track(text)
        return spoken(text)

    def check(self, said):
        """Fail when Orca says nothing, or the focus has no name for Orca to say."""
        role, name = self.locus
        if not said:
            self.fail(f"silent focus stop on [{role}: {name!r}]")
            return
        said_line = " ".join(said)
        if not name:
            if role in NAME_GAPS:
                self.gaps_met.add(role)
                self.log(f"  NOTE known name gap: Orca says {said_line!r}")
            else:
                self.fail(f"no name: [{role}: ''] and Orca says {said_line!r}")
            return
        role_word = re.compile(r"\b" + re.escape(role) + r"\b")
        # The name ends at the last line ending in the role ("Login: text.").
        role_line = None
        for i, s in enumerate(said):
            for m in role_word.finditer(s.lower()):
                tail = s.lower()[m.end():]  # fmt: skip
                if not re.search(r"\w", STATES.sub("", tail)):
                    role_line = i
        last = len(said) if role_line is None else role_line
        before = [s for s in said[:last] if not CONTEXT.search(s.lower().strip())]
        line = " ".join(before + said[last:][:1])
        rest = STATES.sub("", role_word.sub("", line.lower()))
        if not re.search(r"\w", rest):
            self.fail(f"no name: Orca says {line!r} for [{role}: {name!r}]")

    def tab(self):
        """Tab once and check the new focus stop."""
        before = self.locus
        said = self.said = self.press("Tab")
        self.log(f"  [{self.locus[0]}: {self.locus[1]!r}] -> {' | '.join(said)}")
        if self.locus == before:
            self.fail(f"Tab did not move the focus from {before}")
        self.check(said)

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

    def tab_to(self, name, limit=40, seconds=None):
        """Tab until the focus is on NAME, as Orca records it or says it.

        With SECONDS, keep tabbing until that deadline in place of LIMIT presses.
        """
        said = []
        deadline = None if seconds is None else time.monotonic() + seconds
        tabs = 0
        while True:
            if self.locus[1] == name or any(s.startswith(name + " ") for s in said):
                return
            if tabs >= limit if deadline is None else time.monotonic() >= deadline:
                break
            said = self.press("Tab")
            tabs += 1
        raise RuntimeError(f"{self.page}: no focus stop named {name!r}")


# --self-test cases are (focus, speech, named).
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
    (("tree", ""), ["tree."], False),
    (("text", ""), ["On hold panel.", "text."], False),
    (("text", ""), ["/tmp/w", "text."], False),  # a value is no name
    (("push button", ""), ["Options frame.", "button."], False),
    (("push button", "Add"), ["Options frame."], False),
    (("combo box", "Category:"), ["editable combo box."], False),
    (("radio button", ""), ["selected radio button"], False),
    (("push button", "Help"), [], False),
]


# (focus, speech, options_list result) for the options page list.
OPTIONS_TEST = [
    (
        ("list", "Project options"),
        ["Project options.", "Proxy.", "List with 11 items."],
        ("Proxy", 11),
    ),
    (
        ("list item", "Proxy"),
        ["Project options List with 11 items", "Proxy."],
        ("Proxy", 11),
    ),
    (("list", "Project options"), ["List with 11 items."], (None, 11)),
    (("push button", "Proxy"), ["Project options List with 11 items"], None),
    (("list item", "Proxy"), ["Proxy."], None),
    (("list item", "a.txt"), ["Files List with 2 items", "a.txt."], None),
    (
        ("text", "Proxy address:"),
        ["layered pane 0 items", "Proxy address: text."],
        None,
    ),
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
    # The last Tab that reaches the stop counts.
    walk.locus = ("none", "")
    walk.press = lambda key: setattr(walk, "locus", ("push button", "Next")) or []
    try:
        walk.tab_to("Next", limit=1)
    except RuntimeError:
        print("self-test: tab_to misses a stop reached by its last Tab")
        bad += 1
    for locus, said, want in OPTIONS_TEST:
        if options_list(locus, said) != want:
            print(f"self-test: options_list{locus} should give {want}")
            bad += 1
    presses = []
    walk.press = lambda key: presses.append(key) or []
    try:
        walk.tab_to("Nowhere", limit=3)
    except RuntimeError:
        pass
    if len(presses) != 3:
        print(f"self-test: tab_to pressed Tab {len(presses)} times with limit 3")
        bad += 1
    return 1 if bad else 0


def start(cmd, log):
    out = open(log, "w")
    return subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT)


def activate(limit=60):
    """Activate the visible HTTraQt window, retrying for LIMIT seconds.

    On failure, raise with xdotool's last error and the visible windows.
    """
    cmd = ["xdotool", "search", "--onlyvisible", "--name", "HTTraQt"]
    cmd += ["windowactivate", "--sync"]
    end = time.monotonic() + limit
    error = ""
    while time.monotonic() < end:
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
        except subprocess.TimeoutExpired:
            error = "xdotool timed out"
        else:
            if r.returncode == 0:
                return
            error = r.stderr.strip()
        time.sleep(0.2)
    raise RuntimeError(
        f"cannot activate the HTTraQt window: {error or 'no visible window'}\n"
        f"Visible windows: {visible_windows()}"
    )


def visible_windows():
    """Return the id and name of every visible window, for a failure message."""
    search = ["xdotool", "search", "--onlyvisible", "--name", ""]
    try:
        ids = subprocess.run(search, capture_output=True, text=True, timeout=10)
        names = subprocess.run(
            search + ["getwindowname", "%@"], capture_output=True, text=True, timeout=10
        )
    except (subprocess.TimeoutExpired, OSError) as e:
        return f"cannot list them: {e}"
    pairs = zip(ids.stdout.split(), names.stdout.splitlines())
    return ", ".join(f"{w} {n!r}" for w, n in pairs) or "none"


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
            os.remove(orca_log)  # OrcaLog would skip the new log's start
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
        # Activation can fail right after the window maps.
        activate()
        with open(report("speech.txt"), "w") as out:
            walk = Walk(orca, out)
            walk.quick = args.quick
            walk.drain()
            script(walk)
            for role in NAME_GAPS - walk.gaps_met:
                walk.fail(f"no unnamed {role} met: remove it from NAME_GAPS")
            return walk.failures
    finally:
        for p in reversed(procs):
            p.terminate()
        for p in procs:
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()


def options_list(locus, said):
    """Return (page, items) when the focus is on the options page list, else None.

    Orca 46 focuses the list: "Project options." "Proxy." "List with 11 items."
    Orca 48 focuses the item: "Project options List with 11 items" "Proxy."
    """
    at = [i for i, s in enumerate(said) if re.search(r"\bList with \d+ items", s)]
    if not at:
        return None
    items = int(re.search(r"List with (\d+) items", said[at[0]]).group(1))
    if locus == ("list", "Project options"):
        return (said[at[0] - 1].rstrip(".") if at[0] else None), items
    if locus[0] == "list item" and said[at[0]].startswith("Project options "):
        return locus[1], items
    return None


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
    w.tab_to("Action:")
    w.log("  Down on Action: " + " | ".join(w.press("Down")))
    if w.quick:
        return
    w.tab_to("Web Addresses: (URL)")
    # A refused address opens the words box, which must read its message.
    w.xdo("type", "gopher://x")
    w.tab_to("Next")
    said = w.press("space")
    w.log("  Refused address: " + " | ".join(said))
    if "cannot copy this address" not in " ".join(said):
        w.fail("the words box opens without its message")
    w.cycle("words box")
    w.press("Escape")
    w.xdo("type", "http://127.0.0.1:8099/")
    w.tab_to("Modify options...")
    w.press("space")
    w.tab_to("Project options")
    said = w.press("Home")
    seen = set()
    while True:
        name = said[0].rstrip(".") if said else None
        if name in seen:
            w.fail(f"Down came back to the page {name}")
            break
        w.cycle(
            f"options: {name or 'first page'}",
            until=lambda locus: options_list(locus, w.said) is not None,
        )
        # Home says nothing, so take the first page's name from the list stop.
        page, items = options_list(w.locus, w.said) or (None, None)
        seen.add(name or page or "first page")
        said = w.press("Down")
        if not said:
            if items is None or len(seen) != items:
                w.fail(f"Down said nothing after {len(seen)} pages")
            break
    w.press("Escape")

    w.tab_to("Next")
    w.press("space")
    w.cycle("confirm page")
    w.tab_to("Start")
    w.log("  Start: " + " | ".join(w.press("space")))
    w.cycle("progress page")
    w.page = "end of the mirror"
    # The mirror takes about 30 pages at 3 s each, and a Tab returns sooner than that.
    w.tab_to("View log file", seconds=300)
    w.cycle("final page")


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
