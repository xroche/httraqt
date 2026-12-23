// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include "systemproxy.h"

static int failures = 0;

static void expect(const SystemProxy &got, const char *proxy, const char *port, const char *what)
{
    if (got.proxy != proxy || got.port != port) {
        std::printf("FAIL: %s: got \"%s\" port \"%s\"\n", what, qPrintable(got.proxy), qPrintable(got.port));
        failures++;
    }
}

int main()
{
    expect(internetSettingsProxy(true, "proxy.lan:3128"), "proxy.lan", "3128", "one proxy for all protocols");
    expect(internetSettingsProxy(false, "proxy.lan:3128"), "", "", "ProxyEnable=0 offers nothing");
    expect(internetSettingsProxy(true, "https=s:443;http=h:8080;ftp=f:21"), "h", "8080", "the http= entry");
    expect(internetSettingsProxy(true, "HTTP=http://h:80"), "h", "80", "a scheme in the http= entry");
    expect(internetSettingsProxy(true, "https=s:443; http=h:80"), "h", "80", "spaces between entries");
    expect(internetSettingsProxy(true, "https=s:443"), "", "", "no http= entry");
    expect(internetSettingsProxy(true, "proxy.lan"), "proxy.lan", "", "no port");
    expect(internetSettingsProxy(true, "[::1]:3128"), "[::1]", "3128", "an IPv6 host");
    expect(internetSettingsProxy(true, "[::1]"), "[::1]", "", "an IPv6 host without a port");
    expect(internetSettingsProxy(true, ""), "", "", "no ProxyServer");

    expect(environmentProxy("http://proxy.lan:3128/"), "proxy.lan", "3128", "http_proxy");
    expect(environmentProxy("proxy.lan:3128"), "proxy.lan", "3128", "no scheme");
    expect(environmentProxy("http://u:p%40x@proxy.lan:8080"), "u:p%40x@proxy.lan", "8080", "the login stays encoded");
    expect(environmentProxy("http://u:p@proxy.lan"), "u:p@proxy.lan", "", "a password but no port");
    expect(environmentProxy("http://h:80/x?y"), "h", "80", "a path");
    expect(environmentProxy("http://h:80?x"), "h", "80", "a query");
    expect(environmentProxy("http://u:a/b@h:80"), "u:a/b@h", "80", "a '/' in the password");
    expect(environmentProxy("http://u:a:b@h:80"), "u:a:b@h", "80", "a ':' in the password");
    expect(environmentProxy("socks5://proxy.lan:1080"), "", "", "another scheme");
    expect(environmentProxy(""), "", "", "unset");

    if (failures == 0) {
        std::printf("systemproxy: all checks passed\n");
    }

    return failures != 0;
}
