#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Mirror three linked local pages with an HTTraQt binary, through HTTRAQT_SMOKE_MIRROR.

Usage: smoke_mirror.py [--require-resources] APP [WORKDIR]
WORKDIR is emptied first, and defaults to $HTTRAQT_TEST_DIR/smoke.
--require-resources also fails when the app finds no help pages or catalogs.
"""
import argparse
import functools
import http.server
import os
import pathlib
import shutil
import subprocess
import sys
import threading

PAGES = {
    "index.html": '<a href="a.html">a</a>',
    "a.html": '<a href="b.html">b</a>',
    "b.html": "end",
}


def run(app, env):
    try:
        p = subprocess.run([app], env=env, capture_output=True, text=True, timeout=360)
    except subprocess.TimeoutExpired:
        sys.exit("FAIL: the app did not exit in 6 minutes")
    return p.returncode, p.stdout + p.stderr


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--require-resources", action="store_true")
    parser.add_argument("app")
    parser.add_argument("workdir", nargs="?")
    args = parser.parse_args()
    work = pathlib.Path(
        args.workdir or os.environ["HTTRAQT_TEST_DIR"] + "/smoke"
    ).resolve()
    site, project = work / "site", work / "smoke"
    shutil.rmtree(work, ignore_errors=True)
    site.mkdir(parents=True)
    for name, body in PAGES.items():
        (site / name).write_text("<html><body>" + body + "</body></html>")

    handler = functools.partial(
        http.server.SimpleHTTPRequestHandler, directory=str(site)
    )
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = "http://127.0.0.1:%d/" % server.server_address[1]

    (project / "hts-cache").mkdir(parents=True, exist_ok=True)
    (project / "hts-cache" / "winprofile.ini").write_text("CurrentUrl=" + url + "\n")

    env = dict(os.environ)
    env["QT_FORCE_STDERR_LOGGING"] = "1"  # not to the debugger or os_log
    env["HTTRAQT_SMOKE_MIRROR"] = str(work / "missing")
    rc, out = run(args.app, env)
    if rc != 1 or "httraqt: smoke mirror failed: no project folder" not in out:
        sys.exit("FAIL: a missing project folder must exit 1, got %d:\n%s" % (rc, out))

    # A page Next cannot leave, a question box and a refused connection each exit 1.
    controls = {
        "noaddress": ("CurrentUrl=\n", "httraqt: smoke mirror failed: stuck on page 2"),
        "question": (
            "CurrentUrl=" + url + "\nWildCardFilters=-c7\n",
            "httraqt: smoke mirror failed: a box opened",
        ),
        "refused": (
            "CurrentUrl=http://127.0.0.1:1/\n",
            "httraqt: smoke mirror rolled back",
        ),
        "p,q": ("CurrentUrl=" + url + "\n", "httraqt: smoke mirror failed: a box opened"),
    }
    for name, (profile, want) in controls.items():
        (work / name / "hts-cache").mkdir(parents=True, exist_ok=True)
        (work / name / "hts-cache" / "winprofile.ini").write_text(profile)
        env["HTTRAQT_SMOKE_MIRROR"] = str(work / name)
        rc, out = run(args.app, env)
        if rc != 1 or want not in out:
            sys.exit(
                "FAIL: the %s project must exit 1 with %r, got %d:\n%s"
                % (name, want, rc, out)
            )

    env["HTTRAQT_SMOKE_MIRROR"] = str(project)
    rc, out = run(args.app, env)
    if rc != 0 or "httraqt: smoke mirror complete" not in out:
        sys.exit("FAIL: the mirror must complete and exit 0, got %d:\n%s" % (rc, out))

    for name in PAGES:
        if not list(project.glob("127.0.0.1*/" + name)):
            sys.exit("FAIL: %s is not in the mirror:\n%s" % (name, out))
    missing = [
        "MISSING: " + w
        for w in (
            "httraqt: no local help pages found",
            "httraqt: no language catalog found",
        )
        if args.require_resources and w in out
    ]
    if missing:
        sys.exit(
            "%s\nFAIL: the app found no help or catalog:\n%s"
            % ("\n".join(missing), out)
        )
    server.shutdown()
    print("smoke mirror: all checks passed")


if __name__ == "__main__":
    main()
