#ifndef LANGUAGE_HEADER
#define LANGUAGE_HEADER


static const char *engText[] = {
    "HTTraQt",   // 0
    "N# connections", // 1
    "Select font size", // 2
    "TimeOut(s)", // 3
    "Retries", // 4
    "Maximum transfer rate", // 5
    "Minimum transfer rate", // 6
    "Persistent connections (Keep-Alive)", // 7
    "Cancel all links from host if timeout occurs", // 8
    "Cancel all links from host if too slow", // 9
    "Check document type", // 10
    "Spider", // 11
    "Accept cookies", // 12
    "Parse java files", // 13
    "Update hack (limit re-transfers)", // 14
    "URL hacks (join similar URLs)", // 15
    "Tolerant requests (for servers)", // 16
    "Force old HTTP/1.0 requests (no 1.1)", // 17
    "Browser identity", // 18
    "Operation system Identity", // 19
    "Operation", // 20
    "HTML footer", // 21
    "Structure type (how links are saved)", // 22
    "DOS names (8+3)", // 23
    "No error pages", // 24
    "No external pages", // 25
    "Hide passwords", // 26
    "Hide query strings", // 27
    "Do not purge old files", // 28
    "ISO9660 names (CDROM)", // 29
    "Build", // 30
    "These options should be modified only exceptionally", // 31
    "Primary Scan Rule", // 32
    "Travel mode", // 33
    "Global travel mode", // 34
    "Rewrite links: internal / external", // 35
    "Use a cache for updates and retries", // 36
    "Activate Debugging Mode (httraqt.log)", // 37
    "Maximum mirroring depth from root address", // 38
    "Maximum mirroring depth for external/forbidden addresses (0, that is, none, is the default)", // 39
    "Max size of any HTML file (B)", // 40
    "Max size of any non-HTML file", // 41
    "Size limit", // 42
    "Pause after downloading..", // 43
    "Max time", // 44
    "Size", // 45
    "Max connections / seconds", // 46
    "Maximum number of links", // 47
    "All links will match", // 48
    "Get non-HTML files related to a link, eg external .ZIP or pictures", // 49
    "Test all links (even forbidden ones)", // 50
    "Get HTML files first!", // 51
    "Type/MIME associations", // 52
    "File types:", // 53
    "MIME identity:", // 54
    "Proxy address:", // 55
    "Proxy port:", // 56
    "Login", // 57
    "Password", // 58
    "Use proxy for ftp transfers", // 59
    "Use wildcards to exclude or include URLs or links.\nYou can put several scan strings on the same line.\nUse spaces as separators.\n\nExample: +*.zip -www.*.com -www.*.edu/cgi-bin/*.cgi", // 60
    "Criterion", // 61
    "String", // 62
    "Tip: To have ALL GIF files included, use something like +www.someweb.com/*.gif. \n(+*.gif / -*.gif will include/exclude ALL GIFs from ALL sites)", // 63
    "WildCardFilters", // 64
    "Add Scan Rule", // 65
    "Exclude links", // 66
    "Include link(s)", // 67
    "Store ALL files in cache", // 68
    "Do not re-download locally erased files", // 69
    "Create Log files", // 70
    "Make an index", // 71
    "Make a word database", // 72
    "File names with extension:\nFile names containing:\nThis file name:\nFolder names containing:\nThis folder name:\nLinks on this domain:\nLinks on domains containing:\nLinks from this host:\nLinks containing:\nThis link:\nALL LINKS", // 73
    "Show all\nHide debug\nHide infos\nHide debug and infos", // 74
    "Site-structure (default)\nHtml in web/,       images/other files in web/images/\nHtml in web/html,   images/other in web/images\nHtml in web/,       images/other in web/\nHtml in web/,       images/other in web/xxx, where xxx is the file extension\nHtml in web/html,   images/other in web/xxx\nSite-structure, without www.domain.xxx/\nHtml in site_name/, images/other files in site_name/images/\nHtml in site_name/html, images/other in site_name/images\nHtml in site_name/, images/other in site_name/\nHtml in site_name/, images/other in site_name/xxx\nHtml in site_name/html, images/other in site_name/xxx\nAll files in web/, with random names (gadget !)\nAll files in site_name/, with random names (gadget !)\nUser-defined structure..", // 75
    "Just scan\nStore html files\nStore non html files\nStore all files (default)\nStore html files first", // 76
    "Stay in the same directory\nCan go down (default)\nCan go up\nCan both go up & down", // 77
    "Stay on the same address (default)\nStay on the same domain\nStay on the same top level domain\nGo everywhere on the web", // 78
    "Never\nIf unknown (except /)\nIf unknown", // 79
    "no robots.txt rules\nrobots.txt except wizard\nfollow robots.txt rules", // 80
    "normal\nextended\ndebug", // 81
    "Download web site(s)\nDownload web site(s) + questions\nGet individual files\nDownload all sites in pages (multiple mirror)\nTest links in pages (bookmark test)\n* Continue interrupted download\n* Update existing download", // 82
    "Relative URI / Absolute URL (default)\nAbsolute URL / Absolute URL\nAbsolute URI / Absolute URL\nOriginal URL / Original URL", // 83
    "- Mirroring Mode -\n\nEnter address(es) in URL box", // 84
    "- Interactive Wizard Mode (questions) -\n\nEnter address(es) in URL box", // 85
    "- File Download Mode -\n\nEnter file address(es) in URL box", // 86
    "- Links List Mode -\n\nUse URL box to enter address(es) of page(s) containing links to mirror", // 87
    "- Link Testing Mode -\n\nEnter Web address(es) with links to test in URL box", // 88
    "- Update Mode -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button", // 89
    "- Resume Mode (Interrupted Operation) -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button", // 90
    "Ok", // 91
    "Cancel", // 92
    "Exit", // 93
    "Close", // 94
    "Cancel changes", // 95
    "Click to confirm", // 96
    "Click to get help!", // 97
    "Click to return to previous screen", // 98
    "Click to go to next screen", // 99
    "Hide password", // 100
    "Save project", // 101
    "Close current project?", // 102
    "Delete this project?", // 103
    "Delete empty project %s?", // 104
    "Action not yet implemented", // 105
    "Error deleting this project", // 106
    "Select a rule for the filter", // 107
    "Enter keywords for the filter", // 108
    "Add this rule", // 109
    "Please enter one or several keyword(s) for the rule", // 110
    "Add", // 111
    "Scan Rules", // 112
    "Matching links will be excluded:", // 113
    "Matching links will be included:", // 114
    "Example:", // 115
    "gif\nWill match all GIF files", // 116
    "blue\nWill find all files with a matching 'blue' sub-string such as 'bluesky-small.jpeg'", // 117
    "bigfile.mov\nWill match the file 'bigfile.mov', but not 'bigfile2.mov'", // 118
    "cgi\nWill find links with folder name matching sub-string 'cgi' such as /cgi-bin/somecgi.cgi", // 119
    "cgi-bin\nWill find links with folder name matching whole 'cgi-bin' string (but not cgi-bin-2, for example)", // 120
    "someweb.com\nWill find links with matching sub-string such as www.someweb.com, private.someweb.com etc.", // 121
    "someweb\nWill find links with matching folder sub-string such as www.someweb.com, www.someweb.edu, private.someweb.otherweb.com etc.", // 122
    "www.someweb.com\nWill find links matching whole 'www.someweb.com' sub-string (but not links such as private.someweb.com/..)", // 123
    "someweb\nWill find any links with matching sub-string such as www.someweb.com/.., www.test.abc/fromsomeweb/index.html, www.test.abc/test/someweb.html etc.", // 124
    "www.test.com/test/someweb.html\nWill only find the 'www.test.com/test/someweb.html' file. Note that you have to type the complete path (URL + site path)", // 125
    "Add exclusion filter", // 126
    "Add inclusion filter", // 127
    "Existing filters", // 128
    "Cancel changes", // 129
    "Save current preferences as default values", // 130
    "Click to confirm", // 131
    "No log files in %s!", // 132
    "No 'index.html' file in %s!", // 133
    "Click to quit HTTraQt Website Copier", // 134
    "Browse HTML start page", // 135
    "End of mirror", // 136
    "View log files", // 137
    "Browse Mirrored Website", // 138
    "New project...", // 139
    "View error and warning reports", // 140
    "View report", // 141
    "Close the log file window", // 142
    "Info type:", // 143
    "Infos", // 144
    "Find", // 145
    "Find a word", // 146
    "Info log file", // 147
    "Warning/Errors log file", // 148
    "Unable to initialize the OLE system", // 149
    "HTTraQt could not find any interrupted download file cache in the specified folder!", // 150
    "Could not connect to provider", // 151
    "receive", // 152
    "request", // 153
    "connect", // 154
    "search", // 155
    "Ready", // 156
    "ready", // 157
    "waiting", // 158
    "error", // 159
    "Receiving files..", // 160
    "Parsing HTML file..", // 161
    "Purging files..", // 162
    "Loading cache in progress..", // 163
    "Parsing HTML file (testing links)..", // 164
    "Pause - Toggle [Mirror]/[Pause download] to resume operation", // 165
    "Paused (select [File]/[Pause transfer] to continue)", // 166
    "Finishing pending transfers - Select [Cancel] to stop now!", // 167
    "scanning", // 168
    "Waiting for scheduled time..", // 169
    "Transferring data..", // 170
    "Connecting to provider", // 171
    "[%d seconds] to go before start of operation", // 172
    "Site mirroring in progress [%s, %s]", // 173
    "Site mirroring finished!", // 174
    "A problem occured during the mirroring operation\n", // 175
    "\nDuring:\n", // 176
    "\nSee the log file if necessary.\n\nClick FINISH to quit HTTraQt Website Copier.\n\nThanks for using HTTraQt!", // 177
    "Mirroring operation complete.\nClick Exit to quit HTTraQt.\nSee log file(s) if necessary to ensure that everything is OK.\n\nThanks for using HTTraQt!", // 178
    "* * MIRROR ABORTED! * *\nThe current temporary cache is required for any update operation and only contains data downloaded during the present aborted session.\nThe former cache might contain more complete information; if you do not want to lose that information, you have to restore it and delete the current cache.\n[Note: This can easily be done here by erasing the hts-cache/new.* files]\n\nDo you think the former cache might contain more complete information, and do you want to restore it?", // 179
    "* * MIRROR ERROR! * *\nHTTraQt has detected that the current mirror is empty. If it was an update, the previous mirror has been restored.\nReason: the first page(s) either could not be found, or a connection problem occured.\n=> Ensure that the website still exists, and/or check your proxy settings! <=", // 180
    "\n\nTip: Click [View log file] to see warning or error messages", // 181
    "Error deleting a hts-cache/new.* file, please do it manually", // 182
    "Do you really want to quit HTTraQt Website Copier?", // 183
    "Log files Path", // 184
    "New project / Import?", // 185
    "Choose criterion", // 186
    "Maximum link scanning depth", // 187
    "Enter address(es) here", // 188
    "Define additional filtering rules", // 189
    "Proxy Name (if needed)", // 190
    "Proxy Port", // 191
    "Define proxy settings", // 192
    "Use standard HTTP proxy as FTP proxy", // 193
    "Path", // 194
    "Select Path", // 195
    "Quit HTTraQt Website Copier", // 196
    "About HTTraQt", // 197
    "Save current preferences as default values", // 198
    "Click to continue", // 199
    "Click to define options", // 200
    "Click to add a URL", // 201
    "Load URL(s) from text file", // 202
    "HTTraQt preferences (*.opt)|*.opt||", // 203
    "Address List text file (*.txt)|*.txt||", // 204
    "File not found!", // 205
    "Do you really want to change the project name/path?", // 206
    "Load user-default options?", // 207
    "Save user-default options?", // 208
    "Reset all default options?", // 209
    "Welcome to HTTraQt!", // 210
    "Action:", // 211
    "Max Depth", // 212
    "Maximum external depth:", // 213
    "Filters (refuse/accept links) :", // 214
    "Paths", // 215
    "Define..", // 216
    "Set options..", // 217
    "Preferences and mirror options:", // 218
    "Project name", // 219
    "Add a URL...", // 220
    "Web Addresses: (URL)", // 221
    "Stop HTTraQt?", // 222
    "No log files in %s!", // 223
    "Pause Download?", // 224
    "Pause", // 225
    "Stop the mirroring operation", // 226
    "Minimize to System Tray", // 227
    "Click to skip a link or stop parsing", // 228
    "Click to skip a link", // 229
    "Bytes saved", // 230
    "Stop", // 231
    "Links scanned", // 232
    "Time:", // 233
    "Connections:", // 234
    "Running:", // 235
    "Hide", // 236
    "Transfer rate", // 237
    "SKIP", // 238
    "Information", // 239
    "Files written:", // 240
    "Files updated:", // 241
    "Errors:", // 242
    "Errors", // 243
    "In progress:", // 244
    "Follow external links", // 245
    "Test all links in pages", // 246
    "Try to ferret out all links", // 247
    "Download HTML files first (faster)", // 248
    "Choose local site structure", // 249
    "Set user-defined structure on disk", // 250
    "Do not update zero size or user-erased files", // 251
    "Create a Start Page", // 252
    "Create a word database of all html pages", // 253
    "Create error logging and report files", // 254
    "Generate DOS 8-3 filenames ONLY", // 255
    "Generate ISO9660 filenames ONLY for CDROM medias", // 256
    "Do not create HTML error pages", // 257
    "Select file types to be saved to disk", // 258
    "Select parsing direction", // 259
    "Select global parsing direction", // 260
    "Setup URL rewriting rules for internal links (downloaded ones) and external links (not downloaded ones)", // 261
    "Max simultaneous connections", // 262
    "File timeout", // 263
    "Minimum admissible transfer rate", // 264
    "Maximum number of retries on non-fatal errors", // 265
    "Maximum size for any single HTML file", // 266
    "Maximum size for any single non-HTML file", // 267
    "Maximum amount of bytes to retrieve from the Web", // 268
    "Make a pause after downloading this amount of bytes", // 269
    "Maximum duration time for the mirroring operation", // 270
    "Maximum connections/seconds (avoid server overload)", // 271
    "Maximum number of links that can be tested (not saved!)", // 272
    "Comment to be placed in each HTML file", // 273
    "Back to starting page", // 274
    "Save current preferences as default values", // 275
    "Click to continue", // 276
    "Click to cancel changes", // 277
    "Follow local robots rules on sites", // 278
    "Links to non-localised external pages will produce error pages", // 279
    "Do not erase obsolete files after update", // 280
    "Accept cookies?", // 281
    "Check document type when unknown?", // 282
    "Parse java applets to retrieve included files that must be downloaded?", // 283
    "Store all files in cache instead of HTML only", // 284
    "Log file type (if generated)", // 285
    "Create a debugging file", // 286
    "Use non-standard requests to get round some server bugs", // 287
    "Use old HTTP/1.0 requests (limits engine power!)", // 288
    "Attempt to limit retransfers through several tricks (file size test..)", // 289
    "Attempt to limit the number of links by skipping similar URLs (www.foo.com==foo.com, http=https ..)", // 290
    "Write external links without login/password", // 291
    "Write internal links without query string", // 292
    "Try to catch all URLs (even in unknown tags/code)", // 293
    "Use a cache for updates", // 294
    "Log files", // 295
    "Primary Scan Rule", // 296
    "Flow control", // 297
    "Limits", // 298
    "Identity", // 299
    "Abandon host if error", // 300
    "Abandon host if too slow", // 301
    "Configure", // 302
    "Reduce connection time and type lookup time using persistent connections", // 303
    "Max site size", // 304
    "Save prefs", // 305
    "Save", // 306
    "Max transfer rate", // 307
    "Follow robots.txt", // 308
    "Links", // 309
    "Experts Only", // 310
    "Flow Control", // 311
    "Browser ID", // 312
    "Scan Rules", // 313
    "Log, Index, Cache", // 314
    "Proxy", // 315
    "MIME Types", // 316
    "Do not connect to a provider (already connected)", // 317
    "Do not use remote access connection", // 318
    "Schedule the mirroring operation", // 319
    "Click to start!", // 320
    "No saved password for this connection!", // 321
    "Can not get remote connection settings", // 322
    "Select a connection provider", // 323
    "Start", // 324
    "Please adjust connection parameters if necessary,\nthen press FINISH to launch the mirroring operation.", // 325
    "Save settings only, do not launch download now.", // 326
    "On hold", // 327
    "Shutdown PC when finished", // 328
    "Transfer scheduled for: (hh/mm/ss)", // 329
    "Connect to provider (RAS)", // 330
    "Connect to this provider", // 331
    "Disconnect when finished", // 332
    "Disconnect modem on completion", // 333
    "\n(Please notify us of any bug or problem)\n\nDevelopment:\nInterface (Windows): Xavier Roche\n"
    "Spider: Xavier Roche\nJavaParserClasses: Yann Philippot\n\n(C)1998-2003 Xavier Roche and other contributors\n"
    "MANY THANKS for translation tips to:\nRobert Lagadec (rlagadec@yahoo.fr)", // 334
    "About HTTraQt Website Copier", // 335
    "Please visit our Web page", // 336
    "Wizard query", // 337
    "Your answer:", // 338
    "Link detected..", // 339
    "Choose a rule", // 340
    "Ignore this link", // 341
    "Ignore directory", // 342
    "Ignore domain", // 343
    "Catch this page only", // 344
    "Mirror site", // 345
    "Mirror domain", // 346
    "Ignore all", // 347
    "Wizard query", // 348
    "No", // 349
    "Options", // 350
    "Pause transfer", // 351
    "Modify options", // 352
    "View log", // 353
    "View error log", // 354
    "View file transfers", // 355
    "Check program updates...", // 356
    "&Toolbar", // 357
    "&Status Bar", // 358
    "S&plit", // 359
    "File", // 360
    "Progress", // 361
    "Preferences", // 362
    "Mirror", // 363
    "Log", // 364
    "Window", // 365
    "Help", // 366
    "Load default options", // 367
    "Save default options", // 368
    "Reset to default options", // 369
    "Load options...", // 370
    "Save options as...", // 371
    "Language preference...", // 372
    "Contents...", // 373
    "About HTTraQt...", // 374
    "New project\tCtrl+N", // 375
    "&Open...\tCtrl+O", // 376
    "&Save\tCtrl+S", // 377
    "Save &As...", // 378
    "&Delete...", // 379
    "&Browse sites...", // 380
    "User-defined structure", // 381
    "%n\tName of file without file type (ex: image)\n%N\tName of file including file type (ex: image.gif)\n"
    "%t\tFile type only (ex: gif)\n%p\tPath [without ending /] (ex: /someimages)\n"
    "%h\tHost name (ex: www.someweb.com)\n%M\tMD5 URL (128 bits, 32 ascii bytes)\n"
    "%Q\tMD5 query string (128 bits, 32 ascii bytes)\n%q\tMD5 small query string (16 bits, 4 ascii bytes)\n"
    "\n%s?\tShort name (ex: %sN)", // 382
    "Example:\t%h%p/%n%q.%t\n->\t%HOME%/mirror/www.someweb.com/someimages/image.gif", // 383
    "Proxy settings", // 384
    "Authentication (only if needed)", // 385
    "Enter proxy address here", // 386
    "Enter proxy port here", // 387
    "Enter proxy login", // 388
    "Enter proxy password", // 389
    "Enter project name here", // 390
    "Enter saving path here", // 391
    "Select existing project to update", // 392
    "Click here to select path", // 393
    "Select or create a new category name, to sort your mirrors in categories", // 394
    "HTTraQt Project Wizard...", // 395
    "New project name:", // 396
    "Existing project name:", // 397
    "Project name:", // 398
    "Base path:", // 399
    "Project category:", // 400
    "%HOME%/My Web Sites", // 401
    "Type a new project name, \nor select existing project to update/resume", // 402
    "New project", // 403
    "Insert URL", // 404
    "URL:", // 405
    "Authentication (only if needed)", // 406
    "Forms or complex links:", // 407
    "Capture URL...", // 408
    "Enter URL address(es) here", // 409
    "Enter site login", // 410
    "Enter site password", // 411
    "Use this capture tool for links that can only be accessed through forms or javascript code", // 412
    "Choose language according to preference", // 413
    "Catch URL!", // 414
    "Please set temporary browser proxy settings to the following values (Copy/Paste Proxy Address and Port).\n"
    "Then click on the Form SUBMIT button in your browser page, or click on the specific link you want to capture.", // 415
    "This will send the desired link from your browser to HTTraQt.", // 416
    "Abort", // 417
    "Copy/Paste the temporary proxy parameters here", // 418
    "Unable to find Help files!", // 419
    "Unable to save parameters!", // 420
    "Please drag only one folder at a time", // 421
    "Please drag only folders, not files", // 422
    "Please drag folders only", // 423
    "Select user-defined structure?", // 424
    "Please ensure that the user-defined-string is correct,\notherwise filenames will be bogus!", // 425
    "Do you really want to use a user-defined structure?", // 426
    "Too manu URLs, cannot handle so many links!!", // 427
    "Not enough memory, fatal internal error..", // 428
    "Unknown operation!", // 429
    "Add this URL?\n", // 430
    "Warning: main process is still not responding, cannot add URL(s)..", // 431
    "Select or modify your file type(s) here", // 432
    "Select or modify your MIME type(s) here", // 433
    "Go up", // 434
    "Go down", // 435
    "File download information", // 436
    "Freeze Window", // 437
    "More information:", // 438
    "Welcome to HTTraQt Website Copier!\n\nPlease click on the NEXT button to\n"
    "\n- start a new project\n- or resume a partial download", // 439
    "Open Source offline browser", // 440
    "Website Copier/Offline Browser. Copy remote websites to your computer. Free.", // 441
    "httrack, httraqt, webhttrack, offline browser", // 442
    "URL list (*.txt)", // 443
    "Previous", // 444
    "Next", // 445
    "URLs", // 446
    "Warning", // 447
    "Your browser does not currently support javascript. For better results, please use a javascript-aware browser.", // 448
    "Thank you", // 449
    "You can now close this window", // 450
    "Server terminated", // 451
    "A fatal error has occured during this mirror", // 452
    "Wrong URL(s)!", // 453
    "How You can thank a developer:", // 454
    "Share the link to this program or to this project", // 455
    "Report to developer about bugs or mistakes in the program", // 456
    "Make a donation, click:", // 457
    "\n(Please notify us of any bug or problem)\n\nDevelopment:\n"
    "Interface (Windows): Xavier Roche\nInterface (Qt4 based): Eduard Kalinowski\nSpider: Xavier Roche\n"
    "JavaParserClasses: Yann Philippot\n\n(C)1998-2003 Xavier Roche and other contributors\n"
    "MANY THANKS for translation tips to:\nRobert Lagadec (rlagadec@yahoo.fr)", // 458
    "Get from the clipboard", // 459
    "Documents", // 460
    "Archives", // 461
    "Images", // 462
    "Multimedia", // 463
    "Open new GUI", // 464
    "Browse exists projects", // 465
    "Step by step...", // 466
    "To the project page...", // 467
    "About HTTraQt Website Copier...", //468
    "About Qt", // 469
    "Question", // 470
    "Open File", // 471
    "No URL!", // 472
    "The URL list is not complete!", // 473
    "File error", // 474
    "remove", // 475
    "are you sure?", // 476
    "Any subdirectory not empty!", // 477
    "Save File", // 478
    "&Language", // 479
    "Stop?", // 480
    "No directory", // 481
    "Creating error", // 482
    "Can not create directory!", // 483
    "No project", // 484
    "Waiting for specific hour to start", // 485
    "Mirror waiting [%d seconds]", // 486
    "Error", // 487
    "Yes", // 488
    "Build top Index", // 489
    "Units", // 490
    "Open", // 491
    ""
};


#define _PROG_NAME 0
#define _NR_CONN 1
#define _SEL_FONT 2
#define _TIMEOUTS 3
#define _RETRIES 4
#define _MAX_RATE 5
#define _MIN_RATE 6
#define _KEEP_ALIVE 7
#define _CANCEL_TIMEOUT 8
#define _CANCEL_SLOW 9
#define _CHECK_DOC_TYPE 10
#define _SPIDER 11
#define _ACCEPT_COOK 12
#define _PARSE_JAVA 13
#define _UPDATE_HACK 14
#define _URL_HACK 15
#define _TOL_REQ 16
#define _FORCE_OLD 17
#define _BROWS_ID 18
#define _OS_ID 19
#define _OP 20
#define _HTML_FOOT 21
#define _STRUCT_TYPE 22
#define _DOS_NAMES 23
#define _NO_ERR_PAG 24
#define _NO_EXTERAL 25
#define _HIDE_PASS 26
#define _HIDE_QUERY 27
#define _NOT_PURGE 28
#define _ISO9660_NAMES 29
#define _BUILD 30
#define _ONLY_EXPERTS 31
#define _PRIM_SCAN 32
#define _TRAVEL_MODE 33
#define _GLOBAL_TRAVEL 34
#define _REWRITE_LINKS 35
#define _USE_CACHE 36
#define _DEBUG_MODE 37
#define _MAX_FROM_ROOT 38
#define _MAX_EXTERNAL 39
#define _MAX_SIZE_HTML 40
#define _MAX_SIZE_NHTML 41
#define _SIZE_LIMIT 42
#define _PAUSE_DOWN 43
#define _MAX_TIME 44
#define _SIZE 45
#define _MAX_CONN_SEC 46
#define _MAX_LINKS 47
#define _ALL_LINKS_MATCH 48
#define _GET_NHTML 49
#define _TEST_LINKS 50
#define _GET_HTML_FIRST 51
#define _MIME_ASSOC 52
#define _FILE_TYPES 53
#define _MIME_ID 54
#define _PROX_ADDR 55
#define _PROX_PORT 56
#define _LOGIN 57
#define _PASS 58
#define _USE_PROXY 59
#define _USE_WILDCARDS 60
#define _CRITERION 61
#define _STRING 62
#define _TIP_GIF 63
#define _CARD_FILTER 64
#define _ADD_SCAN_RULE 65
#define _EXCL_LINKS 66
#define _INCL_LINKS 67
#define _STORE_CACHE 68
#define _NO_REDOWNLOAD 69
#define _CREATE_LOG 70
#define _MAKE_INDEX 71
#define _MAKE_WORD_INDEX 72
#define LISTDEF_1 73
#define LISTDEF_2 74
#define LISTDEF_3 75
#define LISTDEF_4 76
#define LISTDEF_5 77
#define LISTDEF_6 78
#define LISTDEF_7 79
#define LISTDEF_8 80
#define LISTDEF_9 81
#define LISTDEF_10 82
#define LISTDEF_11 83
#define _MOD00 84
#define _MOD01 85
#define _MOD02 86
#define _MOD03 87
#define _MOD04 88
#define _MOD05 89
#define _MOD06 90
#define _OK 91
#define _CANCEL 92
#define _EXIT 93
#define _CLOSE 94
#define _TIPCANCEL 95
#define _TIPOK 96
#define _TIPHELP 97
#define _TIPPREV 98
#define _TIPNEXT 99
#define _HIDEPWD 100
#define _SAVEPROJECT 101
#define _CLOSEPRJ 102
#define _DELETECONF 103
#define _DELETEEMPTYCONF 104
#define _ACTIONNYP 105
#define _ERRORDEL 106
#define _SELRULE 107
#define _ENTER_KEYWORD 108
#define _ADDRULE 109
#define _ENTERKEYWORDS 110
#define _ADD 111
#define _SCANRULEZ 112
#define _EXCL 113
#define _INCL 114
#define _EXAMPLE 115
#define _GIF 116
#define _BLUE 117
#define _MOV 118
#define _CGI 119
#define _CGIBIN 120
#define _SOMEWEBCOM 121
#define _SOMEWEB 122
#define _WWWSOMEWEBCOM 123
#define L_B31 124
#define _WWWTESTCOM 125
#define _ADDEXCL 126
#define _ADDINCL 127
#define _EXISTFILTERS 128
#define _CANCELCHANG 129
#define _SAVECURRENT 130
#define _CLICKCONFIRM 131
#define _NOLOGFILES 132
#define _NOINDEX 133
#define _CLICKTOQUIT 134
#define _BROWSEHTML 135
#define _ENDMIRROR 136
#define _VIEWLOG 137
#define _BROWSEWEBSITE 138
#define _NEWPROJ 139
#define _VIEWERR 140
#define _VIEWREPORT 141
#define _CLOSELOGWINDOW 142
#define _INFOTYPE 143
#define _INFOS 144
#define _FIND 145
#define _FINDWORD 146
#define _INFOLOG 147
#define _WARNERRLOG 148
#define _UNINITOLE 149
#define _CANTFIND 150
#define _CANTCONNECT 151
#define _RECEIVE 152
#define _REQUEST 153
#define _CONNECT 154
#define _SEARCH 155
#define _READY 156
#define _RDY 157
#define _WAITING 158
#define _ERROR 159
#define _RECFILES 160
#define _PARSHTML 161
#define _PURG 162
#define _LCACHE 163
#define _TESTINGLINKS 164
#define _PAUSETOGGLE 165
#define _PAUSED 166
#define _STOPNOW 167
#define _SCANNING 168
#define _WAITTIME 169
#define _TRDATA 170
#define _CONNPROVIDER 171
#define _SECTOSTART 172
#define _MIRRINPROGRESS 173
#define _MIRRFINISHED 174
#define _PROBLOCCURED 175
#define _DURING 176
#define _F21 177
#define _F22 178
#define _MIRROR_ABORTED 179
#define _MIRROR_ERR 180
#define _F23 181
#define _ERRDELETING 182
#define _REALLYQUIT 183
#define _G7 184
#define _G1C 185
#define _G9 186
#define _G10 187
#define _G11 188
#define _G13 189
#define _G14 190
#define _G15 191
#define _G15b 192
#define _G15c 193
#define _PATH 194
#define _SELECTPATH 195
#define _QUIT 196
#define _ABOUT 197
#define _G22 198
#define _G23 199
#define _G24 200
#define _G24b 201
#define _G24c 202
#define _G25 203
#define _G25b 204
#define _FNOTFOUND 205
#define _G26b 206
#define _LOADDEFAULT 207
#define _SAVEDEFAULT 208
#define _RESETDEFAULT 209
#define _G30 210
#define _ACTION 211
#define _G32 212
#define _G32b 213
#define _G33 214
#define _G34 215
#define _DEFINE 216
#define _SET_OPT 217
#define _PREFS_OPT 218
#define _PROJ 219
#define _ADD_URL 220
#define _WEB_ADDR 221
#define _STOPPROG 222
// #define _NOLOGFILES 223
#define _PAUSEDOWNL 224
#define _PAUSE 225
#define _STOPMIRR 226
#define _MINIMIZE 227
#define _H6 228
#define _H7 229
#define _BYTESSAVED 230
#define _STOP 231
#define _LINKSSCANNED 232
#define _TIME 233
#define _CONNECTIONS 234
#define _RUNNING 235
#define _HIDE 236
#define _TRRATE 237
#define _SKIP 238
#define _INFO 239
#define _FILESWR 240
#define _FILESUP 241
#define _ERRORS 242
#define _ERRS 243
#define _INPROGRESS 244
#define _I1 245
#define _I2 246
#define _I2b 247
#define _I2c 248
#define _I3 249
#define _I4 250
#define _I5b 251
#define _I6 252
#define _I6b 253
#define _I7 254
#define _I8 255
#define _I8b 256
#define _I9 257
#define _I10 258
#define _I11 259
#define _I11b 260
#define _I11c 261
#define _I12 262
#define _I13 263
#define _I15 264
#define _I17 265
#define _I18 266
#define _I19 267
#define _I20 268
#define _I20b 269
#define _I21 270
#define _I22b 271
#define _I22c 272
#define _I23b 273
#define _I24 274
#define _I25 275
#define _I26 276
#define _I27 277
#define _I28 278
#define _I29 279
#define _I1a 280
#define _I1b 281
#define _I1c 282
#define _I1d 283
#define _I1e 284
#define _I1f 285
#define _I1h 286
#define _I1i 287
#define _I1j 288
#define _I1k 289
#define _I1k2 290
#define _I30 291
#define _I30b 292
#define _I32b 293
#define _I34 294
#define _I36 295
#define _I39 296
#define _I41 297
#define _LIMITS 298
#define _IDENTITY 299
#define _I45 300
#define _I47 301
#define _I47b 302
#define _I47f 303
#define _I51 304
#define _SAVE_PREFS 305
#define _SAVE 306
#define _I54 307
#define _I55 308
#define _LINKS 309
#define _EXPERTS 310
#define _FLOWCONTROL 311
#define _BROWSERID 312
#define _IOPT7 313
#define _LOGINDEX 314
#define _PROXY 315
#define _MIMETYPES 316
#define _J2 317
#define _J2b 318
#define _J3 319
#define _J6 320
#define _J7 321
#define _J8 322
#define _J8b 323
#define _J9 324
#define _ADJ 325
#define _SAV_SETTINGS 326
#define _ON_HOLD 327
#define _SHUTD 328
#define _TR_SHED 329
#define _J14 330
#define _J15 331
#define _J16 332
#define _J17 333
#define L_K1 334
#define L_K2 335
#define _VISITPAGE 336
#define L_L1 337
#define L_L2 338
#define _M1 339
#define _M2 340
#define _M3 341
#define _M4 342
#define _M5 343
#define _M6 344
#define _M7 345
#define _M8 346
#define _M9 347
#define L_N1 348
#define _NO 349
#define _OPTIONS 350
#define _PAUSETRANSF 351
#define _MODIFYOPT 352
#define _VIEW_LOG 353
#define _VIEWERRLOG 354
#define _VIEWFILETRANSFERS 355
#define L_O17 356
#define _TOOLBAR 357
#define _STATBAR 358
#define _SPLIT 359
#define _FILE 360
#define _PROGR 361
#define _PREF 362
#define _MIRROR 363
#define _LOG 364
#define _WINDOW 365
#define _HELP 366
#define _LOADDEF 367
#define _SAVEDEF 368
#define _RESETTODEF 369
#define _LOADOPT 370
#define _SAVEOPTAS 371
#define _LANGPREF 372
#define _CONTENTS 373
#define _P17 374
#define _P18 375
#define _P19 376
#define _P20 377
#define _P21 378
#define _P22 379
#define _P23 380
#define _USERDEFSTRUCT 381
#define _Q2 382
#define _Q3 383
#define _R1 384
#define _AUTH 385
#define _R10 386
#define _R11 387
#define _R12 388
#define _R13 389
#define _S1 390
#define _S2 391
#define _S3 392
#define _S4 393
#define _S5 394
#define _S10 395
#define _NEWPROJNAME 396
#define _S11b 397
#define _PROJNAME 398
#define _BASEPATH 399
#define _PROJCAT 400
#define _WORKDIR 401
#define _TYPENEWPROJ 402
#define _NEWPROJECT 403
#define L_T1 404
#define L_T2 405
#define L_T4 406
#define L_T7 407
#define _CAPTURL 408
#define L_T10 409
#define L_T12 410
#define L_T13 411
#define L_T14 412
#define L_U1 413
#define _CATCHURL 414
#define L_V2 415
#define L_V3 416
#define _ABORT 417
#define L_V10 418
#define _DIAL1 419
#define _DIAL2 420
#define _DIAL3 421
#define _DIAL4 422
#define _DIAL5 423
#define _DIAL6 424
#define _DIAL7 425
#define _DIAL8 426
#define _DIAL9 427
#define _DIAL10 428
#define _DIAL11 429
#define _DIAL12 430
#define _DIAL13 431
#define _W4 432
#define _W5 433
#define _W6 434
#define _W7 435
#define _X1 436
#define _X2 437
#define _X3 438
#define _WELCOME 439
#define _OSFWB 440
#define _METADESC 441
#define _METAKEYW 442
#define _URLLIST 443
#define _PREVIOUS 444
#define _NEXT 445
#define _URLS 446
#define _WARNING 447
#define _NOJS 448
#define _THANKYOU 449
#define _CANCLSWND 450
#define _SERVEND 451
#define _FATALERR 452
#define _WRONGURLS 453
#define _HOW_THANK 454
#define _SHARE_LINK 455
#define _REPORT_BUG 456
#define _MAKE_DONATE 457
#define _NOTIFY 458
#define _GETCLIPBOARD 459
#define _DOCUMENTS 460
#define _ARCHIVES 461
#define _IMAGES 462
#define _MULTIMEDIA 463
#define _OPENGUI 464
#define _BROWSEEXISTS 465
#define _STEPBYSTEP 466
#define _TOPROJECTPAGE 467
#define _ABOUTPROG 468
#define _ABOUTQT  469
#define _QUEST  470
#define _OPENFILE 471
#define _NOURL 472
#define _URLNOTCOMP 473
#define _FILEERR 474
#define _REMOVE 475
#define _SURE 476
#define _ANYDIRNOTEMPTY 477
#define _SAVEFILE 478
#define _LANGUAGE  479
#define _STOPQ  480
#define _NODIR 481
#define _CREATEERR 482
#define _CANOTCREATEDIR 483
#define _NOPROJ 484
#define _WAITSPECHOUR 485
#define _MIRRWAIT  486
#define _ERR 487
#define _YES 488
#define _MAKE_TOPINDEX 489
#define _UNITS 490
#define _OPEN 491

#endif
