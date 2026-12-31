#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Run distribution/whatsnew.py on NEWS.md and on a non-ASCII file."""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "distribution" / "whatsnew.py"
NEWS = ROOT / "NEWS.md"


def run(*args):
    return subprocess.run(
        [sys.executable, "-I", str(SCRIPT), *map(str, args)],
        capture_output=True,
        text=True,
    )


def words(b):
    return b.decode("ascii").split()


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        out = tmp / "whatsnew.txt"
        r = run(NEWS, "-o", out, "--crlf")
        assert r.returncode == 0, r.stderr
        data = out.read_bytes()
        assert data.isascii()
        lines = data.split(b"\r\n")
        assert lines[-1] == b"", "the last line has no CRLF"
        assert b"\n" not in b"".join(lines), "a line ends with a bare LF"
        assert max(map(len, lines)) <= 78, "a line is longer than 78"
        # Wrapping moves only spaces, so every word of NEWS.md is kept in order.
        assert words(data) == words(NEWS.read_bytes())
        entries = [s for s in lines if s.startswith(b"+ ")]
        assert len(entries) == NEWS.read_bytes().count(b"\n+ ")
        prev = b""
        for s in lines:
            if prev.startswith((b"+ ", b"  ")) and s:
                assert s.startswith((b"+ ", b"  ")), f"no hanging indent: {s!r}"
            prev = s

        r = run(NEWS, "-o", out)
        assert r.returncode == 0, r.stderr
        assert b"\r" not in out.read_bytes()

        bad = tmp / "bad.md"
        bad.write_bytes(b"ok\n+ caf\xc3\xa9\n")
        r = run(bad, "-o", tmp / "bad.txt")
        assert r.returncode != 0 and "bad.md:2 is not ASCII" in r.stderr, r.stderr
        assert not (tmp / "bad.txt").exists()
    print("whatsnew_test: OK")


if __name__ == "__main__":
    main()
