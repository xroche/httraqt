# HTTraQt release history

This file lists what users and packagers see change. httrack's `NEWS` covers the engine.

## Unreleased

This is the first release of the maintained fork, after Eduard Kalinowski's 1.4.11 (January 2023). It now works like WinHTTrack and uses WinHTTrack's project files.

### Before you upgrade from 1.4.11

- The first start copies the "KarboSoft" settings to "HTTrack".
- Projects use WinHTTrack's key names, so 1.4.11 loses the proxy port and debug setting of a project saved here.
- The "PC off when finished" box, which did nothing, is gone.
- During a mirror, Exit in the tray menu stops the mirror, not the program.

### Copy a site that needs a login

"Log in with a browser..." on the address page opens the site in a browser window, and the mirror uses your login.

- A mirror that reaches a login page pauses and asks you to log in again.
- "Clear login" removes the cookies of the login.
- Sign-in popups work, but Google refuses embedded sign-in.
- HTTraQt warns when the login ended on another host.
- Windows uses Edge WebView2, otherwise Qt WebEngine, which keeps the profile in memory only. Windows ARM64 needs WebView2.

### Use it with a keyboard or a screen reader

Every action now works from the keyboard.

- Screen readers name every field and speak the chosen language. With Qt 6.8 or later they announce pause, stop, errors and the end.
- Each page opens with the focus on its first field. Menus and buttons have Alt letters in languages with upper and lower case.
- F1 opens the help of the current step. Escape asks to stop the mirror, Ctrl+P pauses it, and Ctrl+Q quits (not on Windows).
- HTTraQt follows the desktop font size, and keyboard focus shows a clear ring.
- A question that deletes something defaults to No.

### Set up a project

The wizard and its options now match WinHTTrack.

- A project starts unnamed and is saved only at Finish. Cancel and Quit ask before they drop your typing.
- File > Open and recent projects work. Delete moves projects to the trash.
- A double-click on a `.whtt` file opens it. Drop URLs, files or project folders on the window.
- New projects get WinHTTrack's defaults. The project list also shows command-line mirrors.
- New options include WARC archives, single-file pages, Multipath TCP, extra headers, clean URLs, sitemaps, and the proxy type with a system proxy button.
- Number fields take WinHTTrack's values.
- Help opens httrack's help pages at the right section.

### Run and watch a mirror

You can now follow, pause and resume a mirror.

- The progress page has Log and "Failed links" tabs. The end page says how the mirror ended.
- Stop, closing the window, and logging off on Windows or X11 keep what is needed to continue later.
- The logs open in a live, searchable window.
- "Modify options" during a mirror also sends scan rules.
- The computer stays awake during a mirror, and an optional sound marks its end.
- Fixed: a scheduled time now delays the start instead of stopping the mirror. The "+ questions" mode asks about outside links. Proxy logins are sent, and size limits are saved.

### Stay safe with untrusted projects and URLs

A shared project or a drop can no longer run engine options you did not choose.

- HTTraQt refuses to start when the URL or Scan Rules box holds a dangerous engine option.
- It lists project settings the engine ignores and asks before it starts.
- It refuses unsafe project paths and clears earlier runs' options before each start.
- A double-click asks before it opens a file that can run a program.
- Files with settings or secrets are never written through a symbolic link, and on Linux and macOS only their owner can read them.
- Delete takes only a project folder.

### Install it

HTTraQt now ships builds for Windows and macOS.

- Windows has a signed installer and a zip, for x64 and ARM64.
- macOS has a signed, notarized DMG for Apple silicon, with the `httrack` command line.
- Translations come from httrack's catalogs, shared with WinHTTrack.

Smaller fixes cover crashes and project files that lost values.

### For packagers and distributions

- HTTraQt needs httrack 3.53 or later, found through pkg-config, and refuses a libhttrack that differs from its build headers. GUI-only releases add a fourth number to httrack's version.
- `help/` and `lang/` are gone. Depend on httrack's catalogs (`httrack-lang` in Debian), and recommend `httrack-doc` and `qt6-translations-l10n`.
- The build needs CMake 3.18, C++17 and Qt 6 (Widgets, Network, and DBus on Linux). Qt Test is for the tests, and Qt WebEngine is optional. Qt 4, Qt 5 and Qt Multimedia are gone.
- `PACKAGING.md` describes the options `HTTRAQT_LOGIN_BROWSER`, `BUILD_TESTING`, `HTTRAQT_HTMLDIR` and `HTTRAQT_LANGDIR`. `USE_QT_VERSION`, `USE_DEBUGGER` and `USE_PROFILER` are gone.
- Builds default to Release and use `GNUInstallDirs` paths.
- New installed files: the `*.whtt` MIME type, the AppStream file `io.github.xroche.httraqt.metainfo.xml`, the man page, and icons from 16 to 256 pixels, SVG and symbolic. The desktop entry uses the theme icon `httraqt`.
- `debian/` and `distribution/fedora/httraqt.spec` replace CPack, the `create_*_package.sh` scripts and the SourceForge packaging. `ctest` needs no display on Linux.
- The program stays GPL-3.0-only, new files are GPL-3.0-or-later, and the tree is REUSE compliant.
