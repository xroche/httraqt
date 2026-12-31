# HTTraQt release history

This file lists the changes that users and packagers see in each release. httrack's own `NEWS` lists the changes to the engine.

## Unreleased

This is the first release of the maintained fork, after Eduard Kalinowski's 1.4.11 (January 2023). HTTraQt now takes the version number of the httrack release it needs. Its interface now follows WinHTTrack, and it reads and writes WinHTTrack's project files.

### Browser login

+ New: the address page has a "Log in with a browser..." button. You log in to the site in a browser window and press Done, and the mirror then uses that login (#29, #32, #167, #171, #297)
+ New: when a running mirror reaches a login page, HTTraQt pauses it and asks you to log in again. Then the mirror continues (#34, #36, #170, #268)
+ New: the login window has an address field, a Go button, a "Clear login" button and Help (#38, #171, #276)
+ New: "Clear login" and Delete remove the cookies that the login added to the project. Unlike in WinHTTrack, the next mirror is then signed out (#171, #217, #235, #276)
+ New: sign-in pages that open a popup window work, because the popup opens in a window of its own. Google still refuses sign-in from an embedded browser (#429, #435)
+ New: after a login, HTTraQt says how many cookies it kept, and warns when the login ended on another host (#169)
+ New: HTTraQt refuses a login that ends on a page that is not a web page, or on an address with a user name. A login that returns no cookie is saved, as in WinHTTrack (#362, #365)
+ New: with Qt WebEngine, the browser profile of a login lives in memory, so nothing of it stays on disk after HTTraQt quits. The login files go in the project folder, as in WinHTTrack (#171, #272, #309, #375)
+ New: on Windows the login uses the Microsoft Edge WebView2 runtime. Elsewhere, or when WebView2 is missing, it uses Qt WebEngine. Windows ARM64 can log in only where WebView2 is installed (#294, #363, #383)

### Accessibility

+ New: screen readers read a name for every input field, the time fields and the project tree. They read the transfer table with its progress in percent (#367, #434, #445, #451)
+ New: screen readers announce a pause, a resume, a stop, the first error and the end of the mirror, without moving the focus. This needs Qt 6.8 or later (#432)
+ New: screen readers speak the language that you chose in HTTraQt (#439)
+ New: every action works from the keyboard. Tab reaches the wizard buttons, and Enter presses Next or OK (#369, #373, #436, #446)
+ New: each page and dialog opens with the focus on its first field (#366, #373, #377)
+ New: menus, buttons, check boxes and fields have Alt letters in each language that has upper and lower case letters. Chinese and Japanese texts have none yet (#299, #378)
+ New: F1 opens the help of the current step or dialog, and F6 switches panes. Ctrl+Tab and Ctrl+PgDn switch the pages of the options dialog (#101, #110, #113, #252, #373)
+ New: Escape asks to stop the mirror, and Ctrl+P pauses it. Ctrl+Q quits, except on Windows. Ctrl+M opens "Modify options", except on macOS (#125, #371, #404)
+ New: HTTraQt uses the desktop font size. Buttons and fields grow with their text, so large fonts and long translations are no longer cut (#81)
+ New: most input controls have a tooltip, and tooltips stay until the pointer leaves. The options dialog shows the help of the focused field under the page (#84, #87, #88, #204, #440, #450)
+ New: placeholder text and the Skip buttons have enough contrast in light and dark themes. Keyboard focus shows a clear ring in the Fusion style (#372, #438, #440)
+ New: Help is the last button in the options, Accept headers and login windows on every platform, as in the wizard (#439, #448)
+ New: a question that deletes or replaces something defaults to No. Its buttons name the action, such as Delete (#377, #396, #414, #441)
+ New: error messages say what happened and what to do, and a wrong value shows its message next to its field (#385, #414, #445)
+ Fixed: the "Paused" text no longer blinks on and off, so a screen reader can always read it. It blinks in bold for 5 seconds and then stays bold (#393)

### The wizard and the main window

+ New: wizard buttons name their action: Start, Finish, Stop, and Quit outside Windows. Cancel and Quit ask before they drop a typed project name, URLs or options (#162, #188, #417, #421)
+ New: the project is saved only at Finish, and Cancel starts a new empty wizard (#162)
+ Changed: the wizard starts with an empty project name, and Next stays greyed until you type a name (#155, #282)
+ New: the project page lists every mirror in the base folder, also the ones made with the `httrack` command line. It shows the URL and category of the project you type (#62, #96, #156)
+ New: the URL box fills the page and stays plain text, and "Add URL" builds a correct `user:password@host` address (#107, #182, #197, #380)
+ New: you can drop URLs, files and Internet shortcuts on the URL page. You can drop a project file or folder on the window to open it (#49, #61, #100, #263, #418)
+ New: URLs dropped on the progress page are added to the running mirror, after a question (#49)
+ New: File > Open, File > Delete and the list of recent projects work. Delete moves the project to the trash and takes several projects at once (#46, #183, #249, #396)
+ New: a double-click on a WinHTTrack `.whtt` project file opens it in HTTraQt, on Linux, macOS and Windows. A double-click in the folder tree opens a file (#46, #61, #62, #63)
+ Changed: "Load options..." and "Save options as..." show WinHTTrack's `.opt` files, and suggest the project name (#132)
+ Changed: File > Browse sites opens the index of all projects, from every wizard page (#129, #287)
+ New: new projects start with WinHTTrack's defaults: the engine's User-Agent and footer, and scan rules that keep modern image, font and video formats. Saved projects keep their values (#45, #99, #280)
+ New: the window opens maximized the first time and remembers its state. Its title shows the project during the whole mirror, and then how the mirror ended (#112, #144, #225)
+ New: a question from the engine during a mirror opens over the main window, and the window flashes until you look (#114, #283)
+ Changed: during a mirror, Exit in the tray menu stops the mirror, not the program. The tray menu follows WinHTTrack's order (#133, #273)
+ New: the first start asks for the language. On Linux the default base folder is `~/websites`, as for WebHTTrack and the command line (#281, #397)
+ New: `httraqt --version` and `httraqt --help` work, and a project given on the command line opens (#46, #111)
+ New: the window, the banner and the installers use the HTTrack icon. A new base folder gets that icon too (#160, #191, #399, #411)
+ New: help opens the pages that httrack installs, at the section for the page on screen. Without them, help opens www.httrack.com (#37, #48, #201)
+ Changed: About shows the engine version and credits both authors. "Check program updates..." opens the HTTrack update page, not the old SourceForge page (#48, #185, #196)
+ Changed: the "PC off when finished" box is gone. It did nothing, because it used system services that distros removed years ago (#18)
+ Changed: settings are stored under "HTTrack". The old "KarboSoft" settings are copied once, at the first start (#158)
+ Changed: a project now saves WinHTTrack's key names. So HTTraQt 1.4.11 cannot read the proxy port or the debug setting from a project that this version saved (#19)

### The options dialog

+ New: the options dialog lists its pages on the side and keeps one size on every page. The Log, Flow Control, Spider and Build pages put their options in titled groups (#407, #413, #415, #419)
+ New: the Log page has WARC archive options. They set the WARC file, a CDXJ index, a WACZ package, the segment size, the manifest and the events (#21, #261, #306)
+ New: the Log page also has single-file pages, a mail archive and a changes report (#23, #24)
+ New: Flow Control has the certificate check, no compression, the IP version, Multipath TCP and the local address. It also has a pause between files and the longest Retry-After wait (#22, #23, #25)
+ New: Browser ID has Accept-Language, a default referer, browser headers, a From address, extra headers and an "Accept headers" dialog (#22, #23, #25, #26, #139)
+ New: you can type the User-Agent and the footer, or pick "(none)" (#22, #258)
+ New: Build has "Clean URLs" and "Keep extension". "Do not purge old files" is now "Delete local files that were removed from the site" (#302, #312, #419)
+ New: Links can keep the `www.` prefix, double slashes and the query order, and can convert links to UTF-8 (#22, #24)
+ New: Spider has a sitemap, host aliases and a cookies file. Experts Only has query keys to strip and the "Type check" list (#23, #25, #27, #310)
+ New: Proxy has the proxy type (HTTP, SOCKS5 or HTTP CONNECT) and a button that fills in the system proxy (#31, #78)
+ New: the Options menu has "Sound and notice when a mirror ends", off by default (#74)
+ Fixed: the proxy login and password were saved but never sent. The size and rate limits were never saved (#7, #31)
+ Fixed: limit fields take the values WinHTTrack takes: a typed 0, decimals, and values over 2^31 bytes. Empty number fields show the engine default in grey (#48, #94, #128, #131, #138, #149, #151, #205, #253, #265)
+ Fixed: Max depth offered the list meant for connections per second. The lists on Flow Control and Limits now offer WinHTTrack's values (#257)
+ Fixed: the Scan Rules page adds a new rule at the end of the box, one per line. Before, a rule added before `+*` had no effect (#127, #267)

### Running a mirror

+ New: the progress page has a Log tab, a "Failed links" tab and a Pause/Resume button (#12, #404)
+ New: the end page says how the mirror ended: complete, limit reached, stopped, rolled back or failed. It gives the reason for a failure and counts the failed links (#11, #17, #109, #148, #200)
+ New: Stop ends the mirror on the first press and keeps the data needed to continue it. A second press cuts the running transfers. The status line says "Stopping" until the mirror ends (#10, #150, #239, #416)
+ New: closing the window during a mirror stops the mirror first, so the next run can continue it. Logging off or shutting down does the same on Windows and X11 (#49, #56)
+ New: View log and View error log open in a window of HTTraQt, with a filter and a search. They follow a running mirror (#52, #72, #275)
+ New: a click on a transfer row, or Log > View file transfers, shows the details of that transfer (#50, #76)
+ New: during a mirror, "Modify options" also sends changed scan rules, and greys the options that cannot change. It says when the engine refuses a value (#51, #105, #106, #250)
+ New: the computer stays awake while a mirror runs (#77)
+ New: a mirror that waits for its start time shows a countdown (#117)
+ New: when a mirror ends while the window is in the tray, the window comes back without taking the focus. One click on the tray icon restores the window (#246, #412)
+ New: the transfer list shows each file name in its own column, after its host and folder. A transfer of unknown size shows a busy bar. Sizes and rates have units (#115, #121, #142, #184, #209, #408)
+ New: the progress page refreshes ten times a second, as in WinHTTrack (#124)
+ Fixed: a scheduled start time now delays the start of the mirror. Before, the mirror stopped at that time (#7, #251)
+ Fixed: the "Download web site(s) + questions" mode asks about each link outside the mirror, with WinHTTrack's choices. Before, every link was refused (#5, #60, #66)
+ Fixed: when the engine pauses on "Pause after N bytes", the page shows "Paused", and you can resume or stop the mirror (#5, #75)
+ Fixed: during a mirror, a cleared limit is lifted, and "no error pages" no longer turns error pages on (#9)
+ Fixed: the options dialog closes when the mirror ends. Before, it stayed open and its OK did nothing (#122)
+ Fixed: on Qt 6 the progress page showed no link count, rate or file size. The first row shows the parse percent again (#13, #316)
+ Fixed: Skip on the "scanning" row cancels the page parse (#116)
+ Fixed: the progress page no longer reads the transfer data while the engine writes it (#8)

### Safety refusals

+ New: HTTraQt refuses to start a mirror when the Web Addresses box or the Scan Rules box holds a dangerous engine option. The error names the words (#47, #85, #254)
+ New: before a start, HTTraQt lists the project settings that the engine ignores and asks whether to start anyway (#70, #300, #304)
+ New: HTTraQt refuses a project folder whose path the engine would change. A new project name gets `_` in place of `/`, `\` and other unsafe characters, as in WinHTTrack (#68, #389)
+ New: before each start, HTTraQt empties the project's `hts-cache/doit.log`, so the engine cannot replay old options from it (#389)
+ New: a drop that adds engine options, or that names a file on another host, is refused (#391, #394, #400, #405)
+ New: a double-click in the folder tree asks before it opens a file that can run a program. Web pages, images and text files open at once (#395)
+ New: HTTraQt never writes project files through a symbolic link. On Linux and macOS, files that hold settings, cookies or the proxy password are readable by their owner only (#79)
+ New: Delete takes only a project folder, and never leaves the folder's file system (#79, #396, #427)
+ New: a project's saved URL and the paths in error boxes show as plain text, so a shared project cannot load a remote image (#392)
+ New: OK refuses a Host aliases box that the engine would cut (#295)
+ New: HTTraQt refuses to start when the installed libhttrack does not match the headers it was built with (#14)

### Translations

+ New: HTTraQt reads its translations from httrack's language catalogs, so HTTraQt, WinHTTrack and WebHTTrack share one set (#39, #41)
+ New: Qt's own buttons and edit menus follow the chosen language, and so do file dialogs where Qt draws them. Qt has no translation for a few languages, such as Greek (#89, #409, #439)
+ New: texts that stayed in English in every language are now translated. A language switch also updates the end page and the window title (#208, #222, #223, #445, #451)
+ New: on macOS the language choice is the Preferences item of the app menu (Cmd+,) (#403)
+ Fixed: HTTraQt starts in English, with no error box, when the catalogs are missing. Accented letters in WinHTTrack project files are kept (#163, #230)

### Packages and platforms

+ New: a Windows installer and a zip for x64 and for ARM64. The installer opens `.whtt` files, and release builds are signed (#55, #63, #147, #364, #383)
+ New: a macOS app for Apple silicon in a DMG, signed and notarized in release builds. It also carries the `httrack` command line (#16, #90, #146, #379)
+ New: macOS menus have Minimize and Zoom, and Cmd+? opens the help (#374, #406)
+ New: Debian packaging and a Fedora RPM spec are in the source tree (#152, #177, #277)
+ New: on Linux, the desktop entry opens `.whtt` project files. HTTraQt also installs an AppStream file, a man page and a symbolic icon (#61, #152, #172, #174, #411)

### Other fixes

+ Fixed: several crashes and memory errors, for example in the translator and when there is no tray icon (#6, #7, #326)
+ Fixed: a footer or header with a quote no longer breaks the mirror's command line (#4)
+ Fixed: project files keep a quote at the start or end of a value, values that start with zeros, and cleared settings (#23, #123, #215)
+ Fixed: project files keep scan rules line by line, and the User-Agent of a WinHTTrack project (#126, #247)
+ Fixed: the wizard keeps options loaded from a file and the chosen action. A new project that you rename keeps its URLs and options (#95, #143, #157, #238, #248)
+ Fixed: Enter in the URL box no longer moves the cursor to the start, and Continue and Update show their own help text (#242, #244)
+ Fixed: "Reset to default options" saves the defaults, and "Save settings only" rebuilds the index of all projects. Browse says when there is no `index.html` (#69, #97, #98)
+ Fixed: a URL list file is passed to the engine once, and a base path with missing parent folders is created whole (#108, #159)
+ Fixed: a proxy typed or saved as `host:port` moves the port to the port field. The proxy password is masked when a project loads (#140, #245, #345, #348, #359)
+ Fixed: the scan rule builder shows an example for each criterion, and the MIME page offers the right presets in each column (#93, #141)
+ Fixed: menus grey what cannot be used, and the status bar keeps "Ready". An ellipsis shows only on items that open a dialog (#234, #410)
+ Internal: every change is built and tested on Linux, macOS, Windows and Fedora, with sanitizers and screen reader checks. The Qt 4 and Qt 5 code, dead code and compiler warnings are gone

### For packagers and distributions

- HTTraQt takes the number of the httrack release it needs, and GUI-only fixes add a fourth number (#193)
- HTTraQt builds only against httrack 3.53 or later, which today means httrack master, and support for 3.52.0 is gone. CMake finds libhttrack through pkg-config, so `PKG_CONFIG_PATH` selects the engine (#83, #186)
- The build needs CMake 3.18 or later, a C++17 compiler and Qt 6 with Widgets, Network, and DBus on Linux. Qt Multimedia is no longer needed (#1, #29, #40, #77)
- Qt Test is needed only for the tests, and Qt WebEngine is optional. Qt 4 and Qt 5 are no longer supported (#40, #284)
- The packaging options are `HTTRAQT_LOGIN_BROWSER`, `BUILD_TESTING`, `HTTRAQT_HTMLDIR` and `HTTRAQT_LANGDIR`, and `PACKAGING.md` describes them. `USE_QT_VERSION`, `USE_DEBUGGER` and `USE_PROFILER` are gone (#29, #37, #39, #40, #82, #270)
- Without `CMAKE_BUILD_TYPE`, the build is now a Release build (#82)
- Every file installs under `CMAKE_INSTALL_PREFIX`, with `GNUInstallDirs` paths (#44)
- The new installed files are the MIME type for `*.whtt`, the AppStream file `io.github.xroche.httraqt.metainfo.xml` and the man page (#61, #152)
- The icons now come in sizes from 16 to 256 pixels, as an SVG, and as a symbolic icon (#191, #411)
- The desktop entry names the theme icon `httraqt` and opens `.whtt` files (#44, #61)
- HTTraQt no longer ships `help/` and `lang/`. It uses the help pages and the catalogs that httrack installs, so depend on the catalogs and recommend the help pages (#37, #41)
- Recommend Qt's translations, which translate Qt's own buttons and dialogs (#89, #439)
- The CPack configs, their package targets, the `create_*_package.sh` scripts and the SourceForge packaging are gone (#154, #266)
- The program stays GPL-3.0-only, and Eduard Kalinowski's files keep their notices. New files are GPL-3.0-or-later. The tree is REUSE compliant, with `COPYRIGHT`, `REUSE.toml` and `LICENSES/` (#92, #104, #177, #425)
- `debian/` and `distribution/fedora/httraqt.spec` build packages, and CI builds both. `ctest` needs no display on Linux, and `PACKAGING.md` lists the tests that need more (#152, #177, #270, #274, #277)
