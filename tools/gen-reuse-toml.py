#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Xavier Roche <roche@httrack.com>
"""Write REUSE.toml from the Files paragraphs of COPYRIGHT.

Exit 1 when a file's SPDX header disagrees with COPYRIGHT.

Usage: python3 tools/gen-reuse-toml.py [SOURCE_TREE]   (default: this repository)
"""

import json
import pathlib
import re
import subprocess
import sys
from fnmatch import fnmatchcase

# REUSE takes SPDX identifiers, and a name SPDX lacks must be a LicenseRef.
SPDX_NAMES = {
    "Expat": "MIT",
    "verbatim-license-text": "LicenseRef-verbatim-license-text",
}


def paragraphs(text):
    """Yield each DEP-5 paragraph as a dict of field name to list of lines."""
    for block in text.split("\n\n"):
        fields, name = {}, None
        for line in block.splitlines():
            if line[:1] in (" ", "\t"):
                fields[name].append(line.strip())
            else:
                name, _, value = line.partition(":")
                fields[name] = [value.strip()] if value.strip() else []
        if fields:
            yield fields


def toml_list(items):
    return "[" + ", ".join(json.dumps(i) for i in items) + "]"


def header_licence(path):
    """Return the SPDX licence a file's own header states, or None."""
    try:
        head = path.read_bytes()[:4096].decode("utf-8", "replace")
    except OSError:
        return None
    # REUSE-IgnoreStart
    match = re.search(r"^\W*SPDX-License-Identifier: (\S+)", head, re.MULTILINE)
    # REUSE-IgnoreEnd
    return match.group(1) if match else None


def main():
    root = pathlib.Path(
        sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).parents[1]
    )
    out = [
        "# Generated from COPYRIGHT by tools/gen-reuse-toml.py, so edit COPYRIGHT.",
        "version = 1",
    ]
    rules = []
    for para in paragraphs((root / "COPYRIGHT").read_text(encoding="utf-8")):
        if "Files" not in para:
            continue
        globs = [p for line in para["Files"] for p in line.split()]
        licence = SPDX_NAMES.get(para["License"][0], para["License"][0])
        rules.append((globs, licence))
        out += [
            "",
            "[[annotations]]",
            # A DEP-5 "*" also matches "/", as a REUSE.toml "**" does.
            "path = " + toml_list([g.replace("*", "**") for g in globs]),
            "SPDX-FileCopyrightText = " + toml_list(para["Copyright"]),
            "SPDX-License-Identifier = " + json.dumps(licence),
        ]
    (root / "REUSE.toml").write_text("\n".join(out) + "\n", encoding="utf-8")

    # REUSE prefers a file's own header, so it cannot see a stale COPYRIGHT.
    files = subprocess.run(
        ["git", "-C", str(root), "ls-files", "-z"],
        capture_output=True,
        check=True,
        text=True,
    ).stdout.split("\0")
    stale = 0
    for name in filter(None, files):
        own = header_licence(root / name)
        # In DEP-5, the last paragraph that matches wins.
        listed = [
            lic for globs, lic in rules if any(fnmatchcase(name, g) for g in globs)
        ]
        if own and listed and own != listed[-1]:
            print(f"{name}: the header says {own}, COPYRIGHT says {listed[-1]}")
            stale += 1
    sys.exit(1 if stale else 0)


if __name__ == "__main__":
    main()
