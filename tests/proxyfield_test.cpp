// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include "proxyfield.h"

static int failures = 0;

static void expect(bool ok, const QString &what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", qPrintable(what));
        failures++;
    }
}

int main()
{
    const struct {
        const char *proxy, *login, *pass, *host;
    } cases[] = {
        {"", "", "", ""},
        {"proxy.example", "", "", "proxy.example"},
        {"u@h", "u", "", "h"},
        {"u:p@h", "u", "p", "h"},
        {"u:p:q w@h", "u", "p:q w", "h"},
        {"u:p@x@h", "u", "p@x", "h"},
        {"u%3Ax:p%25%40@h", "u:x", "p%@", "h"},
        {"socks5://u:p@h", "u", "p", "socks5://h"},
        {"u:a://b@h", "u", "a://b", "h"},
        {"socks5://h", "", "", "socks5://h"},
        {":p@h", "", "p", "h"},
        {"@h", "", "", "h"},
    };
    for (const auto &c : cases) {
        const ProxyParts p = splitProxy(c.proxy);
        expect(p.login == c.login && p.pass == c.pass && p.host == c.host,
               QString("split %1: [%2] [%3] [%4]").arg(c.proxy, p.login, p.pass, p.host));
    }

    for (const char *proxy : {"h", "u:@h", "u:p@h", "u%3Ax:p%25%40@h", "socks5://u:p@h", "connect://h"}) {
        expect(joinProxy(splitProxy(proxy)) == proxy, QString("round trip ") + proxy);
    }
    expect(joinProxy({"", "p", "h"}) == "h", "a blank login drops the password");
    expect(joinProxy({"u", "", "h"}) == "u:@h", "a login with no password");
    expect(joinProxy({"u", "p", " "}) == " " && joinProxy({"u", "p", "socks5://"}) == "socks5://", "no host, no login");
    const QString odd = joinProxy({"a:b@c", "p w\"://x%", "h"});
    expect(odd == "a%3Ab%40c:p%20w%22%3A%2F%2Fx%25@h", "encoded " + odd);
    const ProxyParts back = splitProxy(odd);
    expect(back.login == "a:b@c" && back.pass == "p w\"://x%" && back.host == "h", "decoded " + odd);

    expect(proxyScheme(0).isEmpty() && proxyScheme(1) == "socks5://" && proxyScheme(2) == "connect://"
           && proxyScheme(3).isEmpty() && proxyScheme(-1).isEmpty(), "schemes");

    return failures != 0;
}
