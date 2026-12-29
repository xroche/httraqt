#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Mirror two linked local pages with the httrack command line.

Usage: smoke_httrack_cli.py [--plugin MODULE] HTTRACK WORKDIR
WORKDIR is emptied first. --plugin also loads the engine's liblog example
callback with -%W, and checks it ran.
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

    rc, out = run([args.httrack, "--version"], work)
    if rc != 0 or not out.startswith("HTTrack version "):
        sys.exit("FAIL: httrack --version exited %d:\n%s" % (rc, out))
    print(out.splitlines()[0])

    handler = functools.partial(
        http.server.SimpleHTTPRequestHandler, directory=str(site)
    )
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = "http://127.0.0.1:%d/" % server.server_address[1]

    def mirror(name, extra):
        out_dir = work / name
        rc, out = run([args.httrack, url, "-O", str(out_dir), "-q"] + extra, work)
        return rc, out, out_dir

    if args.plugin:
        # Control: a module that does not exist must stop the mirror.
        missing = str(work / "no-such-module.dylib")
        rc, out, _ = mirror("control", ["-%W", missing])
        if rc == 0 or "unable to load the module" not in out:
            sys.exit("FAIL: a missing module must fail, got %d:\n%s" % (rc, out))

    rc, out, out_dir = mirror("mirror", ["-%W", args.plugin] if args.plugin else [])
    if rc != 0:
        sys.exit("FAIL: httrack exited %d:\n%s" % (rc, out))
    for name in PAGES:
        if not list(out_dir.glob("127.0.0.1*/" + name)):
            sys.exit("FAIL: %s is not in the mirror:\n%s" % (name, out))
    if args.plugin and "* mirror start" not in out:
        sys.exit("FAIL: the module did not run:\n%s" % out)
    server.shutdown()
    print("httrack command line: all checks passed")


if __name__ == "__main__":
    main()
