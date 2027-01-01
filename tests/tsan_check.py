# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche

"""Run a test under ThreadSanitizer, and fail on a race between two accesses of ours.

A race with our code on one side only is ignored. Its other side is in uninstrumented
Qt, which hides the ordering from TSan.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

OURS = re.compile(r"#\d+ .*?[ /](?:sources|tests)/\S+:\d+")
FRAME = re.compile(r"^\s+#\d+ ", re.M)
ACCESS = re.compile(
    r"^  (?:[Pp]revious )?(?:[Aa]tomic )?(?:[Rr]ead|[Ww]rite) of size", re.M
)


def racing_reports(text):
    """Yield each report whose two access stacks are ours, or ours and unrestorable."""
    for report in text.split("WARNING: ThreadSanitizer:")[1:]:
        report = report.split("SUMMARY: ThreadSanitizer")[0]
        starts = [m.start() for m in ACCESS.finditer(report)]
        stacks = [report[a:].split("\n\n")[0] for a in starts][:2]

        if len(stacks) == 2 and all(
            OURS.search(s) or not FRAME.search(s) for s in stacks
        ):
            yield report


def main():
    start = sys.argv.index("--") + 1
    command = sys.argv[start:]
    logs = tempfile.mkdtemp(prefix="tsan-check-")
    env = dict(os.environ)
    # The test's exit status must not depend on whether Qt's own reports came first.
    options = env.get("TSAN_OPTIONS", "") + f" exitcode=0 log_path={logs}/tsan"
    env["TSAN_OPTIONS"] = options.strip()
    # Turn off QtGui's thread pool, because TSan cannot see how it orders accesses.
    env["QT_NO_GUI_THREADPOOL"] = "1"
    status = subprocess.run(command, env=env).returncode
    total = 0
    racing = []

    for name in sorted(os.listdir(logs)):
        with open(os.path.join(logs, name), errors="replace") as f:
            text = f.read()

        total += text.count("WARNING: ThreadSanitizer:")
        racing.extend(racing_reports(text))

    shutil.rmtree(logs)

    for report in racing:
        print("WARNING: ThreadSanitizer:" + report)

    print(f"tsan_check: {total} reports, {len(racing)} with our code on both sides")
    return 1 if racing else status


if __name__ == "__main__":
    sys.exit(main())
