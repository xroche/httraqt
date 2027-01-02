HTTraQt release history:
------------------------

This file lists the changes in HTTraQt. httrack's history.txt lists the changes in the engine.

3.53-0
+ Changed: this is the first release of the maintained fork, after Eduard Kalinowski's 1.4.11. It works like WinHTTrack and uses WinHTTrack's project files
+ Changed: a new install asks for the language on the first start. An upgrade copies the "KarboSoft" settings to "HTTrack". Projects use WinHTTrack's key names, so 1.4.11 loses the proxy port and debug setting of a project saved by this version (#19, #158, #281)
+ Changed: a new install keeps projects in ~/websites on Linux, as WebHTTrack does, and in Documents/My Web Sites on macOS. A saved base folder stays (#397, #505)
+ Changed: during a mirror, Exit in the tray menu stops the mirror, not the program. The "PC off when finished" box is gone (#18, #133)
+ New: "Log in with a browser..." opens the site in a browser window, and the mirror uses your login. A mirror that reaches a login page pauses and asks you to log in again (#29, #32, #34, #36, #167, #170)
+ New: logins use WebView2 on Windows, WKWebView on macOS, else Qt WebEngine, with the browser profile in memory only. Windows ARM64 needs WebView2 (#171, #272, #294, #307, #309, #363, #383, #464)
+ New: "Clear login" removes the cookies of the login. Sign-in popups work, but Google refuses embedded sign-in. HTTraQt warns when a login ends on another host (#169, #171, #217, #429, #435)
+ New: every action works from the keyboard, and each page opens with the focus on its first field. Except on macOS, menus and buttons have Alt letters, and Chinese and Japanese labels show theirs as (X) (#299, #366, #369, #373, #378, #446, #505)
+ New: the options dialog lists its pages on the side and shows help for the focused option under the page (#415, #450)
+ New: F1 opens httrack's help at the current step. Escape asks to stop the mirror, Ctrl+P pauses it, and Ctrl+Q quits (not on Windows) (#37, #101, #110, #125, #201, #371, #404)
+ New: screen readers name every field and speak the chosen language. With Qt 6.8 or later they announce pause, stop, errors and the end (#367, #432, #434, #439, #451)
+ New: HTTraQt follows the desktop font size and shows a clear focus ring. Links stay readable on a dark theme. A question that deletes something defaults to No (#81, #372, #377, #438, #441, #516)
+ New: a project starts unnamed and gets WinHTTrack's defaults. It is saved only at Finish, and Cancel and Quit ask before they drop your typing (#45, #155, #162, #280, #417, #421)
+ New: File > Open and recent projects work, and Delete moves projects to the trash. A double-click on a .whtt file opens it. You can drop URLs, files or project folders on the window (#46, #49, #61, #183, #396, #418)
+ New: the project list also shows mirrors made with the httrack command line (#156)
+ New: new options set WARC archives, single-file pages, Multipath TCP, extra headers, clean URLs, sitemaps and the proxy type (#21, #22, #23, #31, #302)
+ New: the progress page has Log and "Failed links" tabs and Pause/Resume. The end page says how the mirror ended (#11, #12, #17, #148, #404)
+ New: Stop, closing the window, and logging off on Windows or X11 keep what is needed to continue later (#10, #49, #56, #150)
+ New: the logs open in a live, searchable window, and "Modify options" during a mirror also sends scan rules. The computer stays awake during a mirror (#51, #52, #72, #77, #105, #275)
+ New: HTTraQt refuses to start when the URL or Scan Rules box holds a dangerous engine option. It lists the project settings the engine ignores and asks before it starts (#47, #70, #85, #254, #300)
+ New: HTTraQt refuses unsafe project paths and clears earlier runs' options before each start. A double-click asks before it opens a file that can run a program (#68, #389, #395)
+ New: HTTraQt refuses an address it cannot copy and shows the line. The options refuse a number out of its range and show the range
+ New: files with settings or secrets are never written through a symbolic link, and on Linux and macOS only their owner can read them. Delete takes only a project folder (#79, #396, #427)
+ New: Windows has a signed installer and zip for x64 and ARM64. macOS has a signed, notarized DMG for Apple silicon, with the httrack command line (#16, #55, #63, #146, #147, #364, #379, #383)
+ Fixed: a scheduled time delays the start instead of stopping the mirror. The "+ questions" mode asks about outside links. Proxy logins are sent, and size limits are saved (#7, #31, #60, #251)
+ Fixed: several crashes, and project files that lost values (#6, #8, #23, #123, #215, #326)
+ Changed: for packagers, HTTraQt needs httrack 3.53 or later through pkg-config, and refuses a libhttrack that differs from its build headers. GUI-only releases add a fourth number (#14, #83, #186, #193)
+ Changed: HTTraQt no longer ships help/ and lang/. Depend on httrack-lang, and recommend httrack-doc and qt6-translations-l10n, as in Debian (#37, #39, #41, #89, #439)
+ Changed: the build needs CMake 3.18, C++17 and Qt 6 (Widgets, Network, and DBus on Linux), with Qt WebEngine optional. PACKAGING.md lists the build options. Qt 4, Qt 5 and Qt Multimedia are gone (#1, #15, #29, #40, #77, #82, #270)
+ Changed: HTTraQt installs a *.whtt MIME type, an AppStream file, a man page and icons, with GNUInstallDirs paths. debian/ and the Fedora spec replace CPack. The program stays GPL-3.0-only (#44, #61, #152, #154, #191, #266, #425)
