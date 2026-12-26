// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the macOS 12 and 13 branch of the WKWebView backend: KEEP and FRESH are refused, MEMORY works.
// Usage: wkpre14check TESTLIB FOLDER

#import <AppKit/AppKit.h>

#include "htsbrowserlogin.h"

#include <cstdio>
#include <cstring>
#include <dlfcn.h>

// The answer the backend gives, from the same header it was built with.
#ifdef HTS_BL_RESULT_UNSUPPORTED
static const int32_t refused = HTS_BL_RESULT_UNSUPPORTED;
#else
static const int32_t refused = HTS_BL_RESULT_BAD_REQUEST;
#endif

static int failures = 0;
static int32_t finished = HTS_BL_RESULT_NONE;

static void check(bool ok, const char *what, int32_t got)
{
    std::printf("%s: %s (got %d)\n", ok ? "PASS" : "FAIL", what, static_cast<int>(got));
    failures += ok ? 0 : 1;
}

static void HTS_BL_CALL onFinished(void *, hts_browser_login_id, int32_t result)
{
    finished = result;
}

static void pump(double seconds)
{
    const CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + seconds;

    while (finished == HTS_BL_RESULT_NONE && CFAbsoluteTimeGetCurrent() < end) {
        @autoreleasepool {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES];

            if (e != nil) {
                [NSApp sendEvent:e];
            }
        }
    }
}

/// Opens a session and discards it. Returns open()'s result, or the end result of the session.
static int32_t session(const hts_browser_login_api *api, int32_t mode, const char *profile)
{
    hts_browser_login_request r;
    std::memset(&r, 0, sizeof(r));
    r.size = sizeof(r);
    r.profile_mode = mode;
    r.profile = profile;
    r.on_finished = onFinished;
    int32_t result = HTS_BL_RESULT_NONE;
    finished = HTS_BL_RESULT_NONE;
    const hts_browser_login_id id = api->open(&r, &result);

    if (id == 0) {
        return result;
    }

    api->close(id, HTS_BL_CLOSE_DISCARD);
    pump(20);
    return finished;
}

static int32_t HTS_BL_CALL noCookie(void *, const hts_browser_login_cookie *)
{
    return 1;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 3) {
            std::fprintf(stderr, "usage: wkpre14check TESTLIB FOLDER\n");
            return 2;
        }

        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
        hts_browser_login_get_fn get = nullptr;
        void (*pre14)(int32_t) = nullptr;
        *(void **) &get = lib != nullptr ? dlsym(lib, HTS_BROWSER_LOGIN_ENTRY) : nullptr;
        *(void **) &pre14 = lib != nullptr ? dlsym(lib, "hts_browser_login_wk_test_pre14") : nullptr;
        const hts_browser_login_api *api = get != nullptr ? get(HTS_BROWSER_LOGIN_ABI) : nullptr;

        if (api == nullptr || pre14 == nullptr) {
            std::fprintf(stderr, "wkpre14check: %s has no test switch\n", argv[1]);
            return 2;
        }

        const char *folder = argv[2];
        // Control: on this macOS 14 or later, KEEP works, so the refusals below come from the switch.
        int32_t r = session(api, HTS_BL_PROFILE_KEEP, folder);
        check(r == HTS_BL_RESULT_DISCARDED, "KEEP opens on macOS 14+", r);
        r = api->forget(folder, HTS_BL_PROFILE_KEEP, 2000);
        check(r == HTS_BL_RESULT_OK, "KEEP forget() on macOS 14+", r);

        pre14(1);
        r = session(api, HTS_BL_PROFILE_KEEP, folder);
        check(r == refused, "macOS 12/13: open(KEEP) is refused", r);
        r = session(api, HTS_BL_PROFILE_FRESH, folder);
        check(r == refused, "macOS 12/13: open(FRESH) is refused", r);
        r = api->cookies(folder, HTS_BL_PROFILE_KEEP, noCookie, nullptr);
        check(r == refused, "macOS 12/13: cookies(KEEP) is refused", r);
        r = api->forget(folder, HTS_BL_PROFILE_KEEP, 0);
        check(r == refused, "macOS 12/13: forget(KEEP) is refused", r);
        r = session(api, HTS_BL_PROFILE_MEMORY, "pre14");
        check(r == HTS_BL_RESULT_DISCARDED, "macOS 12/13: MEMORY still opens", r);
        r = api->forget("pre14", HTS_BL_PROFILE_MEMORY, 0);
        check(r == HTS_BL_RESULT_OK, "macOS 12/13: MEMORY forget()", r);
        check([[NSFileManager defaultManager] fileExistsAtPath:@(folder)] == NO, "the refusals wrote nothing", 0);
        pre14(0);
        return failures == 0 ? 0 : 1;
    }
}
