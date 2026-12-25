// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Logs in to a local server through the real browser window, so a WebEngine that cannot start fails here.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMap>
#include <QProcess>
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
    } else if (path == "/persist") {
        reply = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nSet-Cookie: psid=kept; Path=/; Max-Age=3600\r\n"
                "Content-Length: 2\r\nConnection: close\r\n\r\nok";
    } else if (path == "/check") {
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

/// Child process: logs in to PROJECT with a lasting cookie, or checks that the login came back from the disk.
static int persistRun(const QString &mode, const QUrl &base, const QString &project)
{
    QWidget *owner = new QWidget();
    QUrl start = base;
    start.setPath(mode == "write" ? "/persist" : "/check");
    BrowserLoginWindow *w = openLogin(start, project, owner);
    const bool ok = waitFor([w, start]() {
        return hasCookie(w->cookies(), "psid", "kept", "/", false) && w->landedUrl().path() == start.path();
    }, 30000);
    std::printf("persist %s: %s (%d cookies)\n", qPrintable(mode), ok ? "found" : "missing", int(w->cookies().size()));
    delete owner;
    QCoreApplication::processEvents(QEventLoop::AllEvents, 500);
    return ok ? 0 : 1;
}

/// Runs this program again as a child that logs in to PROJECT, or checks its login, while the server answers.
static int runChild(const QString &mode, const QUrl &base, const QString &project)
{
    QProcess p;
    p.setProcessChannelMode(QProcess::ForwardedChannels);
    p.start(QCoreApplication::applicationFilePath(), QStringList() << "persist" << mode << base.toString() << project);
    waitFor([&p]() {
        return p.state() == QProcess::NotRunning;
    }, 120000);
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
}

int main(int argc, char *argv[])
{
    // A child's lines and ours must come out in order, and survive a timeout.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    qInstallMessageHandler(watchWarnings);
    QStandardPaths::setTestModeEnabled(true);
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    if (argc == 5 && QByteArray(argv[1]) == "persist") {
        return persistRun(QString::fromLocal8Bit(argv[2]), QUrl(QString::fromLocal8Bit(argv[3])),
                          QString::fromLocal8Bit(argv[4]));
    }

    QDir(loginProfileRoot(dataDir)).removeRecursively();
    QTemporaryDir projectA, projectB, projectC;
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

    const QUrl base(QString("http://127.0.0.1:%1/").arg(server.serverPort()));
    const auto at = [&base](const char *path) {
        QUrl u = base;
        u.setPath(path);
        return u;
    };

    // A login kept on disk is harvested again by the next run of the program.
    expect(runChild("write", base, projectC.path()) == 0, "a first run keeps a lasting login");
    expect(runChild("read", base, projectC.path()) == 0, "the next run finds the lasting login in its cookies");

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

    const QString profileA = loginProfileDir(dataDir, projectA.path());
    const QString profileB = loginProfileDir(dataDir, projectB.path());
    expect(profileA != profileB, "two projects keep two profiles");
    expect(profileA == loginProfileDir(dataDir, projectA.path() + "/./"), "one project keeps one profile");
    expect(loginProfileDir(dataDir, projectA.path() + "/../" + QDir(projectA.path()).dirName()).isEmpty(),
           "a path through .. gets no profile");
    expect(profileA.startsWith(loginProfileRoot(dataDir) + "/") && QDir(profileA).exists(), "the profile is kept in the app data");
    expect(QDir(projectA.path()).isEmpty(), "the project folder holds nothing of the browser");

    // The site also keeps a login in local storage and IndexedDB.
    report.clear();
    second->findChild<QLineEdit *>()->setText(at("/store").toString());
    button(second, "Go")->click();
    expect(waitFor([]() {
        return report == "stored=1";
    }), "the page stores its login");

    // Clear forgets everything of this project only, and closes its windows.
    QString clearedProject;
    QObject::connect(second, &BrowserLoginWindow::cleared, [&clearedProject](const QString & p) {
        clearedProject = p;
    });
    QPushButton *clear = button(second, "Clear login");
    expect(clear != nullptr, "the window has a Clear login button");

    if (clear != nullptr) {
        clear->click();
    }

    expect(clearedProject == projectA.path(), "Clear tells the owner which project it cleared");
    expect(!first->isVisible() && !second->isVisible() && first->result() == 0 && second->result() == 0,
           "Clear cancels every window of the project");
    expect(first->cookies().isEmpty() && second->cookies().isEmpty(), "the cancelled windows hold no login");
    expect(waitFor([&profileA]() {
        return !QFileInfo::exists(profileA) && !QFileInfo::exists(profileA + ".forget");
    }), "Clear deletes the project's profile folder");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 1000);
    expect(!QFileInfo::exists(profileA), "the profile folder stays deleted");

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

    // Deleting a project forgets its login, so a new project at that path starts signed out.
    bool forgotten = false;
    forgetLoginProfile(owner, projectB.path(), [&forgotten](bool gone) {
        forgotten = gone;
    });
    expect(!other->isVisible() && other->result() == 0, "forgetting a project cancels its windows");
    expect(waitFor([&forgotten]() {
        return forgotten;
    }) && !QFileInfo::exists(profileB), "forgetting a project deletes its profile folder");
    const int checksBeforeNew = hits.value("/check");
    BrowserLoginWindow *renewed = openLogin(at("/check"), projectB.path(), owner);
    waitFor([checksBeforeNew]() {
        return hits.value("/check") > checksBeforeNew;
    });
    expect(hits.value("/check") > checksBeforeNew && !signedIn("/check") && !hasCookieNamed(renewed->cookies(), "sid"),
           "a project made again at a forgotten path is signed out");

    // As in WinHTTrack, nothing may change the profile while Done collects the cookies.
    button(renewed, "Done")->click();
    expect(!button(renewed, "Clear login")->isEnabled() && !button(renewed, "Go")->isEnabled(),
           "Done turns Clear login and Go off");

    // A folder that could not go is deleted at the next start, and so is one whose project is gone.
    const QString stale = loginProfileRoot(dataDir) + "/stale";
    QDir().mkpath(stale + "/Local Storage");
    QFile kept(stale + "/Local Storage/data");
    expect(kept.open(QIODevice::WriteOnly) && kept.write("x") == 1, "a stale profile is made");
    kept.close();
    QFile mark(stale + ".forget");
    expect(mark.open(QIODevice::WriteOnly), "the stale profile is marked");
    mark.close();
    sweepLoginProfiles();
    expect(!QFileInfo::exists(stale) && !QFileInfo::exists(stale + ".forget"), "the start sweep deletes a marked profile");
    expect(QFileInfo::exists(profileB), "the start sweep keeps the profile of a project that exists");

    delete owner;
    expect(!profileWarned, "the login windows go before their profile");
    QDir(loginProfileRoot(dataDir)).removeRecursively();

    if (failures == 0) {
        std::printf("loginbrowser: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
