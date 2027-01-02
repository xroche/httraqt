#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Copy the signed downloads into OUT with their release names, and write SHA256SUMS."""
import hashlib
import pathlib
import re
import shutil
import sys

# Each download, as the build names it, and as the GitHub Release names it.
ASSETS = [
    ("HTTraQt-{}-macos-arm64.dmg", "HTTraQt-{}-macos-arm64.dmg"),
    ("HTTraQt-{}-windows-x64-setup.exe", "HTTraQt-{}-windows-x64-setup.exe"),
    ("HTTraQt-{}-windows-arm64-setup.exe", "HTTraQt-{}-windows-arm64-setup.exe"),
]
VERSION = re.compile(r"[0-9][A-Za-z0-9._-]*")


def find(artifacts, pattern, version):
    """Return the one file matching pattern, if it was built for this version."""
    found = sorted(artifacts.rglob(pattern.format("*")))
    if len(found) != 1:
        sys.exit(f"want one {pattern.format('*')}, found {[str(f) for f in found]}")
    prefix, suffix = pattern.split("{}")
    built = found[0].name.removeprefix(prefix).removesuffix(suffix)
    # A tag such as 3.53.0-rc1 ships installers built as 3.53.0.
    if version != built and not version.startswith(built + "-"):
        sys.exit(f"{found[0].name} was built as {built}, not for {version}")
    return found[0]


def main():
    if len(sys.argv) != 4:
        sys.exit(f"usage: {sys.argv[0]} VERSION ARTIFACT_DIR OUT_DIR")
    version, artifacts, out = (
        sys.argv[1],
        pathlib.Path(sys.argv[2]),
        pathlib.Path(sys.argv[3]),
    )
    if not VERSION.fullmatch(version):
        sys.exit(f"{version} is not a release version")
    out.mkdir()
    sums = []
    for built, published in ASSETS:
        name = published.format(version)
        shutil.copyfile(find(artifacts, built, version), out / name)
        sums.append(
            f"{hashlib.sha256((out / name).read_bytes()).hexdigest()}  {name}\n"
        )
    (out / "SHA256SUMS").write_text("".join(sums))
    print("".join(sums), end="")


if __name__ == "__main__":
    main()
