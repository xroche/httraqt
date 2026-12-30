#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Run tools/gen-reuse-toml.py on throwaway git trees."""
import pathlib
import subprocess
import sys
import tempfile

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "tools" / "gen-reuse-toml.py"

# REUSE-IgnoreStart
TAG = "SPDX-License-Identifier:"
COPYRIGHT = """Files: *
Copyright: 2012 Old Author
License: GPL-3.0-only

Files: new/*.cpp
Copyright: 2026 New Author
License: Expat
"""


def run(files, copyright_text=COPYRIGHT):
    """Return (exit code, output, REUSE.toml) for a git tree holding these files."""
    with tempfile.TemporaryDirectory() as d:
        root = pathlib.Path(d)
        (root / "COPYRIGHT").write_text(copyright_text)
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)
        subprocess.run(["git", "init", "-q", d], check=True)
        subprocess.run(["git", "-C", d, "add", "-A"], check=True)
        r = subprocess.run(
            [sys.executable, "-I", str(SCRIPT), d], capture_output=True, text=True
        )
        toml = (root / "REUSE.toml").read_text() if r.returncode == 0 else ""
        return r.returncode, r.stdout + r.stderr, toml


def check(label, got, want):
    if got != want:
        sys.exit(f"{label}: got {got!r}, want {want!r}")


code, out, toml = run({"old.cpp": "int a;\n", "new/sub/b.cpp": f"// {TAG} MIT\n"})
check("matching headers pass", (code, out), (0, ""))
check("* becomes **", 'path = ["new/**.cpp"]' in toml, True)
check("Expat becomes MIT", 'SPDX-License-Identifier = "MIT"' in toml, True)

code, out, _ = run({"new/b.cpp": f"// {TAG} GPL-3.0-or-later\n"})
check("a header COPYRIGHT does not list fails", code, 1)
check("the message names the file", out.startswith("new/b.cpp: "), True)

code, _, _ = run({"old.cpp": f"/* {TAG} GPL-3.0-only OR MIT */\n"})
check("a compound expression is read whole", code, 1)

code, _, _ = run({"old.cpp": f"/* {TAG} GPL-3.0-only */\n"})
check("a comment end is not part of the expression", code, 0)

code, _, _ = run({"old.cpp": "x" * 5000 + f"\n// {TAG} MIT\n"})
check("a tag past the first 4 KB is seen", code, 1)

code, out, _ = run({}, COPYRIGHT.replace("new/*.cpp", "new/?.cpp"))
check("a ? glob is refused", (code, "cannot convert" in out), (1, True))
# REUSE-IgnoreEnd
