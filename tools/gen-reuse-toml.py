#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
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
    "public-domain": "LicenseRef-public-domain",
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


def rules(copyright_text):
    """Return (globs, SPDX license, copyright lines) for each Files paragraph."""
    out = []
    for para in paragraphs(copyright_text):
        if "Files" not in para:
            continue
        globs = [g for line in para["Files"] for g in line.split()]
        # REUSE.toml reads "?", "[" and "\" differently from DEP-5.
        odd = [g for g in globs if re.search(r"[?[\\]", g)]
        if odd or "License" not in para or "Copyright" not in para:
            sys.exit(f"COPYRIGHT: cannot convert the paragraph for {globs[0]}")
        license = SPDX_NAMES.get(para["License"][0], para["License"][0])
        out.append((globs, license, para["Copyright"]))
    return out


def toml_list(items):
    return "[" + ", ".join(json.dumps(i) for i in items) + "]"


def toml_lines(items):
    """Return a TOML array of ITEMS, sorted, one per line, so PRs rarely conflict."""
    return "[\n" + "".join(f"    {json.dumps(i)},\n" for i in sorted(items)) + "]"


def reuse_toml(file_rules):
    out = [
        "# Generated from COPYRIGHT by tools/gen-reuse-toml.py, so edit COPYRIGHT.",
        "version = 1",
    ]
    for globs, license, holders in file_rules:
        out += [
            "",
            "[[annotations]]",
            # A DEP-5 "*" also matches "/", as a REUSE.toml "**" does.
            "path = " + toml_lines([g.replace("*", "**") for g in globs]),
            "SPDX-FileCopyrightText = " + toml_list(holders),
            "SPDX-License-Identifier = " + json.dumps(license),
        ]
    return "\n".join(out) + "\n"


def header_license(path):
    """Return the SPDX expression a file's own header states, or None."""
    try:
        text = path.read_bytes().decode("utf-8", "replace")
    except OSError:
        return None
    # REUSE-IgnoreStart
    match = re.search(r"^\W*SPDX-License-Identifier:(.*)$", text, re.MULTILINE)
    # REUSE-IgnoreEnd
    if not match:
        return None
    expression = match.group(1).strip()
    for end in ("*/", "-->", "--!>"):
        expression = expression.removesuffix(end).rstrip()
    return expression


def stale_headers(root, file_rules):
    """Yield a message for each tracked file whose header disagrees with COPYRIGHT."""
    files = subprocess.run(
        ["git", "-C", str(root), "ls-files", "-z"],
        capture_output=True,
        check=True,
        text=True,
    ).stdout.split("\0")
    for name in filter(None, files):
        own = header_license(root / name)
        # In DEP-5, the last paragraph that matches wins.
        listed = [
            lic
            for globs, lic, _ in file_rules
            if any(fnmatchcase(name, g) for g in globs)
        ]
        if own and listed and own != listed[-1]:
            yield f"{name}: the header says {own}, COPYRIGHT says {listed[-1]}"


def main():
    root = pathlib.Path(
        sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).parents[1]
    )
    file_rules = rules((root / "COPYRIGHT").read_text(encoding="utf-8"))
    (root / "REUSE.toml").write_text(reuse_toml(file_rules), encoding="utf-8")
    # REUSE prefers a file's own header, so it cannot see a stale COPYRIGHT.
    stale = list(stale_headers(root, file_rules))
    for line in stale:
        print(line)
    sys.exit(1 if stale else 0)


if __name__ == "__main__":
    main()
