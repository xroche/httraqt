// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Runs in its own process and opens no Qt socket, so only startEngineNetwork() can start Winsock.
#include <cstdio>
#include <QFile>
#include <QTemporaryDir>
#include <httrack-library.h>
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
    expect(startEngineNetwork(), "the engine network does not start");

    QTemporaryDir dir;
    const std::string out = dir.path().toStdString();
    const char *argv[] = {"winsock_test", "http://127.0.0.1:1/", "-O", out.c_str(), "-q", "-c1", "-R0", NULL};
    httrackp *opt = hts_create_opt();
    (void) hts_main2(7, (char **) argv, opt);
    hts_free_opt(opt);

    QFile log(dir.filePath("hts-log.txt"));
    expect(log.open(QIODevice::ReadOnly), "the mirror wrote no log");
    const QByteArray text = log.readAll();
    expect(text.contains("127.0.0.1"), "the log does not name the refused port");
    expect(!text.contains("Unable to create a socket"), "the engine could not create a socket");

    if (failures == 0) {
        std::printf("PASS\n");
    }

    hts_uninit();
    return failures == 0 ? 0 : 1;
}
