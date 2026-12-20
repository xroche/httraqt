// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "relogin.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void expectEq(const QString &got, const char *want, const char *what)
{
    if (got != QString::fromUtf8(want)) {
        std::printf("FAIL: %s: got \"%s\", want \"%s\"\n", what, got.toUtf8().constData(), want);
        failures++;
    }
}

int main()
{
    // A host with no bundle never pauses, whatever the engine guessed.
    expect(!reloginWanted(false, true, true, true), "no bundle, no re-login");
    expect(!reloginWanted(true, false, false, false), "a plain redirect is no login wall");
    expect(reloginWanted(true, true, false, false), "a hit of the login page");
    expect(reloginWanted(true, false, true, false), "a guessed login page");
    expect(reloginWanted(true, false, false, true), "a bot challenge");

    expectEq(reloginOpenUrl("example.com/a/b.html", "../login?next=%2Fa", false).toString(),
             "http://example.com/login?next=%2Fa", "relative location against a scheme-less http URL");
    expectEq(reloginOpenUrl("https://example.com/a", "https://sso.example.org/auth", false).toString(),
             "https://sso.example.org/auth", "absolute location");
    expectEq(reloginOpenUrl("https://example.com/a", "/login", true).toString(),
             "https://example.com/a", "a bot challenge opens the URL asked");
    expectEq(reloginOpenUrl("https://example.com/a", "", false).toString(),
             "https://example.com/a", "no location opens the URL asked");

    const QString urls = "https://other.org/\n  https://example.com/home?x=1#httrack-bundle=example.com\t"
                         "https://example.net/#httrack-bundle=example.net";
    expectEq(reloginStartAddress(urls, "example.com"), "https://example.com/home?x=1", "address of a bundle");
    expectEq(reloginStartAddress(urls, "example.net"), "https://example.net/", "last address");
    expectEq(reloginStartAddress(urls, "ample.com"), "", "a name that only ends another one");
    expectEq(reloginStartAddress(urls, "other.org"), "", "an address with no suffix");
    expectEq(reloginStartAddress(urls, ""), "", "an empty name");
    expectEq(reloginStartAddress("#httrack-bundle=example.com", "example.com"), "", "a suffix with no address");

    ReloginGate gate;
    expect(gate.claim("example.com"), "first claim");
    expect(!gate.claim("example.com"), "second claim of the same bundle");
    expect(gate.claim("example.net"), "another bundle");
    gate.reset();
    expect(gate.claim("example.com"), "a new crawl");

    if (failures == 0) {
        std::printf("relogin: all passed\n");
    }

    return failures == 0 ? 0 : 1;
}
