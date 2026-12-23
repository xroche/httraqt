#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Write THIRD-PARTY-NOTICES.txt for a binary package of HTTraQt.

Each folder under --licenses is one component, and its files are copied as
they are. --qt-sbom reads the libraries Qt bundles from Qt's SPDX files.
License texts come from the SPDX license list and are cached in --spdx-cache.
"""
import argparse
import json
import pathlib
import re
import sys
import urllib.request

SPDX_URL = "https://raw.githubusercontent.com/spdx/license-list-data/v3.29.0/text/"

# Components that ship no license file of their own in the build.
EXTRAS = {
    "chromium": (
        "Qt WebEngine (Chromium)",
        "Copyright 2015 The Chromium Authors",
        "BSD-3-Clause",
        "Qt WebEngine contains Chromium and the libraries Chromium bundles. "
        "Their licenses are listed at "
        "https://doc.qt.io/qt-6/qtwebengine-licensing.html",
    ),
    "mesa": (
        "Mesa llvmpipe (opengl32sw.dll)",
        "Copyright (C) 1999-2007 Brian Paul and the Mesa authors",
        "MIT AND Apache-2.0 WITH LLVM-exception",
        "Qt builds it from Mesa and LLVM: https://gitlab.freedesktop.org/mesa/mesa",
    ),
    "msvc": (
        "Microsoft Visual C++ runtime and D3Dcompiler_47.dll",
        "Copyright (C) Microsoft Corporation",
        None,
        "Redistributed under the Microsoft Visual Studio license terms.",
    ),
}


def license_ids(expr):
    """Return the license and exception ids an SPDX expression names."""
    return [t for t in re.findall(r"[A-Za-z0-9.+-]+", expr) if t not in ("AND", "OR", "WITH")]


def qt_attributions(sbom_dir):
    """Return Qt's bundled libraries, one per attribution id, and the LicenseRef texts."""
    found, refs = {}, {}
    version = None
    for path in sorted(sbom_dir.glob("*.spdx.json")):
        doc = json.loads(path.read_text(encoding="utf-8"))
        for ref in doc.get("hasExtractedLicensingInfos", []):
            refs[ref["licenseId"]] = ref["extractedText"]
        for p in doc["packages"]:
            if p["name"] == "Core":
                version = p.get("versionInfo")
            comment = p.get("comment", "")
            if "qt_attribution.json" not in comment:
                continue
            fields = dict(re.findall(r"^\s*(Id|Name): (.*)$", comment, re.M))
            found.setdefault(
                fields["Id"],
                (
                    fields.get("Name", fields["Id"]),
                    p.get("versionInfo", ""),
                    p.get("copyrightText", "NOASSERTION"),
                    p.get("licenseConcluded", "NOASSERTION"),
                ),
            )
    if not found or version is None:
        sys.exit(f"no Qt Core or attributions in {sbom_dir}")
    return version, found, refs


def license_text(lid, refs, cache):
    if lid in refs:
        return refs[lid]
    path = cache / f"{lid}.txt"
    if not path.exists():
        cache.mkdir(parents=True, exist_ok=True)
        try:
            with urllib.request.urlopen(SPDX_URL + f"{lid}.txt", timeout=60) as r:
                path.write_bytes(r.read())
        except OSError as e:
            sys.exit(f"cannot fetch the {lid} license text: {e}")
    return path.read_text(encoding="utf-8")


def section(title):
    return f"\n\n{'=' * 78}\n{title}\n{'=' * 78}\n\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--licenses", type=pathlib.Path, required=True)
    ap.add_argument("--qt-sbom", type=pathlib.Path, required=True)
    ap.add_argument("--extra", action="append", default=[], choices=sorted(EXTRAS))
    ap.add_argument("--spdx-cache", type=pathlib.Path, required=True)
    ap.add_argument("-o", "--output", type=pathlib.Path, required=True)
    args = ap.parse_args()

    out = [
        "HTTraQt third-party notices\n\n"
        "HTTraQt is distributed under the GNU General Public License version 3,\n"
        "whose text is in LICENSE.txt. This package also contains the components\n"
        "below, under their own licenses. The full license texts are at the end.\n"
    ]
    needed, refs = set(), {}

    components = sorted(d for d in args.licenses.iterdir() if d.is_dir())
    if not components:
        sys.exit(f"no component folders in {args.licenses}")
    for comp in components:
        out.append(section(comp.name))
        for f in sorted(comp.iterdir(), key=lambda f: (not f.name.startswith("NOTICE"), f.name)):
            out.append(f.read_text(encoding="utf-8", errors="replace").rstrip() + "\n\n")

    version, attributions, refs = qt_attributions(args.qt_sbom)
    out.append(section(f"Qt {version}"))
    out.append(
        "Copyright (C) The Qt Company Ltd. and other contributors.\n"
        "HTTraQt uses Qt under the GNU Lesser General Public License version 3\n"
        "(LGPL-3.0-only). You can replace the Qt DLLs with your own build. The\n"
        f"source is at https://download.qt.io/archive/qt/{version.rsplit('.', 1)[0]}/{version}/\n\n"
        "Qt contains the libraries below.\n"
    )
    needed.add("LGPL-3.0-only")
    for name, ver, copyright, lic in sorted(attributions.values(), key=lambda a: a[0].lower()):
        ver = "" if ver in ("", "unknown") else " " + ver
        out.append(f"\n--- {name}{ver}\nLicense: {lic}\n{copyright.strip()}\n")
        needed.update(license_ids(lic))

    for key in args.extra:
        name, copyright, lic, note = EXTRAS[key]
        out.append(section(name))
        out.append(copyright + "\n")
        if lic:
            out.append(f"License: {lic}\n")
            needed.update(license_ids(lic))
        out.append(note + "\n")

    needed -= {"NOASSERTION", "NONE", "LicenseRef-Qt-Commercial"}
    for lid in sorted(needed):
        out.append(section(f"License text: {lid}"))
        out.append(license_text(lid, refs, args.spdx_cache).rstrip() + "\n")

    args.output.write_text("".join(out), encoding="utf-8", newline="\r\n")
    print(
        f"{args.output}: {len(components)} components, {len(attributions)} Qt attributions, "
        f"{len(needed)} license texts"
    )


if __name__ == "__main__":
    main()
