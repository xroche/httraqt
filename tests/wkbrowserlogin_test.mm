// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks of the WKWebView backend that httrack's conformance suite does not make. It compiles the backend's source in.
// Usage: wkbrowserlogin_test, or with --keep-write FOLDER or --keep-read FOLDER UUID for the two runs of the KEEP check.

#include "../sources/browserlogin-wk/wkbrowserlogin.mm"
// The directory-wide Qt definitions reach this target, which links no Qt.
#undef QT_CORE_LIB
#include "check.h"

#include <spawn.h>
#include <sys/wait.h>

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

namespace
{

const double waitMs = 20000;

struct Run {
    hts_browser_login_id sid = 0;
    bool opened = false;
    int ends = 0;
    int32_t result = HTS_BL_RESULT_NONE;
};

const hts_browser_login_api *api()
{
    return hts_browser_login_get(HTS_BROWSER_LOGIN_ABI);
}

void HTS_BL_CALL onOpened(void *ctx, hts_browser_login_id)
{
    static_cast<Run *>(ctx)->opened = true;
}

void HTS_BL_CALL onEnded(void *ctx, hts_browser_login_id, int32_t result)
{
    Run *r = static_cast<Run *>(ctx);
    r->ends++;
    r->result = result;
}

/// Opens a session and waits for its window. Returns open()'s result.
int32_t openRun(Run *r, int32_t mode, const char *profile, void *parent = nullptr)
{
    hts_browser_login_request q;
    std::memset(&q, 0, sizeof(q));
    q.size = sizeof(q);
    q.profile_mode = mode;
    q.profile = profile;
    q.parent = parent;
    q.ctx = r;
    q.on_open = onOpened;
    q.on_finished = onEnded;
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
    NSString *a = homeFolder(@"wk-copy-a");
    NSString *b = homeFolder(@"wk-copy-b");
    NSString *c = homeFolder(@"wk-copy-c");
    NSUUID *ua = keepWithCookie(a, @"copya");
    expect(ua != nil && storeExists(ua), "control: the original folder has a store on disk");
    expect([fm copyItemAtPath:a toPath:b error:nil] && [fm copyItemAtPath:a toPath:c error:nil], "copy the project folder");
    expect(readMap(folderOf(b.UTF8String)).current == nil, "a copied map gives the copy no store");
    expect(openAndDiscard(HTS_BL_PROFILE_KEEP, b.UTF8String) == HTS_BL_RESULT_DISCARDED, "open(KEEP) on the copy");
    NSUUID *ub = readMap(folderOf(b.UTF8String)).current;
    expect(ub != nil && ![ub isEqual:ua], "the copy gets a store of its own");
    expect(api()->forget(b.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the opened copy");
    expect(api()->forget(c.UTF8String, HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() the unopened copy");
    expect(![fm fileExistsAtPath:b] && ![fm fileExistsAtPath:c], "forget() deletes the copies");
    expect(storeExists(ua) && [readMap(folderOf(a.UTF8String)).current isEqual:ua], "forget() on a copy keeps the original's store");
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
    const int32_t refusals[] = {
        openAndDiscard(HTS_BL_PROFILE_KEEP, f),
        openAndDiscard(HTS_BL_PROFILE_FRESH, f),
        api()->cookies(f, HTS_BL_PROFILE_KEEP, noCookie, nullptr),
        api()->forget(f, HTS_BL_PROFILE_KEEP, 0),
    };

    for (const int32_t r : refusals) {
        expect(r == HTS_BL_RESULT_UNSUPPORTED, "macOS 12/13: KEEP and FRESH answer UNSUPPORTED");
    }

    expect(openAndDiscard(HTS_BL_PROFILE_MEMORY, "pre14") == HTS_BL_RESULT_DISCARDED, "macOS 12/13: MEMORY still opens");
    expect(api()->forget("pre14", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "macOS 12/13: MEMORY forget()");
    expect(![[NSFileManager defaultManager] fileExistsAtPath:folder], "macOS 12/13: the refusals wrote nothing");
    bk().pre14 = false;
}

} // namespace

int main(int argc, char **argv)
{
    @autoreleasepool {
        ensureApp();

        if (argc == 3 && std::strcmp(argv[1], "--keep-write") == 0) {
            keepWithCookie(@(argv[2]), @"keepme");
            // The session's end flushes the cookie, and the process then exits at once, as HTTraQt may.
            expect(pumpUntil(waitMs, ^{
                return bk().flushes == 0;
            }), "the KEEP session's end flushes its cookies");
            return exitCode();
        }

        if (argc == 4 && std::strcmp(argv[1], "--keep-read") == 0) {
            return keepRead(argv[2], argv[3]);
        }

        @autoreleasepool {
            testSameSite();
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
            testKeepAcrossProcesses(argv[0]);
        }
        @autoreleasepool {
            testPre14();
        }
        return exitCode();
    }
}
