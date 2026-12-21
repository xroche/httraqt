// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Logs in to a local server through the real browser window, so a WebEngine that cannot start fails here.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDesktopServices>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextBrowser>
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

static QByteArray sentUserAgent;

static void answer(QTcpSocket *s)
{
    const QByteArray req = s->readAll();
    QByteArray reply;

    for (const QByteArray &line : req.split('\n')) {
        if (line.toLower().startsWith("user-agent:")) {
            sentUserAgent = line.mid(11).trimmed();
        }
    }

    if (req.startsWith("GET /login ")) {
        reply = "HTTP/1.1 302 Found\r\nLocation: /home\r\n"
                "Set-Cookie: sid=secret; Path=/; HttpOnly\r\n"
                "Set-Cookie: lang=en; Path=/\r\n"
                "Set-Cookie: gone=1; Path=/\r\n"
                "Content-Length: 0\r\nConnection: close\r\n\r\n";
    } else if (req.startsWith("GET /home ")) {
        const QByteArray body = "<html><body>logged in</body></html>";
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
                "Set-Cookie: lang=fr; Path=/home\r\n"
                "Set-Cookie: gone=; Path=/; Max-Age=0\r\n"
                "Set-Cookie: pref=1; Path=/\r\n"
                "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    } else {
        reply = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    }

    s->write(reply);
    s->disconnectFromHost();
}

static bool hasCookie(const QList<QNetworkCookie> &jar, const QByteArray &name, const QByteArray &value,
                      const QString &path, bool httpOnly)
{
    for (const QNetworkCookie &c : jar) {
        if (c.name() == name && c.value() == value && c.path() == path && c.isHttpOnly() == httpOnly) {
            return true;
        }
    }

    return false;
}

static bool hasCookieNamed(const QList<QNetworkCookie> &jar, const QByteArray &name)
{
    for (const QNetworkCookie &c : jar) {
        if (c.name() == name) {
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
    const QUrl help("httraqt-test:login.html#httraqt");
    BrowserLoginWindow win(start, "login", "Done", "tls", "crash", "Help", help, nullptr);
    win.show();

    // A cold WebEngine start on a CI runner can take several seconds.
    QDeadlineTimer deadline(60000);

    while (!deadline.hasExpired() && !(hasCookie(win.cookies(), "pref", "1", "/", false)
                                       && hasCookie(win.cookies(), "sid", "secret", "/", true)
                                       && win.landedUrl().path() == "/home")) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    const QList<QNetworkCookie> jar = win.cookies();
    expect(hasCookie(jar, "sid", "secret", "/", true), "the HttpOnly cookie of the redirect is kept");
    expect(hasCookie(jar, "pref", "1", "/", false), "the cookie of the landed page is kept");
    expect(hasCookie(jar, "lang", "en", "/", false) && hasCookie(jar, "lang", "fr", "/home", false),
           "two cookies with one name on two paths are both kept");
    expect(!hasCookieNamed(jar, "gone"), "a cookie the server expired is dropped");
    expect(jar.size() == 4, "the jar holds only the live cookies");
    expect(win.landedUrl().path() == "/home", "the browser landed after the redirect");

    QUrl landed = start;
    landed.setPath("/home");
    QUrl cookieHost;
    cookieHost.setScheme("https");
    cookieHost.setHost(start.host());
    expect(win.hostUrls().contains(landed), "the landed page is among the pages to log in to");
    expect(win.hostUrls().contains(cookieHost), "the cookie domain is among the hosts to log in to");
    expect(!sentUserAgent.isEmpty() && win.userAgent() == QString::fromUtf8(sentUserAgent),
           "the reported User-Agent is the one the browser sent");

    // QTextBrowser::setSource is a slot taking a QUrl, so it records what Help opens.
    QTextBrowser opened;
    QDesktopServices::setUrlHandler("httraqt-test", &opened, "setSource");
    QPushButton *helpButton = nullptr;
    QPushButton *doneButton = nullptr;

    for (QPushButton *b : win.findChildren<QPushButton *>()) {
        if (b->text() == "Help") {
            helpButton = b;
        } else if (b->text() == "Done") {
            doneButton = b;
        }
    }

    expect(helpButton != nullptr, "the window has a Help button");

    if (helpButton != nullptr) {
        helpButton->click();
    }

    expect(opened.source() == help, "Help opens the page it was given");
    expect(win.isVisible() && win.result() == 0, "Help leaves the login open");
    expect(doneButton != nullptr && doneButton->isDefault(), "Enter still means Done");
    QDesktopServices::unsetUrlHandler("httraqt-test");

    if (failures == 0) {
        std::printf("loginbrowser: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
