# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche

"""Run a test under ThreadSanitizer and fail on a race between two accesses in our code.

A report with our code on one side only is left alone: there the other side runs inside
uninstrumented Qt, so TSan cannot see what orders the two (see httraqt's B-threading audit).
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile

OURS = re.compile(r"#\d+ .*?[ /](?:sources|tests)/\S+:\d+")
ACCESS = re.compile(r"^  (?:Previous |Atomic )*(?:[Rr]ead|[Ww]rite) of size", re.M)


def racing_reports(text):
    """Yield each report whose two access stacks both hold a frame of ours."""
    for report in text.split("WARNING: ThreadSanitizer:")[1:]:
        report = report.split("SUMMARY: ThreadSanitizer")[0]
        starts = [m.start() for m in ACCESS.finditer(report)]
        stacks = [report[a:].split("\n\n")[0] for a in starts]

        if len(stacks) >= 2 and all(OURS.search(s) for s in stacks[:2]):
            yield report


def main():
    command = sys.argv[sys.argv.index("--") + 1:]
    logs = tempfile.mkdtemp(prefix="tsan-check-")
    env = dict(os.environ)
    env["TSAN_OPTIONS"] = (env.get("TSAN_OPTIONS", "") + f" log_path={logs}/tsan").strip()
    env["QT_NO_GUI_THREADPOOL"] = "1"  # httraqt uses no thread pool, whose Qt handover TSan cannot see
    status = subprocess.run(command, env=env).returncode
    seen = 0
    bad = []

    for name in sorted(os.listdir(logs)):
        with open(os.path.join(logs, name), errors="replace") as f:
            text = f.read()

        seen += text.count("WARNING: ThreadSanitizer:")
        bad.extend(racing_reports(text))

    shutil.rmtree(logs)

    for report in bad:
        print("WARNING: ThreadSanitizer:" + report)

    print(f"tsan_check: {seen} reports, {len(bad)} with our code on both sides")

    if status != 0:
        return status

    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
