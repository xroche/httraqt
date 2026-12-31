# Contributing to HTTraQt

Bug reports and pull requests are welcome. Open a pull request against `master`. It merges by squash once the `ci gate` check is green.

- **Sign off each commit** with `git commit -s`. The sign-off states that you may send the change under the project's license ([Developer Certificate of Origin](https://developercertificate.org/)).
- **License.** The program is GPL version 3 only. The files Eduard Kalinowski wrote keep his GPL-3.0-only copyright header unchanged. A new file may carry <!-- REUSE-IgnoreStart -->`SPDX-License-Identifier: GPL-3.0-or-later`<!-- REUSE-IgnoreEnd -->.
- **Build out of source** against a current libhttrack, as [README.md](README.md) and `.github/workflows/build.yml` show. Add a test under `tests/` when you change behavior.
- **Style:** match the options in `astyle.sh` (K&R, 4 spaces) on the lines you touch. Do not run it, because it rewrites all of `sources/`.
- **Accessibility:** follow [ACCESSIBILITY.md](ACCESSIBILITY.md) for interface changes.
- **Release notes:** if users or packagers will notice your change, add a line to the top section of [NEWS.md](NEWS.md), in its "+ New:" or "+ Fixed:" form.
- **Engine bugs go to [HTTrack](https://github.com/xroche/httrack).**
- **Security problems:** follow [SECURITY.md](SECURITY.md), not a public issue.
