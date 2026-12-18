// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Logs in to a local server through the real browser window, so a WebEngine that cannot start fails here.

#include <QApplication>
#include <QDeadlineTimer>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>
#include "browserlogin.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// /login redirects to /home, and each answer sets a cookie.
static void answer(QTcpSocket *s)
{
    const QByteArray req = s->readAll();
    QByteArray reply;

    if (req.startsWith("GET /login ")) {
        reply = "HTTP/1.1 302 Found\r\nLocation: /home\r\nSet-Cookie: sid=secret; Path=/; HttpOnly\r\n"
                "Content-Length: 0\r\nConnection: close\r\n\r\n";
    } else if (req.startsWith("GET /home ")) {
        const QByteArray body = "<html><body>logged in</body></html>";
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nSet-Cookie: pref=1; Path=/\r\nContent-Length: "
                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    } else {
        reply = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    }

    s->write(reply);
    s->disconnectFromHost();
}

static bool hasCookie(const QList<QNetworkCookie> &jar, const QByteArray &name, const QByteArray &value, bool httpOnly)
{
    for (const QNetworkCookie &c : jar) {
        if (c.name() == name && c.value() == value && c.isHttpOnly() == httpOnly) {
            return true;
        }
    }

    return false;
}

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);

    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        std::printf("FAIL: cannot listen\n");
        return 1;
    }

    QObject::connect(&server, &QTcpServer::newConnection, [&server]() {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
                if (s->peek(4096).contains("\r\n\r\n")) {
                    answer(s);
                }
            });
            QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        }
    });

    const QUrl start(QString("http://127.0.0.1:%1/login").arg(server.serverPort()));
    BrowserLoginWindow win(start, "login", "Done", "tls", "crash", nullptr);
    win.show();

    // A cold WebEngine start on a CI runner can take several seconds.
    QDeadlineTimer deadline(60000);

    while (!deadline.hasExpired() && !(hasCookie(win.cookies(), "pref", "1", false)
                                       && win.landedUrl().path() == "/home")) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    expect(hasCookie(win.cookies(), "sid", "secret", true), "the HttpOnly cookie of the redirect is kept");
    expect(hasCookie(win.cookies(), "pref", "1", false), "the cookie of the landed page is kept");
    expect(win.landedUrl().path() == "/home", "the browser landed after the redirect");
    bool hostSeen = false;

    for (const QUrl &u : win.hostUrls()) {
        hostSeen = hostSeen || u.host() == start.host();
    }

    expect(hostSeen, "the login host is among the hosts to log in to");
    expect(!win.userAgent().isEmpty(), "the browser reports its User-Agent");

    if (failures == 0) {
        std::printf("loginbrowser: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
