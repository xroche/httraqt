#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Check httrack --version, then mirror two linked local pages with httrack.

Usage: smoke_httrack_cli.py [--plugin MODULE] HTTRACK WORKDIR
WORKDIR is emptied first. --plugin loads MODULE with -%W, and checks that it
printed "* mirror start", as the engine's liblog example does.
"""
import argparse
import functools
import http.server
import pathlib
import shutil
import subprocess
import sys
import threading

PAGES = {
    "index.html": '<a href="a.html">a</a>',
    "a.html": "end",
}


def run(cmd, cwd):
    try:
        p = subprocess.run(
            cmd, cwd=cwd, capture_output=True, text=True, timeout=300, check=False
        )
    except subprocess.TimeoutExpired:
        sys.exit("FAIL: %s did not exit in 5 minutes" % cmd)
    return p.returncode, p.stdout + p.stderr


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--plugin")
    parser.add_argument("httrack")
    parser.add_argument("workdir")
    args = parser.parse_args()
    work = pathlib.Path(args.workdir).resolve()
    site = work / "site"
    shutil.rmtree(work, ignore_errors=True)
    site.mkdir(parents=True)
    for name, body in PAGES.items():
        (site / name).write_text("<html><body>" + body + "</body></html>")

    rc, log = run([args.httrack, "--version"], work)
    if rc != 0 or not log.startswith("HTTrack version "):
        sys.exit("FAIL: httrack --version exited %d:\n%s" % (rc, log))
    print(log.splitlines()[0])

    handler = functools.partial(
        http.server.SimpleHTTPRequestHandler, directory=str(site)
    )
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = "http://127.0.0.1:%d/" % server.server_address[1]

    dest = work / "mirror"
    extra = ["-%W", args.plugin] if args.plugin else []
    rc, log = run([args.httrack, url, "-O", str(dest), "-q"] + extra, work)
    if rc != 0:
        sys.exit("FAIL: httrack exited %d:\n%s" % (rc, log))
    for name in PAGES:
        if not list(dest.glob("127.0.0.1*/" + name)):
            sys.exit("FAIL: %s is not in the mirror:\n%s" % (name, log))
    if args.plugin and "* mirror start" not in log:
        sys.exit("FAIL: the module did not run:\n%s" % log)
    server.shutdown()
    print("httrack command line: all checks passed")


if __name__ == "__main__":
    main()
