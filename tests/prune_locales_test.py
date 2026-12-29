#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Run distribution/prune-locales.py on throwaway folders, with and without --pak."""
import pathlib
import subprocess
import sys
import tempfile

SCRIPT = (
    pathlib.Path(__file__).resolve().parent.parent / "distribution" / "prune-locales.py"
)


def make(root, paks):
    lang = root / "lang"
    lang.mkdir()
    (lang / "Francais.txt").write_bytes(b"LANGUAGE_NAME\nFrancais\nLANGUAGE_ISO\nfr\n")
    qm = root / "qm"
    qm.mkdir()
    for n in ("qt_fr.qm", "qt_ko.qm", "qtbase_en.qm"):
        (qm / n).touch()
    pak = root / "pak"
    pak.mkdir()
    for n in paks:
        (pak / n).touch()
    return lang, pak, qm


def run(*args):
    return subprocess.run(
        [sys.executable, "-I", str(SCRIPT), *map(str, args)],
        capture_output=True,
        text=True,
    )


def names(d):
    return sorted(f.name for f in d.iterdir())


def check(cond, what, p):
    if not cond:
        sys.exit(f"FAIL: {what}\n{p.stdout}{p.stderr}")


with tempfile.TemporaryDirectory() as t:
    lang, pak, qm = make(pathlib.Path(t), ["en-US.pak", "fr.pak", "ko.pak"])
    p = run("--lang", lang, "--pak", pak, "--qm", qm)
    check(p.returncode == 0, "--pak and --qm", p)
    check(names(pak) == ["en-US.pak", "fr.pak"], "kept paks", p)
    check(names(qm) == ["qt_fr.qm", "qtbase_en.qm"], "kept qm files", p)

# The ARM64 package has Qt translations but no WebEngine locales.
with tempfile.TemporaryDirectory() as t:
    lang, pak, qm = make(pathlib.Path(t), ["ko.pak"])
    p = run("--lang", lang, "--qm", qm)
    check(p.returncode == 0, "--qm alone", p)
    check(names(qm) == ["qt_fr.qm", "qtbase_en.qm"], "kept qm files without --pak", p)
    check(
        names(pak) == ["ko.pak"],
        "a folder not named on the command line was touched",
        p,
    )
    (qm / "qt_ko.qm").touch()
    p = run("--lang", lang, "--pak", pak, "--qm", qm)
    check(
        p.returncode != 0 and "no en-US.pak" in p.stderr,
        "a --pak folder without en-US.pak is refused",
        p,
    )
    check(names(pak) == ["ko.pak"], "a refused run deleted a .pak file", p)
    check("qt_ko.qm" in names(qm), "a refused run deleted a .qm file", p)
    p = run("--lang", lang)
    check(p.returncode != 0, "neither --pak nor --qm is refused", p)

print("prune_locales: ok")
