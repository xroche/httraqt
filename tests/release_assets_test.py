#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2027 Xavier Roche
"""Run tools/release-assets.py on fake downloads, and check only a tag publishes."""
import hashlib
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "tools" / "release-assets.py"
WORKFLOW = ROOT / ".github" / "workflows" / "release.yml"


def run(tag, files):
    """Return (exit code, stderr, {name: bytes} of OUT) for these downloads."""
    with tempfile.TemporaryDirectory() as d:
        tmp = pathlib.Path(d)
        for path in files:
            (tmp / "dl" / path).parent.mkdir(parents=True, exist_ok=True)
            (tmp / "dl" / path).write_bytes(path.encode())
        r = subprocess.run(
            [sys.executable, SCRIPT, tag, tmp / "dl", tmp / "out"],
            capture_output=True,
            text=True,
        )
        out = {p.name: p.read_bytes() for p in (tmp / "out").glob("*")}
        return r.returncode, r.stderr, out


def downloads(dmg, win):
    return [
        f"mac/HTTraQt-{dmg}-macos-arm64.dmg",
        "mac/httrack-engine.txt",
        f"x64/HTTraQt-{win}-windows-x64-setup.exe",
        f"x64/HTTraQt-{win}-windows-x64.zip",
        f"arm64/HTTraQt-{win}-windows-arm64-setup.exe",
        f"arm64/HTTraQt-{win}-windows-arm64.zip",
    ]


def check_publish(tag, version, dmg, win):
    code, err, out = run(tag, downloads(dmg, win))
    assert code == 0, err
    names = [
        f"HTTraQt-{version}-macos-arm64.dmg",
        f"HTTraQt-{version}-windows-x64-setup.exe",
        f"HTTraQt-{version}-windows-x64.zip",
        f"HTTraQt-{version}-windows-arm64-setup.exe",
        f"HTTraQt-{version}-windows-arm64.zip",
    ]
    assert sorted(out) == sorted(names + ["SHA256SUMS"]), sorted(out)
    want = "".join(f"{hashlib.sha256(out[n]).hexdigest()}  {n}\n" for n in names)
    assert out["SHA256SUMS"].decode() == want, out["SHA256SUMS"]
    assert out[names[1]] == f"x64/HTTraQt-{win}-windows-x64-setup.exe".encode()


def check_refused(tag, files, reason):
    code, err, out = run(tag, files)
    assert code != 0 and reason in err, (tag, err)
    assert "SHA256SUMS" not in out


def check_workflow():
    text = WORKFLOW.read_text()
    assert re.search(r"^permissions:\n  contents: read\n", text, re.M)
    job = re.search(r"^  publish:\n((?:    .*\n|\s*\n)+)", text, re.M)
    assert job, "no publish job"
    for line in [
        "    needs: [macos-sign, windows-sign, windows-install, macos-verify,"
        " windows-verify]\n",
        "    if: ${{ github.event_name == 'push' && github.ref_type == 'tag' }}\n",
        "    permissions:\n      contents: write\n    steps:\n",
        " --draft --verify-tag ",
    ]:
        assert line in job[1], line
    # No other job may write.
    rest = text.replace(job[1], "")
    assert not re.search(r": *write|write-all", rest), "another job can write"


def main():
    check_publish("3.53.0", "3.53.0", "3.53.0", "3.53.0")
    check_publish("v3.53.0", "3.53.0", "3.53.0", "3.53.0")
    # A release candidate tag names the DMG, but Windows files carry the CMake version.
    check_publish("3.53.0-rc1", "3.53.0-rc1", "3.53.0-rc1", "3.53.0")
    arm64_zip_missing = downloads("3.53.0", "3.53.0")[:-1]
    check_refused("3.53.0", arm64_zip_missing, "want one HTTraQt-*-windows-arm64.zip")
    unsigned_too = downloads("3.53.0", "3.53.0") + [
        "x64u/HTTraQt-3.53.0-windows-x64-setup.exe"
    ]
    check_refused("3.53.0", unsigned_too, "want one")
    check_refused("3.53.0", downloads("3.53.0", "3.52.9"), "was built as 3.52.9")
    check_refused("3.53.0", downloads("3.53.0", "3.53"), "was built as 3.53,")
    check_refused("3.53.0-", downloads("3.53.0", "3.53.0"), "is not a release tag")
    check_refused("vv3.53.0", downloads("3.53.0", "3.53.0"), "is not a release tag")
    check_workflow()
    print("release_assets_test: OK")


if __name__ == "__main__":
    main()
