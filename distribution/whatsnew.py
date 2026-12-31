#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Write NEWS.md as whatsnew.txt: ASCII, wrapped for Notepad and TextEdit."""
import argparse
import pathlib
import sys
import textwrap

WIDTH = 78


def convert(text):
    """Wrap text to WIDTH, and indent the continuation lines of each entry."""
    out = []
    for line in text.splitlines():
        indent = "  " if line.startswith("+ ") else ""
        out += textwrap.wrap(
            line,
            WIDTH,
            subsequent_indent=indent,
            break_long_words=False,
            break_on_hyphens=False,
        ) or [""]
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("news", type=pathlib.Path)
    p.add_argument("-o", "--output", type=pathlib.Path, required=True)
    # Notepad before Windows 10 1809 shows an LF-only file as one line.
    p.add_argument("--crlf", action="store_true")
    args = p.parse_args()
    data = args.news.read_bytes()
    for n, line in enumerate(data.splitlines(), 1):
        if not line.isascii():
            sys.exit(f"whatsnew.py: {args.news}:{n} is not ASCII")
    eol = "\r\n" if args.crlf else "\n"
    lines = convert(data.decode("ascii"))
    args.output.write_bytes("".join(s + eol for s in lines).encode("ascii"))


if __name__ == "__main__":
    main()
