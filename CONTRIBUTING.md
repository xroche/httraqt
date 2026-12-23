# Contributing to HTTraQt

Bug reports and pull requests are welcome. Open a pull request against `master`. It merges by squash once the `ci gate` check is green.

- **Sign off each commit** with `git commit -s`. The sign-off states that you may send the change under the project's license ([Developer Certificate of Origin](https://developercertificate.org/)).
- **License.** The program is GPL version 3 only. The files Eduard Kalinowski wrote keep his GPL-3.0-only copyright header: do not change it. A new file may carry `SPDX-License-Identifier: GPL-3.0-or-later`.
- **Build out of source** against a current libhttrack, as [README.md](README.md) and `.github/workflows/build.yml` show. Add a test under `tests/` when you change behavior.
- **Format only the lines you touch** with `astyle.sh`. Do not reformat whole files.
- **Engine bugs go to [HTTrack](https://github.com/xroche/httrack).** A change that needs a new libhttrack API lands here first, then in HTTrack.
- **Security problems:** report them privately through this repository's Security tab, not in a public issue.
