#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Xavier Roche
"""Delete the Qt and Chromium translations of languages HTTraQt has no catalog for.

A language is kept when an engine catalog in --lang names it in LANGUAGE_ISO,
with all its regional variants. English is always kept, because Chromium falls
back to en-US.pak when the system language has no file.
"""
import argparse
import pathlib
import re
import sys

# Chromium names Norwegian Bokmål nb, and the engine names it no.
ALIASES = {"no": "nb"}


def catalog_languages(lang_dir):
    """Return the languages of the engine catalogs, without their region."""
    langs = {"en"}
    for f in lang_dir.glob("*.txt"):
        lines = f.read_bytes().splitlines()
        for key, value in zip(lines, lines[1:]):
            if key.strip() == b"LANGUAGE_ISO":
                lang = value.strip().decode("ascii").split("_")[0].lower()
                langs.add(lang)
                langs.add(ALIASES.get(lang, lang))
                break
    return langs


def qm_language(name):
    """Return the language of qt_pt_BR.qm or qt_help_de.qm, or None."""
    parts = name[: -len(".qm")].split("_")[1:]
    for p in reversed(parts):
        if re.fullmatch(r"[a-z]{2,3}", p):
            return p
    return None


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--lang", required=True, type=pathlib.Path)
    p.add_argument("--pak", type=pathlib.Path)
    p.add_argument("--qm", type=pathlib.Path)
    args = p.parse_args()
    if not args.pak and not args.qm:
        p.error("give --pak, --qm or both")

    langs = catalog_languages(args.lang)
    # A wrong --lang would leave English alone and delete every other file.
    if len(langs) < 2:
        sys.exit(f"prune-locales.py: no catalog in {args.lang}")
    drop = []
    if args.pak:
        if not (args.pak / "en-US.pak").is_file():
            sys.exit(f"prune-locales.py: no en-US.pak in {args.pak}")
        for f in args.pak.glob("*.pak"):
            if f.stem.split("-")[0] not in langs:
                drop.append(f)
    if args.qm:
        if not args.qm.is_dir():
            sys.exit(f"prune-locales.py: no folder at {args.qm}")
        for f in args.qm.glob("*.qm"):
            lang = qm_language(f.name)
            if lang is not None and lang not in langs:
                drop.append(f)
    for f in drop:
        f.unlink()
    kept = sorted(f.stem for f in args.pak.glob("*.pak")) if args.pak else sorted(langs)
    print(f"prune-locales.py: deleted {len(drop)} files, kept {' '.join(kept)}")


if __name__ == "__main__":
    main()
