# HTTraQt

HTTraQt is a Qt desktop GUI for [HTTrack](https://www.httrack.com), the website copier. Eduard Kalinowski wrote it and published it on [SourceForge](https://sourceforge.net/projects/httraqt/).

This repository is the maintained continuation of his project. The SourceForge tree has had no commits since January 2023. We could not reach its author, so the HTTrack project now looks after it here. The full upstream history is kept. If Eduard wants the project back, we will hand it over.

## Download

Alpha builds for Windows on x64 and ARM64, and for macOS on Apple silicon, are on the [HTTrack download page](https://www.httrack.com/page/2/en/index.html). On Linux, build HTTraQt from source as shown below, because the distros still ship Eduard's 1.4.11.

## Supported systems

- Windows 10 and 11 on x64, and Windows 11 on ARM64. The downloads include Qt, and building on Windows needs Qt 6.8 or later. The browser login needs the Microsoft Edge WebView2 runtime, which Windows 11 includes.
- macOS 15 or later, on Apple silicon only.
- Linux with Qt 6.4 or later, for example Debian 13, Ubuntu 24.04 and current Fedora.

## Building

You need a C++17 compiler, CMake 3.18, pkg-config, Qt 6 (Widgets, Network, and DBus on Linux) and libhttrack built from [httrack master](https://github.com/xroche/httrack). No httrack release is recent enough yet, so `libhttrack-dev` from Debian or Ubuntu does not work.

```
PKG_CONFIG_PATH=<libhttrack prefix>/lib/pkgconfig cmake -S . -B build
cmake --build build
```

On macOS the build makes `build/HTTraQt.app`. To copy Qt and libhttrack into the app and pack it as `build/HTTraQt.dmg`, run `distribution/macos/make-app.sh build <libhttrack lib dir> <Qt translations dir>`. It also moves the debug info out of the app into `build/dSYM`, which turns the addresses in a crash report into source lines. This local build has no Apple developer signature, so macOS asks you to confirm the first time you open it. The DMG that the Release workflow builds from a tag is signed and notarized. The app also carries the `httrack` command line, at `HTTraQt.app/Contents/MacOS/httrack`.

On Windows, build libhttrack with MSVC as httrack's `src/libhttrack.vcxproj` does, and stage it as the Windows job in `.github/workflows/build.yml` shows. Then `distribution/windows/make-package.ps1 <build dir> <libhttrack prefix> <WhttBrowserLogin.dll>` makes a zip and an Inno Setup installer for the architecture of the build, x64 or ARM64. CI builds `WhttBrowserLogin.dll` from [httrack-windows](https://github.com/xroche/httrack-windows) at the commit in `distribution/httrack-windows.sha`. A local build has no signature, so Windows SmartScreen warns the first time you run it. `release.yml` signs the release builds.

The "Log in with a browser" button uses Qt WebEngine (`qt6-webengine-dev` on Debian and Ubuntu, `qtwebengine` in Homebrew). On Windows, it first uses WinHTTrack's `WhttBrowserLogin.dll`, which needs the Microsoft Edge WebView2 runtime. Without that runtime, the button uses Qt WebEngine, if the build has it. On macOS, the app that `make-app.sh` packs uses WKWebView first. A build without Qt WebEngine, or with `-DHTTRAQT_LOGIN_BROWSER=OFF`, has the button only on Windows and in the macOS app that `make-app.sh` packs. Google sign-in does not work, because Google refuses embedded browsers.

The Windows downloads, x64 and ARM64, have no Qt WebEngine. So they can log in only where the WebView2 runtime is installed. Windows 11 includes it, but Windows 10 may not.

To build a Debian package, use the `debian/` folder. [PACKAGING.md](PACKAGING.md) explains how to package HTTraQt for other distros. [NEWS.md](NEWS.md) lists the changes since 1.4.11. [README](README) keeps Eduard's version history, and its build steps are out of date.

## Help pages and languages

HTTraQt uses the help pages and the language catalogs that httrack installs. On Debian and Ubuntu, the help pages are in the `httrack-doc` package and the catalogs are in `webhttrack-common`. The next httrack package moves the catalogs to `httrack-lang`. The build finds them through `libhttrack.pc`. To use other folders, pass `-DHTTRAQT_HTMLDIR=<dir>` or `-DHTTRAQT_LANGDIR=<dir>` to CMake. Without the help pages, Help opens the pages on www.httrack.com. Without the catalogs, HTTraQt is in English only.

## Accessibility

HTTraQt works from the keyboard alone:

- Tab and Shift+Tab move through each page and dialog.
- Menus, buttons, check boxes and labelled fields have Alt letters, in every language, except on macOS.
- F6 and Shift+F6 move between the project tree and the wizard page.
- F1 opens the help page for the current step or dialog.
- Esc closes a dialog, and during a mirror it asks whether to stop it.

Screen readers read a name for every control. HTTraQt built with Qt 6.8 or later also has screen readers announce a pause, an error or the end of a mirror. HTTraQt uses the system's theme and font size. It only darkens faint placeholder text, links and focus rings.

CI checks these points on each change:

- Tab reaches every control, and every control has a name.
- Every button, check box and labelled field has its own Alt letter.
- Text and focus rings have enough contrast on the Fusion style in light and dark themes, and no control is squeezed below 24 pixels.
- The Orca screen reader walks the wizard on Linux.

Nobody has tried NVDA, Narrator or VoiceOver yet. [ACCESSIBILITY.md](ACCESSIBILITY.md) gives the rules that every change follows. Please report accessibility problems as issues.

## Reporting bugs

Open an issue in this repository. A bug in the crawl itself, rather than in the GUI, belongs to [HTTrack](https://github.com/xroche/httrack/issues).

## License

GPL version 3 only, see [LICENSE](LICENSE). The files Eduard Kalinowski wrote keep his copyright notices. [COPYRIGHT](COPYRIGHT) gives the copyright holders and licences in the Debian machine-readable format.
