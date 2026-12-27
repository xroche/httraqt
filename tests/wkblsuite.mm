// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Runs httrack's browser-login conformance suite on the WKWebView backend. WebKit needs the AppKit event loop, which
// blsuite_main.c does not run.
// Usage: wkblsuite --ready FILE --scratch DIR --backend LIB

#import <AppKit/AppKit.h>

#include "blsuite.h"

#include <cstdio>
#include <cstring>
#include <dlfcn.h>

static int pumpLoop(void *ctx, blsuite_pred_fn done, void *arg, uint32_t timeoutMs)
{
    (void) ctx;
    const CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + timeoutMs / 1000.0;
    int r;

    while (!(r = done(arg)) && CFAbsoluteTimeGetCurrent() < end) {
        @autoreleasepool {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate dateWithTimeIntervalSinceNow:0.002]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES];

            if (e != nil) {
                [NSApp sendEvent:e];
            }
        }
    }

    return r;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        blsuite_options o;
        std::memset(&o, 0, sizeof(o));
        o.engine = "wkwebview";
        const char *backend = nullptr;

        for (int i = 1; i + 1 < argc; i += 2) {
            if (std::strcmp(argv[i], "--ready") == 0) {
                o.ready_file = argv[i + 1];
            } else if (std::strcmp(argv[i], "--scratch") == 0) {
                o.scratch = argv[i + 1];
            } else if (std::strcmp(argv[i], "--backend") == 0) {
                backend = argv[i + 1];
            }
        }

        if (o.ready_file == nullptr || o.scratch == nullptr || backend == nullptr) {
            std::fprintf(stderr, "usage: wkblsuite --ready FILE --scratch DIR --backend LIB\n");
            return 2;
        }

        // The backend runs inside a GUI app, so the suite gets one too.
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];

        void *lib = dlopen(backend, RTLD_NOW | RTLD_LOCAL);
        *(void **) &o.get = lib != nullptr ? dlsym(lib, HTS_BROWSER_LOGIN_ENTRY) : nullptr;
        *(void **) &o.get_test = lib != nullptr ? dlsym(lib, HTS_BROWSER_LOGIN_TEST_ENTRY) : nullptr;

        if (o.get == nullptr || o.get_test == nullptr) {
            std::fprintf(stderr, "wkblsuite: %s: %s\n", backend, lib == nullptr ? dlerror() : "no entry points");
            return 2;
        }

        const int r =
            blsuite_run(o.get(HTS_BROWSER_LOGIN_ABI), o.get_test(HTS_BROWSER_LOGIN_ABI), pumpLoop, nullptr, &o);
        return r < 0 ? 2 : r > 0 ? 1 : 0;
    }
}
