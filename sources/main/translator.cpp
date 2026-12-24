/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QDir>
#include <iterator>


#include "includes/catalogs.h"
#include "includes/translator.h"
#include "includes/httraqt.h"

extern HTTraQt* mainWidget;

QVector<QString> cTranslator::translateTable;


QString cTranslator::engText[] = {
    "HTTraQt",
    "N# connections",
    "Select font size",
    "TimeOut(s)",
    "Retries",
    "Maximum transfer rate",
    "Minimum transfer rate",
    "Persistent connections (Keep-Alive)",
    "Cancel all links from host if timeout occurs",
    "Cancel all links from host if too slow",
    "Check document type",
    "Spider",
    "Accept cookies",
    "Parse java files",
    "Update hack (limit re-transfers)",
    "URL hacks (join similar URLs)",
    "Tolerant requests (for servers)",
    "Force old HTTP/1.0 requests (no 1.1)",
    "Browser identity",
    "Operation system Identity",
    "Operation",
    "HTML footer",
    "Structure type (how links are saved)",
    "DOS names (8+3)",
    "No error pages",
    "No external pages",
    "Hide passwords",
    "Hide query strings",
    "Do not purge old files",
    "ISO9660 names (CDROM)",
    "Build",
    "These options should be modified only exceptionally",
    "Primary Scan Rule",
    "Travel mode",
    "Global travel mode",
    "Rewrite links: internal / external",
    "Use a cache for updates and retries",
    "Activate Debugging Mode (httraqt.log)",
    "Maximum mirroring depth from root address",
    "Maximum mirroring depth for external/forbidden addresses (0, that is, none, is the default)",
    "Max size of any HTML file",
    "Max size of any non-HTML file",
    "Size limit",
    "Pause after downloading..",
    "Max time",
    "Size",
    "Max connections / seconds",
    "Maximum number of links",
    "All links will match",
    "Get non-HTML files related to a link, eg external .ZIP or pictures",
    "Test all links (even forbidden ones)",
    "Get HTML files first!",
    "Type/MIME associations",
    "File types:",
    "MIME identity:",
    "Proxy address:",
    "Proxy port:",
    "Login",
    "Password",
    "Use proxy for ftp transfers",
    "Use wildcards to exclude or include URLs or links.\nYou can put several scan strings on the same line.\nUse spaces as separators.\n\nExample: +*.zip -www.*.com -www.*.edu/cgi-bin/*.cgi",
    "Criterion",
    "String",
    "Tip: To have ALL GIF files included, use something like +www.someweb.com/*.gif. \n(+*.gif / -*.gif will include/exclude ALL GIFs from ALL sites)",
    "Add Scan Rule",
    "Store ALL files in cache",
    "Do not re-download locally erased files",
    "Create Log files",
    "Make an index",
    "Make a word database",
    "File names with extension:\nFile names containing:\nThis file name:\nFolder names containing:\nThis folder name:\nLinks on this domain:\nLinks on domains containing:\nLinks from this host:\nLinks containing:\nThis link:\nALL LINKS",
    "Site-structure (default)\nHtml in web/,       images/other files in web/images/\nHtml in web/html,   images/other in web/images\nHtml in web/,       images/other in web/\nHtml in web/,       images/other in web/xxx, where xxx is the file extension\nHtml in web/html,   images/other in web/xxx\nSite-structure, without www.domain.xxx/\nHtml in site_name/, images/other files in site_name/images/\nHtml in site_name/html, images/other in site_name/images\nHtml in site_name/, images/other in site_name/\nHtml in site_name/, images/other in site_name/xxx\nHtml in site_name/html, images/other in site_name/xxx\nAll files in web/, with random names (gadget !)\nAll files in site_name/, with random names (gadget !)\nUser-defined structure..",
    "Just scan\nStore html files\nStore non html files\nStore all files (default)\nStore html files first",
    "Stay in the same directory\nCan go down (default)\nCan go up\nCan both go up & down",
    "Stay on the same address (default)\nStay on the same domain\nStay on the same top level domain\nGo everywhere on the web",
    "Never\nIf unknown (except /)\nIf unknown",
    "no robots.txt rules\nrobots.txt except wizard\nfollow robots.txt rules",
    "normal\nextended\ndebug",
    "Download web site(s)\nDownload web site(s) + questions\nGet individual files\nDownload all sites in pages (multiple mirror)\nTest links in pages (bookmark test)\n* Continue interrupted download\n* Update existing download",
    "Relative URI / Absolute URL (default)\nAbsolute URL / Absolute URL\nAbsolute URI / Absolute URL\nOriginal URL / Original URL",
    "- Mirroring Mode -\n\nEnter address(es) in URL box",
    "- Interactive Wizard Mode (questions) -\n\nEnter address(es) in URL box",
    "- File Download Mode -\n\nEnter file address(es) in URL box",
    "- Links List Mode -\n\nUse URL box to enter address(es) of page(s) containing links to mirror",
    "- Link Testing Mode -\n\nEnter Web address(es) with links to test in URL box",
    "- Update Mode -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button",
    "- Resume Mode (Interrupted Operation) -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button",
    "Ok",
    "Cancel",
    "Exit",
    "Close",
    "Scan Rules",
    "No log files in %s!",
    "End of mirror",
    "View log files",
    "Browse Mirrored Website",
    "HTTraQt could not find any interrupted download file cache in the specified folder!",
    "receive",
    "request",
    "connect",
    "search",
    "Ready",
    "waiting",
    "error",
    "Receiving files..",
    "Parsing HTML file..",
    "Purging files..",
    "Loading cache in progress..",
    "Parsing HTML file (testing links)..",
    "Paused (select [File]/[Pause transfer] to continue)",
    "Finishing pending transfers - Select [Cancel] to stop now!",
    "scanning",
    "Waiting for scheduled time..",
    "Transferring data..",
    "Site mirroring in progress [%s, %s]",
    "Mirroring operation complete.\nClick Exit to quit HTTraQt.\nSee log file(s) if necessary to ensure that everything is OK.\n\nThanks for using HTTraQt!",
    "* * MIRROR ERROR! * *\nHTTrack has detected that the current mirror is empty. If it was an update, the previous mirror has been restored.\nReason: the first page(s) either could not be found, or a connection problem occurred.\n=> Ensure that the website still exists, and/or check your proxy settings! <=",
    "Error deleting a hts-cache/new.* file, please do it manually",
    "Do you really want to quit HTTraQt Website Copier?",
    "Define proxy settings",
    "Select Path",
    "Quit HTTraQt Website Copier",
    "Load user-default options?",
    "Save user-default options?",
    "Reset all default options?",
    "Welcome to HTTraQt!",
    "Action:",
    "Set options..",
    "Preferences and mirror options:",
    "Project name",
    "Add a URL...",
    "Web Addresses: (URL)",
    "Stop HTTraQt?",
    "Bytes saved",
    "Stop",
    "Links scanned",
    "Time:",
    "Connections:",
    "Hide",
    "Transfer rate",
    "Information",
    "Files written:",
    "Files updated:",
    "Errors:",
    "In progress:",
    "Limits",
    "Links",
    "Experts Only",
    "Flow Control",
    "Browser ID",
    "Log, Index, Cache",
    "Proxy",
    "MIME Types",
    "Please adjust connection parameters if necessary,\nthen press FINISH to launch the mirroring operation.",
    "Save settings only, do not launch download now.",
    "On hold",
    "Transfer scheduled for: (hh/mm/ss)",
    "About HTTraQt Website Copier",
    "Please visit our Web page",
    "No",
    "Pause transfer",
    "Modify options",
    "View log",
    "View error log",
    "View file transfers",
    "File",
    "Progress",
    "Preferences",
    "Mirror",
    "Log",
    "Window",
    "Help",
    "Load default options",
    "Save default options",
    "Reset to default options",
    "Load options...",
    "Save options as...",
    "Language preference...",
    "Contents...",
    "New project\tCtrl+N",
    "&Browse sites...",
    "User-defined structure",
    "%n\tName of file without file type (ex: image)\n%N\tName of file including file type (ex: image.gif)\n"
    "%t\tFile type only (ex: gif)\n%p\tPath [without ending /] (ex: /someimages)\n"
    "%h\tHost name (ex: www.someweb.com)\n%M\tMD5 URL (128 bits, 32 ascii bytes)\n"
    "%Q\tMD5 query string (128 bits, 32 ascii bytes)\n%q\tMD5 small query string (16 bits, 4 ascii bytes)\n"
    "\n%s?\tShort name (ex: %sN)",
    "Example:\t%h%p/%n%q.%t\n->\t\t%HOME%/mirror/www.someweb.com/someimages/image.gif",
    "Authentication (only if needed)",
    "New project name:",
    "Project name:",
    "Base path:",
    "Project category:",
    "%HOME%/My Web Sites",
    "Type a new project name, \nor select existing project to update/resume",
    "New project",
    "Capture URL...",
    "Welcome to HTTraQt Website Copier!\n\nPlease click on the NEXT button to\n"
    "\n- start a new project\n- or resume a partial download",
    "URL list (*.txt)",
    "Previous",
    "Next",
    "Warning",
    "Wrong URL(s)!",
    "How You can thank a developer:",
    "Share the link to this program or to this project",
    "Report to developer about bugs or mistakes in the program",
    "Donate",
    "\n(Please notify us of any bug or problem)\n\nDevelopment:\n"
    "Interface (Windows): Xavier Roche\nInterface (Qt4/Qt5 based): Eduard Kalinowski\nSpider: Xavier Roche\n"
    "JavaParserClasses: Yann Philippot\n\n(C)1998-2003 Xavier Roche and other contributors\n"
    "MANY THANKS for translation tips to:\nRobert Lagadec (rlagadec@yahoo.fr)",
    "Get from the clipboard",
    "Documents",
    "Archives",
    "Images",
    "Multimedia",
    "Open new GUI",
    "Browse exists projects",
    "Step by step...",
    "To the project page...",
    "About HTTraQt Website Copier...",
    "About Qt",
    "Question",
    "Open File",
    "No URL!",
    "The URL list is not complete!",
    "remove",
    "are you sure?",
    "Any subdirectory not empty!",
    "Save File",
    "&Language",
    "Stop?",
    "No directory",
    "Creating error",
    "Can not create directory!",
    "No project",
    "Waiting for specific hour to start",
    "Mirror waiting [%d seconds]",
    "Error",
    "Yes",
    "Build top Index",
    "Open",
    "Make or correct translation",
    "Browser name",
    "Mirroring operation stopped before the end.\nThe files already downloaded are kept.\nSee log file(s) if necessary.",
    "Mirroring operation stopped at its size or time limit.\nThe files already downloaded are kept.\nSee log file(s) if necessary.",
    "The update downloaded nothing new, so the previous mirror was restored.\nSee log file(s) for the reason.",
    "Mirroring operation failed.\nSee log file(s) for the reason.",
    "Write a WARC archive of the crawl",
    "Also save every fetched response into an ISO-28500 WARC/1.1 archive, next to the mirror.",
    "WARC archive name:",
    "Optional base name for the WARC archive; leave blank to auto-name it under the output directory.",
    "Write a CDXJ index of the WARC archive",
    "Also write a sorted CDXJ index listing every record in the WARC archive, for replay tools.",
    "Package the crawl as a WACZ file",
    "Bundle the WARC archive, its CDXJ index and the mirrored pages into a single WACZ file; implies the WARC archive and the CDXJ index.",
    "Check HTTPS certificates",
    "Refuse a server whose certificate the system does not trust or that names another host.",
    "Do not ask servers for compressed pages",
    "Internet protocol:",
    "IPv4 and IPv6\nIPv4 only\nIPv6 only",
    "Multipath TCP:",
    "System default\nUse it where the system offers it\nDo not use it",
    "Local address to send requests from:",
    "Send the other headers of the chosen browser",
    "Also send the Accept values, header order and Sec-Fetch headers of the browser, and its client hints over HTTPS.",
    "E-mail address for the From header:",
    "Convert links to UTF-8",
    "Inline assets as data: URIs (self-contained pages)",
    "Once the mirror is finished, rewrite every saved page with its stylesheets, scripts, images and fonts embedded, so a page can also be opened on its own.",
    "Largest inlined asset (bytes):",
    "An asset above this size keeps an ordinary link; leave blank for the 10485760-byte default.",
    "Seed the crawl from the site's sitemap",
    "Read the site's sitemap (robots.txt Sitemap: lines, then /sitemap.xml) and add every URL it lists as a start URL.",
    "Sitemap address:",
    "Address of a sitemap to read instead of probing the site; leave blank to probe robots.txt then /sitemap.xml.",
    "Pause between files:",
    "Random delay between file downloads, in seconds. Use MIN:MAX for a random range (e.g. 2:8).",
    "Additional HTTP Headers",
    "Additional HTTP headers to be sent in each requests",
    "Keep the www. prefix (do not merge www.host with host)",
    "Do not treat www.host and host as the same site.",
    "Keep double slashes in URLs",
    "Do not collapse duplicate slashes in URLs.",
    "Keep the original query-string order",
    "Do not reorder query-string parameters when deduplicating URLs.",
    "Build a mail archive",
    "Build a complete RFC822 mail (MHT/EML) archive of the mirror",
    "Report what changed since the previous mirror",
    "Also write hts-changes.json listing what this crawl left new, changed, unchanged and gone compared to the previous mirror.",
    "Languages",
    "Languages accepted by the browser",
    "Default referer URL",
    "HTTP referer to be sent for initial URLs",
    "Max Retry-After(s)",
    "Longest delay to obey when a server sends a Retry-After header. Use 0 to retry without waiting.",
    "Strip query keys:",
    "Comma-separated query keys to drop from the saved-file naming (e.g. sid,utm_source).",
    "Host aliases:",
    "Other hostnames serving this same site, folded onto one, one rule per line (e.g. www2.example.com,m.example.com=example.com).",
    "Accept headers",
    "The Accept header sent for each kind of link. Automatic sends what the chosen browser sends.",
    "Automatic",
    "Old HTTrack value",
    "Default",
    "Pages",
    "Inline frames",
    "Frames",
    "Images",
    "Style sheets",
    "Scripts",
    "Fonts",
    "Audio",
    "Video",
    "Objects",
    "Embedded content",
    "Load cookies from file:",
    "Use a Netscape cookies.txt file as the cookie jar. HTTrack loads it before crawling, and writes it back at the end unless a line in it could not be loaded.",
    "The cookies file could not be copied into the project, so the cookies you chose were not used.",
    "Log in with a browser...",
    "Open a browser window on the address under the cursor. Log in there, then close it: HTTrack uses your login for this project.",
    "Put the address of the login page in the box, with the cursor on its line.",
    "Done",
    "Certificate error, the page was not loaded:",
    "The browser stopped working. Click Done to keep what it had.",
    "The login was not kept:",
    "The login could not be saved in the project, so the mirror runs without it:",
    "Proxy type:",
    "Choose the proxy protocol. Use the CONNECT tunnel for proxies that only accept CONNECT, such as Tor's HTTPTunnelPort. SOCKS5 proxies usually listen on port 1080.",
    "No errors or warnings.",
    "Finish",
    "The crawl is paused because the site asks for a new login. Log in now in a browser window? If you say no, the crawl goes on without it.",
    "Please enter one or several keyword(s) for the rule",
    "The mirror was not started, because HTTrack cannot use this word from the Web Addresses box:\n\n%1\n\nCorrect or remove this word, then try again. Do not put double quotes around an address.",
    "This file was not saved, because HTTraQt cannot write it, or it is a link:\n\n%1",
    "File download information",
    "Freeze Window",
    "More information:",
    "This transfer is over.",
    "Find",
    "Show all\nHide debug\nHide infos\nHide debug and infos", // four lines, in the order of the LogHide bits
    "Add this URL?\n",
    "Warning: main process is still not responding, cannot add URL(s)..",
    "&Open...\tCtrl+O",
    "&Delete...",
    "Recent projects",
    "Delete this project?",
    "Error deleting this project",
    "File not found!",
    "Link detected..",
    "Choose a rule",
    "Ignore this link",
    "Ignore directory",
    "Ignore domain",
    "Catch this page only",
    "Mirror site",
    "Mirror domain",
    "Ignore %s and every host below it",
    "Mirror %s and every host below it",
    "Ignore all",
    "These options were refused and did not change:",
    "These options were lowered to the safety limits:",
    "The rules you set here apply to the mirror now running. Removing a rule lets new links through again, but a link it already refused will not come back in this run.",
    "The mirror now uses at most %1 connections, %2 bytes/s and %3 new connections per second.",
    "This scan rule cannot be used. A rule starts with + or -, then a pattern, and holds one short line.",
    "Sound and notice when a mirror ends",
    "Use the system proxy: %1",
    "Schedule the mirroring operation",
    "Browse HTML start page",
    "Enter URL address(es) here",
    "Enter site login",
    "Enter site password",
    "Enter project name here",
    "Select or create a new category name, to sort your mirrors in categories",
    "Enter saving path here",
    "Click here to select path",
    "Load URL(s) from text file",
    "Click to define options",
    "Choose criterion",
    "Click to add a URL",
    "Enter address(es) here",
    "Click to return to previous screen",
    "Click to continue",
    "Click to get help!",
    "Find a word",
    "View report",
    "Close the log file window",
    ""
};
static_assert(std::size(cTranslator::engText) == _ENG_TEXT_END + 1, "one English text per id, plus the empty end marker");



bool cTranslator::loadTranslation(const QString &engineFile)
{
    const int vecSize = (int)std::size(engText);
    translateTable.clear();
    translateTable.resize(vecSize);
    const QHash<QString, QString> pairs = readEnginePairs(engineFile);

    for (int i = 0; i < vecSize; i++) {
        QString eng = engText[i];
        eng.replace("%HOME%", QDir::homePath());
        translateTable[i] = pairs.value(eng);
    }

    return !pairs.isEmpty();
}


const QString cTranslator::translate( int id )
{
    QString m;

    if (id < 0 || id >= (int)std::size(engText)) {
        return "";
    }

    if (translateTable.size() == 0) {
        return QString(engText[id]);
    }

    if (translateTable[id].length() == 0) {
        m = QString(engText[id]);
    } else {
        m = translateTable[id];
    }

    if (m.indexOf("%HOME%") >= 0) {
        m.replace("%HOME%", QDir::homePath());
    }

    return m;
}




