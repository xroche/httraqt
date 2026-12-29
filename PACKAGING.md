# Packaging HTTraQt

This page lists what a distro needs to package HTTraQt without a patch.

## Version

HTTraQt takes the version number of the httrack release it needs. GUI-only fixes add a fourth number. The first release, 3.53.0, needs httrack 3.53, which is not released yet.

## Build dependencies

- CMake 3.18 or later, pkg-config, a C compiler and a C++17 compiler.
- Qt 6 with the Widgets, Network and Test modules, and DBus on Linux.
- libhttrack 3.53 or later, with its headers and `libhttrack.pc`. CMake finds it through pkg-config, so `PKG_CONFIG_PATH` selects the engine.
- Qt WebEngine (optional). It adds the "Log in with a browser" button.

## CMake options

- `HTTRAQT_LOGIN_BROWSER` is `ON` by default. The build leaves the button out when Qt WebEngine is missing. Set it to `OFF` so the build never uses Qt WebEngine. On Windows, `WhttBrowserLogin.dll` beside `httraqt.exe` gives the button without Qt WebEngine.
- `BUILD_TESTING` is `ON` by default. Set it to `OFF` to skip building the tests.
- `CMAKE_INSTALL_PREFIX` works as usual, and the install paths come from `GNUInstallDirs`.
- `HTTRAQT_HTMLDIR` and `HTTRAQT_LANGDIR` override the engine's folders that `libhttrack.pc` gives. Use `HTTRAQT_HTMLDIR` when your `docdir` contains the httrack version, because that path changes at every httrack update.

## What `cmake --install` installs

- `bin/httraqt`
- the icons, under `share/icons/hicolor`
- `share/applications/httraqt.desktop`
- `share/mime/packages/httraqt.xml`
- `share/metainfo/io.github.xroche.httraqt.metainfo.xml`
- `share/man/man1/httraqt.1`

The build does not install `LICENSE`. Install it with your distro's own macro.

## Runtime dependencies

HTTraQt uses the help pages (`html/`) and the language catalogs (`lang/`) that httrack installs. The build stores both paths in the binary. Without the catalogs, HTTraQt is in English only, so depend on them. Without the help pages, Help opens www.httrack.com, so a recommended dependency is enough. On Debian the catalogs are in `webhttrack-common` and the help pages are in `httrack-doc`. The next httrack package moves the catalogs to `httrack-lang`.

## Tests

Run `ctest` after the build. On Linux you do not need a display, because the GUI tests set `QT_QPA_PLATFORM=offscreen` themselves.

- `keepawake_gnome` and `keepawake_pm` need `dbus-run-session`. Without it, CMake leaves them out.
- The tests need the engine's `lang/` and `html/`. Many translation tests fail without `lang/`.
- `version_sync` needs `debian/`, and `selfhosted_routing` needs `.github/`. CMake leaves each out when its folder is missing.
- The loginflow and blsuite tests need httrack's `tests/browserlogin` source folder in `HTTRACK_BROWSERLOGIN_DIR`. Without it, the loginflow tests report as skipped and CMake leaves the blsuite tests out. They also need Python 3, and without it the blsuite tests fail. `smoke_mirror` needs Python 3 too.
- With WebEngine, the tests that start a browser carry the label `webengine`. `ctest -LE webengine` skips them.

## Checks

Run these on the installed files:

```
desktop-file-validate share/applications/httraqt.desktop
appstreamcli validate --no-net share/metainfo/io.github.xroche.httraqt.metainfo.xml
```

## Debian

The `debian/` folder in this tree builds the Debian package.
