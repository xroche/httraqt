// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <httrack-library.h>
#include "acceptrows.h"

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
    // WinHTTrack writes these keys, so a profile reads the same in both.
    QStringList keys;
    for (const char *kind : acceptRows()) {
        keys << acceptProfileKey(kind);
    }
    expect(keys == QStringList({"AcceptDefault", "AcceptDocument", "AcceptIframe", "AcceptFrame", "AcceptImage", "AcceptStyle",
                                "AcceptScript", "AcceptFont", "AcceptAudio", "AcceptVideo", "AcceptObject", "AcceptEmbed"}), "profile keys");

    expect(acceptChoices(nullptr) == QStringList("*/*"), "the Default row offers only */*");
    expect(acceptPresetBrowsers(nullptr, hts_accept_preset("legacy", nullptr)).isEmpty(), "the Default row has no browser");

    for (const char *const *k = hts_accept_kinds(); *k != nullptr; k++) {
        QStringList c = acceptChoices(*k);
        expect(c.contains("*/*") && c.removeDuplicates() == 0, "*/* once, no duplicate");
        for (const char *b : {"chrome", "firefox", "legacy"}) {
            const char *v = hts_accept_preset(b, *k);
            if (v != nullptr && *v != '\0') {
                expect(c.contains(QString::fromLatin1(v)), "each preset is offered");
                expect(acceptPresetBrowsers(*k, QString::fromLatin1(v)).contains(b), "a preset is named");
            }
        }
    }

    const char *chrome = hts_accept_preset("chrome", "image");
    const char *firefox = hts_accept_preset("firefox", "image");
    expect(chrome != nullptr && firefox != nullptr && qstrcmp(chrome, firefox) != 0, "the image presets differ");
    expect(acceptPresetBrowsers("image", chrome) == QStringList("chrome"), "only Chrome sends its image value");
    expect(acceptPresetBrowsers("image", QString(chrome).chopped(1)).isEmpty() && acceptPresetBrowsers("image", QString(chrome) + "x").isEmpty(),
           "only the exact preset names a browser");
    expect(acceptChoices("image").mid(0, 2) == QStringList({chrome, firefox}), "Chrome first, then Firefox");

    return failures == 0 ? 0 : 1;
}
