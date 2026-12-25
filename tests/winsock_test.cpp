// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A mirror started from the wizard can open a socket. The test opens no Qt socket, so only the GUI can start Winsock.

#ifdef _WIN32
#include <winsock2.h>
#endif
#include <cstdio>
#include <QApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include "wizardtest.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Runs a mirror of @p url through the wizard until the end page shows.
void mirror(const QString &base, const QString &url)
{
    wizard::sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] {
        wizard::fillWizard(url, base, "winsock", [](wizard::Page) {});

        if (wizard::step == wizard::MirrorStarted && wizard::app->currentTab == wizard::Final) {
            qApp->exit();
        }
    });
    timer.start(50);
    qApp->exec();
}

#ifdef _WIN32
// Is Winsock still unstarted in this process?
bool winsockUnstarted()
{
    const SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    if (s != INVALID_SOCKET) {
        closesocket(s);
        return false;
    }

    return WSAGetLastError() == WSANOTINITIALISED;
}
#endif
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;

    HTTraQt app(0, Qt::Window);
    app.show();
    wizard::app = &app;
#ifdef _WIN32
    expect(winsockUnstarted(), "Winsock was started before the mirror, so this test cannot see the GUI start it");
#endif
    mirror(tmp.path(), "http://127.0.0.1:1/"); // nothing listens on port 1

    QFile log(tmp.path() + "/winsock/hts-log.txt");
    expect(log.open(QIODevice::ReadOnly), "the mirror wrote no log");
    const QByteArray text = log.readAll();
    // the engine words a refusal seen at once (connect error: reason) and one seen later (Connect Error)
    expect(text.contains("\"Connect Error\" (-4)") || text.contains("\"Connect error: "), "the engine never tried to connect");

    if (failures == 0) {
        std::printf("winsock: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
