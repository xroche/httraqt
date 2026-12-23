#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Write THIRD-PARTY-NOTICES.txt for a binary package of HTTraQt.

Each --notices file, such as the engine's own notices, is copied as it is.
--qt-sbom reads the libraries Qt bundles from Qt's SPDX files, and
fails when a module named by --qt-module has none. Without it, --qt-version
names Qt and a link lists its libraries. --extra and --component add a
component that ships no license file. License texts come from the SPDX
license list.
"""
import argparse
import collections
import json
import pathlib
import re
import sys
import urllib.request

SPDX_URL = "https://raw.githubusercontent.com/spdx/license-list-data/v3.29.0/text/"

Entry = collections.namedtuple("Entry", "name version copyright license note")

EXTRAS = {
    "chromium": Entry(
        "Qt WebEngine (Chromium)",
        "",
        "Copyright 2015 The Chromium Authors",
        "BSD-3-Clause",
        "Qt WebEngine contains Chromium and the libraries Chromium bundles.\n"
        "Their licenses are listed at "
        "https://doc.qt.io/qt-6/qtwebengine-licensing.html",
    ),
    "mesa": Entry(
        "Mesa llvmpipe (opengl32sw.dll)",
        "",
        "Copyright (C) 1999-2007 Brian Paul\n"
        "Copyright (c) 2013-2016 The Khronos Group Inc.\n"
        "Copyright (c) 2012 yohhoy",
        "MIT AND BSL-1.0",
        "See https://doc.qt.io/qt-6/qt-attribution-llvmpipe.html",
    ),
    "msvc": Entry(
        "Microsoft Visual C++ runtime and D3Dcompiler_47.dll",
        "",
        "Copyright (C) Microsoft Corporation",
        None,
        "Redistributed under the Visual Studio and Windows SDK license terms.",
    ),
}


def license_ids(expr):
    """Return the license and exception ids an SPDX expression names."""
    return [
        t
        for t in re.findall(r"[A-Za-z0-9.+-]+", expr)
        if t not in ("AND", "OR", "WITH")
    ]


def qt_attributions(sbom_dir, modules):
    """Return Qt's version, its bundled libraries by id, and the LicenseRef texts."""
    found, refs, packages = {}, {}, {}
    for path in sorted(sbom_dir.glob("*.spdx.json")):
        doc = json.loads(path.read_text(encoding="utf-8"))
        for ref in doc.get("hasExtractedLicensingInfos", []):
            refs[ref["licenseId"]] = ref["extractedText"]
        for p in doc["packages"]:
            packages[p["name"]] = p
            comment = p.get("comment", "")
            if "qt_attribution.json" not in comment:
                continue
            fields = dict(re.findall(r"^\s*(Id|Name): (.*)$", comment, re.M))
            version = p.get("versionInfo", "")
            found.setdefault(
                fields["Id"],
                Entry(
                    fields.get("Name", fields["Id"]),
                    "" if version == "unknown" else version,
                    p.get("copyrightText", "NOASSERTION").strip(),
                    p.get("licenseConcluded", "NOASSERTION"),
                    "",
                ),
            )
    missing = [m for m in ["Core", *modules] if m not in packages]
    if missing or not found:
        sys.exit(f"{sbom_dir} has no SBOM entry for Qt module(s) {' '.join(missing)}")
    return packages["Core"]["versionInfo"], found, refs


def license_text(lid, refs):
    if lid in refs:
        return refs[lid]
    try:
        with urllib.request.urlopen(f"{SPDX_URL}{lid}.txt", timeout=60) as r:
            return r.read().decode("utf-8").replace("\r\n", "\n")
    except OSError as e:
        sys.exit(f"cannot fetch the {lid} license text: {e}")


def section(title):
    return f"\n\n{'=' * 78}\n{title}\n{'=' * 78}\n\n"


def entry_text(e):
    text = f"{e.copyright}\n" if e.copyright else ""
    if e.license:
        text += f"License: {e.license}\n"
    if e.note:
        text += f"{e.note}\n"
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--notices", type=pathlib.Path, action="append", required=True)
    qt = ap.add_mutually_exclusive_group(required=True)
    qt.add_argument("--qt-sbom", type=pathlib.Path)
    qt.add_argument("--qt-version")
    ap.add_argument("--qt-module", action="append", default=[])
    ap.add_argument("--extra", action="append", default=[], choices=sorted(EXTRAS))
    ap.add_argument(
        "--component",
        nargs=3,
        action="append",
        default=[],
        metavar=("NAME", "VERSION", "SPDX"),
    )
    ap.add_argument("-o", "--output", type=pathlib.Path, required=True)
    args = ap.parse_args()

    out = [
        "HTTraQt third-party notices\n\n"
        "HTTraQt is distributed under the GNU General Public License version 3,\n"
        "whose text is in LICENSE.txt. This package also contains the components\n"
        "below, under their own licenses. The full license texts are at the end.\n"
    ]
    needed = set()

    for f in args.notices:
        out.append(
            "\n\n" + f.read_text(encoding="utf-8", errors="replace").rstrip() + "\n"
        )

    if args.qt_sbom:
        version, attributions, refs = qt_attributions(args.qt_sbom, args.qt_module)
    else:
        version, attributions, refs = args.qt_version, {}, {}
    series = version.rsplit(".", 1)[0]
    out.append(section(f"Qt {version}"))
    out.append(
        "Copyright (C) The Qt Company Ltd. and other contributors.\n"
        "HTTraQt uses Qt under the GNU Lesser General Public License version 3\n"
        "(LGPL-3.0-only). You can replace the Qt libraries with your own build. The\n"
        f"source is at https://download.qt.io/archive/qt/{series}/{version}/\n\n"
    )
    if attributions:
        out.append("Qt contains the libraries below.\n")
    else:
        out.append(
            "Qt contains libraries listed at\n"
            f"https://doc.qt.io/qt-{version.split('.')[0]}/licenses-used-in-qt.html\n"
        )
    needed.add("LGPL-3.0-only")
    for e in sorted(attributions.values(), key=lambda e: e.name.lower()):
        out.append(f"\n--- {e.name} {e.version}".rstrip() + "\n" + entry_text(e))
        needed.update(license_ids(e.license))

    for name, cversion, lic in args.component:
        out.append(
            section(f"{name} {cversion}")
            + entry_text(Entry(name, cversion, "", lic, ""))
        )
        needed.update(license_ids(lic))

    for key in args.extra:
        e = EXTRAS[key]
        out.append(section(e.name) + entry_text(e))
        if e.license:
            needed.update(license_ids(e.license))

    needed -= {"NOASSERTION", "NONE", "LicenseRef-Qt-Commercial"}
    for lid in sorted(needed):
        out.append(section(f"License text: {lid}"))
        out.append(license_text(lid, refs).rstrip() + "\n")

    # CRLF on Windows, LF elsewhere.
    args.output.write_text("".join(out), encoding="utf-8")
    print(
        f"{args.output}: {len(args.notices)} notices files, "
        f"{len(attributions)} Qt attributions, "
        f"{len(needed)} license texts"
    )


if __name__ == "__main__":
    main()
