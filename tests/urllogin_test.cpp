// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "urllogin.h"

static int failures = 0;

static void expect(const QString &got, const char *want)
{
    if (got != QString::fromUtf8(want)) {
        std::printf("FAIL: got \"%s\", want \"%s\"\n", got.toUtf8().constData(), want);
        failures++;
    }
}

int main()
{
    expect(urlWithLogin("", "", "www.example.com/"), "www.example.com/");
    expect(urlWithLogin("smith", "secret", "www.example.com/a/"), "smith:secret@www.example.com/a/");
    expect(urlWithLogin("smith", "secret", "http://www.example.com/"), "http://smith:secret@www.example.com/");
    expect(urlWithLogin("smith", "secret", "https://www.example.com/"), "https://smith:secret@www.example.com/");
    expect(urlWithLogin("a@b.com", "p:w@/x", "www.example.com/"), "a%40b%2ecom:p%3aw%40%2fx@www.example.com/");
    expect(urlWithLogin("smith", "", "www.example.com/"), "smith:@www.example.com/");
    expect(urlWithLogin("j\u00e9r", "%", "www.example.com/"), "j%c3%a9r:%25@www.example.com/");

    if (failures == 0) {
        std::printf("urllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
