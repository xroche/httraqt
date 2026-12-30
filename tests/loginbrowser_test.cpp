// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Logs in to a local server through the real browser window, so a WebEngine that cannot start fails here.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMap>
#include <QPointer>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <cstdio>
#include "browserlogin.h"
#include "check.h"

static QByteArray sentUserAgent;
static QMap<QByteArray, QByteArray> sentCookies;  // the Cookie header of the last request, by path
static QMap<QByteArray, int> hits;                // how many requests, by path
static QByteArray report;                         // the query of the last /report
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

static QByteArray page(const QByteArray &script)
{
    const QByteArray body = "<html><body><script>" + script + "</script></body></html>";
    return "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: " + QByteArray::number(body.size())
           + "\r\nConnection: close\r\n\r\n" + body;
}

static void answer(QTcpSocket *s)
{
    const QByteArray req = s->readAll();
    const QByteArray target = req.split(' ').value(1);
    const QByteArray path = target.split('?').value(0);
    QByteArray reply;

    sentCookies[path].clear();
    hits[path]++;

    for (const QByteArray &line : req.split('\n')) {
        if (line.toLower().startsWith("user-agent:")) {
            sentUserAgent = line.mid(11).trimmed();
        } else if (line.toLower().startsWith("cookie:")) {
            sentCookies[path] = line.mid(7).trimmed();
        }
    }

    if (path == "/login") {
        reply = "HTTP/1.1 302 Found\r\nLocation: /home\r\n"
                "Set-Cookie: sid=secret; Path=/; HttpOnly\r\n"
                "Set-Cookie: lang=en; Path=/\r\n"
                "Set-Cookie: gone=1; Path=/\r\n"
                "Content-Length: 0\r\nConnection: close\r\n\r\n";
    } else if (path == "/home") {
        const QByteArray body = "<html><body>logged in</body></html>";
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
                "Set-Cookie: lang=fr; Path=/home\r\n"
                "Set-Cookie: gone=; Path=/; Max-Age=0\r\n"
                "Set-Cookie: pref=1; Path=/\r\n"
                "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    } else if (path == "/check" || path == "/again") {
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
    } else if (path == "/store") {
        // A site may keep its login out of the cookies.
        reply = page("localStorage.setItem('tok', 'LSSECRET');"
                     "var r = indexedDB.open('db', 1);"
                     "r.onupgradeneeded = function() { r.result.createObjectStore('s'); };"
                     "r.onsuccess = function() { var t = r.result.transaction('s', 'readwrite');"
                     " t.objectStore('s').put('IDBSECRET', 'k');"
                     " t.oncomplete = function() { fetch('/report?stored=1'); }; };");
    } else if (path == "/read") {
        reply = page("var ls = localStorage.getItem('tok') || '';"
                     "var r = indexedDB.open('db', 1);"
                     "r.onupgradeneeded = function() { r.result.createObjectStore('s'); };"
                     "r.onsuccess = function() { var g = r.result.transaction('s').objectStore('s').get('k');"
                     " g.onsuccess = function() { fetch('/report?ls=' + ls + '&idb=' + (g.result || '')); }; };");
    } else if (path == "/red") {
        reply = page("document.body.style.margin = '0'; document.body.style.background = '#f00';");
    } else if (path == "/report") {
        report = target.mid(8);
        reply = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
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
template <typename F> static bool waitFor(F done, int ms = 60000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}

static bool signedIn(const QByteArray &path)
{
    return sentCookies.value(path).contains("sid=secret");
}

static BrowserLoginWindow *openLogin(const QUrl &start, const QString &project, QWidget *owner)
{
    BrowserLoginWindow *w = new BrowserLoginWindow(start, "login", "Done", "tls", "crash", "Help",
            QUrl("httraqt-test:login.html#httraqt"), "Go", "Clear login", project, owner);
    w->show();
    return w;
}

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    qInstallMessageHandler(watchWarnings);
    QTemporaryDir projectA, projectB;
    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        std::printf("FAIL: cannot listen\n");
        return 1;
    }

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server]() {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
                if (s->peek(4096).contains("\r\n\r\n")) {
                    answer(s);
                }
            });
            QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        }
    });

    const QUrl base(QString("http://127.0.0.1:%1/").arg(server.serverPort()));
    const auto at = [&base](const char *path) {
        QUrl u = base;
        u.setPath(path);
        return u;
    };

    // The main window owns the profiles, and deleting it at the end checks the order they go in.
    QWidget *owner = new QWidget();
    const QUrl start = at("/login");
    const QUrl help("httraqt-test:login.html#httraqt");
    BrowserLoginWindow *first = openLogin(start, projectA.path(), owner);
    BrowserLoginWindow &win = *first;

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

    QUrl cookieHost;
    cookieHost.setScheme("https");
    cookieHost.setHost(start.host());
    expect(win.hostUrls().contains(at("/home")), "the landed page is among the pages to log in to");
    expect(win.hostUrls().contains(cookieHost), "the cookie domain is among the hosts to log in to");
    expect(!sentUserAgent.isEmpty() && win.userAgent() == QString::fromUtf8(sentUserAgent),
           "the reported User-Agent is the one the browser sent");

    QUrl requested;
    QObject::connect(&win, &BrowserLoginWindow::helpRequested, &win, [&requested](const QUrl & url) {
        requested = url;
    });
    QPushButton *helpButton = button(&win, "Help");
    QPushButton *doneButton = button(&win, "Done");
    expect(helpButton != nullptr && doneButton != nullptr && doneButton->nextInFocusChain() == helpButton
           && doneButton->geometry().right() < helpButton->geometry().left(), "Help comes after Done, on screen and for Tab");

    if (helpButton != nullptr) {
        helpButton->click();
    }

    expect(requested == help, "Help asks for the page it was given");
    expect(win.isVisible() && win.result() == 0, "Help leaves the login open");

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
    expect(signedIn("/check"), "the typed address gets the login cookies");
    expect(button(&win, "Go") != nullptr, "the window has a Go button");

    // A second login of the same project finds the user still signed in.
    sentCookies.remove("/check");
    BrowserLoginWindow *second = openLogin(at("/check"), projectA.path(), owner);
    waitFor([second]() {
        return second->landedUrl().path() == "/check" && signedIn("/check")
               && hasCookie(second->cookies(), "sid", "secret", "/", true);
    });
    expect(signedIn("/check"), "a second window of one project sends the login");
    expect(hasCookie(second->cookies(), "sid", "secret", "/", true), "a second window of one project keeps the login");

    // Another project never sees it, then logs in on its own.
    const int checksBefore = hits.value("/check");
    BrowserLoginWindow *other = openLogin(at("/check"), projectB.path(), owner);
    waitFor([other, checksBefore]() {
        return other->landedUrl().path() == "/check" && hits.value("/check") > checksBefore;
    });
    expect(hits.value("/check") > checksBefore && !signedIn("/check"), "another project does not send the login");
    expect(!hasCookieNamed(other->cookies(), "sid"), "another project does not hold the login");
    QLineEdit *otherAddress = other->findChild<QLineEdit *>();
    QPushButton *otherGo = button(other, "Go");

    if (otherAddress != nullptr && otherGo != nullptr) {
        otherAddress->setText(start.toString());
        otherGo->click();
    }

    waitFor([other]() {
        return hasCookie(other->cookies(), "sid", "secret", "/", true);
    });
    expect(hasCookie(other->cookies(), "sid", "secret", "/", true), "Go logs another project in");

    QPointer<QWebEngineProfile> profileA = findLoginProfile(owner, projectA.path());
    QPointer<QWebEngineProfile> profileB = findLoginProfile(owner, projectB.path());
    expect(profileA != nullptr && profileB != nullptr && profileA != profileB, "two projects keep two profiles");
    expect(findLoginProfile(owner, projectA.path() + "/./") == profileA, "one project keeps one profile");
    expect(findLoginProfile(owner, projectA.path() + "/../" + QDir(projectA.path()).dirName()) == nullptr,
           "a path through .. gets no profile");
    expect(profileA != nullptr && profileA->isOffTheRecord(), "the project's profile is off the record");
    expect(QDir(projectA.path()).isEmpty(), "the project folder holds nothing of the browser");

    // The site also keeps a login in local storage and IndexedDB.
    report.clear();
    second->findChild<QLineEdit *>()->setText(at("/store").toString());
    button(second, "Go")->click();
    expect(waitFor([]() {
        return report == "stored=1";
    }), "the page stores its login");

    // As in WinHTTrack, Clear forgets this window's login only, and the project's other windows keep theirs.
    second->findChild<QLineEdit *>()->setText(at("/again").toString());
    button(second, "Go")->click();
    expect(waitFor([second, &at]() {
        return second->landedUrl() == at("/again") && signedIn("/again");
    }), "the window goes to a page with the login");
    const int againBefore = hits.value("/again");
    bool secondFinished = false;
    QObject::connect(second, &QDialog::finished, second, [&secondFinished]() {
        secondFinished = true;
    });
    QPushButton *clear = button(second, "Clear login");
    expect(clear != nullptr, "the window has a Clear login button");

    if (clear != nullptr) {
        clear->click();
    }

    expect(!profileA.isNull() && findLoginProfile(owner, projectA.path()) != nullptr
           && findLoginProfile(owner, projectA.path()) != profileA,
           "Clear gives its window a new profile and leaves the old one to the other windows");
    QPointer<QWebEngineProfile> newA = findLoginProfile(owner, projectA.path());
    expect(waitFor([second, &at, againBefore]() {
        return hits.value("/again") > againBefore && second->landedUrl() == at("/again");
    }), "Clear reloads the page");
    expect(first->isVisible() && first->result() == 0 && hasCookie(first->cookies(), "sid", "secret", "/", true),
           "Clear keeps the project's other windows open and signed in");
    expect(second->isVisible() && !secondFinished, "Clear keeps its own window open");
    expect(!signedIn("/again") && second->cookies().isEmpty(), "the reloaded page is signed out");
    expect(second->hostUrls() == QList<QUrl>({at("/again")}), "Clear forgets the pages of the old session");
    expect(button(second, "Go")->isEnabled() && button(second, "Clear login")->isEnabled()
           && button(second, "Done")->isEnabled() && second->findChild<QLineEdit *>()->isEnabled(),
           "the cleared window can log in again");
    expect(hasCookie(loginProfileCookies(owner, projectA.path()), "sid", "secret", "/", true),
           "the project's cookies include those of the windows left in the old profile");

    report.clear();
    sentCookies.remove("/read");
    BrowserLoginWindow *after = openLogin(at("/read"), projectA.path(), owner);
    expect(waitFor([]() {
        return report.startsWith("ls=");
    }), "the page reads its storage again");
    expect(report == "ls=&idb=", "Clear forgets local storage and IndexedDB");
    expect(!sentCookies.value("/read").contains("sid=") && !hasCookieNamed(after->cookies(), "sid"),
           "Clear forgets the cookies");
    expect(other->isVisible() && hasCookie(other->cookies(), "sid", "secret", "/", true),
           "Clear leaves another project's login");

    // The cleared window logs in again in the project's new profile, which later windows share.
    second->findChild<QLineEdit *>()->setText(start.toString());
    button(second, "Go")->click();
    expect(waitFor([after]() {
        return hasCookie(after->cookies(), "sid", "secret", "/", true);
    }), "the cleared window logs in to the project's new profile");

    // The old window clears in turn, and must not join the session the cleared window just made.
    const int againFirst = hits.value("/again");
    first->findChild<QLineEdit *>()->setText(at("/again").toString());
    button(first, "Go")->click();
    expect(waitFor([first, &at, againFirst]() {
        return hits.value("/again") > againFirst && first->landedUrl() == at("/again");
    }), "the old window goes to a page");
    const int againCleared = hits.value("/again");
    button(first, "Clear login")->click();
    expect(waitFor([againCleared]() {
        return hits.value("/again") > againCleared;
    }), "a second Clear reloads its page");
    expect(profileA.isNull(), "the old profile goes with its last window");
    expect(!signedIn("/again") && !hasCookieNamed(first->cookies(), "sid"),
           "a second Clear gets an empty profile, not the session of the first cleared window");
    expect(hasCookie(second->cookies(), "sid", "secret", "/", true) && hasCookie(after->cookies(), "sid", "secret", "/", true),
           "a second Clear leaves the first cleared window signed in");
    QPointer<QWebEngineProfile> lastA = findLoginProfile(owner, projectA.path());
    expect(!lastA.isNull() && lastA != newA, "a second Clear makes the project's new profile");

    // Forgetting the project also reaches the windows Clear left in the old profile.
    BrowserLoginWindow *during = nullptr;
    QObject::connect(first, &QDialog::finished, first, [&during, &at, &projectA, owner]() {
        if (during == nullptr) {
            during = openLogin(at("/check"), projectA.path(), owner);
        }
    });
    forgetLoginProfile(owner, projectA.path());
    expect(!first->isVisible() && !second->isVisible() && !after->isVisible(),
           "forgetting a project cancels all its windows");
    expect(newA.isNull() && lastA.isNull(), "forgetting a project deletes its old and new profiles");
    expect(during != nullptr && during->isVisible() && findLoginProfile(owner, projectA.path()) != nullptr,
           "a window opened while the project is forgotten gets a new profile");
    const int checksDuring = hits.value("/check");
    expect(waitFor([checksDuring]() {
        return hits.value("/check") > checksDuring;
    }) && !signedIn("/check") && during != nullptr && !hasCookieNamed(during->cookies(), "sid"),
    "a window opened while the project is forgotten is signed out");
    expect(other->isVisible() && hasCookie(other->cookies(), "sid", "secret", "/", true),
           "forgetting a project leaves another project's windows");

    // The project's profile outlives its windows, so the next window of the run is still signed in.
    QPointer<BrowserLoginWindow> otherGone(other);
    other->setAttribute(Qt::WA_DeleteOnClose);
    other->close();
    waitFor([&otherGone]() {
        return otherGone.isNull();
    });
    expect(profileB == findLoginProfile(owner, projectB.path()) && !profileB.isNull(),
           "a project's profile survives when its last window closes");
    BrowserLoginWindow *otherAgain = openLogin(at("/check"), projectB.path(), owner);
    expect(waitFor([otherAgain]() {
        return hasCookie(otherAgain->cookies(), "sid", "secret", "/", true);
    }), "the next window of the project is still signed in");

    // Deleting a project forgets its login, so a new project at that path starts signed out.
    forgetLoginProfile(owner, projectB.path());
    expect(!otherAgain->isVisible() && otherAgain->result() == 0, "forgetting a project cancels its windows");
    expect(profileB.isNull(), "forgetting a project deletes its profile");
    const int checksBeforeNew = hits.value("/check");
    BrowserLoginWindow *renewed = openLogin(at("/check"), projectB.path(), owner);
    waitFor([checksBeforeNew]() {
        return hits.value("/check") > checksBeforeNew;
    });
    expect(hits.value("/check") > checksBeforeNew && !signedIn("/check") && !hasCookieNamed(renewed->cookies(), "sid"),
           "a project made again at a forgotten path is signed out");

    // Clear deletes the project's profile once no window uses it, with the cookies of the window that made it.
    QTemporaryDir projectC;
    BrowserLoginWindow *oldWindow = openLogin(at("/check"), projectC.path(), owner);
    BrowserLoginWindow *gone = openLogin(at("/check"), projectC.path(), owner);
    button(gone, "Clear login")->click();
    QPointer<QWebEngineProfile> goneProfile = findLoginProfile(owner, projectC.path());

    if (goneProfile) {
        goneProfile->cookieStore()->setCookie(QNetworkCookie("gone", "1"), at("/"));
    }

    expect(waitFor([gone]() {
        return hasCookieNamed(gone->cookies(), "gone");
    }), "the cleared window holds a cookie");
    delete gone;
    expect(!goneProfile.isNull(), "the project's profile outlives the window that made it");
    button(oldWindow, "Clear login")->click();
    expect(goneProfile.isNull(), "Clear deletes the project's profile that no window uses");
    expect(!hasCookieNamed(loginProfileCookies(owner, projectC.path()), "gone"), "the project keeps no cookie of a closed window");
    delete oldWindow;

    // As in WinHTTrack, nothing may change the profile while Done collects the cookies.
    button(renewed, "Done")->click();
    expect(!button(renewed, "Clear login")->isEnabled() && !button(renewed, "Go")->isEnabled()
           && !renewed->findChild<QLineEdit *>()->isEnabled(), "Done turns the address, Clear login and Go off");

    // A real screen must show the page, so a package missing a graphics file fails here.
    if (QGuiApplication::platformName() != "offscreen") {
        QWebEngineView *view = openLogin(at("/red"), projectA.path(), owner)->findChild<QWebEngineView *>();
        QColor c;
        const bool painted = view != nullptr && waitFor([view, &c]() {
            const QImage shot = view->grab().toImage();
            c = shot.isNull() ? QColor() : shot.pixelColor(shot.rect().center());
            return c.red() > 200 && c.green() < 60 && c.blue() < 60;
        });
        expect(painted, "the window paints the page");

        // CI greps this line, so a skipped check fails there.
        if (painted) {
            std::printf("loginbrowser: painted on %s, centre %s\n", qPrintable(QGuiApplication::platformName()),
                        qPrintable(c.name()));
        }
    }

    delete owner;
    expect(!profileWarned, "the login windows go before their profile");

    if (failures == 0) {
        std::printf("loginbrowser: all checks passed\n");
    }

    return exitCode();
}
