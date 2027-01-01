#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Run distribution/whatsnew.py on a fixture, on NEWS.md and on a non-ASCII file."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "distribution" / "whatsnew.py"
NEWS = ROOT / "NEWS.md"

WORD = "abcdefghi"
FIXTURE_IN = [
    "Title",
    "",
    "x" * 80,
    "",
    "+ " + " ".join([WORD] * 10),
    "a" * 70 + " bbbb-cccc",
    "One. Two.",
]
# Long words stay whole, entries continue after two spaces, and hyphens never break.
FIXTURE_OUT = [
    "Title",
    "",
    "x" * 80,
    "",
    "+ " + " ".join([WORD] * 7),
    "  " + " ".join([WORD] * 3),
    "a" * 70,
    "bbbb-cccc",
    "One. Two.",
]


def run(*args):
    return subprocess.run(
        [sys.executable, "-I", str(SCRIPT), *map(str, args)],
        capture_output=True,
        text=True,
    )


def convert(tmp, text, *flags):
    src, out = tmp / "in.md", tmp / "out.txt"
    src.write_bytes(text.encode("ascii"))
    r = run(src, "-o", out, *flags)
    assert r.returncode == 0, r.stderr
    return out.read_bytes()


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        fixture = "\n".join(FIXTURE_IN) + "\n"
        want = "".join(s + "\n" for s in FIXTURE_OUT).encode("ascii")
        assert convert(tmp, fixture) == want
        assert convert(tmp, fixture, "--crlf") == want.replace(b"\n", b"\r\n")

        news = convert(tmp, NEWS.read_text(encoding="ascii"), "--crlf")
        lines = news.split(b"\r\n")
        assert lines[-1] == b"", "the last line has no CRLF"
        assert b"\n" not in b"".join(lines), "a line ends with a bare LF"
        assert max(map(len, lines)) <= 78, "a line is longer than 78"

        bad = tmp / "bad.md"
        bad.write_bytes(b"ok\n+ caf\xc3\xa9\n")
        r = run(bad, "-o", tmp / "bad.txt")
        assert r.returncode != 0 and "bad.md:2 is not ASCII" in r.stderr, r.stderr
        assert not (tmp / "bad.txt").exists()
    print("whatsnew_test: OK")


if __name__ == "__main__":
    main()
