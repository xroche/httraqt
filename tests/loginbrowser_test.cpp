// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Logs in to a local server through the real browser window, so a WebEngine that cannot start fails here.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDesktopServices>
#include <QDir>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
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
static QByteArray checkCookies;  // the Cookie header of the last GET /check
static int checks = 0;
static bool profileWarned = false;

static void watchWarnings(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (msg.contains("Release of profile requested")) {
        profileWarned = true;
    }

    std::fprintf(stderr, "%s\n", qPrintable(msg));

    if (type == QtFatalMsg) {
        abort();
    }
}

static void answer(QTcpSocket *s)
{
    const QByteArray req = s->readAll();
    QByteArray reply;

    for (const QByteArray &line : req.split('\n')) {
        if (line.toLower().startsWith("user-agent:")) {
            sentUserAgent = line.mid(11).trimmed();
        }
    }

    if (req.startsWith("GET /check ")) {
        checkCookies.clear();

        for (const QByteArray &line : req.split('\n')) {
            if (line.toLower().startsWith("cookie:")) {
                checkCookies = line.mid(7).trimmed();
            }
        }

        checks++;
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
    } else if (req.startsWith("GET /check ")) {
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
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

static QPushButton *button(QWidget *win, const QString &text)
{
    for (QPushButton *b : win->findChildren<QPushButton *>()) {
        if (b->text() == text) {
            return b;
        }
    }

    return nullptr;
}

/// Runs the event loop until DONE holds, or a cold WebEngine start on a CI runner has had its time.
template <typename F> static void waitFor(F done)
{
    QDeadlineTimer deadline(60000);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }
}

static bool signedIn(const QByteArray &cookieHeader)
{
    return cookieHeader.contains("sid=secret");
}

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    qInstallMessageHandler(watchWarnings);
    QStandardPaths::setTestModeEnabled(true);
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(dataDir + "/browser-profiles").removeRecursively();
    QTemporaryDir projectA, projectB;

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
    // The main window owns the profiles, and deleting it at the end checks the order they go in.
    QWidget *owner = new QWidget();
    BrowserLoginWindow *first = new BrowserLoginWindow(start, "login", "Done", "tls", "crash", "Help", help, "Go",
            "Clear login", projectA.path(), owner);
    BrowserLoginWindow &win = *first;
    win.show();

    waitFor([&win]() {
        return hasCookie(win.cookies(), "pref", "1", "/", false) && hasCookie(win.cookies(), "sid", "secret", "/", true)
               && win.landedUrl().path() == "/home";
    });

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
    QPushButton *helpButton = button(&win, "Help");
    QPushButton *doneButton = button(&win, "Done");
    expect(helpButton != nullptr, "the window has a Help button");

    if (helpButton != nullptr) {
        helpButton->click();
    }

    expect(opened.source() == help, "Help opens the page it was given");
    expect(win.isVisible() && win.result() == 0, "Help leaves the login open");
    QDesktopServices::unsetUrlHandler("httraqt-test");

    // A key the page leaves unhandled reaches the window, and Enter there must not end the login.
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QCoreApplication::sendEvent(&win, &enter);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 500);
    expect(doneButton != nullptr && !doneButton->isDefault(), "Done is not the default button");
    expect(win.isVisible() && win.result() == 0, "Enter outside the address leaves the login open");

    QLineEdit *address = win.findChild<QLineEdit *>();
    expect(address != nullptr && !address->isReadOnly(), "the address can be typed in");

    if (address != nullptr) {
        address->setText(QString("127.0.0.1:%1/check").arg(server.serverPort()));
        QKeyEvent typedEnter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QCoreApplication::sendEvent(address, &typedEnter);
    }

    waitFor([&win]() {
        return win.landedUrl().path() == "/check";
    });
    expect(win.landedUrl().scheme() == "http" && win.landedUrl().path() == "/check",
           "Enter in the address opens it, and a bare host gets http://");
    expect(win.isVisible() && win.result() == 0, "Enter in the address leaves the login open");
    expect(signedIn(checkCookies), "the typed address gets the login cookies");
    expect(button(&win, "Go") != nullptr, "the window has a Go button");

    // A second login of the same project finds the user still signed in.
    checkCookies.clear();
    QUrl checkUrl = start;
    checkUrl.setPath("/check");
    BrowserLoginWindow *second = new BrowserLoginWindow(checkUrl, "login", "Done", "tls", "crash", "Help", help, "Go",
            "Clear login", projectA.path(), owner);
    second->show();
    waitFor([second]() {
        return second->landedUrl().path() == "/check" && signedIn(checkCookies)
               && hasCookie(second->cookies(), "sid", "secret", "/", true);
    });
    expect(signedIn(checkCookies), "a second window of one project sends the login");
    expect(hasCookie(second->cookies(), "sid", "secret", "/", true), "a second window of one project keeps the login");

    // Another project never sees it.
    const int checksBefore = checks;
    BrowserLoginWindow *other = new BrowserLoginWindow(checkUrl, "login", "Done", "tls", "crash", "Help", help, "Go",
            "Clear login", projectB.path(), owner);
    other->show();
    waitFor([other, checksBefore]() {
        return other->landedUrl().path() == "/check" && checks > checksBefore;
    });
    expect(checks > checksBefore && !signedIn(checkCookies), "another project does not send the login");
    expect(!hasCookieNamed(other->cookies(), "sid"), "another project does not hold the login");

    const QString profileA = loginProfileDir(dataDir, projectA.path());
    expect(profileA != loginProfileDir(dataDir, projectB.path()), "two projects keep two profiles");
    expect(profileA == loginProfileDir(dataDir, projectA.path() + "/./"), "one project keeps one profile");
    expect(profileA.startsWith(dataDir + "/") && QDir(profileA).exists(), "the profile is kept in the app data");
    expect(QDir(projectA.path()).isEmpty(), "the project folder holds nothing of the browser");

    // Clear forgets the login of this project only.
    QPushButton *clear = button(second, "Clear login");
    expect(clear != nullptr, "the window has a Clear login button");
    const int checksBeforeClear = checks;

    if (clear != nullptr) {
        clear->click();
    }

    waitFor([first, second, checksBeforeClear]() {
        return checks > checksBeforeClear && !hasCookieNamed(second->cookies(), "sid")
               && !hasCookieNamed(first->cookies(), "sid");
    });
    expect(checks > checksBeforeClear && !signedIn(checkCookies), "Clear reloads the page without the login");
    expect(!hasCookieNamed(second->cookies(), "sid") && !hasCookieNamed(first->cookies(), "sid"),
           "Clear forgets the login in every window of the project");
    expect(second->isVisible() && second->result() == 0, "Clear leaves the login open");

    delete owner;
    expect(!profileWarned, "the login windows go before their profile");
    QDir(dataDir + "/browser-profiles").removeRecursively();

    if (failures == 0) {
        std::printf("loginbrowser: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
