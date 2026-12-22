// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QUrlQuery>
#include <httrack-library.h>
#include <htsglobal.h>
#include "engineinfo.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main()
{
    hts_init();

    expect(engineVersionText("3.52.0", "TLS, zlib") == "3.52.0 (TLS, zlib)", "version with features");
    expect(engineVersionText("3.49.2", "") == "3.49.2", "no empty parentheses");
    expect(engineVersionText("3.52.1", nullptr) == "3.52.1", "no features at all");

    expect(QUrlQuery(updateUrl("Francais")).queryItemValue("Language") == "Francais", "the language asked");
    const QUrl url = updateUrl("English");
    const QUrlQuery query(url);
    expect(url.host() == "www.httrack.com" && url.path() == "/update.php3", "the engine's update page");
    expect(query.queryItemValue("Version") == HTTRACK_VERSIONID, "the engine version");
    expect(query.queryItemValue("Language") == "English", "the catalog basename");
#ifdef Q_OS_WIN
    expect(query.queryItemValue("Platform") == "0", "Windows asks for Windows builds");
#else
    expect(query.queryItemValue("Platform") == "1", "elsewhere asks for the source release");
#endif

    expect(engineDefaults() == engineDefaults(), "one shared copy");

    if (failures == 0) {
        std::printf("engineinfo: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
