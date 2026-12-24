// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstring>
#include <QUrl>
#include <httrack-library.h>
#include "urllogin.h"

static int failures = 0;

static void fail(const QString &got, const char *why)
{
    std::printf("FAIL: \"%s\": %s\n", got.toUtf8().constData(), why);
    failures++;
}

static void expect(const QString &got, const char *want)
{
    if (got != QString::fromUtf8(want)) {
        std::printf("FAIL: got \"%s\", want \"%s\"\n", got.toUtf8().constData(), want);
        failures++;
    }
}

// The GUI keeps only addresses QUrl accepts, and the engine must read back the same credentials and host.
static void expectLogin(const char *login, const char *password, const char *address, const char *host, const char *want)
{
    const QString got = urlWithLogin(QString::fromUtf8(login), QString::fromUtf8(password), QString::fromUtf8(address));
    expect(got, want);

    const QUrl u(got);

    if (!u.isValid()) {
        fail(got, "QUrl rejects it");
    } else if (u.userName() != QString::fromUtf8(login) || u.password() != QString::fromUtf8(password)) {
        fail(got, "QUrl reads other credentials");
    }

    const QByteArray url = got.toUtf8();
    const char *const hostStart = jump_identification_const(url.constData());

    if (qstrcmp(hostStart, host) != 0) {
        fail(got, "the engine finds another host");
        return;
    }

    const char *const scheme = strstr(url.constData(), "://");
    const char *const userStart = scheme != NULL && scheme < hostStart ? scheme + 3 : url.constData();
    const QByteArray userInfo(userStart, static_cast<int>(hostStart - userStart - 1));
    char decoded[1024];

    if (QByteArray(unescape_http(decoded, sizeof(decoded), userInfo.constData())) != QByteArray(login) + ":" + password) {
        fail(got, "the engine decodes other credentials");
    }
}

int main()
{
    expect(urlWithLogin("", "", "www.example.com/"), "www.example.com/");
    expect(urlWithLogin("", "secret", "www.example.com/"), "www.example.com/");
    expectLogin("smith", "secret", "www.example.com/a/", "www.example.com/a/", "http://smith:secret@www.example.com/a/");
    expectLogin("smith", "secret", "http://www.example.com/", "www.example.com/", "http://smith:secret@www.example.com/");
    expectLogin("smith", "secret", "https://www.example.com/", "www.example.com/", "https://smith:secret@www.example.com/");
    expectLogin("smith", "secret", "HTTP://www.example.com/", "www.example.com/", "HTTP://smith:secret@www.example.com/");
    expectLogin("smith", "secret", "ftp://ftp.example.com/", "ftp.example.com/", "ftp://smith:secret@ftp.example.com/");
    expectLogin("smith", "secret", "www.example.com/?u=http://x", "www.example.com/?u=http://x",
                "http://smith:secret@www.example.com/?u=http://x");
    expectLogin("smith", "secret", " www.example.com/ ", "www.example.com/", "http://smith:secret@www.example.com/");
    expectLogin("john.doe", "pw", "www.example.com/", "www.example.com/", "http://john%2edoe:pw@www.example.com/");
    expectLogin("john_doe-1", "pw", "www.example.com/", "www.example.com/", "http://john%5fdoe%2d1:pw@www.example.com/");
    expectLogin("123", "pw", "www.example.com/", "www.example.com/", "http://123:pw@www.example.com/");
    expectLogin("a@b.com", "p:w@/x", "www.example.com/", "www.example.com/", "http://a%40b%2ecom:p%3aw%40%2fx@www.example.com/");
    expectLogin("smith", "", "www.example.com/", "www.example.com/", "http://smith:@www.example.com/");
    expectLogin("j\u00e9r", "%", "www.example.com/", "www.example.com/", "http://j%c3%a9r:%25@www.example.com/");

    if (failures == 0) {
        std::printf("urllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
