// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Starts httrack's tests/browserlogin/blserver.py for the login tests.
#ifndef HTTRAQT_TESTS_BLSERVER_HELPERS_H
#define HTTRAQT_TESTS_BLSERVER_HELPERS_H

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <cstdio>

/// Starts blserver.py from DIR with PYTHON in SERVER, on free ports, with its ready file at READYFILE.
/// Returns the ready line, or an empty object when the server did not start within 20 seconds.
inline QJsonObject startBlserver(QProcess &server, const QString &python, const QString &dir, const QString &readyFile)
{
    server.start(python, {dir + "/blserver.py", "--port", "0", "--tls-port", "0", "--ready-file", readyFile});
    QDeadlineTimer deadline(20000);
    QJsonObject ready;

    while (ready.isEmpty() && !deadline.hasExpired()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        QFile f(readyFile);

        if (f.open(QIODevice::ReadOnly)) {
            ready = QJsonDocument::fromJson(f.readAll()).object();
        }
    }

    if (ready.isEmpty()) {
        std::printf("blserver.py: state %d, exit %d, stderr: %s\n", int(server.state()), server.exitCode(),
                    server.readAllStandardError().constData());
    }

    return ready;
}

/// Makes WebEngine, WebView2 and OpenSSL trust only the test certificate READY names. Call it before the first login
/// profile.
inline void trustBlserverCert(const QJsonObject &ready)
{
    const QByteArray pin =
        QByteArray("--ignore-certificate-errors-spki-list=") + ready.value("spki_sha256").toString().toLatin1();
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", QByteArray(qgetenv("QTWEBENGINE_CHROMIUM_FLAGS") + " " + pin));
    qputenv("WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", pin);
    qputenv("SSL_CERT_FILE", QFile::encodeName(ready.value("cert").toString()));
}

#endif
