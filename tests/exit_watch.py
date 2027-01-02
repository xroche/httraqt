# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche

"""Run a test, and fail when it hangs after printing its last line.

Usage: exit_watch.py [--grace SECONDS] LAST_LINE_REGEX -- COMMAND...
Once a line matches LAST_LINE_REGEX, the test must exit within the grace period,
and its output must close too. A child still holding the output keeps ctest waiting.
"""

import os
import re
import signal
import subprocess
import sys
import threading


def main():
    args = sys.argv[1:]
    grace = 30.0

    if args[:1] == ["--grace"]:
        grace = float(args[1])
        args = args[2:]

    last_line = re.compile(args[0])
    start = args.index("--") + 1
    command = args[start:]
    # Its own session, so a hang can also kill the servers it started (POSIX only).
    posix = os.name == "posix"
    p = subprocess.Popen(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        start_new_session=posix,
    )
    seen = threading.Event()
    closed = threading.Event()

    def pump():
        for raw in p.stdout:
            # Copy bytes, because a Windows console cannot print every character.
            sys.stdout.buffer.write(raw)
            sys.stdout.flush()

            if last_line.search(raw.decode(errors="replace")):
                seen.set()

        closed.set()

    threading.Thread(target=pump, daemon=True).start()

    # The grace period starts at the last line.
    while p.poll() is None and not seen.wait(0.5):
        pass

    try:
        status = p.wait(timeout=grace)
    except subprocess.TimeoutExpired:
        if posix:
            os.killpg(p.pid, signal.SIGKILL)
        else:
            p.kill()

        print(f"exit_watch: the test did not exit {grace:g} s after its last line")
        return 1

    if not closed.wait(grace):
        print(f"exit_watch: the test exited, but a child held its output {grace:g} s")
        return 1

    # sys.exit cannot carry a signal or a Windows crash code, so name them.
    if status < 0:
        print(f"exit_watch: signal {-status} ended the test")
        return 1

    if status > 0x7FFFFFFF:
        print(f"exit_watch: the test ended with status {status:#x}")
        return 1

    return status


if __name__ == "__main__":
    sys.exit(main())
