#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Serve a small linked site slowly, for the progress page: serve.py PORT [DELAY]."""
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

N = 30
DELAY = 1.0


def page(i):
    item = '<li><a href="/page{0}.html">Page {0}</a></li>'
    links = "".join(item.format(j) for j in range(N) if j != i)
    return (
        "<!doctype html><html><head>"
        f"<title>Demo page {i}</title></head>"
        f"<body><h1>Demo page {i}</h1>"
        "<p>Sample content for the mirror demo.</p>"
        f"<ul>{links}</ul></body></html>"
    ).encode()


class DemoHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        time.sleep(DELAY)
        if self.path == "/":
            i = 0
        elif self.path[5:-5].isdigit() and self.path.startswith("/page"):
            i = int(self.path[5:-5])
        else:
            self.send_error(404)
            return
        body = page(i)
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


if __name__ == "__main__":
    port = int(sys.argv[1])
    if len(sys.argv) > 2:
        DELAY = float(sys.argv[2])
    print(f"serving {N} pages on :{port}", flush=True)
    ThreadingHTTPServer(("0.0.0.0", port), DemoHandler).serve_forever()
