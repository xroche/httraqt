#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Copy the signed downloads for TAG into OUT, and write SHA256SUMS over them."""
import hashlib
import pathlib
import re
import shutil
import sys

ASSETS = [
    "HTTraQt-{}-macos-arm64.dmg",
    "HTTraQt-{}-windows-x64-setup.exe",
    "HTTraQt-{}-windows-x64.zip",
    "HTTraQt-{}-windows-arm64-setup.exe",
    "HTTraQt-{}-windows-arm64.zip",
]
VERSION = re.compile(r"[0-9](?:[A-Za-z0-9._-]*[A-Za-z0-9])?")


def find(artifacts, pattern, version):
    """Return the one file matching pattern, if it was built for this version."""
    found = sorted(artifacts.rglob(pattern.format("*")))
    if len(found) != 1:
        sys.exit(f"want one {pattern.format('*')}, found {[str(f) for f in found]}")
    prefix, suffix = pattern.split("{}")
    built = found[0].name.removeprefix(prefix).removesuffix(suffix)
    # A tag such as 3.53.0-rc1 ships Windows files built as 3.53.0.
    if version != built and not version.startswith(built + "-"):
        sys.exit(f"{found[0].name} was built as {built}, not for {version}")
    return found[0]


def main():
    if len(sys.argv) != 4:
        sys.exit(f"usage: {sys.argv[0]} TAG ARTIFACT_DIR OUT_DIR")
    tag, artifacts, out = (
        sys.argv[1],
        pathlib.Path(sys.argv[2]),
        pathlib.Path(sys.argv[3]),
    )
    version = tag.removeprefix("v")
    if not VERSION.fullmatch(version):
        sys.exit(f"{tag} is not a release tag")
    out.mkdir()
    sums = []
    for pattern in ASSETS:
        name = pattern.format(version)
        shutil.copyfile(find(artifacts, pattern, version), out / name)
        sums.append(
            f"{hashlib.sha256((out / name).read_bytes()).hexdigest()}  {name}\n"
        )
    (out / "SHA256SUMS").write_bytes("".join(sums).encode())
    print("".join(sums), end="")


if __name__ == "__main__":
    main()
