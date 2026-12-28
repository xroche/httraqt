// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include <QList>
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
        {"u:50%off@h", "u", "50%off", "h"},
        {"u:%E9@h", "u", "%E9", "h"},
        {"u:%4g@h", "u", "%4g", "h"},
        {"%C3%A9:%c3%a9%41@h", "\u00e9", "\u00e9A", "h"},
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
    expect(joinProxy({"-u", "\u00e9", "h"}) == "-u:%C3%A9@h", "UTF-8 is encoded");
    for (const char *proxy : {"u:50%off@h", "u:%E9@h", "u@h", ":p@h", "a@b@h"}) {
        expect(editedProxy(proxy, splitProxy(proxy)) == proxy, QString("unedited ") + proxy);
    }
    ProxyParts edited = splitProxy("u:50%off@h");
    edited.pass = "60%";
    expect(editedProxy("u:50%off@h", edited) == "u:60%25@h", "edited " + editedProxy("u:50%off@h", edited));
    for (const auto &e : QList<QPair<ProxyParts, QString> >({{{"u", "%E9%41", "h2"}, "u:%E9%41@h2"},
        {{"v", "%E9%41", "h"}, "v:%E9%41@h"}, {{"u", "q", "h"}, "u:q@h"}, {{"u", "%E9%41", ""}, ""}})) {
        expect(editedProxy("u:%E9%41@h", e.first) == e.second, "unedited fields keep their bytes " + e.second);
    }
    expect(editedProxy("%E9:p@h", {"%E9", "q", "h"}) == "%E9:q@h", "an unedited login keeps its bytes");
    ProxyParts trimmed = splitProxy("u:p@h ");
    trimmed.host = trimmed.host.trimmed(); // as the dialog saves it
    expect(editedProxy("u:p@h ", trimmed) == "u:p@h ", "a trimmed host is not an edit");
    expect(joinProxy({"u", "p", " "}) == " " && joinProxy({"u", "p", "socks5://"}) == "socks5://", "no host, no login");
    const QString odd = joinProxy({"a:b@c", "p w\"://x%", "h"});
    expect(odd == "a%3Ab%40c:p%20w%22%3A%2F%2Fx%25@h", "encoded " + odd);
    const ProxyParts back = splitProxy(odd);
    expect(back.login == "a:b@c" && back.pass == "p w\"://x%" && back.host == "h", "decoded " + odd);

    expect(proxyScheme(0).isEmpty() && proxyScheme(1) == "socks5://" && proxyScheme(2) == "connect://"
           && proxyScheme(3).isEmpty() && proxyScheme(-1).isEmpty(), "schemes");

    const struct {
        const char *address, *host;
        int port;
    } hostPorts[] = {
        {"proxy.lan:3128", "proxy.lan", 3128},
        {"proxy.lan", "proxy.lan", -1},
        {"proxy.lan:", "proxy.lan", -1},
        {"proxy.lan:0", "proxy.lan", -1},
        {"proxy.lan:65536", "proxy.lan", -1},
        {"proxy.lan:99999", "proxy.lan", -1},
        {"proxy.lan:abc", "proxy.lan:abc", -1},
        {"proxy.lan:65535", "proxy.lan", 65535},
        {"proxy.lan:80x", "proxy.lan:80x", -1},
        {"http://proxy.lan:3128/", "http://proxy.lan", 3128},
        {"http://proxy.lan/", "http://proxy.lan", -1},
        {"proxy.lan:3128/x", "proxy.lan", 3128},
        {"u/x@proxy.lan:8080/", "u/x@proxy.lan", 8080},
        {"[::1]:0", "[::1]", -1},
        {"socks5://proxy.lan:1080", "socks5://proxy.lan", 1080},
        {"socks5://proxy.lan", "socks5://proxy.lan", -1},
        {"[::1]:8080", "[::1]", 8080},
        {"fe80::1", "fe80::1", -1},
        {"fe80::1:8080", "fe80::1:8080", -1},
        {"u@proxy.lan:8080", "u@proxy.lan", 8080},
        {"user:secret", "user:secret", -1},
        {"localhost:8080", "localhost", 8080},
        {"proxy.lan:abc/x", "proxy.lan:abc/x", -1},
        {"user:pa/ss", "user:pa/ss", -1},
        {"proxy.lan:0080", "proxy.lan", 80},
        {"proxy.lan:000080", "proxy.lan", -1},
        {"user:p/w@proxy.lan:3128", "user:p/w@proxy.lan", 3128},
        {"http://u:p@proxy.lan:3128/", "http://u:p@proxy.lan", 3128},
        {"u:p@[::1]:8080", "u:p@[::1]", 8080},
        {"u:p@proxy.lan", "u:p@proxy.lan", -1},
        {"a:b@c/d@proxy.lan:9", "a:b@c/d@proxy.lan", 9},
    };

    for (const auto &c : hostPorts) {
        const HostPort hp = splitHostPort(c.address);
        expect(hp.host == c.host && hp.port == c.port, QString("splitHostPort(%1) gives %2 and %3, not %4 and %5").arg(c.address, c.host).arg(c.port).arg(hp.host).arg(hp.port));
    }

    const struct {
        const char *address;
        int type;
        const char *result;
    } schemes[] = {
        {"socks5://h", 0, "socks5://h"}, {"socks5://h", 1, "h"}, {"socks5://h", 2, "socks5://h"},
        {"CONNECT://h", 2, "h"}, {"socks5h://h", 1, "socks5h://h"}, {"h", 1, "h"},
    };

    for (const auto &c : schemes) {
        expect(withoutTypeScheme(c.address, c.type) == c.result, QString("withoutTypeScheme(%1, %2) is %3").arg(c.address).arg(c.type).arg(withoutTypeScheme(c.address, c.type)));
    }

    const QList<QPair<const char *, int> > defaults = {{"", 8080}, {"proxy.lan", 8080}, {"connect://proxy.lan", 8080}, {"http://proxy.lan", 8080},
        {"socks5://proxy.lan", 1080}, {"SOCKS5H://proxy.lan", 1080}, {" socks5:proxy.lan", 1080}, {"socks4://proxy.lan", 8080}, {"proxy.socks5.lan", 8080}, {"socks5.proxy.lan", 8080}
    };

    for (const auto &d : defaults) {
        expect(defaultProxyPort(d.first) == d.second, QString("defaultProxyPort(%1) is %2").arg(d.first).arg(d.second));
    }

    return failures != 0;
}
