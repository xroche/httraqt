# HTTraQt

HTTraQt is a Qt desktop GUI for [HTTrack](https://www.httrack.com), the website copier. Eduard Kalinowski wrote it and published it on [SourceForge](https://sourceforge.net/projects/httraqt/).

This repository is the maintained continuation of his project. The SourceForge tree has had no commits since January 2023. We could not reach its author, so the HTTrack project now looks after it here. The full upstream history is kept. If Eduard wants the project back, we will hand it over.

## Building

You need a C++17 compiler, CMake, Qt 6 (Widgets) and libhttrack built from [httrack master](https://github.com/xroche/httrack). No httrack release is recent enough yet, so `libhttrack-dev` from Debian or Ubuntu does not work.

```
cmake -S . -B build
cmake --build build
```

On macOS the build makes `build/HTTraQt.app`. To copy Qt and libhttrack into the app and pack it as `build/HTTraQt.dmg`, run `distribution/macos/make-app.sh build <libhttrack lib dir>`. The app has no Apple developer signature, so macOS asks you to confirm the first time you open it.

On Windows, build libhttrack with MSVC as httrack's `src/libhttrack.vcxproj` does, and stage it as the Windows job in `.github/workflows/build.yml` shows. Then `distribution/windows/make-package.ps1 <build dir> <libhttrack prefix>` makes a zip and an Inno Setup installer. A local build has no signature, so Windows SmartScreen warns the first time you run it. The release builds of `.github/workflows/windows-release.yml` are signed.

The "Log in with a browser" button needs Qt WebEngine (`qt6-webengine-dev` on Debian and Ubuntu, `qtwebengine` in Homebrew). Without it, or with `-DHTTRAQT_LOGIN_BROWSER=OFF`, the build has no button. Google sign-in does not work in that browser, because Google refuses embedded browsers.

The older notes in [README](README) still describe the packaging targets.

## Reporting bugs

Open an issue in this repository. A bug in the crawl itself, rather than in the GUI, belongs to [HTTrack](https://github.com/xroche/httrack/issues).

## License

GPL version 3 only, see [LICENSE](LICENSE). The files Eduard Kalinowski wrote keep his copyright notices. [COPYRIGHT](COPYRIGHT) gives the copyright holders and licences in the Debian machine-readable format.
