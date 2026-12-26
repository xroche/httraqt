// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Runs httrack's browser-login conformance suite on the WKWebView backend, with an AppKit loop that blsuite_main.c
// lacks (TODO: drop once xroche/httrack#2954 pumps it).
// Usage: wkblsuite --ready FILE --scratch DIR --backend LIB

#import <AppKit/AppKit.h>

#include "blsuite.h"

#include <cstdio>
#include <cstring>
#include <dlfcn.h>

// The suite's trace callback, wrapped so every event also reaches the log.
static hts_browser_login_test_api traced;
static hts_browser_login_trace_fn suiteTrace = nullptr;
static int32_t (HTS_BL_CALL *backendConfigure)(const hts_browser_login_test_config *) = nullptr;

static void HTS_BL_CALL logTrace(void *ctx, hts_browser_login_id id, int32_t event, const char *url, int32_t status,
                                 const char *detail)
{
    std::fprintf(stderr, "trace %llu event %d status %d url %s detail %s\n", static_cast<unsigned long long>(id),
                 static_cast<int>(event), static_cast<int>(status), url != nullptr ? url : "-",
                 detail != nullptr ? detail : "-");

    if (suiteTrace != nullptr) {
        suiteTrace(ctx, id, event, url, status, detail);
    }
}

static int32_t HTS_BL_CALL configureTraced(const hts_browser_login_test_config *config)
{
    if (config == nullptr) {
        return backendConfigure(config);
    }

    hts_browser_login_test_config c = *config;
    suiteTrace = c.on_trace;
    c.on_trace = logTrace;
    return backendConfigure(&c);
}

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

        const hts_browser_login_test_api *tapi = o.get_test(HTS_BROWSER_LOGIN_ABI);

        if (tapi != nullptr) {
            traced = *tapi;
            backendConfigure = tapi->configure;
            traced.configure = configureTraced;
            tapi = &traced;
        }

        const int r = blsuite_run(o.get(HTS_BROWSER_LOGIN_ABI), tapi, pumpLoop, nullptr, &o);
        return r < 0 ? 2 : r > 0 ? 1 : 0;
    }
}
