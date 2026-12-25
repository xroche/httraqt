# Contributing to HTTraQt

Bug reports and pull requests are welcome. Open a pull request against `master`. It merges by squash once the `ci gate` check is green.

- **Sign off each commit** with `git commit -s`. The sign-off states that you may send the change under the project's license ([Developer Certificate of Origin](https://developercertificate.org/)).
- **License.** The program is GPL version 3 only. The files Eduard Kalinowski wrote keep his GPL-3.0-only copyright header unchanged. A new file may carry `SPDX-License-Identifier: GPL-3.0-or-later`.
- **Build out of source** against a current libhttrack, as [README.md](README.md) and `.github/workflows/build.yml` show. Add a test under `tests/` when you change behavior.
- **Style:** match the options in `astyle.sh` (K&R, 4 spaces) on the lines you touch. Do not run it, because it rewrites all of `sources/`.
- **Engine bugs go to [HTTrack](https://github.com/xroche/httrack).**
- **Release signing.** Tagged releases are signed with the maintainer's certificate. Code under `.github/`, `tools/simplysign-login.ps1` and `distribution/windows/` runs in that signing job, so changes there get a stricter review.
- **Security problems:** follow [SECURITY.md](SECURITY.md), not a public issue.
