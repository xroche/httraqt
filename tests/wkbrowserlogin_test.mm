// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks of the WKWebView backend that httrack's conformance suite does not make. It compiles the backend's source in.
// Usage: wkbrowserlogin_test, or with --keep-write FOLDER or --keep-read FOLDER UUID for the two runs of the KEEP check.

#include "../sources/browserlogin-wk/wkbrowserlogin.mm"
// The directory-wide Qt definitions reach this target, which links no Qt.
#undef QT_CORE_LIB
#include "check.h"

#include <arpa/inet.h>
#include <objc/message.h>
#include <netinet/in.h>
#include <signal.h>
#include <spawn.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/// A parent window that counts the clicks it receives.
@interface WkCountingWindow : NSWindow
@property int clicks;
@end

@implementation WkCountingWindow
- (void)sendEvent:(NSEvent *)e
{
    if (e.type == NSEventTypeLeftMouseDown) {
        self.clicks++;
    }

    [super sendEvent:e];
}
@end

/// A UI delegate that counts the file choosers WebKit asks for, then passes every call on.
@interface WkPanelCounter : NSProxy
@property(nonatomic, strong) id<WKUIDelegate> target;
@property int panels;
@end

@implementation WkPanelCounter
- (instancetype)initWithTarget:(id<WKUIDelegate>)target
{
    _target = target;
    return self;
}

- (void)webView:(WKWebView *)v
    runOpenPanelWithParameters:(WKOpenPanelParameters *)params
              initiatedByFrame:(WKFrameInfo *)frame
             completionHandler:(void (^)(NSArray<NSURL *> *))handler
{
    self.panels++;
    [self.target webView:v runOpenPanelWithParameters:params initiatedByFrame:frame completionHandler:handler];
}

- (BOOL)respondsToSelector:(SEL)sel
{
    return [self.target respondsToSelector:sel];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)sel
{
    return [(NSObject *) self.target methodSignatureForSelector:sel];
}

- (void)forwardInvocation:(NSInvocation *)inv
{
    [inv invokeWithTarget:self.target];
}
@end

namespace
{

const double waitMs = 20000;
// The KEEP writer quits inside on_finished, the earliest a host may.
bool exitInFinished = false;

struct Run {
    hts_browser_login_id sid = 0;
    bool opened = false;
    int ends = 0;
    int32_t result = HTS_BL_RESULT_NONE;
    std::string finalUrl;
    bool wantPages = false; // a test sets it before openRun, so on_page fills pages
    std::vector<std::string> pages;
    std::vector<const char *> texts; // a test sets it before openRun, indexed by HTS_BL_TEXT_*
};

const hts_browser_login_api *api()
{
    return hts_browser_login_get(HTS_BROWSER_LOGIN_ABI);
}

void HTS_BL_CALL onOpened(void *ctx, hts_browser_login_id)
{
    static_cast<Run *>(ctx)->opened = true;
}

void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *value)
{
    if (std::strcmp(key, "final-url") == 0) {
        static_cast<Run *>(ctx)->finalUrl = value;
    }
}

int32_t HTS_BL_CALL onPage(void *ctx, const char *site)
{
    static_cast<Run *>(ctx)->pages.push_back(site);
    return 1;
}

void HTS_BL_CALL onEnded(void *ctx, hts_browser_login_id, int32_t result)
{
    Run *r = static_cast<Run *>(ctx);
    r->ends++;
    r->result = result;

    if (exitInFinished) {
        std::fflush(nullptr);
        _exit(exitCode());
    }
}

/// Opens a session on URL and waits for its window. Returns open()'s result.
int32_t openRun(Run *r, int32_t mode, const char *profile, void *parent = nullptr, const char *url = nullptr)
{
    hts_browser_login_request q;
    std::memset(&q, 0, sizeof(q));
    q.size = sizeof(q);
    q.profile_mode = mode;
    q.profile = profile;
    q.parent = parent;
    q.url = url;
    q.ctx = r;
    q.on_open = onOpened;
    q.on_info = onInfo;
    q.on_finished = onEnded;
    q.on_page = r->wantPages ? onPage : nullptr;
    q.texts = r->texts.empty() ? nullptr : r->texts.data();
    q.text_count = r->texts.size();
    int32_t res = HTS_BL_RESULT_NONE;
    r->sid = api()->open(&q, &res);

    if (r->sid != 0) {
        pumpUntil(waitMs, ^{
            return r->opened;
        });
    }

    return res;
}

/// Closes R with MODE and returns its end result.
int32_t closeRun(Run *r, int32_t mode)
{
    api()->close(r->sid, mode);
    pumpUntil(waitMs, ^{
        return r->ends > 0;
    });
    return r->result;
}

/// Opens and discards a session, so a KEEP or FRESH folder gets its map. Returns the end result.
int32_t openAndDiscard(int32_t mode, const char *profile)
{
    Run r;
    const int32_t res = openRun(&r, mode, profile);
    return r.sid == 0 ? res : closeRun(&r, HTS_BL_CLOSE_DISCARD);
}

NSString *homeFolder(NSString *name)
{
    return [NSHomeDirectory() stringByAppendingPathComponent:name];
}

/// Puts a persistent cookie NAME into the store of PROFILE. Did WebKit take it?
bool putCookie(NSString *profile, NSString *name, int32_t mode = HTS_BL_PROFILE_KEEP)
{
    auto it = bk().profiles.find(keyOf(profile.UTF8String, mode));

    if (it == bk().profiles.end()) {
        return false;
    }

    // A cookie store left in the outer pool would keep the store in use.
    @autoreleasepool {
        NSHTTPCookie *c = [NSHTTPCookie cookieWithProperties:@{
            NSHTTPCookieName : name,
            NSHTTPCookieValue : @"1",
            NSHTTPCookieDomain : @"wk.test",
            NSHTTPCookiePath : @"/",
            NSHTTPCookieExpires : [NSDate dateWithTimeIntervalSinceNow:86400],
        }];
        __block bool done = false;
        [it->second->store.httpCookieStore setCookie:c
                                   completionHandler:^{
                                       done = true;
                                   }];
        return pumpUntil(waitMs, ^{
            return done;
        });
    }
}

/// Does WebKit still hold the store U?
bool storeExists(NSUUID *u)
{
    if (@available(macOS 14, *)) {
        __block NSArray<NSUUID *> *ids = nil;
        [WKWebsiteDataStore fetchAllDataStoreIdentifiers:^(NSArray<NSUUID *> *got) {
            ids = got ?: @[];
        }];
        pumpUntil(waitMs, ^{
            return ids != nil;
        });
        return [ids containsObject:u];
    }

    return false;
}

/// Opens a KEEP session on FOLDER, stores a cookie, and discards it. Returns the folder's store.
NSUUID *keepWithCookie(NSString *folder, NSString *cookie)
{
    Run r;
    const int32_t res = openRun(&r, HTS_BL_PROFILE_KEEP, folder.UTF8String);
    expect(res == HTS_BL_RESULT_OK, "open(KEEP)");
    expect(putCookie(folder, cookie), "WebKit takes the cookie");
    expect(closeRun(&r, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "the KEEP session ends as DISCARDED");
    return readMap(folderOf(folder.UTF8String)).current;
}

void testUnknownCloseMode()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkmode") == HTS_BL_RESULT_OK, "open() for the close mode check");
    api()->close(r->sid, 99);
    pumpUntil(waitMs, ^{
        return r->ends > 0;
    });
    pumpUntil(500, ^{
        return false;
    });
    expect(r->ends == 1 && r->result == HTS_BL_RESULT_BAD_REQUEST, "an unknown close mode ends the session once as BAD_REQUEST");
}

/// How many cookies does MEMORY profile NAME hold?
int memoryCookies(const char *name)
{
    int n = 0;
    const auto count = [](void *ctx, const hts_browser_login_cookie *) -> int32_t {
        ++*static_cast<int *>(ctx);
        return 1;
    };
    return api()->cookies(name, HTS_BL_PROFILE_MEMORY, count, &n) == HTS_BL_RESULT_OK ? n : -1;
}

void testClearOutlivesSession()
{
    const char *name = "wkclear";
    Run run;
    expect(openRun(&run, HTS_BL_PROFILE_MEMORY, name) == HTS_BL_RESULT_OK, "open() for the Clear check");
    expect(putCookie(@(name), @"wipeme", HTS_BL_PROFILE_MEMORY) && memoryCookies(name) == 1, "control: the profile holds a cookie");
    Profile *p = findSession(run.sid)->profile;
    clearClicked(run.sid);
    expect(closeRun(&run, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "a session discarded during Clear ends");
    const bool released = pumpUntil(waitMs, ^{
        return !p->clearing;
    });
    expect(released, "the wipe completes after its session closed");
    expect(memoryCookies(name) == 0, "the wipe emptied the profile");

    // forget() during a wipe drops the profile, and with it the wipe lock.
    Run again;
    expect(openRun(&again, HTS_BL_PROFILE_MEMORY, name) == HTS_BL_RESULT_OK, "open() for the forget() during Clear check");
    clearClicked(again.sid);
    expect(api()->forget(name, HTS_BL_PROFILE_MEMORY, 5000) == HTS_BL_RESULT_OK, "forget() during a wipe");
    expect(openAndDiscard(HTS_BL_PROFILE_MEMORY, name) == HTS_BL_RESULT_DISCARDED, "open() after forget() is not held by the wipe");
}

void testSameSite()
{
    NSDictionary *base = @{
        NSHTTPCookieName : @"plain",
        NSHTTPCookieValue : @"1",
        NSHTTPCookieDomain : @"wk.test",
        NSHTTPCookiePath : @"/",
    };
    NSHTTPCookie *plain = [NSHTTPCookie cookieWithProperties:base];
    NSMutableDictionary *laxProps = [base mutableCopy];
    laxProps[NSHTTPCookieSameSitePolicy] = NSHTTPCookieSameSiteLax;
    NSHTTPCookie *lax = [NSHTTPCookie cookieWithProperties:laxProps];
    expect(plain.sameSitePolicy == nil, "control: WebKit gives nil SameSite for a cookie without one");
    const std::vector<CookieCopy> got = copyCookies(@[plain, lax]);
    expect(got.size() == 2 && got[0].c.same_site == HTS_BL_SAMESITE_UNKNOWN, "a nil SameSite reads as unknown");
    expect(got.size() == 2 && got[1].c.same_site == HTS_BL_SAMESITE_LAX, "control: Lax reads as Lax");
    NSMutableDictionary *oldProps = [base mutableCopy];
    oldProps[NSHTTPCookieExpires] = [NSDate dateWithTimeIntervalSinceNow:-60];
    expect(copyCookies(@[[NSHTTPCookie cookieWithProperties:oldProps], plain]).size() == 1, "an expired cookie is not handed over");
}

void testWindowClose()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkclose") == HTS_BL_RESULT_OK, "open() for the window.close() check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);

    if (s == nullptr) {
        expect(false, "the window.close() session is open");
        return;
    }

    [s->view loadHTMLString:@"<!DOCTYPE html><p>close me</p>" baseURL:[NSURL URLWithString:@"http://wk.test/"]];
    const bool loaded = pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && !t->view.loading && [t->view.URL.host isEqualToString:@"wk.test"];
    });
    expect(loaded, "the window.close() page loads");

    if ((s = findSession(sid)) != nullptr) {
        [s->view evaluateJavaScript:@"window.close()" completionHandler:nil];
    }

    pumpUntil(waitMs, ^{
        return r->ends > 0;
    });
    expect(r->ends == 1 && r->result == HTS_BL_RESULT_DONE_WINDOW, "window.close() from the page ends as DONE_WINDOW");
}

void testParentBlocked()
{
    WkCountingWindow *parent = [[WkCountingWindow alloc] initWithContentRect:NSMakeRect(100, 100, 300, 200)
                                                                   styleMask:NSWindowStyleMaskTitled
                                                                     backing:NSBackingStoreBuffered
                                                                       defer:NO];
    parent.releasedWhenClosed = NO;
    [parent orderFront:nil];
    // Posts a click into the parent and returns how many reached it.
    const auto click = [parent]() {
        const int before = parent.clicks;

        for (NSEventType type : {NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp}) {
            [NSApp postEvent:[NSEvent mouseEventWithType:type
                                                location:NSMakePoint(50, 50)
                                           modifierFlags:0
                                               timestamp:NSProcessInfo.processInfo.systemUptime
                                            windowNumber:parent.windowNumber
                                                 context:nil
                                             eventNumber:0
                                              clickCount:1
                                                pressure:1]
                     atStart:NO];
        }

        pumpUntil(500, ^{
            return false;
        });
        return parent.clicks - before;
    };
    expect(click() == 1, "control: a click reaches the parent with no session");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_MEMORY, "wkparent", (__bridge void *) parent) == HTS_BL_RESULT_OK,
           "open() with a parent");
    expect(click() == 0, "an open session keeps clicks from its parent");
    expect(closeRun(&r, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "the parent's session ends");
    expect(click() == 1, "the parent takes clicks again once the session ends");
    [parent close];
}

void testNilUuid()
{
    NSString *folder = homeFolder(@"wk-niluuid");
    [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
    NSString *text = [NSString stringWithFormat:@"folder %@\nstore 00000000-0000-0000-0000-000000000000\n", folderOf(folder.UTF8String)];
    [text writeToFile:mapPath(folderOf(folder.UTF8String)) atomically:YES encoding:NSUTF8StringEncoding error:nil];
    expect(readMap(folderOf(folder.UTF8String)).current == nil, "a map naming the nil uuid gives no store");
    NSString *good = [text stringByReplacingOccurrencesOfString:@"00000000-0000" withString:@"12345678-0000"];
    [good writeToFile:mapPath(folderOf(folder.UTF8String)) atomically:YES encoding:NSUTF8StringEncoding error:nil];
    expect(readMap(folderOf(folder.UTF8String)).current != nil, "control: the same map with another uuid gives a store");
}

void testCopiedFolder()
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *orig = homeFolder(@"wk-copy-orig");
    NSString *opened = homeFolder(@"wk-copy-opened");
    NSString *unopened = homeFolder(@"wk-copy-unopened");
    NSUUID *uorig = keepWithCookie(orig, @"copied");
    expect(uorig != nil && storeExists(uorig), "control: the original folder has a store on disk");
    expect([fm copyItemAtPath:orig toPath:opened error:nil] && [fm copyItemAtPath:orig toPath:unopened error:nil],
           "copy the project folder");
    expect(readMap(folderOf(opened.UTF8String)).current == nil, "a copied map gives the copy no store");
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, opened.UTF8String) == HTS_BL_RESULT_DISCARDED, "open(KEEP) on the copy");
    NSUUID *uopened = readMap(folderOf(opened.UTF8String)).current;
    expect(uopened != nil && ![uopened isEqual:uorig], "the copy gets a store of its own");
    expect(api()->forget(opened.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the opened copy");
    expect(api()->forget(unopened.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the unopened copy");
    expect(![fm fileExistsAtPath:opened] && ![fm fileExistsAtPath:unopened], "forget() deletes the copies");
    expect(storeExists(uorig) && [readMap(folderOf(orig.UTF8String)).current isEqual:uorig],
           "forget() on a copy keeps the original's store");
}

void testForgetRemovesMap()
{
    NSString *d = homeFolder(@"wk-forget");
    NSUUID *u = keepWithCookie(d, @"forgetme");
    expect(u != nil && storeExists(u), "control: the folder has a store on disk");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget(KEEP)");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:mapPath(folderOf(d.UTF8String))], "forget() deletes the map");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:d], "forget() deletes the folder");
    expect(!storeExists(u), "forget() deletes the store");
}

void testFreshSweep()
{
    NSString *f = homeFolder(@"wk-fresh");
    NSString *folder = folderOf(f.UTF8String);
    NSUUID *u1 = keepWithCookie(f, @"before");
    expect(u1 != nil && storeExists(u1), "control: the KEEP store is on disk");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_FRESH, f.UTF8String) == HTS_BL_RESULT_OK, "open(FRESH)");
    NSUUID *u2 = readMap(folder).current;
    expect(u2 != nil && ![u2 isEqual:u1], "FRESH gives the folder a new store");
    expect([readMap(folder).old containsObject:u1], "FRESH queues the old store for the sweep");
    expect(closeRun(&r, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "the FRESH session ends");
    const bool swept = pumpUntil(15000, ^{
        return readMap(folder).old.count == 0 && !storeExists(u1);
    });
    expect(swept, "the sweep deletes the old store and drops it from the map");
}

void testRenamedFolder()
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *a = homeFolder(@"wk-rename");
    NSString *moved = homeFolder(@"wk-rename-moved");
    [fm removeItemAtPath:moved error:nil];
    NSUUID *ua = keepWithCookie(a, @"renamed");
    expect(ua != nil, "control: the folder has a store");
    const bool renamed = [fm moveItemAtPath:a toPath:moved error:nil];
    expect(renamed && [fm createDirectoryAtPath:a withIntermediateDirectories:NO attributes:nil error:nil],
           "rename the folder and make a new one in its place");
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, a.UTF8String) == HTS_BL_RESULT_DISCARDED, "open(KEEP) on the new folder");
    NSUUID *ub = readMap(folderOf(a.UTF8String)).current;
    expect(ub != nil && ![ub isEqual:ua], "a new folder in a renamed one's place gets a store of its own");
    expect(api()->forget(a.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the new folder");
    // The renamed copy's map still names A, so forget(A) deletes its store.
    expect(!storeExists(ua), "forget() on the new folder deletes the store the old one had");
}

void testForgetCachedStore()
{
    NSString *d = homeFolder(@"wk-forget-cached");
    NSUUID *u = keepWithCookie(d, @"cached");
    expect(u != nil && storeExists(u), "control: the folder has a store on disk");
    expect([[NSFileManager defaultManager] removeItemAtPath:mapPath(folderOf(d.UTF8String)) error:nil], "delete the map");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() with the map gone");
    expect(!storeExists(u), "forget() deletes the store its profile had, with the map gone");
}

int32_t HTS_BL_CALL anyCookie(void *, const hts_browser_login_cookie *)
{
    return 1;
}

void testForgetEvicted()
{
    NSString *d = homeFolder(@"wk-evicted");
    NSUUID *u = keepWithCookie(d, @"evicted");
    expect(u != nil && storeExists(u), "control: the folder has a store on disk");
    expect([[NSFileManager defaultManager] removeItemAtPath:mapPath(folderOf(d.UTF8String)) error:nil], "delete the map");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_OK, "cookies()");
    expect(bk().profiles.count(keyOf(d.UTF8String, HTS_BL_PROFILE_KEEP)) == 0, "control: cookies() drops the cached profile");
    expect(storeExists(u), "the eviction keeps the store until forget()");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() after the drop");
    expect(!storeExists(u), "forget() deletes the store of a profile evicted from the cache");
}

/// Marks a forget() of FOLDER as owed, with a store WebKit never made, and starts its retry. Did cookies() answer BUSY?
bool owedRetry(NSString *d)
{
    StoreMap m;
    m.current = [NSUUID UUID];
    m.forget = true;
    return writeMap(folderOf(d.UTF8String), m)
           && api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_BUSY;
}

/// Calls cookies() on D until an owed forget()'s retry is done. Returns its last answer.
int32_t cookiesUntilNotBusy(NSString *d)
{
    int32_t res = HTS_BL_RESULT_BUSY;

    for (int i = 0; i < 40 && res == HTS_BL_RESULT_BUSY; i++) {
        res = api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr);
        pumpUntil(500, ^{
            return false;
        });
    }

    return res;
}

/// Drops the cached KEEP profile of PROFILE, as a restart would.
void dropCached(NSString *profile)
{
    auto it = bk().profiles.find(keyOf(profile.UTF8String, HTS_BL_PROFILE_KEEP));

    if (it != bk().profiles.end()) {
        dropProfile(it->second, noSession);
    }
}

void testForgetDeferredKeepsEvicted()
{
    NSString *d = homeFolder(@"wk-evicted-deferred");
    NSUUID *u = keepWithCookie(d, @"deferred");
    NSString *folder = folderOf(d.UTF8String);
    expect(u != nil && [[NSFileManager defaultManager] removeItemAtPath:mapPath(folder) error:nil], "delete the map");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_OK, "cookies() evicts");

    if (u == nil) {
        return;
    }

    if (@available(macOS 14, *)) {
        @autoreleasepool {
            // WebKit deletes no store a loaded page uses, so this one keeps the forget() owed.
            WKWebViewConfiguration *cfg = [[WKWebViewConfiguration alloc] init];
            cfg.websiteDataStore = [WKWebsiteDataStore dataStoreForIdentifier:u];
            WKWebView *held = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100) configuration:cfg];
            [held loadHTMLString:@"<p>held</p>" baseURL:[NSURL URLWithString:@"http://wk.test/held"]];
            pumpUntil(waitMs, ^{
                return !held.loading && held.URL != nil;
            });
            expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 500) == HTS_BL_RESULT_DEFERRED,
                   "control: forget() of a store in use answers DEFERRED");
            StoreMap m = readMap(folder);
            expect(m.forget && [m.old containsObject:u], "the owed forget()'s map names the evicted store");
            (void) held;
        }

        // cookies() retries the owed forget() in the background and answers BUSY until it is done.
        expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "cookies() answers OK once the owed forget() is done");
        expect(!storeExists(u), "the owed forget()'s retry deletes the evicted store");
        expect(![[NSFileManager defaultManager] fileExistsAtPath:folder], "the owed forget()'s retry deletes the folder");
    }

    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() once the store is free");
    expect(!storeExists(u), "forget() leaves no evicted store");
}

void testForgetNested()
{
    NSString *d = homeFolder(@"wk-nested");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    NSString *sibling = [d stringByAppendingString:@"x"];
    NSUUID *u = keepWithCookie(sub, @"nested");
    NSUUID *us = keepWithCookie(sibling, @"sibling");
    expect(u != nil && storeExists(u), "control: the subfolder has a store on disk");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() of the outer folder");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:d], "forget() deletes the outer folder");
    expect(!storeExists(u), "forget() deletes the store of a profile saved in a subfolder");
    expect(us != nil && storeExists(us) && bk().profiles.count(keyOf(sibling.UTF8String, HTS_BL_PROFILE_KEEP)) == 1,
           "forget() keeps a cached sibling whose name starts with the folder's name");
    expect(api()->forget(sibling.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the sibling");
}

void testForgetNestedOpen()
{
    NSString *d = homeFolder(@"wk-nested-open");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    NSString *cached = [d stringByAppendingPathComponent:@"cached"];
    NSUUID *uc = keepWithCookie(cached, @"cached");
    // With its map gone, only the cache names this store.
    NSString *cachedMap = mapPath(folderOf(cached.UTF8String));
    expect(uc != nil && [[NSFileManager defaultManager] removeItemAtPath:cachedMap error:nil],
           "delete the map of an idle cached profile in a subfolder");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, sub.UTF8String) == HTS_BL_RESULT_OK, "open(KEEP) on the subfolder");
    NSUUID *u = readMap(folderOf(sub.UTF8String)).current;
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 500) == HTS_BL_RESULT_DEFERRED,
           "forget() with a session open in a subfolder answers DEFERRED");
    expect(r.ends == 0, "the outer forget() keeps the subfolder's session");
    StoreMap m = readMap(folderOf(d.UTF8String));
    expect(u != nil && [m.old containsObject:u] && [m.old containsObject:uc],
           "the owed forget()'s map names the nested stores");
    expect(putCookie(sub, @"nested-open") && storeExists(u), "control: the subfolder's session writes its store");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_BUSY,
           "the retry waits for the subfolder's session");
    expect(bk().profiles.count(keyOf(cached.UTF8String, HTS_BL_PROFILE_KEEP)) == 1,
           "the waiting retry keeps the idle cached profile below the folder");
    dropCached(cached);
    expect(closeRun(&r, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "the subfolder's session ends");
    expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "cookies() answers OK once the owed forget() is done");
    expect(u != nil && !storeExists(u), "the retry deletes the subfolder's store");
    expect(uc != nil && !storeExists(uc), "the retry deletes the store only the owed map names");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:d], "the retry deletes the outer folder");
}

void testForgetNestedOld()
{
    NSString *d = homeFolder(@"wk-nested-old");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    NSString *src = homeFolder(@"wk-nested-old-src");
    NSUUID *u1 = keepWithCookie(sub, @"current");
    NSUUID *u2 = keepWithCookie(src, @"old");
    dropCached(sub);
    dropCached(src);
    StoreMap m = readMap(folderOf(sub.UTF8String));

    if (u2 != nil) {
        [m.old addObject:u2];
    }

    expect(u1 != nil && u2 != nil && writeMap(folderOf(sub.UTF8String), m)
           && [[NSFileManager defaultManager] removeItemAtPath:src error:nil],
           "the map of an uncached subfolder names an old store too");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() of the outer folder");
    expect(u1 != nil && !storeExists(u1), "forget() deletes the current store of an uncached subfolder");
    expect(u2 != nil && !storeExists(u2), "forget() deletes the old store of an uncached subfolder");
}

void testForgetNestedCopiedMap()
{
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *orig = homeFolder(@"wk-nested-copy-orig");
    NSString *d = homeFolder(@"wk-nested-copy");
    NSString *sub = folderOf([d stringByAppendingPathComponent:@"sub"].UTF8String);
    NSUUID *u = keepWithCookie(orig, @"orig");
    // Uncached, the store can be deleted, so only the copied map's folder line keeps it.
    dropCached(orig);
    expect([fm createDirectoryAtPath:sub withIntermediateDirectories:YES attributes:nil error:nil]
           && [fm copyItemAtPath:mapPath(folderOf(orig.UTF8String)) toPath:mapPath(sub) error:nil],
           "copy another folder's map into a subfolder");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() of the outer folder");
    expect(![fm fileExistsAtPath:d], "forget() deletes the outer folder");
    expect(u != nil && storeExists(u), "forget() keeps the store a copied map in a subfolder names");
    expect(api()->forget(orig.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the original");
}

void testForgetMemoryKeepsNested()
{
    NSString *d = homeFolder(@"wk-nested-memory");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    expect(keepWithCookie(sub, @"disk") != nil, "control: a disk profile below the folder");
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_MEMORY, 5000) == HTS_BL_RESULT_OK,
           "forget(MEMORY) named as a folder");
    expect(bk().profiles.count(keyOf(sub.UTF8String, HTS_BL_PROFILE_KEEP)) == 1,
           "forget(MEMORY) keeps the cached disk profile below the folder of that name");
    expect(api()->forget(sub.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the disk profile");
}

void testForgetOwedNested()
{
    NSString *d = homeFolder(@"wk-nested-owed");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    NSUUID *u = keepWithCookie(sub, @"nested");
    dropCached(sub);
    StoreMap m;
    m.forget = true;
    expect(u != nil && writeMap(folderOf(d.UTF8String), m), "mark a forget() of the outer folder as owed");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_BUSY,
           "cookies() starts the retry");
    expect([readMap(folderOf(d.UTF8String)).old containsObject:u],
           "the retry writes the nested store into the owed map");
    expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "cookies() answers OK once the owed forget() is done");
    expect(!storeExists(u), "the retry deletes the nested store");
}

void testForgetBlocksNestedOpen()
{
    NSString *d = homeFolder(@"wk-nested-forgetting");
    NSString *sub = [d stringByAppendingPathComponent:@"new"];
    NSUUID *u = keepWithCookie(d, @"outer");
    Run r;
    Run *rp = &r;
    __block int32_t res = HTS_BL_RESULT_NONE;
    // forget() pumps while WebKit deletes the store, so this open() runs inside it.
    dispatch_async(dispatch_get_main_queue(), ^{
        res = openRun(rp, HTS_BL_PROFILE_KEEP, sub.UTF8String);
    });
    expect(u != nil && api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK,
           "forget() of the folder");
    expect(res != HTS_BL_RESULT_NONE, "control: open() ran inside forget()");
    expect(res == HTS_BL_RESULT_BUSY, "open() below a folder whose forget() runs answers BUSY");

    if (r.sid != 0) {
        closeRun(&r, HTS_BL_CLOSE_DISCARD);
        expect(api()->forget(sub.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the subfolder");
    }
}

void testNestedForgetHoldsRetry()
{
    NSString *d = homeFolder(@"wk-nested-holds-retry");
    NSString *sub = [d stringByAppendingPathComponent:@"sub"];
    NSUUID *u = keepWithCookie(sub, @"nested");
    StoreMap m;
    m.current = [NSUUID UUID];
    m.forget = true;
    expect(u != nil && writeMap(folderOf(d.UTF8String), m), "mark a forget() of the outer folder as owed");
    const std::string key = keyOf(d.UTF8String, HTS_BL_PROFILE_KEEP);
    Run r;
    Run *rp = &r;
    __block int32_t res = HTS_BL_RESULT_NONE;
    __block size_t retries = 0;
    // forget() pumps while WebKit deletes the nested store, so this open() runs inside it.
    dispatch_async(dispatch_get_main_queue(), ^{
        res = openRun(rp, HTS_BL_PROFILE_KEEP, d.UTF8String);
        retries = bk().retrying.count(key);
    });
    expect(api()->forget(sub.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() of the subfolder");
    expect(res == HTS_BL_RESULT_BUSY, "control: open() ran inside forget() and found the owed forget()");
    expect(retries == 0, "an owed forget() above a running forget() starts no retry");

    if (r.sid != 0) {
        closeRun(&r, HTS_BL_CLOSE_DISCARD);
    }

    expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "the owed forget() is retried later");
}

void testRetryBlocksNested()
{
    NSString *d = homeFolder(@"wk-nested-retry");
    NSString *sub = [d stringByAppendingPathComponent:@"new"];
    expect(owedRetry(d), "control: cookies() starts the retry of an owed forget()");
    expect(api()->cookies(sub.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_BUSY,
           "cookies() below a folder whose forget() is retried answers BUSY");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, sub.UTF8String) == HTS_BL_RESULT_BUSY,
           "open() below a folder whose forget() is retried answers BUSY");
    expect(api()->forget(sub.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_BUSY,
           "forget() below a folder whose forget() is retried answers BUSY");

    if (r.sid != 0) {
        closeRun(&r, HTS_BL_CLOSE_DISCARD);
    }

    expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "the retry ends");
    expect(api()->forget(sub.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the subfolder");
}

void HTS_BL_CALL countDestroyed(void *ctx, hts_browser_login_id, int32_t event, const char *, int32_t, const char *)
{
    *static_cast<int *>(ctx) += event == HTS_BL_EV_PROFILE_DESTROYED ? 1 : 0;
}

void testForgetEvictedOpen()
{
    NSString *d = homeFolder(@"wk-evicted-open");
    int destroyed = 0;
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, d.UTF8String) == HTS_BL_RESULT_OK, "open(KEEP)");
    expect(putCookie(d, @"orphan"), "WebKit takes the cookie");
    NSUUID *u = readMap(folderOf(d.UTF8String)).current;
    expect([[NSFileManager defaultManager] removeItemAtPath:mapPath(folderOf(d.UTF8String)) error:nil], "delete the map");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_OK, "cookies()");
    expect(r.ends == 0 && findSession(r.sid) != nullptr && findSession(r.sid)->profile->orphan,
           "control: the open session keeps its evicted profile");
    bk().trace = countDestroyed;
    bk().traceCtx = &destroyed;
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() with a session open");
    pumpUntil(500, ^{
        return false;
    });
    bk().trace = nullptr;
    expect(destroyed == 1, "forget() destroys the evicted profile once");
    expect(r.ends == 1 && r.result == HTS_BL_RESULT_DISCARDED, "forget() discards the session on the dropped profile");
    expect(u != nil && !storeExists(u), "forget() deletes the dropped profile's store");

    if (r.ends == 0) {
        closeRun(&r, HTS_BL_CLOSE_DISCARD);
    }
}

std::string storageProfile;
int destroyedInFinished = -1;

void HTS_BL_CALL storageInFinished(void *ctx, hts_browser_login_id sid, int32_t result)
{
    char path[PATH_MAX];
    (void) hts_browser_login_get_test(HTS_BROWSER_LOGIN_ABI)->storage(storageProfile.c_str(), HTS_BL_PROFILE_KEEP, path,
                                                                       sizeof(path));
    destroyedInFinished = *static_cast<int *>(bk().traceCtx);
    onEnded(ctx, sid, result);
}

void testForgetStorageInFinished()
{
    NSString *d = homeFolder(@"wk-forget-storage");
    int destroyed = 0;
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, d.UTF8String) == HTS_BL_RESULT_OK, "open(KEEP)");
    Session *s = findSession(r.sid);
    expect(s != nullptr, "control: the session is open");

    if (s == nullptr) {
        return;
    }

    // storage() in on_finished sees the stale map and evicts the profile forget() is dropping.
    storageProfile = d.UTF8String;
    s->onFinished = storageInFinished;
    expect([[NSFileManager defaultManager] removeItemAtPath:mapPath(folderOf(d.UTF8String)) error:nil], "delete the map");
    bk().trace = countDestroyed;
    bk().traceCtx = &destroyed;
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() with storage() in on_finished");
    bk().trace = nullptr;
    expect(r.ends == 1, "control: on_finished ran");
    expect(destroyedInFinished == 0, "the profile of a session inside on_finished outlives its eviction");
    expect(destroyed == 1, "forget() frees a profile storage() evicted only once");
}

void testStaleRetryKeepsNewMap()
{
    NSString *d = homeFolder(@"wk-stale-retry");
    NSString *folder = folderOf(d.UTF8String);
    const std::string key = keyOf(d.UTF8String, HTS_BL_PROFILE_KEEP);
    const auto retried = ^{
        return bk().retrying.count(key) == 0;
    };
    expect(owedRetry(d), "control: cookies() answers BUSY with a forget() owed");
    pumpUntil(waitMs, retried);
    expect(!exists(folder), "control: the retry deletes the folder");

    expect(owedRetry(d), "cookies() starts a retry");
    // As if a forget() finished first, open() writes a new map.
    expect([[NSFileManager defaultManager] removeItemAtPath:folder error:nil], "delete the folder");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, d.UTF8String) == HTS_BL_RESULT_OK, "open(KEEP) on the deleted folder");
    NSUUID *fresh = readMap(folder).current;
    expect(fresh != nil, "open() names a new store");
    pumpUntil(waitMs, retried);
    expect([readMap(folder).current isEqual:fresh], "a stale retry keeps the new map");
    closeRun(&r, HTS_BL_CLOSE_DISCARD);
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the new store");
}

void testOwedRetryWaitsForSession()
{
    NSString *d = homeFolder(@"wk-owed-session");
    NSString *folder = folderOf(d.UTF8String);
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, d.UTF8String) == HTS_BL_RESULT_OK, "open(KEEP)");
    StoreMap m = readMap(folder);
    m.forget = true;
    expect(writeMap(folder, m), "mark a forget() as owed");
    expect(api()->cookies(d.UTF8String, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == HTS_BL_RESULT_BUSY, "cookies()");
    expect(bk().retrying.count(keyOf(d.UTF8String, HTS_BL_PROFILE_KEEP)) == 0,
           "an owed forget() deletes nothing while a session uses the store");
    expect([[NSFileManager defaultManager] fileExistsAtPath:mapPath(folder)], "the map stays while the session runs");
    closeRun(&r, HTS_BL_CLOSE_DISCARD);
    expect(api()->forget(d.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() after the session");
}

/// Sets the environment variable NAME to VALUE, or unsets it when VALUE is NULL.
void putEnv(const char *name, const char *value)
{
    if (value != nullptr) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
}

void testProtectedForget()
{
    // The folder is missing, so a forget() that wrongly runs deletes nothing.
    const char *f = "/htsbl-wk-test-missing";
    expect(api()->forget(f, HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_BAD_REQUEST,
           "forget() of a folder just below the root answers BAD_REQUEST");
    expect(api()->forget("/private/htsbl-wk-test-missing", HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_OK,
           "control: a folder two levels down is allowed");
    expect(api()->forget("/", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK,
           "control: a MEMORY profile takes any name");

    // HOME and TMPDIR name scratch folders, so a forget() that wrongly runs deletes only those.
    // The real home and temporary folders are not tested, because a regression would delete them.
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *above = homeFolder(@"wk-fake-home");
    NSString *home = [above stringByAppendingPathComponent:@"home"];
    NSString *tmp = homeFolder(@"wk-fake-tmp");
    expect([fm createDirectoryAtPath:home withIntermediateDirectories:YES attributes:nil error:nil]
           && [fm createDirectoryAtPath:tmp withIntermediateDirectories:YES attributes:nil error:nil],
           "make the scratch folders");
    const char *oldHome = getenv("HOME");
    const char *oldTmp = getenv("TMPDIR");
    const std::string savedHome = oldHome != nullptr ? oldHome : "";
    const std::string savedTmp = oldTmp != nullptr ? oldTmp : "";
    setenv("HOME", home.UTF8String, 1);
    setenv("TMPDIR", tmp.UTF8String, 1);
    expect(api()->forget(home.UTF8String, HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_BAD_REQUEST,
           "forget() of the home folder answers BAD_REQUEST");
    expect(api()->forget(above.UTF8String, HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_BAD_REQUEST,
           "forget() of a folder above the home folder answers BAD_REQUEST");
    expect(api()->forget(tmp.UTF8String, HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_BAD_REQUEST,
           "forget() of the temporary folder answers BAD_REQUEST");
    expect(api()->forget([home stringByAppendingPathComponent:@"sub"].UTF8String, HTS_BL_PROFILE_KEEP, 0)
           == HTS_BL_RESULT_OK,
           "control: a folder below the home folder is allowed");
    putEnv("HOME", oldHome != nullptr ? savedHome.c_str() : nullptr);
    putEnv("TMPDIR", oldTmp != nullptr ? savedTmp.c_str() : nullptr);
    [fm removeItemAtPath:above error:nil];
    [fm removeItemAtPath:tmp error:nil];
}

const char *openOnDestroyedProfile = nullptr;
int32_t openOnDestroyedResult = HTS_BL_RESULT_NONE;

void HTS_BL_CALL openOnDestroyed(void *ctx, hts_browser_login_id, int32_t event, const char *, int32_t, const char *)
{
    if (event == HTS_BL_EV_PROFILE_DESTROYED && openOnDestroyedResult == HTS_BL_RESULT_NONE) {
        openOnDestroyedResult = openRun(static_cast<Run *>(ctx), HTS_BL_PROFILE_KEEP, openOnDestroyedProfile);
    }
}

enum class Lookup { Open, Cookies, OwedOpen, OwedCookies };

/// Does open() of another folder, from the trace of a profile that open() or cookies() drops, answer BUSY?
void testTraceInLookup(Lookup how)
{
    NSString *d = homeFolder(@"wk-trace-lookup");
    NSString *other = homeFolder(@"wk-trace-other");
    const char *f = d.UTF8String;
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, f) == HTS_BL_RESULT_DISCARDED, "control: open(KEEP) and discard");
    StoreMap m = readMap(folderOf(f));
    const bool owed = how == Lookup::OwedOpen || how == Lookup::OwedCookies;

    // A stale map makes the lookup drop the cached profile, and an owed forget() makes the retry drop it.
    if (owed) {
        m.forget = true;
        expect(writeMap(folderOf(f), m), "mark a forget() as owed");
    } else {
        expect([[NSFileManager defaultManager] removeItemAtPath:mapPath(folderOf(f)) error:nil], "delete the map");
    }

    Run inner;
    Run outer;
    openOnDestroyedProfile = other.UTF8String;
    openOnDestroyedResult = HTS_BL_RESULT_NONE;
    bk().trace = openOnDestroyed;
    bk().traceCtx = &inner;

    const int32_t want = owed ? HTS_BL_RESULT_BUSY : HTS_BL_RESULT_OK;

    if (how == Lookup::Open || how == Lookup::OwedOpen) {
        expect(openRun(&outer, HTS_BL_PROFILE_KEEP, f) == want, "open() drops the profile");
    } else {
        expect(api()->cookies(f, HTS_BL_PROFILE_KEEP, anyCookie, nullptr) == want, "cookies() drops the profile");
    }

    bk().trace = nullptr;
    expect(openOnDestroyedResult != HTS_BL_RESULT_NONE, "control: the drop was traced");
    expect(openOnDestroyedResult == HTS_BL_RESULT_BUSY, "open() from a trace inside open() or cookies() answers BUSY");

    if (outer.sid != 0) {
        closeRun(&outer, HTS_BL_CLOSE_DISCARD);
    }

    // Only a regression opens the other folder.
    if (inner.sid != 0) {
        closeRun(&inner, HTS_BL_CLOSE_DISCARD);
        expect(api()->forget(other.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the other folder");
    }

    expect(cookiesUntilNotBusy(d) == HTS_BL_RESULT_OK, "control: no forget() is owed any more");
    expect(api()->forget(f, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the folder");
}

void testForgetOwedBusy()
{
    NSString *d = homeFolder(@"wk-owed");
    const char *f = d.UTF8String;
    const auto noCookie = [](void *, const hts_browser_login_cookie *) -> int32_t {
        return 1;
    };
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, f) == HTS_BL_RESULT_DISCARDED, "control: open(KEEP) leaves a cached profile");
    StoreMap m = readMap(folderOf(f));
    m.forget = true;
    expect(writeMap(folderOf(f), m), "mark a forget() as owed");
    Run r;
    expect(openRun(&r, HTS_BL_PROFILE_KEEP, f) == HTS_BL_RESULT_BUSY, "open() on a cached profile with a forget() owed answers BUSY");
    expect(api()->cookies(f, HTS_BL_PROFILE_KEEP, noCookie, nullptr) == HTS_BL_RESULT_BUSY,
           "cookies() on a cached profile with a forget() owed answers BUSY");
    expect(api()->forget(f, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the owed folder");
}

void testFolderKey()
{
    NSFileManager *fm = [NSFileManager defaultManager];
    // On macOS the temporary folder sits under the /var symlink.
    NSString *top = [NSTemporaryDirectory() stringByAppendingPathComponent:@"wk-notyet"];
    NSString *f = [top stringByAppendingPathComponent:@"project"];
    [fm removeItemAtPath:top error:nil];
    NSString *before = folderOf(f.UTF8String);
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, f.UTF8String) == HTS_BL_RESULT_DISCARDED,
           "open(KEEP) on a folder that does not exist yet");
    NSString *after = folderOf(f.UTF8String);
    expect([before isEqualToString:after], "a folder's key does not change once it exists");
    expect(readMap(after).current != nil, "the folder's map names its store under that key");
    NSString *link = [top stringByAppendingPathComponent:@"link"];
    expect([fm createSymbolicLinkAtPath:link withDestinationPath:f error:nil], "make a symlink to the folder");
    expect([folderOf(link.UTF8String) isEqualToString:after], "a symlinked folder has its target's key");
    expect(api()->forget(f.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the folder");

    NSString *real = [top stringByAppendingPathComponent:@"real"];
    NSString *viaLink = [[top stringByAppendingPathComponent:@"parent-link"] stringByAppendingPathComponent:@"project"];
    expect([fm createDirectoryAtPath:real withIntermediateDirectories:NO attributes:nil error:nil]
           && [fm createSymbolicLinkAtPath:[top stringByAppendingPathComponent:@"parent-link"] withDestinationPath:real error:nil],
           "make a symlinked parent folder");
    NSString *linkBefore = folderOf(viaLink.UTF8String);
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, viaLink.UTF8String) == HTS_BL_RESULT_DISCARDED,
           "open(KEEP) under a symlinked parent");
    expect([linkBefore isEqualToString:folderOf(viaLink.UTF8String)],
           "a folder under a symlinked parent keeps its key once it exists");
    expect([folderOf(viaLink.UTF8String) isEqualToString:folderOf([real stringByAppendingPathComponent:@"project"].UTF8String)],
           "a folder under a symlinked parent has its target's key");
    expect(api()->forget(viaLink.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the linked folder");

    NSString *dotted = [top stringByAppendingPathComponent:@"missing/../dotted"];
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, dotted.UTF8String) == HTS_BL_RESULT_DISCARDED, "open(KEEP) on a/../b");
    NSUUID *first = readMap(folderOf(dotted.UTF8String)).current;
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, dotted.UTF8String) == HTS_BL_RESULT_DISCARDED, "open(KEEP) on a/../b again");
    expect(first != nil && [first isEqual:readMap(folderOf(dotted.UTF8String)).current],
           "a/../b with a missing a keeps one store");
    expect([folderOf(dotted.UTF8String) isEqualToString:folderOf([top stringByAppendingPathComponent:@"dotted"].UTF8String)],
           "a/../b with a missing a has b's key");
    expect(api()->forget(dotted.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() a/../b");

    // The kernel resolves link/.. to the parent of the link's target, not to the link's own parent.
    NSString *deep = [top stringByAppendingPathComponent:@"deep"];
    NSString *inner = [deep stringByAppendingPathComponent:@"inner"];
    NSString *under = [deep stringByAppendingPathComponent:@"sibling"];
    NSString *beside = [top stringByAppendingPathComponent:@"sibling"];
    expect([fm createDirectoryAtPath:inner withIntermediateDirectories:YES attributes:nil error:nil]
           && [fm createSymbolicLinkAtPath:[top stringByAppendingPathComponent:@"deep-link"] withDestinationPath:inner error:nil],
           "make a symlink to a nested folder");
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, under.UTF8String) == HTS_BL_RESULT_DISCARDED
           && openAndDiscard(HTS_BL_PROFILE_KEEP, beside.UTF8String) == HTS_BL_RESULT_DISCARDED,
           "open(KEEP) on both sibling folders");
    NSUUID *uUnder = readMap(folderOf(under.UTF8String)).current;
    NSUUID *uBeside = readMap(folderOf(beside.UTF8String)).current;
    NSString *viaDots = [top stringByAppendingPathComponent:@"deep-link/../sibling"];
    expect(api()->forget(viaDots.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() link/../sibling");
    expect(uUnder != nil && !storeExists(uUnder), "forget() link/../sibling deletes the folder beside the target");
    expect(uBeside != nil && storeExists(uBeside), "forget() link/../sibling keeps the folder beside the link");
    expect(api()->forget(beside.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the other sibling");
    [fm removeItemAtPath:top error:nil];
}

void testCrashFinalUrl()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkcrash") == HTS_BL_RESULT_OK, "open() for the crash check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);

    if (s == nullptr) {
        expect(false, "the crash session is open");
        return;
    }

    [s->view loadHTMLString:@"<!DOCTYPE html><p>crash me</p>" baseURL:[NSURL URLWithString:@"http://wk.test/crash"]];
    const bool loaded = pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && !t->view.loading && [t->view.URL.host isEqualToString:@"wk.test"];
    });
    expect(loaded, "the crash page loads");
    expect(blCrashRenderer(sid) == HTS_BL_RESULT_OK, "the test hook kills the page");
    const bool crashed = pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && [t->status.stringValue isEqualToString:t->texts[HTS_BL_TEXT_CRASH]];
    });
    expect(crashed, "control: the session sees the crash");
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the crashed session still harvests");
    expect(r->finalUrl == "http://wk.test/crash", "a crash keeps the last URL as the final URL");
}

/// Listens on a loopback port, which answers nothing by itself. Returns the socket and sets PORT, or returns -1.
int listenLoopback(int *port)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a;
    std::memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof(a);

    if (fd < 0 || bind(fd, reinterpret_cast<sockaddr *>(&a), len) != 0 || listen(fd, 4) != 0
            || getsockname(fd, reinterpret_cast<sockaddr *>(&a), &len) != 0) {
        if (fd >= 0) {
            ::close(fd);
        }

        return -1;
    }

    *port = ntohs(a.sin_port);
    return fd;
}

/// Can FD be read now?
bool readableNow(int fd)
{
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    timeval none = {0, 0};
    return select(fd + 1, &set, nullptr, nullptr, &none) == 1;
}

/// Accepts a connection on FD and reads its request head, pumping meanwhile, since WebKit asks the main thread first.
int acceptRequest(int fd, std::string *head)
{
    // WebKit can open a spare connection and close it unused, so a connection without a request is skipped.
    for (;;) {
        head->clear();
        const bool knocked = pumpUntil(waitMs, ^{
            return readableNow(fd);
        });
        const int c = knocked ? accept(fd, nullptr, nullptr) : -1;

        while (c >= 0 && head->find("\r\n\r\n") == std::string::npos) {
            const bool more = pumpUntil(waitMs, ^{
                return readableNow(c);
            });
            char buf[4096];
            const ssize_t n = more ? read(c, buf, sizeof(buf)) : 0;

            if (n <= 0) {
                break;
            }

            head->append(buf, static_cast<size_t>(n));
        }

        if (c < 0 || !head->empty()) {
            return c;
        }

        ::close(c);
    }
}

/// Writes ANSWER to connection C, then closes it.
void answerAndClose(int c, const char *answer)
{
    if (c >= 0) {
        expect(write(c, answer, std::strlen(answer)) > 0, "the test server answers");
        ::close(c);
    }
}

std::vector<std::string> navDone; // the URLs of the main-frame loads that ended, as traced

void HTS_BL_CALL traceNavDone(void *, hts_browser_login_id, int32_t event, const char *url, int32_t, const char *)
{
    if (event == HTS_BL_EV_NAV_DONE) {
        navDone.push_back(url == nullptr ? "" : url);
    }
}

/// Waits until a load of URL ends, as traced.
bool navEnded(const std::string &url)
{
    return pumpUntil(waitMs, ^{
        return std::find(navDone.begin(), navDone.end(), url) != navDone.end();
    });
}

/// Done before a page commits reports the start address, and Done during a later load reports the earlier page.
void testNoCommitFinalUrl()
{
    int port = 0;
    const int fd = listenLoopback(&port);
    expect(fd >= 0, "a silent server listens");
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + "/hop";
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wknocommit", nullptr, url.c_str()) == HTS_BL_RESULT_OK,
           "open() for the no-commit check");
    std::string head;
    // The start address redirects, so the pending page and the start address differ.
    answerAndClose(fd < 0 ? -1 : acceptRequest(fd, &head), "HTTP/1.1 302 Found\r\nLocation: /hang\r\n"
                   "Content-Length: 0\r\nConnection: close\r\n\r\n");
    int c = fd < 0 ? -1 : acceptRequest(fd, &head);
    expect(head.rfind("GET /hang ", 0) == 0, "control: the redirect target was requested");
    Session *s = findSession(r->sid);
    expect(s != nullptr && s->view.loading, "control: the redirect target is still loading");
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the loading session still harvests");
    expect(r->finalUrl == url, ("a page that never committed reports the start address, got " + r->finalUrl).c_str());

    if (c >= 0) {
        ::close(c);
    }

    Run later;
    r = &later;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkpending") == HTS_BL_RESULT_OK, "open() for the pending check");
    const hts_browser_login_id sid = r->sid;
    s = findSession(sid);

    if (s != nullptr && fd >= 0) {
        [s->view loadHTMLString:@"<!DOCTYPE html><p>shown</p>" baseURL:[NSURL URLWithString:@"http://wk.test/shown"]];
        expect(pumpUntil(waitMs, ^{
            Session *t = findSession(sid);
            return t != nullptr && !t->view.loading && [t->view.URL.path isEqualToString:@"/shown"];
        }), "the first page loads");
        NSString *hang = [NSString stringWithFormat:@"http://127.0.0.1:%d/hang", port];
        [s->view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:hang]]];
        c = acceptRequest(fd, &head);
        expect(head.rfind("GET /hang ", 0) == 0 && s->view.loading, "control: the second page hangs");
    }

    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the pending session harvests");
    expect(r->finalUrl == "http://wk.test/shown", ("a pending load is not the final URL, got " + r->finalUrl).c_str());

    if (c >= 0) {
        ::close(c);
    }

    if (fd >= 0) {
        ::close(fd);
    }
}

/// Reports the final URL of a page whose script changes the URL while an image loads. ANSWER_FIRST ends the load
/// before Done.
std::string finalAfterHistoryChange(bool answerFirst)
{
    int port = 0;
    const int fd = listenLoopback(&port);
    expect(fd >= 0, "an image server listens");
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkhistory") == HTS_BL_RESULT_OK, "open() for the history check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);

    if (s == nullptr || fd < 0) {
        expect(false, "the history session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return "";
    }

    // The image keeps the page loading until the test answers it.
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><img src=\"http://127.0.0.1:%d/img\">"
                      "<script>history.replaceState(null, '', '/after')</script>", port];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/land"]];
    std::string head;
    const int c = acceptRequest(fd, &head);
    __block bool loadingAtChange = false;
    const bool changed = pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        loadingAtChange = t != nullptr && t->view.loading;
        return t != nullptr && [t->view.URL.path isEqualToString:@"/after"];
    });
    expect(changed && loadingAtChange, "control: the script changes the URL while the page loads");
    const char *missing = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

    if (answerFirst) {
        navDone.clear();
        bk().trace = traceNavDone;
        answerAndClose(c, missing);
        expect(navEnded("http://wk.test/after"), "control: the page finishes loading");
        bk().trace = nullptr;
    } else {
        expect(findSession(sid) != nullptr && findSession(sid)->view.loading, "control: the page still loads at Done");
    }

    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the history session harvests");

    if (!answerFirst && c >= 0) {
        ::close(c);
    }

    ::close(fd);
    return r->finalUrl;
}

/// A history change made while the page still loads is the final URL, whether the load ends before Done or not.
void testHistoryWhileLoading()
{
    const std::string ended = finalAfterHistoryChange(true);
    expect(ended == "http://wk.test/after", ("a history change during a load is the final URL, got " + ended).c_str());
    const std::string loading = finalAfterHistoryChange(false);
    expect(loading == "http://wk.test/after",
           ("a history change in a page still loading at Done is the final URL, got " + loading).c_str());
}

/// Runs SCRIPT in session SID and waits for its answer.
void runScript(hts_browser_login_id sid, NSString *script)
{
    Session *s = findSession(sid);
    __block bool answered = false;
    [s->view evaluateJavaScript:script completionHandler:^(id, NSError *) {
        answered = true;
    }];
    expect(pumpUntil(waitMs, ^{
        return answered;
    }), ("control: the page runs " + std::string(script.UTF8String)).c_str());
}

/// A page that committed but still loads an image at Done is the final URL.
void testCommittedWhileLoading()
{
    int port = 0;
    const int fd = listenLoopback(&port);
    expect(fd >= 0, "an image server listens");
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkcommitted") == HTS_BL_RESULT_OK, "open() for the commit check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    int c = -1;

    if (s != nullptr && fd >= 0) {
        NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><img src=\"http://127.0.0.1:%d/img\">", port];
        [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/land"]];
        std::string head;
        c = acceptRequest(fd, &head);
        // WebKit asks for an image only once its page has committed.
        expect(head.rfind("GET /img ", 0) == 0, ("control: the committed page asks for its image, got " + head).c_str());
        // The image request can reach us before the app hears of the commit, but a script answer cannot.
        runScript(sid, @"1");
        expect(findSession(sid) != nullptr && findSession(sid)->view.loading, "control: the image still loads at Done");
    }

    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the commit session harvests");
    expect(r->finalUrl == "http://wk.test/land",
           ("a committed page still loading at Done is the final URL, got " + r->finalUrl).c_str());

    if (c >= 0) {
        ::close(c);
    }

    if (fd >= 0) {
        ::close(fd);
    }
}

/// Loads URL after a committed page, then returns the final URL Done reports.
std::string finalAfterFailure(const char *profile, NSString *url)
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, profile) == HTS_BL_RESULT_OK, "open() for a failed load");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);

    if (s == nullptr) {
        expect(false, "the failed-load session is open");
        return "";
    }

    [s->view loadHTMLString:@"<!DOCTYPE html><p>shown</p>" baseURL:[NSURL URLWithString:@"http://wk.test/shown"]];
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && !t->view.loading && [t->view.URL.path isEqualToString:@"/shown"];
    }), "the first page loads");
    navDone.clear();
    bk().trace = traceNavDone;
    [s->view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:url]]];
    expect(navEnded(url.UTF8String), ("control: the load of " + std::string(url.UTF8String) + " fails").c_str());
    bk().trace = nullptr;
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the failed-load session harvests");
    return r->finalUrl;
}

/// How many popup windows of session SID are on screen.
int shownPopups(hts_browser_login_id sid)
{
    Session *s = findSession(sid);
    int n = 0;

    for (HtsBlPopup *p in s != nullptr ? s->popups : @[]) {
        n += p.window.visible ? 1 : 0;
    }

    return n;
}

/// A popup to anything but a web page shows no window.
void testBadPopup()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkbadpopup") == HTS_BL_RESULT_OK, "open() for the bad popup check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    int port = 0;
    const int fd = listenLoopback(&port);

    if (s == nullptr || fd < 0) {
        expect(false, "the bad popup session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return;
    }

    // window.open and the target=_blank click both reach createWebView. The page title rides in the last popup's
    // query, so "ok" means none of the refused ones ran in this page.
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><title>ok</title>"
                      "<a id=l target=_blank href='data:text/html,<title>pwn</title>'>l</a><script>"
                      "window.open('data:text/html,<title>pwn</title>'); window.open(\"javascript:document.title='pwn'\");"
                      " window.open('about:blank'); document.getElementById('l').click(); setTimeout(function() {"
                      " window.open('http://127.0.0.1:%d/popped?' + document.title); }, 1000);</script>", port];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/bad"]];
    std::string head;
    int c = acceptRequest(fd, &head);
    expect(head.find("GET /popped?") != std::string::npos, "control: a web popup still loads after the refused ones");
    expect(head.find("GET /popped?ok ") != std::string::npos, "a javascript: popup runs nothing in the login page");
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"
                   "<script>window.open('/nested');</script>");
    c = acceptRequest(fd, &head);
    expect(head.find("GET /nested ") != std::string::npos, "a popup opens a popup of its own");
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    ::close(fd);
    pumpUntil(waitMs, ^{
        return shownPopups(sid) >= 2;
    });
    pumpUntil(500, ^{
        return false;
    });
    expect(shownPopups(sid) == 2, ("only the web popups show a window, got " + std::to_string(shownPopups(sid))).c_str());
    s = findSession(sid);
    NSMutableArray<NSWindow *> *wins = [NSMutableArray array];
    int hidden = 0;

    for (HtsBlPopup *p in s != nullptr ? s->popups : @[]) {
        [wins addObject:p.window];
        hidden += p.window.visible ? 0 : 1;
        NSURL *u = p.view.URL;
        const std::string got = std::string("a popup holds only a web or blank page, got ") + utf8(u.absoluteString);
        expect(!siteOf(u).empty() || blankUrl(u), got.c_str());
    }

    expect(hidden >= 1, "control: a refused popup exists but stays hidden");
    const std::string site = "http://127.0.0.1:" + std::to_string(port);
    expect(s != nullptr && std::find(s->sites.begin(), s->sites.end(), site) != s->sites.end(), "the popup's site is noted");
    closeRun(r, HTS_BL_CLOSE_DISCARD);

    for (NSWindow *w in wins) {
        expect(!w.visible, "no popup window outlives its session");
    }
}

/// A popup cannot later navigate away from web pages.
void testPopupStaysOnWeb()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkpopnav") == HTS_BL_RESULT_OK, "open() for the popup navigation check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    int port = 0;
    const int fd = listenLoopback(&port);

    if (s == nullptr || fd < 0) {
        expect(false, "the popup navigation session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return;
    }

    const std::string origin = "http://127.0.0.1:" + std::to_string(port);
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><script>window.open('%s/popnav');</script>", origin.c_str()];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/navopener"]];
    std::string head;
    int c = acceptRequest(fd, &head);
    expect(head.find("GET /popnav ") != std::string::npos, "control: the popup asks for its page");
    // The data: page would send the popup to /pwn, so /after comes first only if the data: page never loaded.
    const std::string page = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"
                             "<script>location = 'data:text/html,%3Cscript%3Elocation=%22" + origin + "/pwn%22%3C/script%3E';"
                             " setTimeout(function() { location = '/after'; }, 1500);</script>";
    answerAndClose(c, page.c_str());
    c = acceptRequest(fd, &head);
    expect(head.find("GET /after ") != std::string::npos, ("the popup stays on web pages, got " + head.substr(0, 40)).c_str());
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    ::close(fd);
    closeRun(r, HTS_BL_CLOSE_DISCARD);
    api()->forget("wkpopnav", HTS_BL_PROFILE_MEMORY, 0);
}

/// A popup that goes through a server redirect reports the redirecting site to on_page.
void testPopupRedirectSites()
{
    Run run;
    Run *r = &run;
    r->wantPages = true;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkpopredir") == HTS_BL_RESULT_OK, "open() for the popup redirect check");
    Session *s = findSession(r->sid);
    int hopPort = 0;
    int landPort = 0;
    const int hop = listenLoopback(&hopPort);
    const int land = listenLoopback(&landPort);

    if (s == nullptr || hop < 0 || land < 0) {
        expect(false, "the popup redirect session is open");

        for (int fd : {hop, land}) {
            if (fd >= 0) {
                ::close(fd);
            }
        }

        return;
    }

    const std::string hopSite = "http://127.0.0.1:" + std::to_string(hopPort);
    const std::string landSite = "http://127.0.0.1:" + std::to_string(landPort);
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><script>window.open('%s/hop');</script>", hopSite.c_str()];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/rediropener"]];
    std::string head;
    int c = acceptRequest(hop, &head);
    expect(head.find("GET /hop ") != std::string::npos, "control: the popup asks for the redirecting page");
    const std::string moved = "HTTP/1.1 302 Found\r\nLocation: " + landSite + "/land\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    answerAndClose(c, moved.c_str());
    c = acceptRequest(land, &head);
    expect(head.find("GET /land ") != std::string::npos, "control: the popup follows the redirect");
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    const bool landed = pumpUntil(waitMs, ^{
        Session *t = findSession(r->sid);
        return t != nullptr && std::find(t->sites.begin(), t->sites.end(), landSite) != t->sites.end();
    });
    expect(landed, "control: the popup's landing site is noted");
    ::close(hop);
    ::close(land);
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the popup redirect session harvests");
    const auto reported = [r](const std::string &site) {
        return std::find(r->pages.begin(), r->pages.end(), site) != r->pages.end();
    };
    expect(reported(landSite), "control: on_page gets the popup's landing site");
    expect(reported(hopSite), "on_page gets the site a popup was redirected from");
    api()->forget("wkpopredir", HTS_BL_PROFILE_MEMORY, 0);
}

enum class PopupStart { Direct, Blank };

/// A sign-in popup answers its opener through window.opener, then closes itself. Blank opens it blank first, as
/// msal-browser does.
void testPopupSignIn(PopupStart start)
{
    const bool blank = start == PopupStart::Blank;
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkpopsign") == HTS_BL_RESULT_OK, "open() for the popup sign-in check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    int port = 0;
    const int fd = listenLoopback(&port);

    if (s == nullptr || fd < 0) {
        expect(false, "the popup sign-in session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return;
    }

    NSString *auth = [NSString stringWithFormat:@"http://127.0.0.1:%d/auth", port];
    NSString *opens = blank ? [NSString stringWithFormat:@"var w = window.open('about:blank', 'auth', 'width=300,height=200');"
                               " setTimeout(function() { w.location = '%@'; }, 300);", auth]
                      : [NSString stringWithFormat:@"window.open('%@', 'auth', 'width=300,height=200');", auth];
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><script>window.addEventListener('message', function(e) {"
                      " location = 'http://127.0.0.1:%d/got?' + e.data; }); %@</script>", port, opens];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/signin"]];
    std::string head;
    int c = acceptRequest(fd, &head);
    expect(head.find("GET /auth ") != std::string::npos, blank ? "the blank popup goes to its sign-in page" : "the popup asks for its page");
    expect(pumpUntil(waitMs, ^{
        return shownPopups(sid) == 1;
    }), "control: the popup shows a window");
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n"
                   "<script>if (window.opener) { window.opener.postMessage('signed', '*'); } window.close();</script>");
    c = acceptRequest(fd, &head);
    expect(head.find("GET /got?signed ") != std::string::npos, ("the opener gets the popup's answer, got " + head.substr(0, 40)).c_str());
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    ::close(fd);
    const bool closed = pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && t->popups.count == 0;
    });
    expect(closed, "window.close() closes the popup");
    expect(r->ends == 0, "the popup's window.close() leaves the login open");
    closeRun(r, HTS_BL_CLOSE_DISCARD);
    api()->forget("wkpopsign", HTS_BL_PROFILE_MEMORY, 0);
}

/// Waits for the one dialog of session SID, and returns it, or nil.
HtsBlJsDialog *waitDialog(hts_browser_login_id sid)
{
    pumpUntil(waitMs, ^{
        Session *s = findSession(sid);
        return s != nullptr && s->dialogs.count == 1 && s->dialogs[0].sheet.visible;
    });
    Session *s = findSession(sid);
    return s != nullptr && s->dialogs.count == 1 ? s->dialogs[0] : nil;
}

/// Is any sheet still on screen?
bool sheetShown()
{
    for (NSWindow *w in NSApp.windows) {
        if (w.sheet && w.visible) {
            return true;
        }
    }

    return false;
}

/// Presses key CHARS (virtual key CODE) on dialog D's sheet, as the keyboard would.
void pressKey(HtsBlJsDialog *d, NSString *chars, unsigned short code)
{
    NSWindow *w = d.alert.window;
    NSEvent *e = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0
                              windowNumber:w.windowNumber context:nil characters:chars charactersIgnoringModifiers:chars
                                 isARepeat:NO keyCode:code];

    if (![w performKeyEquivalent:e]) {
        [w sendEvent:e];
    }
}

/// Each dialog is a sheet on the login window, and the page gets the answer clicked.
void testJsDialogs()
{
    NSBundle *appKit = [NSBundle bundleForClass:[NSAlert class]];
    expect(![[appKit localizedStringForKey:@"OK" value:@"-" table:@"Common"] isEqualToString:@"-"]
           && ![[appKit localizedStringForKey:@"Cancel" value:@"-" table:@"Common"] isEqualToString:@"-"],
           "AppKit's Common table has the OK and Cancel titles");
    Run run;
    Run *r = &run;
    r->texts.assign(HTS_BL_TEXT_CANCEL + 1, nullptr);
    r->texts[HTS_BL_TEXT_OK] = "Oui";
    r->texts[HTS_BL_TEXT_CANCEL] = "Non";
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkjsdialogs") == HTS_BL_RESULT_OK, "open() for the dialog check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    int port = 0;
    const int fd = listenLoopback(&port);

    if (s == nullptr || fd < 0) {
        expect(false, "the dialog session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return;
    }

    // The hidden popup's h is refused, q and c are cancelled, and join() writes the null of q as empty.
    NSString *html = [NSString stringWithFormat:@"<!DOCTYPE html><script>var h = window.open('').confirm('h');"
                      " var a = confirm('c1'); var b = prompt('p', 'x'); var q = prompt('q', 'y'); var c = confirm('c2');"
                      " alert('a'); location = 'http://127.0.0.1:%d/got?' + [h, a, b, q, c].join();</script>", port];
    [s->view loadHTMLString:html baseURL:[NSURL URLWithString:@"http://wk.test/dialogs"]];
    HtsBlJsDialog *d = waitDialog(sid);
    expect(d != nil && [d.alert.messageText isEqualToString:@"c1"], "confirm() shows its text, and a hidden popup's does not");
    expect(d != nil && s->window.attachedSheet == d.alert.window, "the dialog is a sheet on the login window");
    expect(d != nil && [d.alert.informativeText isEqualToString:@"http://wk.test"], "the dialog names the page's site");
    expect(d != nil && d.alert.buttons.count == 2 && [d.alert.buttons[1].keyEquivalent isEqualToString:@"\033"],
           "confirm() has a second button that Escape presses");
    expect(d != nil && d.alert.buttons.count == 2 && [d.alert.buttons[0].title isEqualToString:@"Oui"]
           && [d.alert.buttons[1].title isEqualToString:@"Non"], "the buttons take the host's OK and Cancel texts");
    std::printf("PROBE oui: ok=[%s] cancel=[%s] default=%d key=%d\n",
                [d.alert.buttons[0].keyEquivalent isEqualToString:@"\r"] ? "CR" : d.alert.buttons[0].keyEquivalent.UTF8String,
                [d.alert.buttons[1].keyEquivalent isEqualToString:@"\033"] ? "ESC" : d.alert.buttons[1].keyEquivalent.UTF8String,
                d.alert.window.defaultButtonCell == d.alert.buttons[0].cell, d.alert.window.keyWindow);
    HtsBlJsDialog *before = d;
    pressKey(d, @"\r", 36); // Return, so the page must get true
    pumpUntil(2000, ^{ return s->dialogs.firstObject != before; });
    std::printf("PROBE oui: return closed=%d\n", s->dialogs.firstObject != before);
    if (s->dialogs.firstObject == before) {
        pumpUntil(3000, ^{ return (bool) before.alert.window.keyWindow; });
        std::printf("PROBE oui: key after wait=%d sheet=%d\n", before.alert.window.keyWindow, before.alert.window.isSheet);
        pressKey(before, @"\r", 36);
        pumpUntil(2000, ^{ return s->dialogs.firstObject != before; });
        std::printf("PROBE oui: second return, no binding, closed=%d\n", s->dialogs.firstObject != before);
    }
    if (s->dialogs.firstObject == before) {
        before.alert.buttons[0].keyEquivalent = @"\r";
        pressKey(before, @"\r", 36);
        pumpUntil(2000, ^{ return s->dialogs.firstObject != before; });
        std::printf("PROBE oui: return after binding closed=%d\n", s->dialogs.firstObject != before);
    }
    std::fflush(stdout);
    expect(false, "the probe always fails, so ctest prints its output");
    d = waitDialog(sid);
    expect(d != nil && d.input != nil && [d.input.stringValue isEqualToString:@"x"], "prompt() shows its default text");
    expect(d != nil && d.alert.window.initialFirstResponder == d.input, "the prompt's field gets the focus");
    d.input.stringValue = @"typed";
    [d.alert.buttons[0] performClick:nil];
    d = waitDialog(sid);
    [d.alert.buttons[1] performClick:nil];
    d = waitDialog(sid);
    expect(d != nil && [d.alert.messageText isEqualToString:@"c2"], "the second confirm() shows");
    pressKey(d, @"\033", 53); // Escape, so the page must get false
    d = waitDialog(sid);
    expect(d != nil && d.alert.buttons.count == 1, "alert() has one button");
    [d.alert.buttons[0] performClick:nil];
    std::string head;
    const int c = acceptRequest(fd, &head);
    expect(head.find("GET /got?false,true,typed,,false ") != std::string::npos,
           ("the page gets each answer, got " + head.substr(0, 50)).c_str());
    answerAndClose(c, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    ::close(fd);
    closeRun(r, HTS_BL_CLOSE_DISCARD);
}

/// Runs SCRIPT in V's page until it returns true. Returns false on timeout.
bool pollPage(WKWebView *v, NSString *script)
{
    __block bool yes = false;
    __block bool asking = false;
    return pumpUntil(waitMs, ^{
        if (!yes && !asking) {
            asking = true;
            [v evaluateJavaScript:script completionHandler:^(id r, NSError *) {
                yes = [r isEqual:@YES];
                asking = false;
            }];
        }

        return yes;
    });
}

/// Clicks element ELEMENT of V's page once it loads.
void clickWhenLoaded(WKWebView *v, NSString *element)
{
    // WebKit runs this script as a user gesture, which a file input needs.
    NSString *script = [NSString stringWithFormat:@"var e = document.getElementById('%@'); if (e) { e.click(); } !!e", element];
    expect(pollPage(v, script), ("control: the page has " + std::string(element.UTF8String) + " to click").c_str());
}

/// A file input's chooser takes the input's options, and the page gets the files picked, or none on Cancel.
void testFileChooser()
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkfilechooser") == HTS_BL_RESULT_OK, "open() for the file chooser check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    NSURL *picked = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"wkpicked.txt"]];

    if (s == nullptr || ![@"x" writeToURL:picked atomically:YES encoding:NSUTF8StringEncoding error:nil]) {
        expect(false, "the file chooser session is open, with a file to pick");
        return;
    }

    [s->view loadHTMLString:@"<!DOCTYPE html><input type=file id=one><input type=file id=many multiple>"
                             "<input type=file id=dir webkitdirectory>"
                    baseURL:[NSURL URLWithString:@"http://wk.test/files"]];

    WkPanelCounter *counter = [[WkPanelCounter alloc] initWithTarget:s->view.UIDelegate];
    s->view.UIDelegate = (id<WKUIDelegate>) counter;

    for (NSString *input in @[@"one", @"many", @"dir"]) {
        const bool dir = [input isEqualToString:@"dir"];
        const int asked = counter.panels;
        clickWhenLoaded(s->view, input);
        HtsBlJsDialog *d = waitDialog(sid);
        expect(counter.panels == asked + 1,
               ("WebKit asks once for the chooser of " + std::string(input.UTF8String) + ", asked " +
                std::to_string(counter.panels - asked)).c_str());
        NSOpenPanel *panel = [d.sheet isKindOfClass:[NSOpenPanel class]] ? (NSOpenPanel *) d.sheet : nil;
        expect(panel != nil && s->window.attachedSheet == panel,
               ("the file chooser of " + std::string(input.UTF8String) + " is a sheet on the login window").c_str());
        expect(panel != nil && (dir || panel.allowsMultipleSelection == [input isEqualToString:@"many"]),
               "the chooser takes several files only for a multiple input");
        expect(panel != nil && panel.canChooseDirectories == dir && panel.canChooseFiles == !dir,
               "a folder input chooses folders only, and a file input files only");
        const bool pick = [input isEqualToString:@"one"];
        __block int calls = 0;
        __block BOOL said = !pick;

        if (d != nil) {
            void (^handler)(BOOL, NSString *) = d.handler;
            d.handler = ^(BOOL ok, NSString *text) {
                calls++;
                said = ok;
                handler(ok, text);
            };
            // The system chooser runs in another process, so the test cannot pick there.
            d.files = ^{
                return @[picked];
            };
        }

        [d.parent endSheet:d.sheet returnCode:pick ? NSModalResponseOK : NSModalResponseCancel];
        pumpUntil(waitMs, ^{
            return calls > 0 && s->dialogs.count == 0;
        });
        expect(calls == 1 && said == pick && s->dialogs.count == 0, "the chooser answers the page once");
        // WebKit opens no new chooser until the page has the last one's files.
        expect(!pick || pollPage(s->view, @"one.files.length == 1"), "the page gets the picked file");
    }

    __block NSString *got = nil;
    [s->view evaluateJavaScript:@"[one.files.length, one.files.length ? one.files[0].name : '', many.files.length].join()"
              completionHandler:^(id v, NSError *) {
                  got = [v isKindOfClass:[NSString class]] ? v : @"?";
              }];
    pumpUntil(waitMs, ^{
        return got != nil;
    });
    expect([got isEqualToString:@"1,wkpicked.txt,0"],
           ("the page gets the picked file, and none on Cancel, got " + std::string(got.UTF8String ?: "nil")).c_str());
    [NSFileManager.defaultManager removeItemAtURL:picked error:nil];
    s->view.UIDelegate = counter.target;
    closeRun(r, HTS_BL_CLOSE_DISCARD);
}

enum class DialogIn { Login, Popup, Queued, Chooser, PopupChooser };
enum class DialogEnd { Discard, Harvest, ClosePopup };

/// Ending a login or a popup during a dialog answers it no once, and takes its sheet away.
void testJsDialogEnds(DialogIn where, DialogEnd how)
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkjsdialogend") == HTS_BL_RESULT_OK, "open() for the dialog end check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);
    const bool popup = where == DialogIn::Popup || where == DialogIn::PopupChooser;
    int port = 0;
    const int fd = popup ? listenLoopback(&port) : -1;

    if (s == nullptr || (popup && fd < 0)) {
        expect(false, "the dialog end session is open");

        if (fd >= 0) {
            ::close(fd);
        }

        return;
    }

    NSString *page = popup
                     ? [NSString stringWithFormat:@"<!DOCTYPE html><script>window.open('http://127.0.0.1:%d/pop');</script>", port]
                     : where == DialogIn::Chooser ? @"<!DOCTYPE html><input type=file id=f>"
                     : @"<!DOCTYPE html><script>confirm('q'); confirm('q2');</script>";
    [s->view loadHTMLString:page baseURL:[NSURL URLWithString:@"http://wk.test/end"]];

    if (where == DialogIn::Chooser) {
        clickWhenLoaded(s->view, @"f");
    }

    if (popup) {
        std::string head;
        const int c = acceptRequest(fd, &head);
        answerAndClose(c, where == DialogIn::Popup
                       ? "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n<script>confirm('q');</script>"
                       : "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n<input type=file id=f>");
        ::close(fd);
    }

    if (where == DialogIn::PopupChooser) {
        pumpUntil(waitMs, ^{
            return s->popups.count == 1;
        });
        clickWhenLoaded(s->popups.firstObject.view, @"f");
    }

    HtsBlJsDialog *d = waitDialog(sid);
    expect(d != nil, "control: the page's dialog shows");
    if (d.alert != nil) {
        std::printf("PROBE english %d: ok=[%s] default=%d\n", (int) where,
                    [d.alert.buttons[0].keyEquivalent isEqualToString:@"\r"] ? "CR" : d.alert.buttons[0].keyEquivalent.UTF8String,
                    d.alert.window.defaultButtonCell == d.alert.buttons[0].cell);
        std::fflush(stdout);
    }
    const bool chooser = where == DialogIn::Chooser || where == DialogIn::PopupChooser;
    NSBundle *appKit = [NSBundle bundleForClass:[NSAlert class]];
    expect(chooser
           || (d.alert.buttons.count == 2
               && [d.alert.buttons[0].title isEqualToString:[appKit localizedStringForKey:@"OK" value:@"" table:@"Common"]]
               && [d.alert.buttons[1].title isEqualToString:[appKit localizedStringForKey:@"Cancel" value:@"" table:@"Common"]]),
           "with no host text, the buttons take AppKit's OK and Cancel");

    if (where == DialogIn::Queued && d != nil) {
        // The second dialog waits for the first sheet to leave, and the login ends meanwhile.
        [d.alert.buttons[0] performClick:nil];
        pumpUntil(waitMs, ^{
            Session *t = findSession(sid);
            return t != nullptr && t->dialogs.count == 1 && t->dialogs[0] != d;
        });
        d = s->dialogs.firstObject;
    }

    NSWindow *on = popup ? (s->popups.count == 1 ? s->popups[0].window : nil) : s->window;
    expect(d != nil && on != nil && d.parent == on, "the dialog is a sheet on the window of its page");
    __block int calls = 0;
    __block BOOL said = YES;
    __block bool finishing = true;

    // Count the answers, and note whether the login was already ending.
    if (d != nil) {
        void (^handler)(BOOL, NSString *) = d.handler;
        d.handler = ^(BOOL ok, NSString *text) {
            calls++;
            said = ok;
            Session *t = findSession(sid);
            finishing = t == nullptr || t->finishing;
            handler(ok, text);
        };
    }

    if (how == DialogEnd::ClosePopup) {
        HtsBlPopup *p = s->popups.firstObject;
        [p windowShouldClose:p.window];
        expect(r->ends == 0 && s->popups.count == 0, "closing the popup leaves the login open");
        expect(calls == 1 && !said, "closing the popup answers its dialog no");
        closeRun(r, HTS_BL_CLOSE_DISCARD);
    } else if (how == DialogEnd::Harvest) {
        expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the harvest ends the login");
        expect(!finishing, "the harvest answers the dialog before the login ends");
    } else {
        expect(closeRun(r, HTS_BL_CLOSE_DISCARD) == HTS_BL_RESULT_DISCARDED, "the discard ends the login");
    }

    expect(r->ends == 1, "the login ends once");
    expect(calls == 1 && !said, "the page gets one answer, no");
    expect(d != nil && d.sheet.sheetParent == nil, "the sheet leaves its window");
    pumpUntil(500, ^{
        return false;
    });
    expect(!sheetShown(), "no sheet stays on screen");
}

/// A refused connection reports its URL, but a scheme WebKit cannot show keeps the page on screen.
void testFailedLoadFinalUrl()
{
    int port = 0;
    const int fd = listenLoopback(&port);
    expect(fd >= 0, "a port to refuse is found");
    ::close(fd);
    NSString *refused = [NSString stringWithFormat:@"http://127.0.0.1:%d/gone", port];
    const std::string gone = finalAfterFailure("wkrefused", refused);
    expect(gone == refused.UTF8String, ("a refused load is the final URL, got " + gone).c_str());
    const std::string scheme = finalAfterFailure("wkscheme", @"htsnosuchscheme://cb");
    expect(scheme == "http://wk.test/shown", ("a scheme WebKit cannot show is not the final URL, got " + scheme).c_str());
}

/// Answers connection C with a page holding EXTRA, then closes it.
void answerPage(int c, const std::string &extra = "")
{
    const std::string body = "<html><body>ok" + extra + "</body></html>";
    // Without no-store, going back reads /a from the HTTP cache.
    const std::string answer = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nCache-Control: no-store\r\nContent-Length: "
                               + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    answerAndClose(c, answer.c_str());
}

/// Loads PATH from PORT in session SID, answers it with EXTRA in its page if ANSWER, and returns the connection
/// otherwise.
int loadFrom(hts_browser_login_id sid, int fd, int port, const char *path, bool answer, const std::string &extra = "")
{
    Session *s = findSession(sid);

    if (s == nullptr || fd < 0) {
        return -1;
    }

    NSString *url = [NSString stringWithFormat:@"http://127.0.0.1:%d%s", port, path];
    [s->view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:url]]];
    std::string head;
    const int c = acceptRequest(fd, &head);
    expect(head.rfind(std::string("GET ") + path + " ", 0) == 0, ("control: " + std::string(path) + " was requested").c_str());

    if (!answer) {
        return c;
    }

    answerPage(c, extra);
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && [t->committed.path isEqualToString:@(path)];
    }), ("control: " + std::string(path) + " commits").c_str());
    return -1;
}

/// Turns off the back-forward cache of S, so that going back or forward loads from the network.
void noBackForwardCache(Session *s)
{
    // WebKit keeps a page in that cache even while it still loads, and only a private setter turns it off.
    WKPreferences *prefs = s == nullptr ? nil : s->view.configuration.preferences;
    const SEL off = NSSelectorFromString(@"_setUsesPageCache:");
    expect([prefs respondsToSelector:off], "control: the back-forward cache can be turned off");

    if ([prefs respondsToSelector:off]) {
        reinterpret_cast<void (*)(id, SEL, BOOL)>(objc_msgSend)(prefs, off, NO);
    }
}

/// A pending load of a page already in the history is not the final URL.
void testPendingHistoryFinalUrl()
{
    int port = 0;
    const int fd = listenLoopback(&port);
    expect(fd >= 0, "a server for the pending history checks listens");
    const std::string urlA = "http://127.0.0.1:" + std::to_string(port) + "/a";
    const std::string urlB = "http://127.0.0.1:" + std::to_string(port) + "/b";
    std::string head;

    Run backRun;
    Run *r = &backRun;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkback") == HTS_BL_RESULT_OK, "open() for the pending back check");
    noBackForwardCache(findSession(r->sid));
    loadFrom(r->sid, fd, port, "/a", /*answer=*/true);
    loadFrom(r->sid, fd, port, "/b", /*answer=*/true);
    runScript(r->sid, @"history.back()");
    int pageConn = acceptRequest(fd, &head);
    expect(head.rfind("GET /a ", 0) == 0, ("control: going back fetches /a again, got " + head.substr(0, head.find('\r'))).c_str());
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the pending back session harvests");
    expect(r->finalUrl == urlB, ("a pending back is not the final URL, got " + r->finalUrl).c_str());
    ::close(pageConn);

    Run forwardRun;
    r = &forwardRun;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkforward") == HTS_BL_RESULT_OK, "open() for the pending forward check");
    noBackForwardCache(findSession(r->sid));
    loadFrom(r->sid, fd, port, "/a", /*answer=*/true);
    loadFrom(r->sid, fd, port, "/b", /*answer=*/true);
    const hts_browser_login_id forwardSid = r->sid;
    runScript(r->sid, @"history.back()");
    answerPage(acceptRequest(fd, &head));
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(forwardSid);
        return t != nullptr && [t->committed.path isEqualToString:@"/a"];
    }), "control: going back commits /a");
    runScript(r->sid, @"history.forward()");
    pageConn = acceptRequest(fd, &head);
    expect(head.rfind("GET /b ", 0) == 0, ("control: going forward fetches /b again, got " + head.substr(0, head.find('\r'))).c_str());
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the pending forward session harvests");
    expect(r->finalUrl == urlA, ("a pending forward is not the final URL, got " + r->finalUrl).c_str());
    ::close(pageConn);

    // Going back inside one document loads nothing, so it counts even while an image of the page still loads.
    int imagePort = 0;
    const int imageFd = listenLoopback(&imagePort);
    Run sameRun;
    r = &sameRun;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wksame") == HTS_BL_RESULT_OK, "open() for the same-document back check");
    loadFrom(r->sid, fd, port, "/a", /*answer=*/true, "<img src=\"http://127.0.0.1:" + std::to_string(imagePort) + "/img\">");
    const hts_browser_login_id sameSid = r->sid;
    const int imageConn = acceptRequest(imageFd, &head);
    expect(head.rfind("GET /img ", 0) == 0, "control: /a waits for its image");
    runScript(r->sid, @"history.pushState(null, '', '/a2')");
    runScript(r->sid, @"history.back()");
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sameSid);
        return t != nullptr && [t->view.URL.path isEqualToString:@"/a"] && t->view.loading;
    }), "control: going back shows /a while its image still loads");
    answerAndClose(imageConn, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sameSid);
        return t != nullptr && !t->view.loading;
    }), "control: /a ends loading");
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the same-document back session harvests");
    expect(r->finalUrl == urlA, ("a same-document back is the final URL, got " + r->finalUrl).c_str());
    ::close(imageFd);

    int refusedPort = 0;
    ::close(listenLoopback(&refusedPort));
    NSString *refused = [NSString stringWithFormat:@"http://127.0.0.1:%d/gone", refusedPort];
    Run revisitRun;
    r = &revisitRun;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkagain") == HTS_BL_RESULT_OK, "open() for the pending reload check");
    loadFrom(r->sid, fd, port, "/a", /*answer=*/true);
    Session *s = findSession(r->sid);

    if (s != nullptr) {
        navDone.clear();
        bk().trace = traceNavDone;
        [s->view loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:refused]]];
        expect(navEnded(refused.UTF8String), "control: the refused load fails");
        bk().trace = nullptr;
    }

    const int hangConn = loadFrom(r->sid, fd, port, "/hang", /*answer=*/false);
    pageConn = loadFrom(r->sid, fd, port, "/a", /*answer=*/false);
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the pending reload session harvests");
    expect(r->finalUrl == refused.UTF8String,
           ("a pending load of an earlier page is not the final URL, got " + r->finalUrl).c_str());

    for (const int k : {hangConn, pageConn, fd}) {
        if (k >= 0) {
            ::close(k);
        }
    }
}

/// Shows our TLS error page after a page, reloads it, directly or through reloadAll (CLEAR), then returns the
/// final URL Done reports.
std::string finalAfterErrorPage(bool clear)
{
    Run run;
    Run *r = &run;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wkerrorpage") == HTS_BL_RESULT_OK, "open() for the error page check");
    const hts_browser_login_id sid = r->sid;
    Session *s = findSession(sid);

    if (s == nullptr) {
        expect(false, "the error page session is open");
        return "";
    }

    WKNavigation *shown = [s->view loadHTMLString:@"<!DOCTYPE html><p>shown</p>"
                                          baseURL:[NSURL URLWithString:@"http://wk.test/shown"]];
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && !t->view.loading && [t->view.URL.path isEqualToString:@"/shown"];
    }), "the first page loads");
    NSURL *bad = [NSURL URLWithString:@"https://wk.test/bad"];
    NSError *e = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorServerCertificateUntrusted
                                 userInfo:@{NSURLErrorFailingURLErrorKey: bad}];
    navFailed(sid, shown, e);
    expect(pumpUntil(waitMs, ^{
        Session *t = findSession(sid);
        return t != nullptr && t->errorNav != nil && !t->view.loading
               && [t->view.URL.absoluteString isEqualToString:@"about:blank"];
    }), "control: the TLS error page shows");
    navDone.clear();
    bk().trace = traceNavDone;

    if ((s = findSession(sid)) != nullptr && clear) {
        s->address.stringValue = @"";
        reloadAll(s->profile);
    } else if (s != nullptr) {
        [s->view reload];
    }

    expect(navEnded("about:blank"), "control: the error page reloads");
    bk().trace = nullptr;
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the error page session harvests");
    return r->finalUrl;
}

/// Our error page and a blank page are never the final URL.
void testBlankFinalUrl()
{
    const std::string reloaded = finalAfterErrorPage(false);
    expect(reloaded == "https://wk.test/bad", ("a reloaded error page is not the final URL, got " + reloaded).c_str());
    const std::string cleared = finalAfterErrorPage(true);
    expect(cleared == "https://wk.test/bad",
           ("an error page Clear reloads is not the final URL, got " + cleared).c_str());

    Run run;
    Run *r = &run;
    navDone.clear();
    bk().trace = traceNavDone;
    expect(openRun(r, HTS_BL_PROFILE_MEMORY, "wknoaddress") == HTS_BL_RESULT_OK, "open() with no address");
    expect(navEnded("about:blank"), "control: the blank page loads");
    bk().trace = nullptr;
    expect(closeRun(r, HTS_BL_CLOSE_HARVEST) == HTS_BL_RESULT_DONE_HOST, "the session with no address harvests");
    expect(r->finalUrl.empty(), ("a request with no address reports an empty final URL, got " + r->finalUrl).c_str());
}

/// The second process of the KEEP check: reads the store the first one left. Returns 0 when the cookie is there.
int keepRead(const char *folder, const char *uuid)
{
    NSUUID *want = [[NSUUID alloc] initWithUUIDString:@(uuid)];
    bool seen = false;
    const auto onCookie = [](void *ctx, const hts_browser_login_cookie *c) -> int32_t {
        if (std::strcmp(c->name, "keepme") == 0) {
            *static_cast<bool *>(ctx) = true;
        }

        return 1;
    };
    const int32_t res = api()->cookies(folder, HTS_BL_PROFILE_KEEP, onCookie, &seen);
    const bool same = [readMap(folderOf(folder)).current isEqual:want];
    std::printf("keep-read: cookies() %d, same store %d, cookie seen %d\n", static_cast<int>(res), same, seen);
    return res == HTS_BL_RESULT_OK && same && seen ? 0 : 1;
}

/// Runs this program with ARGS. Returns its exit status, or -1.
int spawnSelf(const char *self, std::vector<const char *> args)
{
    args.insert(args.begin(), self);
    args.push_back(nullptr);
    pid_t pid = 0;
    int status = 0;

    if (posix_spawn(&pid, self, nullptr, nullptr, const_cast<char *const *>(args.data()), environ) != 0
            || waitpid(pid, &status, 0) != pid) {
        return -1;
    }

    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void testKeepAcrossProcesses(const char *self)
{
    NSString *k = homeFolder(@"wk-keep");
    // As in HTTraQt, one run logs in and quits, and a later run reads the cookie.
    expect(spawnSelf(self, {"--keep-write", k.UTF8String}) == 0, "a first process stores a KEEP cookie and exits");
    NSUUID *u = readMap(folderOf(k.UTF8String)).current;
    expect(u != nil && spawnSelf(self, {"--keep-read", k.UTF8String, u.UUIDString.UTF8String}) == 0,
           "a second process reads the KEEP cookie through the same map");
}

void testPre14()
{
    NSString *folder = homeFolder(@"wk-pre14");
    const char *f = folder.UTF8String;
    const auto noCookie = [](void *, const hts_browser_login_cookie *) -> int32_t {
        return 1;
    };
    // Control: on this macOS 14 or later, KEEP works, so the refusals below come from the switch.
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, f) == HTS_BL_RESULT_DISCARDED, "control: KEEP opens on macOS 14+");
    expect(api()->forget(f, HTS_BL_PROFILE_KEEP, 2000) == HTS_BL_RESULT_OK, "control: KEEP forget() on macOS 14+");
    bk().pre14 = true;
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, f) == HTS_BL_RESULT_UNSUPPORTED, "macOS 12/13: open(KEEP) answers UNSUPPORTED");
    expect(openAndDiscard(HTS_BL_PROFILE_FRESH, f) == HTS_BL_RESULT_UNSUPPORTED,
           "macOS 12/13: open(FRESH) answers UNSUPPORTED");
    expect(api()->cookies(f, HTS_BL_PROFILE_KEEP, noCookie, nullptr) == HTS_BL_RESULT_UNSUPPORTED,
           "macOS 12/13: cookies(KEEP) answers UNSUPPORTED");
    expect(api()->forget(f, HTS_BL_PROFILE_KEEP, 0) == HTS_BL_RESULT_UNSUPPORTED,
           "macOS 12/13: forget(KEEP) answers UNSUPPORTED");

    expect(openAndDiscard(HTS_BL_PROFILE_MEMORY, "pre14") == HTS_BL_RESULT_DISCARDED, "macOS 12/13: MEMORY still opens");
    expect(api()->forget("pre14", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "macOS 12/13: MEMORY forget()");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:folder], "macOS 12/13: the refusals wrote nothing");
    bk().pre14 = false;
}

} // namespace

int main(int argc, char **argv)
{
    // A write to a connection WebKit closed must fail the check, not kill the test.
    signal(SIGPIPE, SIG_IGN);

    @autoreleasepool {
        ensureApp();

        if (argc == 3 && std::strcmp(argv[1], "--keep-write") == 0) {
            exitInFinished = true;
            keepWithCookie(@(argv[2]), @"keepme");
            expect(false, "the writer exits inside on_finished");
            return exitCode();
        }

        if (argc == 4 && std::strcmp(argv[1], "--keep-read") == 0) {
            return keepRead(argv[2], argv[3]);
        }

        @autoreleasepool {
            testSameSite();
        }
        @autoreleasepool {
            testNoCommitFinalUrl();
        }
        @autoreleasepool {
            testHistoryWhileLoading();
            testCommittedWhileLoading();
        }
        @autoreleasepool {
            testFailedLoadFinalUrl();
        }
        @autoreleasepool {
            testBadPopup();
        }
        @autoreleasepool {
            testPopupStaysOnWeb();
        }
        @autoreleasepool {
            testPopupRedirectSites();
        }
        @autoreleasepool {
            testPopupSignIn(PopupStart::Direct);
        }
        @autoreleasepool {
            testPopupSignIn(PopupStart::Blank);
        }
        @autoreleasepool {
            testJsDialogs();
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Login, DialogEnd::Discard);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Login, DialogEnd::Harvest);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Queued, DialogEnd::Harvest);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Popup, DialogEnd::Harvest);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Popup, DialogEnd::ClosePopup);
        }
        @autoreleasepool {
            testFileChooser();
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Chooser, DialogEnd::Discard);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::Chooser, DialogEnd::Harvest);
        }
        @autoreleasepool {
            testJsDialogEnds(DialogIn::PopupChooser, DialogEnd::ClosePopup);
        }
        @autoreleasepool {
            testPendingHistoryFinalUrl();
        }
        @autoreleasepool {
            testBlankFinalUrl();
        }
        @autoreleasepool {
            testNilUuid();
        }
        @autoreleasepool {
            testUnknownCloseMode();
        }
        @autoreleasepool {
            testWindowClose();
        }
        @autoreleasepool {
            testClearOutlivesSession();
        }
        @autoreleasepool {
            testParentBlocked();
        }
        @autoreleasepool {
            testCopiedFolder();
        }
        @autoreleasepool {
            testForgetRemovesMap();
        }
        @autoreleasepool {
            testFreshSweep();
        }
        @autoreleasepool {
            testRenamedFolder();
        }
        @autoreleasepool {
            testForgetCachedStore();
        }
        @autoreleasepool {
            testForgetEvicted();
        }
        @autoreleasepool {
            testForgetDeferredKeepsEvicted();
        }
        @autoreleasepool {
            testForgetNested();
        }
        @autoreleasepool {
            testForgetNestedOpen();
        }
        @autoreleasepool {
            testForgetNestedOld();
        }
        @autoreleasepool {
            testForgetNestedCopiedMap();
        }
        @autoreleasepool {
            testForgetMemoryKeepsNested();
        }
        @autoreleasepool {
            testRetryBlocksNested();
        }
        @autoreleasepool {
            testForgetOwedNested();
        }
        @autoreleasepool {
            testForgetBlocksNestedOpen();
        }
        @autoreleasepool {
            testNestedForgetHoldsRetry();
        }
        @autoreleasepool {
            testForgetEvictedOpen();
        }
        @autoreleasepool {
            testForgetStorageInFinished();
        }
        @autoreleasepool {
            testStaleRetryKeepsNewMap();
        }
        @autoreleasepool {
            testOwedRetryWaitsForSession();
        }
        @autoreleasepool {
            testForgetOwedBusy();
        }
        @autoreleasepool {
            testProtectedForget();
        }
        @autoreleasepool {
            testTraceInLookup(Lookup::Open);
        }
        @autoreleasepool {
            testTraceInLookup(Lookup::Cookies);
        }
        @autoreleasepool {
            testTraceInLookup(Lookup::OwedOpen);
        }
        @autoreleasepool {
            testTraceInLookup(Lookup::OwedCookies);
        }
        @autoreleasepool {
            testFolderKey();
        }
        @autoreleasepool {
            testCrashFinalUrl();
        }
        @autoreleasepool {
            testKeepAcrossProcesses(argv[0]);
        }
        @autoreleasepool {
            testPre14();
        }
        return exitCode();
    }
}
