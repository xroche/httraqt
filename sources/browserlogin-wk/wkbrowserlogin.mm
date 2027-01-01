// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The WKWebView backend of htsbrowserlogin.h, loaded from Contents/PlugIns. Only close() and available() work
// off the main thread.

#import <AppKit/AppKit.h>
#import <CommonCrypto/CommonDigest.h>
#import <Security/Security.h>
#import <WebKit/WebKit.h>

#include <htsbrowserlogin.h>

#ifdef HTS_BROWSER_LOGIN_TEST
#include "htsbrowserlogin_test.h"
#include "wktestpin.h"
#else
// The trace calls compile to nothing without the test table.
#define HTS_BL_EV_OPEN 0
#define HTS_BL_EV_NAV_START 1
#define HTS_BL_EV_NAV_DONE 2
#define HTS_BL_EV_COOKIE 3
#define HTS_BL_EV_CLEAR 4
#define HTS_BL_EV_CLOSE 5
#define HTS_BL_EV_PROFILE_CREATED 6
#define HTS_BL_EV_PROFILE_DESTROYED 7
#define HTS_BL_EV_RENDERER_CRASH 8
#endif

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#define HTS_BL_EXPORT extern "C" __attribute__((visibility("default")))

@class HtsBlDelegate;

/// One popup window of a session, and its view's delegate. It finds the session by id.
@interface HtsBlPopup : NSObject <WKNavigationDelegate, WKUIDelegate, NSWindowDelegate>
@property(nonatomic) hts_browser_login_id sid;
@property(nonatomic, strong) NSWindow *window;
@property(nonatomic, strong) WKWebView *view;
@property(nonatomic) BOOL webSeen; // a web page started loading, so the window shows
@property(nonatomic, strong) NSURL *provisional; // a redirect may leave this URL, so the popup keeps it
@end

/// A JavaScript dialog or file chooser sheet answers its page exactly once.
@interface HtsBlJsDialog : NSObject
@property(nonatomic, weak) WKWebView *view;
@property(nonatomic, weak) NSWindow *parent; // the window the sheet is on
@property(nonatomic, strong) NSWindow *sheet;
@property(nonatomic, strong) NSAlert *alert; // JavaScript dialogs only
@property(nonatomic, strong) NSTextField *input; // prompt() only
@property(nonatomic, copy) void (^handler)(BOOL ok, NSString *text); // the page's completion handler
@property(nonatomic, copy) NSArray<NSURL *> * (^files)(void); // the chooser's pick, which a test can replace
- (void)answer:(BOOL)ok;
@end

namespace
{

const int defaultWidth = 900;
const int defaultHeight = 700;
const int32_t noHttpStatus = -1;
const hts_browser_login_id noSession = 0;
/// forget() waits this much past the harvest bound, so the bound ends a stuck harvest first.
const double forgetSlackMs = 1000;
/// A failed store removal is tried again this often while forget() may still wait.
const double removeRetryMs = 100;
const double pumpSliceSec = 0.02;
/// The end sequence waits at most this long for WebKit to write a disk profile's cookies.
const double flushBoundMs = 2000;
/// WebKitErrorFrameLoadInterruptedByPolicyChange: a download we refused.
const NSInteger frameLoadInterrupted = 102;
/// After a FRESH swap, the old views let go of their store once the run loop has turned, so the sweep waits this long.
const double sweepDelayMs = 1000;
/// The file in a KEEP or FRESH folder that names its WebKit store.
NSString *const mapFileName = @"wkwebview-store.txt";
NSString *const closeHandlerName = @"htsBlClose";

enum class State { Open, Ending };

/// A KEEP or FRESH folder's store: the one in use, older ones to delete, and a forget() still owed.
struct StoreMap {
    NSUUID *current = nil;
    NSMutableArray<NSUUID *> *old = [NSMutableArray array];
    bool forget = false;
};

struct Profile {
    std::string key;
    std::string name;
    int32_t mode = HTS_BL_PROFILE_MEMORY;
    NSString *folder = nil; // KEEP and FRESH only
    NSUUID *uuid = nil;     // KEEP and FRESH only
    WKWebsiteDataStore *store = nil;
    bool clearing = false;
    bool orphan = false; // out of the cache, and its last session frees it
    int ending = 0;      // sessions inside their on_finished
};

struct CookieCopy {
    std::string name, value, domain, path;
    hts_browser_login_cookie c;
};

struct Session {
    hts_browser_login_id sid = 0;
    Profile *profile = nullptr;
    __weak NSWindow *parentWindow = nil;
    void *parentKey = nullptr; // the window blocked for this session
    NSArray<NSString *> *texts = nil;
    NSURL *start = nil;
    void *ctx = nullptr;
    hts_browser_login_event_fn onOpen = nullptr;
    hts_browser_login_event_fn onHelp = nullptr;
    hts_browser_login_clear_fn onClear = nullptr;
    hts_browser_login_page_fn onPage = nullptr;
    hts_browser_login_info_fn onInfo = nullptr;
    hts_browser_login_cookie_fn onCookie = nullptr;
    hts_browser_login_finished_fn onFinished = nullptr;
    State state = State::Open;
    int32_t result = HTS_BL_RESULT_NONE;
    bool openDelivered = false;
    bool finishing = false;
    bool blocking = false;   // counted in the parent's block
    HtsBlDelegate *delegate = nil;
    NSWindow *window = nil;
    NSView *webBox = nil;
    WKWebView *view = nil;
    NSMutableArray<HtsBlPopup *> *popups = [NSMutableArray new]; // the windows its pages opened
    NSMutableArray<HtsBlJsDialog *> *dialogs = [NSMutableArray new]; // unanswered JavaScript dialogs
    NSTextField *address = nil;
    NSTextField *status = nil;
    WKNavigation *errorNav = nil; // our own TLS error page
    NSURL *provisional = nil;
    NSArray<WKBackForwardListItem *> *otherItems = nil; // back and forward items when the page was shown
    NSURL *committed = nil; // the page shown, whose URL WebKit restores after a failure
    int32_t navStatus = noHttpStatus;
    std::vector<std::string> sites;
    NSString *finalUrl = @"";
    NSString *windowSize = @"";
    NSString *userAgent = nil;
    CFAbsoluteTime harvestStart = 0;
    std::vector<CookieCopy> cookies;
    // configure() values as of open()
    NSString *automation = nil;
    NSString *donePrefix = nil;
    NSString *customAgent = nil;
    int32_t *runResult = nullptr;
};

struct Backend {
    hts_browser_login_id nextId = 1;
    std::map<hts_browser_login_id, Session *> sessions;
    std::map<std::string, Profile *> profiles;
    // Stores findProfile() evicted from the cache: forget() of their key still deletes them.
    std::map<std::string, NSMutableArray<NSUUID *> *> evicted;
    // While forget() drops these, open() and cookies() answer BUSY.
    std::set<std::string> forgetting;
    // Folders with an owed forget()'s removal in flight.
    std::set<std::string> retrying;
    // Inside a callback, pumping calls and configure() answer BUSY.
    int callbackDepth = 0;
    // open() answers BUSY while a trace callback runs under open(), cookies() or forget().
    int traceInsideApi = 0;
    int apiDepth = 0;
    // Only one pumping call (run, cookies, forget, screenshot) may run at a time.
    bool pumping = false;
    int flushes = 0; // cookie flushes not yet on disk
    std::atomic<int> forceAbsent{0};
    double harvestBoundMs = HTS_BL_HARVEST_MAX_MS;
    // Sessions with a close(HARVEST) still in the queue: open(FRESH) on their profile answers BUSY.
    std::mutex closeLock;
    std::set<hts_browser_login_id> queuedHarvests;
    // Parent windows with an open session, and how many.
    std::map<void *, int> blocked;
    id monitor = nil;
#ifdef HTS_BROWSER_LOGIN_TEST
    bool pre14 = false; // makes a newer macOS take the macOS 12 and 13 code, for wkbrowserlogin_test
    hts_browser_login_trace_fn trace = nullptr;
    void *traceCtx = nullptr;
#endif
    int32_t width = 0;
    int32_t height = 0;
    NSString *customAgent = nil;
    NSString *automation = nil;
    NSString *donePrefix = nil;
};

/// Never freed, so no static destructor runs after AppKit is gone.
Backend &bk()
{
    static Backend *b = new Backend;
    return *b;
}

/// Can KEEP and FRESH work here? They need dataStoreForIdentifier:, from macOS 14.
bool diskStores()
{
#ifdef HTS_BROWSER_LOGIN_TEST
    if (bk().pre14) {
        return false;
    }
#endif

    if (@available(macOS 14, *)) {
        return true;
    }

    return false;
}

bool onMain()
{
    return [NSThread isMainThread];
}

/// May a pumping call (run, cookies, forget, screenshot) start now?
bool mayPump()
{
    return onMain() && bk().callbackDepth == 0 && !bk().pumping;
}

double nowMs()
{
    return CFAbsoluteTimeGetCurrent() * 1000.0;
}

void ensureApp()
{
    if (NSApp == nil) {
        // A host with no AppKit of its own, such as the conformance suite.
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
    }
}

/// Runs BLOCK from the main run loop, also inside a nested pump.
void post(void (^block)(void))
{
    CFRunLoopRef main = CFRunLoopGetMain();
    CFRunLoopPerformBlock(main, kCFRunLoopCommonModes, block);
    CFRunLoopWakeUp(main);
}

void after(double ms, void (^block)(void))
{
    CFRunLoopTimerRef t = CFRunLoopTimerCreateWithHandler(kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + ms / 1000.0,
                          0, 0, 0, ^(CFRunLoopTimerRef timer) {
                              (void) timer;
                              block();
                          });
    CFRunLoopAddTimer(CFRunLoopGetMain(), t, kCFRunLoopCommonModes);
    CFRelease(t);
}

/// Pumps the main loop until DONE holds, for at most MS. Did DONE hold?
bool pumpUntil(double ms, bool (^done)(void))
{
    ensureApp();
    const double end = nowMs() + ms;

    while (!done()) {
        if (nowMs() > end) {
            return false;
        }

        @autoreleasepool {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate dateWithTimeIntervalSinceNow:pumpSliceSec]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES];

            if (e != nil) {
                [NSApp sendEvent:e];
            }
        }
    }

    return true;
}

template <typename F> void inCallback(F f)
{
    bk().callbackDepth++;
    f();
    bk().callbackDepth--;
}

NSString *str(const char *s)
{
    return s == nullptr ? nil : [NSString stringWithUTF8String:s];
}

const char *utf8(NSString *s)
{
    return s == nil ? "" : s.UTF8String;
}

void trace(hts_browser_login_id sid, int32_t event, NSString *url = nil, int32_t status = 0, NSString *detail = nil)
{
#ifdef HTS_BROWSER_LOGIN_TEST
    Backend &b = bk();

    if (b.trace == nullptr) {
        return;
    }

    const bool insideApi = b.apiDepth > 0;
    b.traceInsideApi += insideApi ? 1 : 0;
    inCallback([&]() {
        b.trace(b.traceCtx, sid, event, url == nil ? nullptr : url.UTF8String, status,
                detail == nil ? nullptr : detail.UTF8String);
    });
    b.traceInsideApi -= insideApi ? 1 : 0;
#else
    (void) sid;
    (void) event;
    (void) url;
    (void) status;
    (void) detail;
#endif
}

Session *findSession(hts_browser_login_id sid)
{
    auto it = bk().sessions.find(sid);
    return it == bk().sessions.end() ? nullptr : it->second;
}

std::vector<Session *> sessionsOn(const Profile *p)
{
    std::vector<Session *> list;

    for (auto &e : bk().sessions) {
        if (e.second->profile == p) {
            list.push_back(e.second);
        }
    }

    return list;
}

/// May P be freed? A session inside its on_finished still uses it.
bool idle(const Profile *p)
{
    return p->ending == 0 && sessionsOn(p).empty();
}

/// The ids of the sessions on any profile with KEY, the cached one and those findProfile() evicted.
std::vector<hts_browser_login_id> sessionsOfKey(const std::string &key)
{
    std::vector<hts_browser_login_id> list;

    for (auto &e : bk().sessions) {
        if (e.second->profile->key == key) {
            list.push_back(e.first);
        }
    }

    return list;
}

std::vector<CookieCopy> copyCookies(NSArray<NSHTTPCookie *> *list)
{
    std::vector<CookieCopy> out;
    NSDate *now = [NSDate date];

    for (NSHTTPCookie *q in list) {
        // WebKit may still list a cookie that has expired, and the host must not get it.
        if (q.expiresDate != nil && [q.expiresDate compare:now] != NSOrderedDescending) {
            continue;
        }

        out.emplace_back();
        CookieCopy &k = out.back();
        k.name = utf8(q.name);
        k.value = utf8(q.value);
        k.domain = utf8(q.domain);
        k.path = utf8(q.path);
        std::memset(&k.c, 0, sizeof(k.c));
        k.c.size = sizeof(k.c);
        k.c.secure = q.isSecure ? 1 : 0;
        k.c.expires = q.isSessionOnly || q.expiresDate == nil ? -1
                      : static_cast<int64_t>(std::floor(q.expiresDate.timeIntervalSince1970));
        k.c.http_only = q.isHTTPOnly ? 1 : 0;
        k.c.host_only = [q.domain hasPrefix:@"."] ? 0 : 1;
        NSString *ss = q.sameSitePolicy;

        // WebKit gives nil both for SameSite=None and for no attribute, so nil tells nothing.
        if ([ss isEqualToString:NSHTTPCookieSameSiteStrict]) {
            k.c.same_site = HTS_BL_SAMESITE_STRICT;
        } else if ([ss isEqualToString:NSHTTPCookieSameSiteLax]) {
            k.c.same_site = HTS_BL_SAMESITE_LAX;
        } else {
            k.c.same_site = HTS_BL_SAMESITE_UNKNOWN;
        }
    }

    // The strings move with the vector, so point at them once it is final.
    for (CookieCopy &k : out) {
        k.c.name = k.name.c_str();
        k.c.value = k.value.c_str();
        k.c.domain = k.domain.c_str();
        k.c.path = k.path.c_str();
    }

    return out;
}

/// Returns "scheme://host[:port]" for an http or https URL, else "".
std::string siteOf(NSURL *u)
{
    NSString *scheme = u.scheme.lowercaseString;

    if (u == nil || u.host.length == 0 || (![scheme isEqualToString:@"http"] && ![scheme isEqualToString:@"https"])) {
        return std::string();
    }

    NSURLComponents *c = [NSURLComponents new];
    c.scheme = scheme;
    c.host = u.host;
    c.port = u.port;
    return utf8(c.string);
}

void addSite(Session *s, NSURL *u)
{
    const std::string site = siteOf(u);

    if (!site.empty() && std::find(s->sites.begin(), s->sites.end(), site) == s->sites.end()) {
        s->sites.push_back(site);
    }
}

/// An address without a scheme gets http://. A port number does not read as a scheme.
NSURL *typedUrl(NSString *typed)
{
    NSString *t = [typed stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];

    if (t.length == 0) {
        return nil;
    }

    return [NSURL URLWithString:[t containsString:@":/"] ? t : [@"http://" stringByAppendingString:t]];
}

// --- KEEP and FRESH stores ---

NSString *mapPath(NSString *folder)
{
    return [folder stringByAppendingPathComponent:mapFileName];
}

/// FOLDER's map, or an empty one when the map names another folder, as in a copied project.
StoreMap readMap(NSString *folder)
{
    StoreMap m;
    NSString *text = [NSString stringWithContentsOfFile:mapPath(folder) encoding:NSUTF8StringEncoding error:nil];
    NSArray<NSString *> *lines = [text componentsSeparatedByString:@"\n"];
    NSString *const folderTag = @"folder ";
    NSUUID *const nilUuid = [[NSUUID alloc] initWithUUIDString:@"00000000-0000-0000-0000-000000000000"];

    if (lines.count == 0 || ![lines[0] isEqualToString:[folderTag stringByAppendingString:folder]]) {
        return m;
    }

    for (NSString *line in lines) {
        NSArray<NSString *> *w = [line componentsSeparatedByString:@" "];

        if ([w[0] isEqualToString:@"forget"]) {
            m.forget = true;
        } else if (w.count == 2) {
            NSUUID *u = [[NSUUID alloc] initWithUUIDString:w[1]];

            if (u == nil || [u isEqual:nilUuid]) {
                continue;
            } else if ([w[0] isEqualToString:@"store"]) {
                m.current = u;
            } else if ([w[0] isEqualToString:@"old"]) {
                [m.old addObject:u];
            }
        }
    }

    return m;
}

/// Appends to TO the uuids of FROM it does not hold yet.
void addUnique(NSMutableArray<NSUUID *> *to, NSArray<NSUUID *> *from)
{
    for (NSUUID *u in from) {
        if (![to containsObject:u]) {
            [to addObject:u];
        }
    }
}

/// The stores M names: the current one, then the old ones.
NSMutableArray<NSUUID *> *storesOf(const StoreMap &m)
{
    NSMutableArray<NSUUID *> *stores = [NSMutableArray array];

    if (m.current != nil) {
        [stores addObject:m.current];
    }

    addUnique(stores, m.old);
    return stores;
}

[[nodiscard]] bool writeMap(NSString *folder, const StoreMap &m)
{
    NSMutableString *text = [NSMutableString stringWithFormat:@"folder %@\n", folder];

    if (m.current != nil) {
        [text appendFormat:@"store %@\n", m.current.UUIDString];
    }

    for (NSUUID *u in m.old) {
        [text appendFormat:@"old %@\n", u.UUIDString];
    }

    if (m.forget) {
        [text appendString:@"forget\n"];
    }

    [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
    return [text writeToFile:mapPath(folder) atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

/// The folder WebKit keeps the store U in. WebKit picks it, under the home folder.
NSString *storeFolder(NSUUID *u)
{
    NSString *webkit = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/WebKit"];
    NSMutableArray<NSString *> *owners = [NSMutableArray array];
    NSString *bundle = NSBundle.mainBundle.bundleIdentifier;

    if (bundle.length > 0) {
        [owners addObject:bundle];
    }

    [owners addObject:NSProcessInfo.processInfo.processName];

    for (NSString *owner in owners) {
        NSString *base = [[webkit stringByAppendingPathComponent:owner] stringByAppendingPathComponent:@"WebsiteDataStore"];

        for (NSString *e in [[NSFileManager defaultManager] contentsOfDirectoryAtPath:base error:nil]) {
            if ([e caseInsensitiveCompare:u.UUIDString] == NSOrderedSame) {
                return [base stringByAppendingPathComponent:e];
            }
        }
    }

    return [[[webkit stringByAppendingPathComponent:owners[0]] stringByAppendingPathComponent:@"WebsiteDataStore"]
            stringByAppendingPathComponent:u.UUIDString];
}

bool exists(NSString *path)
{
    return [[NSFileManager defaultManager] fileExistsAtPath:path];
}

/// Asks WebKit to delete the store U. DONE gets whether it is gone.
void removeStore(NSUUID *u, void (^done)(bool gone))
{
    if (@available(macOS 14, *)) {
        [WKWebsiteDataStore removeDataStoreForIdentifier:u
                                       completionHandler:^(NSError *e) {
                                           NSString *f = storeFolder(u);

                                           if (e == nil && exists(f)) {
                                               [[NSFileManager defaultManager] removeItemAtPath:f error:nil];
                                           }

                                           done(e == nil && !exists(f));
                                       }];
    } else {
        done(false); // unreachable: KEEP and FRESH are refused before macOS 14
    }
}

/// Asks WebKit to delete STORES. DONE gets whether all of them are gone.
void removeStores(NSArray<NSUUID *> *stores, void (^done)(bool allGone))
{
    __block NSUInteger left = stores.count;
    __block bool all = true;

    if (left == 0) {
        done(true);
        return;
    }

    for (NSUUID *u in stores) {
        removeStore(u, ^(bool gone) {
            all = all && gone;

            if (--left == 0) {
                done(all);
            }
        });
    }
}

/// Deletes the stores FOLDER no longer uses, in the background. One still in use goes at a later sweep.
void sweepOld(NSString *folder)
{
    StoreMap m = readMap(folder);

    for (NSUUID *u in [m.old copy]) {
        removeStore(u, ^(bool gone) {
            // A forget() may have deleted the folder meanwhile, and the map must not bring it back.
            if (gone && exists(mapPath(folder))) {
                StoreMap now = readMap(folder);
                [now.old removeObject:u];
                (void) writeMap(folder, now);
            }
        });
    }
}

// --- profiles ---

bool validMode(int32_t mode)
{
    return mode == HTS_BL_PROFILE_KEEP || mode == HTS_BL_PROFILE_FRESH || mode == HTS_BL_PROFILE_MEMORY;
}

/// Resolves the symlinks in the absolute path P, also before its last folders exist.
/// A symlinked folder and its target must share one key, and creating the folder must not change it.
NSString *resolvedPath(NSString *p)
{
    NSMutableArray<NSString *> *missing = [NSMutableArray array];
    NSString *head = p;

    while (!exists(head) && head.length > 1) {
        [missing insertObject:head.lastPathComponent atIndex:0];
        head = head.stringByDeletingLastPathComponent;
    }

    char real[PATH_MAX];

    if (realpath(head.fileSystemRepresentation, real) == nullptr) {
        return p;
    }

    NSString *out = [[NSFileManager defaultManager] stringWithFileSystemRepresentation:real length:std::strlen(real)];
    bool climbed = false;

    // realpath() resolved the head's "..", so only the missing tail is folded by name.
    for (NSString *c in missing) {
        if ([c isEqualToString:@".."]) {
            out = out.stringByDeletingLastPathComponent;
            climbed = true;
        } else if ([c isEqualToString:@"."]) {
            continue;
        } else {
            out = [out stringByAppendingPathComponent:c];
        }
    }

    // A ".." can climb back into existing folders, whose symlinks then need resolving.
    return climbed ? resolvedPath(out) : out;
}

/// The folder a KEEP or FRESH profile named NAME uses.
NSString *folderOf(const char *name)
{
    if (name != nullptr && *name != '\0') {
        NSString *p = str(name).stringByExpandingTildeInPath;

        if (!p.absolutePath) {
            p = [[NSFileManager defaultManager].currentDirectoryPath stringByAppendingPathComponent:p];
        }

        return resolvedPath(p);
    }

    NSString *support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory, NSUserDomainMask, YES).firstObject;
    NSString *owner = NSBundle.mainBundle.bundleIdentifier ?: NSProcessInfo.processInfo.processName;
    return [[support stringByAppendingPathComponent:owner] stringByAppendingPathComponent:@"browser-login"];
}

const std::string diskPrefix = "disk:";

std::string diskKey(NSString *folder)
{
    return diskPrefix + utf8(folder);
}

/// Is KEY a disk key?
bool isDiskKey(const std::string &key)
{
    return key.compare(0, diskPrefix.size(), diskPrefix) == 0;
}

/// Return the folder of the disk key KEY.
NSString *folderOfKey(const std::string &key)
{
    return str(key.c_str() + diskPrefix.size());
}

/// NULL and "" name the same default profile.
std::string keyOf(const char *name, int32_t mode)
{
    if (mode == HTS_BL_PROFILE_MEMORY) {
        return std::string("memory:") + (name == nullptr ? "" : name);
    }

    return diskKey(folderOf(name));
}

/// Is KEY the key TOP, or the disk key of a folder below the disk key TOP?
bool under(const std::string &key, const std::string &top)
{
    if (key.compare(0, top.size(), top) != 0) {
        return false;
    }

    // The root folder's key already ends in '/'.
    return key.size() == top.size() || (isDiskKey(top) && (top.back() == '/' || key[top.size()] == '/'));
}

/// Adds the environment variable NAME to PATHS when it holds an absolute path.
void addEnvPath(NSMutableArray<NSString *> *paths, const char *name)
{
    const char *v = getenv(name);
    NSString *p = v != nullptr ? str(v) : nil;

    if (p.absolutePath) {
        [paths addObject:p];
    }
}

/// Must forget() refuse FOLDER, because it walks and deletes the whole folder?
/// Returns true for the root, a folder just below it, a home folder or one above it, and a temporary root.
bool protectedFolder(NSString *folder)
{
    if (folder.pathComponents.count < 3) {
        return true;
    }

    NSMutableArray<NSString *> *homes = [NSMutableArray arrayWithObject:NSHomeDirectory()];
    NSMutableArray<NSString *> *temps = [NSMutableArray arrayWithObjects:NSTemporaryDirectory(), @"/tmp", nil];
    addEnvPath(homes, "HOME");
    addEnvPath(temps, "TMPDIR");
    NSString *above = [folder stringByAppendingString:@"/"];

    for (NSString *h in homes) {
        NSString *r = resolvedPath(h);

        if ([r isEqualToString:folder] || [r hasPrefix:above]) {
            return true;
        }
    }

    for (NSString *t in temps) {
        if ([resolvedPath(t) isEqualToString:folder]) {
            return true;
        }
    }

    return false;
}

/// Is a forget() of KEY or of a folder above it running, or a retry of a folder above it?
bool forgetRunning(const std::string &key)
{
    for (const std::string &k : bk().forgetting) {
        if (under(key, k)) {
            return true;
        }
    }

    for (const std::string &k : bk().retrying) {
        // KEY's own retry may be stale, so forgetOwed() decides from KEY's map.
        if (k != key && under(key, k)) {
            return true;
        }
    }

    return false;
}

void makeStore(Profile *p, hts_browser_login_id traceId)
{
    if (p->mode == HTS_BL_PROFILE_MEMORY) {
        p->store = [WKWebsiteDataStore nonPersistentDataStore];
    } else if (@available(macOS 14, *)) {
        p->store = [WKWebsiteDataStore dataStoreForIdentifier:p->uuid];
    }

    trace(traceId, HTS_BL_EV_PROFILE_CREATED, nil, 0, str(p->name.c_str()));
}

/// Gives FOLDER a new store and queues INUSE, if any, for the sweep. Returns nil if the map cannot be written.
NSUUID *newStore(NSString *folder, NSUUID *inUse)
{
    StoreMap m = readMap(folder);

    if (inUse != nil) {
        [m.old addObject:inUse];
    }

    // Once the map names the new store, nothing opens the old one again, even if deleting it fails.
    m.current = [NSUUID UUID];
    return writeMap(folder, m) ? m.current : nil;
}

/// Makes the profile for KEY, with a new store when FRESH. Returns nullptr if its folder cannot hold the map.
Profile *newProfile(const std::string &key, const char *name, int32_t mode, hts_browser_login_id traceId)
{
    Profile *p = new Profile;
    p->key = key;
    p->name = name == nullptr ? "" : name;
    p->mode = mode == HTS_BL_PROFILE_MEMORY ? HTS_BL_PROFILE_MEMORY : HTS_BL_PROFILE_KEEP;

    if (p->mode != HTS_BL_PROFILE_MEMORY) {
        p->folder = folderOf(name);
        NSUUID *current = readMap(p->folder).current;
        p->uuid = mode == HTS_BL_PROFILE_FRESH || current == nil ? newStore(p->folder, current) : current;

        if (p->uuid == nil) {
            delete p;
            return nullptr;
        }

        sweepOld(p->folder);
    }

    makeStore(p, traceId);
    return p;
}

/// Frees P, which the cache no longer holds.
void freeProfile(Profile *p, hts_browser_login_id traceId)
{
    p->store = nil;
    trace(traceId, HTS_BL_EV_PROFILE_DESTROYED, nil, 0, str(p->name.c_str()));
    delete p;
}

/// Removes P from the cache and frees it. P must have no session left.
void dropProfile(Profile *p, hts_browser_login_id traceId)
{
    bk().profiles.erase(p->key);
    freeProfile(p, traceId);
}

/// The cached profile for KEY, or nullptr. A disk profile whose map now names another store, as after its folder
/// was renamed, leaves the cache.
Profile *findProfile(const std::string &key)
{
    auto it = bk().profiles.find(key);

    if (it == bk().profiles.end()) {
        return nullptr;
    }

    Profile *p = it->second;

    if (p->mode == HTS_BL_PROFILE_MEMORY || [readMap(p->folder).current isEqual:p->uuid]) {
        return p;
    }

    auto ev = bk().evicted.find(key);

    if (ev == bk().evicted.end()) {
        ev = bk().evicted.emplace(key, [NSMutableArray array]).first;
    }

    [ev->second addObject:p->uuid];

    if (idle(p)) {
        dropProfile(p, noSession);
    } else {
        bk().profiles.erase(it);
        p->orphan = true;
    }

    return nullptr;
}

// --- the parent's block ---

NSWindow *loginWindowFor(void *parent)
{
    for (auto &e : bk().sessions) {
        Session *s = e.second;

        if (s->parentKey == parent && s->state == State::Open && s->window != nil) {
            return s->window;
        }
    }

    return nil;
}

void blockParent(Session *s)
{
    NSWindow *pw = s->parentWindow;

    if (pw == nil) {
        return;
    }

    Backend &b = bk();
    s->parentKey = (__bridge void *) pw;
    b.blocked[s->parentKey]++;
    s->blocking = true;

    if (b.monitor == nil) {
        const NSEventMask mask = NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp | NSEventMaskRightMouseDown
                                 | NSEventMaskRightMouseUp | NSEventMaskOtherMouseDown | NSEventMaskOtherMouseUp
                                 | NSEventMaskLeftMouseDragged | NSEventMaskRightMouseDragged
                                 | NSEventMaskOtherMouseDragged | NSEventMaskScrollWheel | NSEventMaskKeyDown
                                 | NSEventMaskKeyUp;
        b.monitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask
                                                          handler:^NSEvent * (NSEvent * e) {
                                                              void *w = (__bridge void *) e.window;

                                                              if (bk().blocked.count(w) == 0) {
                                                                  return e;
                                                              }

                                                              [loginWindowFor(w) makeKeyAndOrderFront:nil];
                                                              return nil;
                                                          }];
    }
}

void unblockParent(Session *s)
{
    if (!s->blocking) {
        return;
    }

    s->blocking = false;
    Backend &b = bk();
    auto it = b.blocked.find(s->parentKey);

    if (--it->second <= 0) {
        b.blocked.erase(it);
    }

    if (b.blocked.empty() && b.monitor != nil) {
        [NSEvent removeMonitor:b.monitor];
        b.monitor = nil;
    }
}

// --- sessions ---

void deliverOpen(Session *s)
{
    if (s->openDelivered) {
        return;
    }

    s->openDelivered = true;

    if (s->onOpen != nullptr) {
        inCallback([s]() {
            s->onOpen(s->ctx, s->sid);
        });
    }
}

void info(Session *s, const char *key, NSString *value)
{
    if (s->onInfo != nullptr) {
        inCallback([s, key, value]() {
            s->onInfo(s->ctx, key, utf8(value));
        });
    }
}

/// Answers no and closes the dialogs of V, or all of S's when V is nil. S may be nullptr.
void endDialogs(Session *s, WKWebView *v)
{
    for (HtsBlJsDialog *d in s != nullptr ? [s->dialogs copy] : @[]) {
        if (v == nil || d.view == v) {
            [s->dialogs removeObject:d];
            [d answer:NO];
            [d.parent endSheet:d.sheet returnCode:NSModalResponseAbort];
        }
    }
}

enum class JsKind { Alert, Confirm, Prompt };

/// Returns S's text INDEX, or else AppKit's own translation of the standard button title KEY.
NSString *buttonText(Session *s, size_t index, NSString *key)
{
    return s->texts[index].length > 0 ? s->texts[index]
           : [[NSBundle bundleForClass:[NSAlert class]] localizedStringForKey:key value:key table:@"Common"];
}

/// Returns V's window, or nil if it is hidden or S is not open or nullptr.
NSWindow *dialogWindow(Session *s, WKWebView *v)
{
    NSWindow *win = v.window;

    // A popup that has not loaded a web page yet stays hidden, so its dialogs are refused.
    return s == nullptr || s->state != State::Open || win == nil || !(win.visible || win.miniaturized) ? nil : win;
}

using SheetDone = void (^)(NSModalResponse);

/// Adds D to S's dialogs. Returns the sheet's completion, which removes D and answers ok when the sheet returns ACCEPT.
SheetDone trackDialog(hts_browser_login_id sid, Session *s, HtsBlJsDialog *d, NSModalResponse accept)
{
    [s->dialogs addObject:d];
    return ^(NSModalResponse r) {
        if (Session *t = findSession(sid)) {
            [t->dialogs removeObject:d];
        }

        [d answer:r == accept];
    };
}

/// Shows a KIND dialog of V as a sheet on its window. ANSWER gets no at once if dialogWindow() is nil.
void showDialog(hts_browser_login_id sid, WKWebView *v, WKFrameInfo *frame, JsKind kind, NSString *message,
                NSString *defaultText, void (^answer)(BOOL ok, NSString *text))
{
    Session *s = findSession(sid);
    NSWindow *win = dialogWindow(s, v);

    if (win == nil) {
        answer(NO, nil);
        return;
    }

    NSAlert *a = [NSAlert new];
    a.messageText = message ?: @"";
    WKSecurityOrigin *o = frame.securityOrigin;

    // Name the asking site, as a browser does.
    if (o.host.length > 0) {
        a.informativeText = o.port > 0 ? [NSString stringWithFormat:@"%@://%@:%ld", o.protocol, o.host, (long) o.port]
                                       : [NSString stringWithFormat:@"%@://%@", o.protocol, o.host];
    }

    [a addButtonWithTitle:buttonText(s, HTS_BL_TEXT_OK, @"OK")];

    if (kind != JsKind::Alert) {
        // AppKit binds Escape by itself only to a "Cancel" title.
        [a addButtonWithTitle:buttonText(s, HTS_BL_TEXT_CANCEL, @"Cancel")].keyEquivalent = @"\033";
    }

    HtsBlJsDialog *d = [HtsBlJsDialog new];

    if (kind == JsKind::Prompt) {
        NSTextField *f = [NSTextField textFieldWithString:defaultText ?: @""];
        f.frame = NSMakeRect(0, 0, 300, f.intrinsicContentSize.height);
        f.accessibilityLabel = a.messageText;
        a.accessoryView = f;
        [a layout];
        a.window.initialFirstResponder = f;
        d.input = f;
    }

    d.view = v;
    d.parent = win;
    d.sheet = a.window;
    d.alert = a;
    d.handler = answer;
    [a beginSheetModalForWindow:win completionHandler:trackDialog(sid, s, d, NSAlertFirstButtonReturn)];
    // AppKit clears a Return set before the sheet shows, and binds it to no translated title.
    a.buttons.firstObject.keyEquivalent = @"\r";
}

/// Shows the file chooser of V as a sheet on its window. ANSWER gets nil at once if dialogWindow() is nil.
void showOpenPanel(hts_browser_login_id sid, WKWebView *v, WKOpenPanelParameters *params,
                   void (^answer)(NSArray<NSURL *> *urls))
{
    Session *s = findSession(sid);
    NSWindow *win = dialogWindow(s, v);

    if (win == nil) {
        answer(nil);
        return;
    }

    NSOpenPanel *panel = [NSOpenPanel openPanel];
    // A folder input picks folders only, as Qt's does. WebKit gives no public accepted types, so every file shows.
    panel.allowsMultipleSelection = params.allowsMultipleSelection;
    panel.canChooseDirectories = params.allowsDirectories;
    panel.canChooseFiles = !params.allowsDirectories;
    HtsBlJsDialog *d = [HtsBlJsDialog new];
    d.view = v;
    d.parent = win;
    d.sheet = panel;
    d.files = ^{
        return panel.URLs;
    };
    __weak HtsBlJsDialog *weak = d;
    d.handler = ^(BOOL ok, NSString *) {
        answer(ok ? weak.files() : nil);
    };
    [panel beginSheetModalForWindow:win completionHandler:trackDialog(sid, s, d, NSModalResponseOK)];
}

/// Closes popup P and forgets it.
void closePopup(Session *s, HtsBlPopup *p)
{
    WKWebView *v = p.view;
    NSWindow *w = p.window;
    endDialogs(s, v);
    v.navigationDelegate = nil;
    v.UIDelegate = nil;
    [v stopLoading];
    w.delegate = nil;
    [w orderOut:nil];
    [w close];

    if (s != nullptr) {
        [s->popups removeObject:p];
    }

    // P may be in one of its own callbacks, so it lives until the run loop turns.
    post(^{
        (void) p;
    });
}

/// Closes every popup window of S.
void closePopups(Session *s)
{
    for (HtsBlPopup *p in [s->popups copy]) {
        closePopup(s, p);
    }
}

/// Returns the popup of S that shows V, or nil.
HtsBlPopup *popupOf(Session *s, WKWebView *v)
{
    for (HtsBlPopup *p in s->popups) {
        if (p.view == v) {
            return p;
        }
    }

    return nil;
}

/// Is U blank, as a popup that gets its address later starts?
bool blankUrl(NSURL *u)
{
    return u == nil || u.absoluteString.length == 0 || [u.absoluteString isEqualToString:@"about:blank"];
}

/// Opens a popup of session SID for ACTION, sized by FEATURES. CFG comes from the opener, so the page keeps window.opener.
/// Only a web page or a blank one may open, and the window shows once a web page loads in it. Returns the popup's view, or nil.
WKWebView *openPopup(hts_browser_login_id sid, WKWebViewConfiguration *cfg, WKNavigationAction *action,
                     WKWindowFeatures *features)
{
    Session *s = findSession(sid);
    NSURL *u = action.request.URL;

    if (s == nullptr || s->state != State::Open || s->profile->clearing || s->window == nil
        || (siteOf(u).empty() && !blankUrl(u))) {
        return nil;
    }

    const CGFloat w = features.width != nil && features.width.doubleValue > 0 ? features.width.doubleValue : 500;
    const CGFloat h = features.height != nil && features.height.doubleValue > 0 ? features.height.doubleValue : 600;
    NSWindow *win = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, w, h)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                          | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    win.releasedWhenClosed = NO;
    const NSRect lf = s->window.frame;
    [win setFrameOrigin:NSMakePoint(NSMidX(lf) - win.frame.size.width / 2, NSMidY(lf) - win.frame.size.height / 2)];
    WKWebView *v = [[WKWebView alloc] initWithFrame:win.contentView.bounds configuration:cfg];
    v.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    if (s->customAgent != nil) {
        v.customUserAgent = s->customAgent;
    }

    [win.contentView addSubview:v];
    HtsBlPopup *p = [HtsBlPopup new];
    p.sid = sid;
    p.window = win;
    p.view = v;
    v.navigationDelegate = p;
    v.UIDelegate = p;
    win.delegate = p;
    [s->popups addObject:p];
    return v;
}

void destroyView(Session *s)
{
    endDialogs(s, nil);
    closePopups(s);
    WKWebView *v = s->view;

    if (v == nil) {
        return;
    }

    s->view = nil;
    [v removeObserver:(id) s->delegate forKeyPath:@"URL"];
    [v removeObserver:(id) s->delegate forKeyPath:@"loading"];
    [v.configuration.userContentController removeScriptMessageHandlerForName:closeHandlerName];
    v.navigationDelegate = nil;
    v.UIDelegate = nil;
    [v stopLoading];
    [v removeFromSuperview];
}

/// Destroys the window and lifts the parent's block if this was its last session.
void destroyWindow(Session *s)
{
    destroyView(s);

    if (s->window != nil) {
        NSWindow *w = s->window;
        s->window = nil;
        w.delegate = nil;
        [w orderOut:nil];
        [w close];
    }

    unblockParent(s);
}

/// Makes U the final URL of S, if S is open and U is a web address.
void noteFinal(Session *s, NSURL *u)
{
    if (s->state == State::Open && !siteOf(u).empty()) {
        s->finalUrl = u.absoluteString;
    }
}

/// Records the page S shows now as its final URL.
void notePage(Session *s)
{
    WKBackForwardList *list = s->view.backForwardList;
    s->committed = s->view.URL;
    s->otherItems = [list.backList arrayByAddingObjectsFromArray:list.forwardList];
    noteFinal(s, s->view.URL);
}

void captureEnd(Session *s)
{
    if (s->window != nil) {
        const NSSize size = s->window.contentView.frame.size;
        s->windowSize = [NSString stringWithFormat:@"%dx%d", static_cast<int>(std::lround(size.width)),
                         static_cast<int>(std::lround(size.height))];
    }
}

bool harvests(int32_t result)
{
    return result == HTS_BL_RESULT_DONE_BUTTON || result == HTS_BL_RESULT_DONE_WINDOW
           || result == HTS_BL_RESULT_DONE_HOST;
}

/// Runs the end sequence of S, with no pumping inside, then deletes it.
void endSequence(Session *s)
{
    Backend &b = bk();
    const hts_browser_login_id sid = s->sid;
    const int32_t result = s->result;
    Profile *p = s->profile;

    if (s->onPage != nullptr) {
        for (const std::string &site : s->sites) {
            int32_t more = 0;
            inCallback([s, &site, &more]() {
                more = s->onPage(s->ctx, site.c_str());
            });

            if (more == 0) {
                break;
            }
        }
    }

    info(s, "user-agent", s->customAgent ?: s->userAgent);
    // With no page, report the start address.
    info(s, "final-url", s->finalUrl.length > 0 ? s->finalUrl : (s->start.absoluteString ?: @""));
    info(s, "window-size", s->windowSize);

    if (s->onCookie != nullptr) {
        for (const CookieCopy &k : s->cookies) {
            int32_t more = 0;
            inCallback([s, &k, &more]() {
                more = s->onCookie(s->ctx, &k.c);
            });

            if (more == 0) {
                break;
            }
        }
    }

    // From here on, its id answers NO_SESSION.
    b.sessions.erase(sid);
    p->ending++;
    inCallback([s, sid, result]() {
        s->onFinished(s->ctx, sid, result);
    });
    p->ending--;

    if (s->runResult != nullptr) {
        *s->runResult = result;
    }

    delete s;

    if (p->orphan && idle(p)) {
        freeProfile(p, noSession);
    }
}

/// Asks WebKit to write the cookies of S's disk profile now rather than seconds later, so a host that quits once
/// on_finished returns keeps them. The end sequence waits for it, at most flushBoundMs and not past the harvest bound.
void flushThenEnd(Session *s)
{
    WKHTTPCookieStore *cs = s->profile->mode == HTS_BL_PROFILE_MEMORY ? nil : s->profile->store.httpCookieStore;
    SEL sel = NSSelectorFromString(@"_flushCookiesToDiskWithCompletionHandler:");
    const bool canFlush = cs != nil && [cs respondsToSelector:sel];
    static bool told = false;

    if (cs != nil && !canFlush && !told) {
        told = true;
        NSLog(@"htsbrowserlogin-wk: this WebKit cannot write cookies on demand, so a run that quits at once "
              @"may lose its login");
    }

    if (!canFlush) {
        endSequence(s);
        return;
    }

    const hts_browser_login_id sid = s->sid;
    const double wait = s->harvestStart > 0 ? std::min(flushBoundMs, s->harvestStart + bk().harvestBoundMs - nowMs())
                        : flushBoundMs;
    // Runs twice, after the flush and at the timer, and the second run finds no session.
    void (^end)(void) = ^{
        if (Session *t = findSession(sid)) {
            endSequence(t);
        }
    };
    void (^flushed)(void) = ^{
        bk().flushes--;
        end();
    };
    bk().flushes++;
    // A private WebKit call, because WebKit has no public one that writes cookies to disk.
    reinterpret_cast<void (*)(id, SEL, id)>([cs methodForSelector:sel])(cs, sel, flushed);
    after(std::max(wait, 0.0), end);
}

/// Ends S with RESULT: collects nothing more, destroys its window, then runs its end sequence.
void finish(Session *s, int32_t result)
{
    if (s->finishing) {
        return;
    }

    s->finishing = true;
    s->state = State::Ending;
    s->result = result;
    deliverOpen(s);
    captureEnd(s);
    destroyWindow(s);

    if (!harvests(result)) {
        s->cookies.clear();
    }

    trace(s->sid, HTS_BL_EV_CLOSE, nil, result);
    flushThenEnd(s);
}

/// Reads the cookies of S's profile, once no wipe runs, then ends S.
void collect(hts_browser_login_id sid)
{
    Session *s = findSession(sid);

    if (s == nullptr || s->finishing) {
        return;
    }

    if (nowMs() - s->harvestStart >= bk().harvestBoundMs) {
        finish(s, HTS_BL_RESULT_BROWSER_GONE);
        return;
    }

    // A harvest that starts during a wipe of its profile waits for it.
    if (s->profile->clearing) {
        after(pumpSliceSec * 1000, ^{
            collect(sid);
        });
        return;
    }

    [s->profile->store.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *list) {
        Session *t = findSession(sid);

        if (t == nullptr || t->finishing) {
            return;
        }

        if (nowMs() - t->harvestStart >= bk().harvestBoundMs) {
            finish(t, HTS_BL_RESULT_BROWSER_GONE);
            return;
        }

        t->cookies = copyCookies(list);

        for (const CookieCopy &k : t->cookies) {
            trace(sid, HTS_BL_EV_COOKIE, nil, 0, str(k.name.c_str()));
        }

        if ((t = findSession(sid)) != nullptr) {
            finish(t, t->result);
        }
    }];
}

/// Starts the harvest of S, which ends it with RESULT once the cookies are read.
void harvest(Session *s, int32_t result)
{
    if (s->state != State::Open) {
        return;
    }

    const hts_browser_login_id sid = s->sid;
    s->state = State::Ending;
    s->result = result;
    s->harvestStart = nowMs();
    captureEnd(s);
    endDialogs(s, nil);
    closePopups(s);
    [s->window orderOut:nil];
    after(bk().harvestBoundMs, ^{
        if (Session *t = findSession(sid)) {
            finish(t, HTS_BL_RESULT_BROWSER_GONE);
        }
    });
    collect(sid);
}

void discard(Session *s)
{
    if (s->state == State::Open) {
        finish(s, HTS_BL_RESULT_DISCARDED);
    }
}

void buildView(Session *s, NSURL *url);

/// The reload after a wipe: reloads the page, or the address bar's URL after an error, in every open session on P.
void reloadAll(Profile *p)
{
    for (Session *s : sessionsOn(p)) {
        if (s->state == State::Open && s->view != nil) {
            endDialogs(s, s->view);
            NSURL *u = s->errorNav == nil && s->view.URL != nil ? s->view.URL : typedUrl(s->address.stringValue);
            s->errorNav = nil;

            if (u != nil) {
                [s->view loadRequest:[NSURLRequest requestWithURL:u]];
            } else {
                [s->view reload];
            }
        }
    }
}

void clearClicked(hts_browser_login_id sid)
{
    Session *s = findSession(sid);

    if (s == nullptr || s->state != State::Open || s->profile->clearing) {
        return;
    }

    Profile *p = s->profile;

    for (Session *o : sessionsOn(p)) {
        if (o->state != State::Open) {
            return; // no Clear during a harvest
        }
    }

    const std::string key = p->key;
    p->clearing = true;

    for (Session *o : sessionsOn(p)) {
        closePopups(o);
    }

    deliverOpen(s);
    trace(sid, HTS_BL_EV_CLEAR);
    WKWebsiteDataStore *store = p->store;
    [store.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *list) {
        Session *t = findSession(sid);

        if (t != nullptr && t->onClear != nullptr) {
            const std::vector<CookieCopy> cookies = copyCookies(list);
            std::vector<const hts_browser_login_cookie *> ptrs;

            for (const CookieCopy &k : cookies) {
                ptrs.push_back(&k.c);
            }

            inCallback([t, &ptrs]() {
                t->onClear(t->ctx, t->sid, ptrs.data(), ptrs.size());
            });
        }

        [store removeDataOfTypes:[WKWebsiteDataStore allWebsiteDataTypes]
                   modifiedSince:[NSDate distantPast]
               completionHandler:^{
                   auto it = bk().profiles.find(key);

                   if (it != bk().profiles.end() && it->second->store == store) {
                       it->second->clearing = false;
                       reloadAll(it->second);
                   }
               }];
    }];
}

void helpClicked(hts_browser_login_id sid)
{
    Session *s = findSession(sid);

    if (s != nullptr && s->state == State::Open && s->onHelp != nullptr) {
        deliverOpen(s);

        if ((s = findSession(sid)) != nullptr) {
            inCallback([s]() {
                s->onHelp(s->ctx, s->sid);
            });
        }
    }
}

void goClicked(hts_browser_login_id sid)
{
    Session *s = findSession(sid);
    NSURL *u = s == nullptr ? nil : typedUrl(s->address.stringValue);

    if (u != nil && s->view != nil && s->state == State::Open) {
        s->errorNav = nil;
        [s->view loadRequest:[NSURLRequest requestWithURL:u]];
    }
}

NSString *htmlEscape(NSString *t)
{
    t = [t stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"];
    t = [t stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
    return [t stringByReplacingOccurrencesOfString:@">" withString:@"&gt;"];
}

bool isTlsError(NSError *e)
{
    return [e.domain isEqualToString:NSURLErrorDomain] && e.code <= NSURLErrorSecureConnectionFailed
           && e.code >= NSURLErrorClientCertificateRequired;
}

/// A failed main-frame load: WebKit keeps the old page, so a TLS error gets a page of ours.
void navFailed(hts_browser_login_id sid, WKNavigation *nav, NSError *e)
{
    Session *s = findSession(sid);

    if (s == nullptr || nav == s->errorNav) {
        return;
    }

    if (([e.domain isEqualToString:NSURLErrorDomain] && e.code == NSURLErrorCancelled)
            || ([e.domain isEqualToString:@"WebKitErrorDomain"] && e.code == frameLoadInterrupted)) {
        return; // replaced by another load, or a download refused
    }

    NSURL *failed = e.userInfo[NSURLErrorFailingURLErrorKey] ?: s->provisional;

    // WebView2 commits an error page at the failed URL, so WinHTTrack reports it.
    if ([e.domain isEqualToString:NSURLErrorDomain]) {
        noteFinal(s, failed);
    }

    trace(sid, HTS_BL_EV_NAV_DONE, failed.absoluteString, s->navStatus);

    if ((s = findSession(sid)) == nullptr || s->state != State::Open || s->view == nil) {
        return;
    }

    if (!isTlsError(e)) {
        s->status.stringValue = e.localizedDescription ?: @"";
        return;
    }

    NSString *host = failed.host ?: @"";
    NSString *reason = e.localizedDescription ?: @"";
    NSString *line = [NSString stringWithFormat:@"%@ %@: %@", s->texts[HTS_BL_TEXT_TLS_ERROR], host, reason];
    s->status.stringValue = line;
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><meta charset=\"utf-8\"><title>%@</title>"
                      "<body style=\"font-family:-apple-system,sans-serif;margin:2em\"><h2>%@</h2><p>%@</p></body>",
                      htmlEscape(s->texts[HTS_BL_TEXT_TLS_ERROR]), htmlEscape(host), htmlEscape(reason)];
    s->errorNav = [s->view loadHTMLString:html baseURL:nil];
    deliverOpen(s);

    if ((s = findSession(sid)) != nullptr) {
        info(s, "tls-error", [NSString stringWithFormat:@"%@ %@", host, reason]);
    }
}

#ifdef HTS_BROWSER_LOGIN_TEST
/// Does the server certificate of TRUST match the test certificate compiled in?
bool testPinned(SecTrustRef trust)
{
    CFArrayRef chain = SecTrustCopyCertificateChain(trust);
    bool match = false;

    if (chain != nullptr && CFArrayGetCount(chain) > 0) {
        SecCertificateRef leaf = (SecCertificateRef) CFArrayGetValueAtIndex(chain, 0);
        NSData *der = CFBridgingRelease(SecCertificateCopyData(leaf));
        unsigned char md[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(der.bytes, static_cast<CC_LONG>(der.length), md);
        NSMutableString *hex = [NSMutableString string];

        for (unsigned char c : md) {
            [hex appendFormat:@"%02X", c];
        }

        match = [hex isEqualToString:str(HTS_BL_TEST_CERT_SHA256)];
    }

    if (chain != nullptr) {
        CFRelease(chain);
    }

    return match;
}
#endif

} // namespace

/// Every delegate of one session. It holds only the id, so a late call after the end finds nothing.
@interface HtsBlDelegate : NSObject <WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler, NSWindowDelegate>
@property(nonatomic) hts_browser_login_id sid;
@end

@implementation HtsBlDelegate

- (void)go:(id)sender
{
    (void) sender;
    goClicked(self.sid);
}

- (void)clear:(id)sender
{
    (void) sender;
    clearClicked(self.sid);
}

- (void)help:(id)sender
{
    (void) sender;
    helpClicked(self.sid);
}

- (void)done:(id)sender
{
    (void) sender;

    if (Session *s = findSession(self.sid)) {
        harvest(s, HTS_BL_RESULT_DONE_BUTTON);
    }
}

- (BOOL)windowShouldClose:(NSWindow *)sender
{
    (void) sender;

    if (Session *s = findSession(self.sid)) {
        harvest(s, HTS_BL_RESULT_DONE_WINDOW);
    }

    return NO;
}

- (void)userContentController:(WKUserContentController *)ucc didReceiveScriptMessage:(WKScriptMessage *)message
{
    (void) ucc;
    Session *s = findSession(self.sid);

    if (s == nullptr || !message.frameInfo.isMainFrame) {
        return;
    }

    // Popups share the user script, so their window.close() lands here too and closes only the popup.
    if (message.webView != s->view) {
        if (HtsBlPopup *p = popupOf(s, message.webView)) {
            closePopup(s, p);
        }

        return;
    }

    // WebKit ignores window.close() from a page it did not open, so the user script reports it.
    harvest(s, HTS_BL_RESULT_DONE_WINDOW);
}

- (void)observeValueForKeyPath:(NSString *)keyPath
                      ofObject:(id)object
                        change:(NSDictionary<NSKeyValueChangeKey, id> *)change
                       context:(void *)context
{
    (void) change;
    (void) context;
    Session *s = findSession(self.sid);

    if (s != nullptr && s->view == object && s->errorNav == nil && s->view.URL != nil) {
        if ([keyPath isEqualToString:@"URL"]) {
            s->address.stringValue = s->view.URL.absoluteString;
        }

        // A pending back or forward is already the current item, so a same-document one counts once loading ends.
        // A failed load restores the shown URL.
        WKBackForwardListItem *item = s->view.backForwardList.currentItem;
        if ((!s->view.loading || ([s->view.URL isEqual:item.URL] && ![s->otherItems containsObject:item]))
                && ![s->view.URL isEqual:s->committed]) {
            notePage(s);
        }
    }
}

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationAction:(WKNavigationAction *)action
                    decisionHandler:(void (^)(WKNavigationActionPolicy))handler
{
    (void) webView;
    (void) action;
    // Allow target=_blank too, so WebKit asks createWebView for a window.
    handler(WKNavigationActionPolicyAllow);
}

- (WKWebView *)webView:(WKWebView *)webView
    createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
               forNavigationAction:(WKNavigationAction *)action
                    windowFeatures:(WKWindowFeatures *)features
{
    (void) webView;
    return openPopup(self.sid, configuration, action, features);
}

- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation
{
    Session *s = findSession(self.sid);

    if (s == nullptr || navigation == s->errorNav) {
        return;
    }

    s->errorNav = nil;
    s->provisional = webView.URL;
    s->navStatus = noHttpStatus;
    trace(self.sid, HTS_BL_EV_NAV_START, webView.URL.absoluteString);
}

- (void)webView:(WKWebView *)webView didReceiveServerRedirectForProvisionalNavigation:(WKNavigation *)navigation
{
    (void) navigation;
    Session *s = findSession(self.sid);

    // The site before the redirect answered with it.
    if (s != nullptr) {
        addSite(s, s->provisional);
        s->provisional = webView.URL;
    }
}

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationResponse:(WKNavigationResponse *)response
                      decisionHandler:(void (^)(WKNavigationResponsePolicy))handler
{
    (void) webView;
    Session *s = findSession(self.sid);

    if (s != nullptr && response.forMainFrame) {
        if ([response.response isKindOfClass:[NSHTTPURLResponse class]]) {
            s->navStatus = static_cast<int32_t>(((NSHTTPURLResponse *) response.response).statusCode);
        }

        // A site counts once it answered, even with an HTTP error.
        addSite(s, response.response.URL);
    }

    handler(WKNavigationResponsePolicyAllow);
}

- (void)webView:(WKWebView *)webView didCommitNavigation:(WKNavigation *)navigation
{
    (void) webView;
    Session *s = findSession(self.sid);

    if (s != nullptr && navigation != s->errorNav) {
        notePage(s);
    }
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
    const hts_browser_login_id sid = self.sid;
    Session *s = findSession(sid);

    if (s == nullptr || navigation == s->errorNav) {
        return;
    }

    trace(sid, HTS_BL_EV_NAV_DONE, webView.URL.absoluteString, s->navStatus);

    if ((s = findSession(sid)) == nullptr || s->state != State::Open) {
        return;
    }

    if (s->customAgent == nil && s->userAgent == nil) {
        [webView evaluateJavaScript:@"navigator.userAgent"
                  completionHandler:^(id r, NSError *e) {
                      Session *t = findSession(sid);

                      if (t != nullptr && e == nil && [r isKindOfClass:[NSString class]]) {
                          t->userAgent = r;
                      }
                  }];
    }

    if (s->donePrefix.length > 0 && [webView.URL.absoluteString hasPrefix:s->donePrefix]) {
        harvest(s, HTS_BL_RESULT_DONE_BUTTON);
        return;
    }

    if (s->automation.length > 0) {
        [webView evaluateJavaScript:s->automation completionHandler:nil];
    }
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    (void) webView;
    navFailed(self.sid, navigation, error);
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    (void) webView;
    navFailed(self.sid, navigation, error);
}

- (void)webView:(WKWebView *)webView
    didReceiveAuthenticationChallenge:(NSURLAuthenticationChallenge *)challenge
                    completionHandler:(void (^)(NSURLSessionAuthChallengeDisposition, NSURLCredential *))handler
{
    (void) webView;
#ifdef HTS_BROWSER_LOGIN_TEST
    NSURLProtectionSpace *space = challenge.protectionSpace;

    if ([space.authenticationMethod isEqualToString:NSURLAuthenticationMethodServerTrust] && testPinned(space.serverTrust)) {
        handler(NSURLSessionAuthChallengeUseCredential, [NSURLCredential credentialForTrust:space.serverTrust]);
        return;
    }
#else
    (void) challenge;
#endif
    handler(NSURLSessionAuthChallengePerformDefaultHandling, nil);
}

- (void)webView:(WKWebView *)webView
    runJavaScriptAlertPanelWithMessage:(NSString *)message
                      initiatedByFrame:(WKFrameInfo *)frame
                     completionHandler:(void (^)(void))handler
{
    showDialog(self.sid, webView, frame, JsKind::Alert, message, nil, ^(BOOL, NSString *) {
        handler();
    });
}

- (void)webView:(WKWebView *)webView
    runJavaScriptConfirmPanelWithMessage:(NSString *)message
                        initiatedByFrame:(WKFrameInfo *)frame
                       completionHandler:(void (^)(BOOL result))handler
{
    showDialog(self.sid, webView, frame, JsKind::Confirm, message, nil, ^(BOOL ok, NSString *) {
        handler(ok);
    });
}

- (void)webView:(WKWebView *)webView
    runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
                              defaultText:(NSString *)defaultText
                         initiatedByFrame:(WKFrameInfo *)frame
                        completionHandler:(void (^)(NSString *result))handler
{
    showDialog(self.sid, webView, frame, JsKind::Prompt, prompt, defaultText, ^(BOOL ok, NSString *text) {
        handler(ok ? text : nil);
    });
}

- (void)webView:(WKWebView *)webView
    runOpenPanelWithParameters:(WKOpenPanelParameters *)parameters
              initiatedByFrame:(WKFrameInfo *)frame
             completionHandler:(void (^)(NSArray<NSURL *> *URLs))handler
{
    (void) frame;
    showOpenPanel(self.sid, webView, parameters, handler);
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView
{
    const hts_browser_login_id sid = self.sid;
    Session *s = findSession(sid);
    endDialogs(s, webView);

    // The cookies live in the network process, so Done still harvests.
    if (s == nullptr || s->state != State::Open) {
        return;
    }

    s->status.stringValue = s->texts[HTS_BL_TEXT_CRASH];
    trace(sid, HTS_BL_EV_RENDERER_CRASH);

    if ((s = findSession(sid)) != nullptr) {
        deliverOpen(s);
    }

    if ((s = findSession(sid)) != nullptr) {
        info(s, "renderer-crash", @"");
    }
}

@end

@implementation HtsBlPopup

- (BOOL)windowShouldClose:(NSWindow *)sender
{
    (void) sender;
    closePopup(findSession(self.sid), self);
    return NO;
}

- (void)webViewDidClose:(WKWebView *)webView
{
    (void) webView;
    closePopup(findSession(self.sid), self);
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView
{
    endDialogs(findSession(self.sid), webView);
}

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationAction:(WKNavigationAction *)action
                    decisionHandler:(void (^)(WKNavigationActionPolicy))handler
{
    (void) webView;
    NSURL *u = action.request.URL;

    // The popup's main frame loads only web pages, except a first about:blank.
    if (action.targetFrame != nil && !action.targetFrame.isMainFrame) {
        handler(WKNavigationActionPolicyAllow);
        return;
    }

    if (!siteOf(u).empty()) {
        handler(WKNavigationActionPolicyAllow);
        return;
    }

    if (!self.webSeen && blankUrl(u)) {
        handler(WKNavigationActionPolicyAllow);
        return;
    }

    handler(WKNavigationActionPolicyCancel);
}

- (WKWebView *)webView:(WKWebView *)webView
    createWebViewWithConfiguration:(WKWebViewConfiguration *)configuration
               forNavigationAction:(WKNavigationAction *)action
                    windowFeatures:(WKWindowFeatures *)features
{
    (void) webView;
    return openPopup(self.sid, configuration, action, features);
}

- (void)webView:(WKWebView *)webView didStartProvisionalNavigation:(WKNavigation *)navigation
{
    (void) navigation;
    self.provisional = webView.URL;

    // A blank popup stays hidden until a web page loads in it.
    if (!self.webSeen && !siteOf(webView.URL).empty()) {
        self.webSeen = YES;
        [self.window makeKeyAndOrderFront:nil];
    }
}

- (void)webView:(WKWebView *)webView didReceiveServerRedirectForProvisionalNavigation:(WKNavigation *)navigation
{
    (void) navigation;
    Session *s = findSession(self.sid);

    // The site before the redirect sent the redirect, so report it too.
    if (s != nullptr) {
        addSite(s, self.provisional);
    }

    self.provisional = webView.URL;
}

- (void)webView:(WKWebView *)webView
    decidePolicyForNavigationResponse:(WKNavigationResponse *)response
                      decisionHandler:(void (^)(WKNavigationResponsePolicy))handler
{
    (void) webView;
    Session *s = findSession(self.sid);

    // As for the login page, a site counts once it answered.
    if (s != nullptr && response.forMainFrame) {
        addSite(s, response.response.URL);
    }

    handler(WKNavigationResponsePolicyAllow);
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
    (void) navigation;
    self.window.title = webView.title ?: @"";
}

- (void)webView:(WKWebView *)webView
    runJavaScriptAlertPanelWithMessage:(NSString *)message
                      initiatedByFrame:(WKFrameInfo *)frame
                     completionHandler:(void (^)(void))handler
{
    showDialog(self.sid, webView, frame, JsKind::Alert, message, nil, ^(BOOL, NSString *) {
        handler();
    });
}

- (void)webView:(WKWebView *)webView
    runJavaScriptConfirmPanelWithMessage:(NSString *)message
                        initiatedByFrame:(WKFrameInfo *)frame
                       completionHandler:(void (^)(BOOL result))handler
{
    showDialog(self.sid, webView, frame, JsKind::Confirm, message, nil, ^(BOOL ok, NSString *) {
        handler(ok);
    });
}

- (void)webView:(WKWebView *)webView
    runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
                              defaultText:(NSString *)defaultText
                         initiatedByFrame:(WKFrameInfo *)frame
                        completionHandler:(void (^)(NSString *result))handler
{
    showDialog(self.sid, webView, frame, JsKind::Prompt, prompt, defaultText, ^(BOOL ok, NSString *text) {
        handler(ok ? text : nil);
    });
}

- (void)webView:(WKWebView *)webView
    runOpenPanelWithParameters:(WKOpenPanelParameters *)parameters
              initiatedByFrame:(WKFrameInfo *)frame
             completionHandler:(void (^)(NSArray<NSURL *> *URLs))handler
{
    (void) frame;
    showOpenPanel(self.sid, webView, parameters, handler);
}

@end

@implementation HtsBlJsDialog

- (void)answer:(BOOL)ok
{
    void (^h)(BOOL, NSString *) = self.handler;

    if (h != nil) {
        self.handler = nil;
        h(ok, self.input.stringValue);
    }
}

@end

namespace
{

void buildView(Session *s, NSURL *url)
{
    WKWebViewConfiguration *cfg = [WKWebViewConfiguration new];
    cfg.websiteDataStore = s->profile->store;
    cfg.preferences.javaScriptCanOpenWindowsAutomatically = YES;
    [cfg.userContentController addScriptMessageHandler:s->delegate name:closeHandlerName];
    NSString *hook = [NSString stringWithFormat:@"window.close = function () { window.webkit.messageHandlers.%@.postMessage(1); };",
                      closeHandlerName];
    [cfg.userContentController addUserScript:[[WKUserScript alloc] initWithSource:hook
                                                                    injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                                                 forMainFrameOnly:YES]];
    WKWebView *v = [[WKWebView alloc] initWithFrame:s->webBox.bounds configuration:cfg];
    v.navigationDelegate = s->delegate;
    v.UIDelegate = s->delegate;

    if (s->customAgent != nil) {
        v.customUserAgent = s->customAgent;
    }

    v.translatesAutoresizingMaskIntoConstraints = NO;
    [s->webBox addSubview:v];
    [NSLayoutConstraint activateConstraints:@[
        [v.leadingAnchor constraintEqualToAnchor:s->webBox.leadingAnchor],
        [v.trailingAnchor constraintEqualToAnchor:s->webBox.trailingAnchor],
        [v.topAnchor constraintEqualToAnchor:s->webBox.topAnchor],
        [v.bottomAnchor constraintEqualToAnchor:s->webBox.bottomAnchor],
    ]];
    [v addObserver:s->delegate forKeyPath:@"URL" options:NSKeyValueObservingOptionNew context:nullptr];
    [v addObserver:s->delegate forKeyPath:@"loading" options:NSKeyValueObservingOptionNew context:nullptr];
    s->view = v;
    [v loadRequest:[NSURLRequest requestWithURL:url ?: [NSURL URLWithString:@"about:blank"]]];
}

NSButton *button(NSString *title, HtsBlDelegate *target, SEL action)
{
    NSButton *b = [NSButton buttonWithTitle:title target:target action:action];
    // Enter belongs to the address and to the page, so no button may take it.
    b.keyEquivalent = @"";
    return b;
}

void buildWindow(Session *s, int w, int h)
{
    NSWindow *win = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, w, h)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                          | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    win.releasedWhenClosed = NO;
    win.title = s->texts[HTS_BL_TEXT_TITLE];
    win.delegate = s->delegate;
    s->window = win;

    s->address = [NSTextField textFieldWithString:s->start.absoluteString ?: @""];
    s->address.target = s->delegate;
    s->address.action = @selector(go:);
    [s->address setContentHuggingPriority:NSLayoutPriorityDefaultLow forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSStackView *bar = [NSStackView stackViewWithViews:@[
        s->address, button(s->texts[HTS_BL_TEXT_GO], s->delegate, @selector(go:)),
        button(s->texts[HTS_BL_TEXT_CLEAR], s->delegate, @selector(clear:))
    ]];
    NSTextField *message = [NSTextField wrappingLabelWithString:s->texts[HTS_BL_TEXT_MESSAGE]];
    message.hidden = s->texts[HTS_BL_TEXT_MESSAGE].length == 0;
    s->webBox = [NSView new];
    [s->webBox setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationVertical];
    [s->webBox setContentCompressionResistancePriority:1 forOrientation:NSLayoutConstraintOrientationVertical];
    s->status = [NSTextField wrappingLabelWithString:@""];
    NSButton *help = button(s->texts[HTS_BL_TEXT_HELP], s->delegate, @selector(help:));
    help.hidden = s->onHelp == nullptr;
    NSView *spacer = [NSView new];
    [spacer setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    // Help goes last, as in the wizard.
    NSStackView *buttons = [NSStackView stackViewWithViews:@[button(s->texts[HTS_BL_TEXT_DONE], s->delegate, @selector(done:)),
                                                             spacer, help]];
    NSStackView *column = [NSStackView stackViewWithViews:@[bar, message, s->webBox, s->status, buttons]];
    column.orientation = NSUserInterfaceLayoutOrientationVertical;
    column.alignment = NSLayoutAttributeLeading;
    column.edgeInsets = NSEdgeInsetsMake(8, 8, 8, 8);
    column.translatesAutoresizingMaskIntoConstraints = NO;
    NSView *content = win.contentView;
    [content addSubview:column];
    NSMutableArray<NSLayoutConstraint *> *c = [NSMutableArray arrayWithArray:@[
        [column.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [column.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [column.topAnchor constraintEqualToAnchor:content.topAnchor],
        [column.bottomAnchor constraintEqualToAnchor:content.bottomAnchor],
    ]];

    for (NSView *v in @[bar, message, s->webBox, s->status, buttons]) {
        [c addObject:[v.widthAnchor constraintEqualToAnchor:column.widthAnchor constant:-16]];
    }

    [NSLayoutConstraint activateConstraints:c];

    NSWindow *pw = s->parentWindow;

    if (pw != nil) {
        const NSRect pf = pw.frame;
        [win setFrameOrigin:NSMakePoint(NSMidX(pf) - win.frame.size.width / 2, NSMidY(pf) - win.frame.size.height / 2)];
    } else {
        [win center];
    }

    blockParent(s);

    buildView(s, s->start);
    [win makeKeyAndOrderFront:nil];
}

/// Gives every open session on P a view on P's current store: the FRESH swap.
void rebuildViews(Profile *p)
{
    for (Session *s : sessionsOn(p)) {
        if (s->state == State::Open && s->view != nil) {
            NSURL *u = s->errorNav == nil && s->view.URL != nil ? s->view.URL : s->start;
            destroyView(s);
            s->errorNav = nil;
            buildView(s, u);
        }
    }
}

/// The FRESH swap: gives P a new store and moves its open sessions to it. Returns false if the map cannot be written.
bool swapStore(Profile *p, hts_browser_login_id sid)
{
    NSUUID *u = newStore(p->folder, p->uuid);

    if (u == nil) {
        return false;
    }

    p->uuid = u;
    trace(sid, HTS_BL_EV_PROFILE_DESTROYED, nil, 0, str(p->name.c_str()));
    makeStore(p, sid);
    p->clearing = false;
    rebuildViews(p);
    NSString *folder = p->folder;
    after(sweepDelayMs, ^{
        sweepOld(folder);
    });
    return true;
}

const char *const englishTexts[] = {
    "Log in", "Go", "Done", "Clear login", "Help", "Certificate error:", "The page crashed. Done still keeps the login.",
    "", "", "" // OK and Cancel fall back to AppKit's titles
};

/// Is no profile saved below FOLDER in use? Adds their stores to STORES and keys to KEYS, and drops their idle cached
/// profiles when none is in use. A map naming another folder adds nothing, as readMap() does.
bool nestedIdle(NSString *folder, NSMutableArray<NSUUID *> *stores, std::vector<std::string> &keys)
{
    const std::string top = diskKey(folder);
    std::set<std::string> found;

    // A profile is found by its map, or in memory when its map is gone.
    for (NSString *rel in [[NSFileManager defaultManager] enumeratorAtPath:folder]) {
        if ([rel.lastPathComponent isEqualToString:mapFileName] && rel.pathComponents.count > 1) {
            found.insert(diskKey([folder stringByAppendingPathComponent:rel.stringByDeletingLastPathComponent]));
        }
    }

    for (auto &e : bk().profiles) {
        found.insert(e.first);
    }

    for (auto &e : bk().evicted) {
        found.insert(e.first);
    }

    for (auto &e : bk().sessions) {
        found.insert(e.second->profile->key);
    }

    bool allIdle = true;

    for (const std::string &key : found) {
        if (key == top || !under(key, top)) {
            continue;
        }

        auto it = bk().profiles.find(key);
        NSMutableArray<NSUUID *> *uuids = storesOf(readMap(folderOfKey(key)));

        if (it != bk().profiles.end()) {
            [uuids addObject:it->second->uuid];
            allIdle = allIdle && idle(it->second);
        }

        auto ev = bk().evicted.find(key);
        addUnique(uuids, ev != bk().evicted.end() ? ev->second : @[]);
        addUnique(stores, uuids);
        keys.push_back(key);
        allIdle = allIdle && sessionsOfKey(key).empty();
    }

    if (!allIdle) {
        return false;
    }

    for (const std::string &key : keys) {
        auto it = bk().profiles.find(key);

        if (it != bk().profiles.end()) {
            dropProfile(it->second, noSession);
        }
    }

    return true;
}

/// Is a forget() of FOLDER still owed? Tries it again in the background.
bool forgetOwed(NSString *folder)
{
    StoreMap m = readMap(folder);

    if (!m.forget) {
        return false;
    }

    const std::string key = diskKey(folder);

    // The retry would delete a map that a forget() below may still write.
    for (const std::string &k : bk().forgetting) {
        if (under(k, key)) {
            return true;
        }
    }

    // One retry at a time, and none while a session may use a store WebKit has not written yet.
    if (bk().retrying.count(key) != 0 || !sessionsOfKey(key).empty()) {
        return true;
    }

    // The retry is marked first, because a trace callback inside dropProfile() may call open().
    bk().retrying.insert(key);
    NSMutableArray<NSUUID *> *nested = [NSMutableArray array];
    std::vector<std::string> nestedKeys;

    if (!nestedIdle(folder, nested, nestedKeys)) {
        bk().retrying.erase(key);
        return true;
    }

    // A later retry, maybe after a restart, must still know the stores of the profiles this one dropped.
    if (nested.count > 0) {
        addUnique(m.old, nested);
        (void) writeMap(folder, m);
    }

    NSArray<NSUUID *> *stores = storesOf(m);

    if (stores.count == 0) {
        bk().retrying.erase(key);
        [[NSFileManager defaultManager] removeItemAtPath:folder error:nil];
        return exists(folder);
    }

    // WebKit deletes no store a cached profile still holds.
    auto it = bk().profiles.find(key);

    if (it != bk().profiles.end() && idle(it->second)) {
        dropProfile(it->second, noSession);
    }

    // The map, and with it the owed forget(), stays until every store is gone.
    removeStores(stores, ^(bool allGone) {
        bk().retrying.erase(key);
        // A forget() or open() may have written another map meanwhile.
        StoreMap now = readMap(folder);
        NSMutableArray<NSUUID *> *left = storesOf(now);
        [left removeObjectsInArray:stores];

        if (allGone && now.forget && left.count == 0) {
            [[NSFileManager defaultManager] removeItemAtPath:folder error:nil];
            bk().evicted.erase(key);

            for (const std::string &k : nestedKeys) {
                bk().evicted.erase(k);
            }
        }
    });
    return true;
}

int32_t HTS_BL_CALL blAvailable(char *version, size_t versionSize)
{
    if (version != nullptr && versionSize > 0) {
        NSString *v = [[NSBundle bundleForClass:[WKWebView class]] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
        const char *t = utf8(v);
        const size_t n = std::min(std::strlen(t), versionSize - 1);
        std::memcpy(version, t, n);
        version[n] = '\0';
    }

    return bk().forceAbsent.load() != 0 ? 0 : 1;
}

hts_browser_login_id HTS_BL_CALL blOpen(const hts_browser_login_request *request, int32_t *result)
{
    int32_t dummy = 0;
    int32_t &res = result != nullptr ? *result : dummy;
    Backend &b = bk();

    if (!onMain() || b.traceInsideApi > 0) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    if (request == nullptr || request->size < HTS_BL_REQUEST_SIZE_1 || request->on_finished == nullptr
            || !validMode(request->profile_mode) || (request->text_count > 0 && request->texts == nullptr)
            || request->width < 0 || request->height < 0) {
        res = HTS_BL_RESULT_BAD_REQUEST;
        return 0;
    }

    if (b.forceAbsent.load() != 0) {
        res = HTS_BL_RESULT_NO_RUNTIME;
        return 0;
    }

    if (request->profile_mode != HTS_BL_PROFILE_MEMORY && !diskStores()) {
        res = HTS_BL_RESULT_UNSUPPORTED;
        return 0;
    }

    ensureApp();
    const bool fresh = request->profile_mode == HTS_BL_PROFILE_FRESH;
    const bool disk = request->profile_mode != HTS_BL_PROFILE_MEMORY;
    const std::string key = keyOf(request->profile, request->profile_mode);

    // A profile dropped from here on traces inside this call.
    b.apiDepth++;

    if (forgetRunning(key) || (disk && forgetOwed(folderOf(request->profile)))) {
        b.apiDepth--;
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    Profile *p = findProfile(key);

    // A FRESH swap would empty a pending harvest's cookies, and a queued close(HARVEST) counts as pending.
    if (p != nullptr && fresh) {
        std::lock_guard<std::mutex> lock(b.closeLock);

        for (Session *o : sessionsOn(p)) {
            if (o->state != State::Open || b.queuedHarvests.count(o->sid) != 0) {
                b.apiDepth--;
                res = HTS_BL_RESULT_BUSY;
                return 0;
            }
        }
    }

    const hts_browser_login_id sid = b.nextId++;

    if (p == nullptr) {
        p = newProfile(key, request->profile, request->profile_mode, sid);

        if (p == nullptr) {
            b.apiDepth--;
            res = HTS_BL_RESULT_BAD_REQUEST;
            return 0;
        }

        b.profiles[key] = p;
    } else if (fresh && !swapStore(p, sid)) {
        b.apiDepth--;
        res = HTS_BL_RESULT_BAD_REQUEST;
        return 0;
    }

    Session *s = new Session;
    s->sid = sid;
    s->profile = p;
    s->delegate = [HtsBlDelegate new];
    s->delegate.sid = sid;

    if (request->parent != nullptr) {
        // HTTraQt passes winId(), the NSView of its top-level widget.
        id parent = (__bridge id) request->parent;
        s->parentWindow = [parent isKindOfClass:[NSWindow class]] ? parent
                          : [parent isKindOfClass:[NSView class]] ? ((NSView *) parent).window : nil;
    }

    s->start = request->url == nullptr ? nil : typedUrl(str(request->url));
    NSMutableArray<NSString *> *texts = [NSMutableArray array];

    for (size_t i = 0; i < sizeof(englishTexts) / sizeof(englishTexts[0]); i++) {
        const char *t = i < request->text_count ? request->texts[i] : nullptr;
        [texts addObject:str(t != nullptr ? t : englishTexts[i]) ?: @""];
    }

    s->texts = texts;
    s->ctx = request->ctx;
    s->onOpen = request->on_open;
    s->onHelp = request->on_help;
    s->onClear = request->on_clear;
    s->onPage = request->on_page;
    s->onInfo = request->on_info;
    s->onCookie = request->on_cookie;
    s->onFinished = request->on_finished;
    s->automation = b.automation;
    s->donePrefix = b.donePrefix;
    s->customAgent = b.customAgent;
    b.sessions[sid] = s;

    const int w = b.width > 0 ? b.width : request->width > 0 ? request->width : defaultWidth;
    const int h = b.height > 0 ? b.height : request->height > 0 ? request->height : defaultHeight;
    buildWindow(s, w, h);
    trace(sid, HTS_BL_EV_OPEN, s->start.absoluteString);
    b.apiDepth--;

    // on_open comes at the first pump, never inside open().
    post(^{
        if (Session *t = findSession(sid)) {
            deliverOpen(t);
        }
    });

    res = HTS_BL_RESULT_OK;
    return sid;
}

int32_t HTS_BL_CALL blRun(const hts_browser_login_request *request)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    int32_t result = HTS_BL_RESULT_NONE;
    const hts_browser_login_id sid = blOpen(request, &result);

    if (sid == 0) {
        return result;
    }

    int32_t finished = HTS_BL_RESULT_NONE;
    int32_t *slot = &finished;
    findSession(sid)->runResult = slot;
    b.pumping = true;
    deliverOpen(findSession(sid));
    pumpUntil(INFINITY, ^{
        return *slot != HTS_BL_RESULT_NONE;
    });
    b.pumping = false;
    return finished;
}

void HTS_BL_CALL blClose(hts_browser_login_id sid, int32_t mode)
{
    if (mode == HTS_BL_CLOSE_HARVEST) {
        std::lock_guard<std::mutex> lock(bk().closeLock);
        bk().queuedHarvests.insert(sid);
    }

    // Posted from any thread, so it runs after the current callback returns.
    post(^{
        {
            std::lock_guard<std::mutex> lock(bk().closeLock);
            bk().queuedHarvests.erase(sid);
        }

        Session *s = findSession(sid);

        if (s == nullptr || s->state != State::Open) {
            return;
        }

        if (mode == HTS_BL_CLOSE_HARVEST) {
            harvest(s, HTS_BL_RESULT_DONE_HOST);
        } else if (mode == HTS_BL_CLOSE_DISCARD) {
            discard(s);
        } else {
            finish(s, HTS_BL_RESULT_BAD_REQUEST);
        }
    });
}

int32_t HTS_BL_CALL blCookies(const char *profile, int32_t mode, hts_browser_login_cookie_fn onCookie, void *ctx)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (onCookie == nullptr || !validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (b.forceAbsent.load() != 0) {
        return HTS_BL_RESULT_NO_RUNTIME;
    }

    if (mode != HTS_BL_PROFILE_MEMORY && !diskStores()) {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    const std::string key = keyOf(profile, mode);
    const bool disk = mode != HTS_BL_PROFILE_MEMORY;

    b.apiDepth++;

    if (forgetRunning(key) || (disk && forgetOwed(folderOf(profile)))) {
        b.apiDepth--;
        return HTS_BL_RESULT_BUSY;
    }

    Profile *p = findProfile(key);

    // A store from an earlier run, kept for a later open().
    if (p == nullptr && disk && readMap(folderOf(profile)).current != nil) {
        p = newProfile(key, profile, HTS_BL_PROFILE_KEEP, noSession);

        if (p != nullptr) {
            b.profiles[key] = p;
        }
    }

    __block NSArray<NSHTTPCookie *> *list = p == nullptr ? @[] : nil;
    bool complete = true;

    if (p != nullptr) {
        b.pumping = true;
        Profile *const q = p;
        const std::string pk = key;
        __block bool asked = false;
        complete = pumpUntil(b.harvestBoundMs, ^{
            // A wipe running on the profile finishes first.
            auto it = bk().profiles.find(pk);

            if (it == bk().profiles.end() || it->second != q) {
                list = @[];
                return true;
            }

            if (!asked && !q->clearing) {
                asked = true;
                WKWebsiteDataStore *store = q->store;
                void (^read)(void) = ^{
                    [store.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *got) {
                        list = got ?: @[];
                    }];
                };

                // A disk store shows no cookie from an earlier run until WebKit loads it, and a fetch does that.
                if (q->mode == HTS_BL_PROFILE_MEMORY) {
                    read();
                } else {
                    [store fetchDataRecordsOfTypes:[NSSet setWithObject:WKWebsiteDataTypeCookies]
                                 completionHandler:^(NSArray<WKWebsiteDataRecord *> *) {
                                     read();
                                 }];
                }
            }

            return list != nil;
        });
        b.pumping = false;
    }

    if (complete) {
        for (const CookieCopy &k : copyCookies(list)) {
            int32_t more = 0;
            inCallback([&]() {
                more = onCookie(ctx, &k.c);
            });

            if (more == 0) {
                break;
            }
        }
    }

    b.apiDepth--;
    return complete ? HTS_BL_RESULT_OK : HTS_BL_RESULT_NO_BROWSER;
}

/// Deletes STORES, retrying until END. Are they all gone?
bool removeStoresBy(NSArray<NSUUID *> *stores, double end)
{
    __block bool gone = false;

    while (true) {
        __block bool back = false;
        removeStores(stores, ^(bool g) {
            gone = g;
            back = true;
        });
        // The first answer is awaited even past END, because WebKit's reply is no lock.
        pumpUntil(bk().harvestBoundMs, ^{
            return back;
        });

        if (gone || nowMs() + removeRetryMs > end) {
            return gone;
        }

        pumpUntil(removeRetryMs, ^{
            return false;
        });
    }
}

/// Deletes FOLDER's STORES, then its map and the folder, retrying for WAIT_MS. Is it all gone?
bool removeFolder(NSString *folder, NSArray<NSUUID *> *stores, double waitMs)
{
    if (!removeStoresBy(stores, nowMs() + waitMs)) {
        return false;
    }

    [[NSFileManager defaultManager] removeItemAtPath:folder error:nil];
    return !exists(folder);
}

int32_t HTS_BL_CALL blForget(const char *profile, int32_t mode, uint32_t waitMs)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (!validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (mode != HTS_BL_PROFILE_MEMORY && !diskStores()) {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    if (mode != HTS_BL_PROFILE_MEMORY && protectedFolder(folderOf(profile))) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    const std::string key = keyOf(profile, mode);

    // The retry would delete a deferred map below it.
    if (forgetRunning(key)) {
        return HTS_BL_RESULT_BUSY;
    }

    b.apiDepth++;
    b.pumping = true;
    b.forgetting.insert(key);
    auto found = b.profiles.find(key);
    Profile *p = found == b.profiles.end() ? nullptr : found->second;
    // A cached store goes too, even when the folder's map no longer names it.
    NSUUID *cachedStore = p != nullptr ? p->uuid : nil;
    bool dropped = true;
    NSMutableArray<NSUUID *> *nested = [NSMutableArray array];
    std::vector<std::string> nestedKeys;
    // Sessions open in a subfolder defer this forget(), as a locked folder does.
    bool idleBelow = true;

    // This pool frees the views' autoreleased objects before the removal, because WebKit deletes no store in use.
    @autoreleasepool {
        for (const hts_browser_login_id sid : sessionsOfKey(key)) {
            if (Session *s = findSession(sid)) {
                discard(s);
            }
        }

        // A session already harvesting keeps its result, and the harvest bound ends it.
        pumpUntil(b.harvestBoundMs + forgetSlackMs, ^{
            return sessionsOfKey(key).empty();
        });
        dropped = sessionsOfKey(key).empty();
        // open() or cookies() from a callback may have evicted and freed P meanwhile.
        found = b.profiles.find(key);
        p = found == b.profiles.end() ? nullptr : found->second;

        if (p != nullptr && dropped && p->mode == HTS_BL_PROFILE_MEMORY) {
            // The store dies with its last reference, but wipe it first so nothing waits on that.
            __block bool wiped = false;
            [p->store removeDataOfTypes:[WKWebsiteDataStore allWebsiteDataTypes]
                          modifiedSince:[NSDate distantPast]
                      completionHandler:^{
                          wiped = true;
                      }];
            pumpUntil(b.harvestBoundMs, ^{
                return wiped;
            });
        }

        if (p != nullptr && dropped) {
            dropProfile(p, noSession);
        }

        if (mode != HTS_BL_PROFILE_MEMORY) {
            idleBelow = nestedIdle(folderOf(profile), nested, nestedKeys);
        }
    }

    int32_t result = HTS_BL_RESULT_OK;

    if (mode != HTS_BL_PROFILE_MEMORY) {
        NSString *folder = folderOf(profile);
        StoreMap m = readMap(folder);
        NSMutableArray<NSUUID *> *stores = storesOf(m);
        auto ev = b.evicted.find(key);
        addUnique(stores, cachedStore != nil ? @[cachedStore] : @[]);
        addUnique(stores, ev != b.evicted.end() ? ev->second : @[]);
        addUnique(stores, nested);

        // A store whose cookies WebKit is still writing is in use.
        pumpUntil(flushBoundMs, ^{
            return bk().flushes == 0;
        });

        if (!dropped || !idleBelow || !removeFolder(folder, stores, waitMs)) {
            // open() and cookies() answer BUSY until a later try deletes it.
            // A later try, maybe after a restart, knows the stores only from the map.
            for (NSUUID *u in stores) {
                if (![u isEqual:m.current] && ![m.old containsObject:u]) {
                    [m.old addObject:u];
                }
            }

            m.forget = true;

            if (!writeMap(folder, m)) {
                NSLog(@"htsbrowserlogin-wk: cannot write %@, so the deferred forget() may leave stores behind",
                      mapPath(folder));
            }

            result = HTS_BL_RESULT_DEFERRED;
        } else {
            b.evicted.erase(key);

            for (const std::string &k : nestedKeys) {
                b.evicted.erase(k);
            }
        }
    }

    b.forgetting.erase(key);
    b.pumping = false;
    b.apiDepth--;
    return result;
}

// A host may call from outside any run-loop pool, and a store an autoreleased object holds cannot be deleted.
hts_browser_login_id HTS_BL_CALL pooledOpen(const hts_browser_login_request *request, int32_t *result)
{
    @autoreleasepool {
        return blOpen(request, result);
    }
}

int32_t HTS_BL_CALL pooledRun(const hts_browser_login_request *request)
{
    @autoreleasepool {
        return blRun(request);
    }
}

int32_t HTS_BL_CALL pooledCookies(const char *profile, int32_t mode, hts_browser_login_cookie_fn onCookie, void *ctx)
{
    @autoreleasepool {
        return blCookies(profile, mode, onCookie, ctx);
    }
}

int32_t HTS_BL_CALL pooledForget(const char *profile, int32_t mode, uint32_t waitMs)
{
    @autoreleasepool {
        return blForget(profile, mode, waitMs);
    }
}

const hts_browser_login_api table = {
    sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, blAvailable, pooledOpen, pooledRun, blClose, pooledCookies,
    pooledForget
};

#ifdef HTS_BROWSER_LOGIN_TEST
/// screenshot() gives the page this long to paint.
const double paintMs = 200;

int32_t HTS_BL_CALL blConfigure(const hts_browser_login_test_config *config)
{
    Backend &b = bk();

    if (!onMain() || b.callbackDepth > 0) {
        return HTS_BL_RESULT_BUSY;
    }

    if (config != nullptr && config->size < HTS_BL_TEST_CONFIG_SIZE_1) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    // WKWebView has no API for the Accept-Language header.
    if (config != nullptr && config->accept_language != nullptr && config->accept_language[0] != '\0') {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    const hts_browser_login_test_config defaults{};
    const hts_browser_login_test_config &c = config != nullptr ? *config : defaults;
    const auto text = [](const char *s) {
        return s == nullptr || *s == '\0' ? nil : str(s);
    };
    b.forceAbsent = c.force_absent;
    b.trace = c.on_trace;
    b.traceCtx = c.trace_ctx;
    b.width = c.width;
    b.height = c.height;
    b.customAgent = text(c.user_agent);
    b.automation = text(c.automation_script);
    b.donePrefix = text(c.done_url_prefix);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blCrashRenderer(hts_browser_login_id sid)
{
    if (!onMain()) {
        return HTS_BL_RESULT_BUSY;
    }

    Session *s = findSession(sid);

    if (s == nullptr) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    // A private WebKit call, looked up at run time so a WebKit without it answers UNSUPPORTED.
    SEL kill = NSSelectorFromString(@"_killWebContentProcess");

    if (s->view == nil || ![s->view respondsToSelector:kill]) {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    using KillFn = void (*)(id, SEL);
    reinterpret_cast<KillFn>([s->view methodForSelector:kill])(s->view, kill);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blStorage(const char *profile, int32_t mode, char *folder, size_t folderSize)
{
    if (!onMain()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (folder == nullptr || !validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (mode != HTS_BL_PROFILE_MEMORY && !diskStores()) {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    NSString *path = @"";

    if (mode != HTS_BL_PROFILE_MEMORY) {
        Profile *cached = findProfile(keyOf(profile, mode));
        NSUUID *u = cached != nullptr ? cached->uuid : readMap(folderOf(profile)).current;
        path = u == nil ? @"" : storeFolder(u);
    }

    const char *p = path.length == 0 ? "" : path.fileSystemRepresentation;
    const size_t n = std::strlen(p);

    if (n >= folderSize) {
        return HTS_BL_RESULT_TOO_SMALL;
    }

    std::memcpy(folder, p, n + 1);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blScreenshot(hts_browser_login_id sid, const char *pngPath)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (pngPath == nullptr) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (findSession(sid) == nullptr) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    b.pumping = true;
    pumpUntil(paintMs, ^{
        return false;
    });
    Session *s = findSession(sid);
    __block NSImage *image = nil;
    __block bool back = false;

    if (s != nullptr && s->view != nil) {
        [s->view takeSnapshotWithConfiguration:nil
                             completionHandler:^(NSImage *i, NSError *e) {
                                 (void) e;
                                 image = i;
                                 back = true;
                             }];
        pumpUntil(b.harvestBoundMs, ^{
            return back;
        });
    }

    b.pumping = false;

    if (findSession(sid) == nullptr) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    CGImageRef cg = [image CGImageForProposedRect:nullptr context:nil hints:nil];

    if (cg == nullptr) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    NSData *png = [[[NSBitmapImageRep alloc] initWithCGImage:cg] representationUsingType:NSBitmapImageFileTypePNG
                                                                                properties:@{}];
    return [png writeToFile:str(pngPath) atomically:YES] ? HTS_BL_RESULT_OK : HTS_BL_RESULT_BAD_REQUEST;
}

const hts_browser_login_test_api testTable = {
    sizeof(hts_browser_login_test_api), HTS_BROWSER_LOGIN_ABI, blConfigure, blCrashRenderer, blStorage, blScreenshot
};
#endif

} // namespace

HTS_BL_EXPORT const hts_browser_login_api *HTS_BL_CALL hts_browser_login_get(uint32_t abi)
{
    return abi == HTS_BROWSER_LOGIN_ABI ? &table : nullptr;
}

#ifdef HTS_BROWSER_LOGIN_TEST
HTS_BL_EXPORT const hts_browser_login_test_api *HTS_BL_CALL hts_browser_login_get_test(uint32_t abi)
{
    return abi == HTS_BROWSER_LOGIN_ABI ? &testTable : nullptr;
}
#endif
