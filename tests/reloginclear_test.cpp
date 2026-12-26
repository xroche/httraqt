// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Clear login in the re-login window of a real mirror wipes only the window's browser: Done, Cancel and Stop after it.

#include <QDeadlineTimer>
#include <QEventLoop>
#include <QMessageBox>
#include <QNetworkCookie>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QWebEngineProfile>
#include "browserlogin.h"
#include "check.h"
#include "loginbundle.h"
#include "wizardtest.h"

using wizard::Final;
using wizard::Start;

// main() skips the test on macOS, where these helpers would be unused.
#ifndef Q_OS_MACOS
static int reloginAsks = 0;
static QStringList requests;  // "path cookies" of each request the server got
static int loginHits = 0;
static bool loginSetsCookie = true;

template <typename F> static bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}

/// "/" links to the private page, which needs a cookie the login page set, else redirects there.
/// Each visit of the login page sets a new cookie, cN=N, unless loginSetsCookie is false.
static QByteArray reply(const QByteArray &request)
{
    const QByteArray path = request.split(' ').value(1);
    QByteArray cookies;

    for (const QByteArray &line : request.split('\n')) {
        if (line.toLower().startsWith("cookie:")) {
            cookies = line.mid(7).trimmed();
        }
    }

    requests << QString::fromLatin1(path + " " + cookies);

    if (path == "/") {
        const QByteArray body = "<html><a href=\"private.html\">private</a></html>";
        return "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: " + QByteArray::number(body.size())
               + "\r\n\r\n" + body;
    }

    if (path == "/private.html" && QRegularExpression("(^|; )c\\d+=").match(QString::fromLatin1(cookies)).hasMatch()) {
        const QByteArray body = "<html>secret</html>";
        return "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: " + QByteArray::number(body.size())
               + "\r\n\r\n" + body;
    }

    if (path == "/private.html") {
        return "HTTP/1.0 302 Found\r\nLocation: /login\r\nContent-Length: 0\r\n\r\n";
    }

    if (path == "/login") {
        const QByteArray n = QByteArray::number(++loginHits);
        const QByteArray body = "<html><form>login</form></html>";
        const QByteArray cookie = loginSetsCookie ? "Set-Cookie: c" + n + "=" + n + "; Path=/\r\n" : QByteArray();
        return "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\n" + cookie + "Content-Length: "
               + QByteArray::number(body.size()) + "\r\n\r\n" + body;
    }

    return "HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n";
}

/// Returns the name field of the cookie the login page set at visit N, as a cookies.txt line holds it.
static QByteArray cookieName(int n)
{
    return QByteArray("\tc") + QByteArray::number(n) + QByteArray("\t");
}

static QByteArray fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static BrowserLoginWindow *shownLogin(HTTraQt *app)
{
    for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
        if (w->isVisible()) {
            return w;
        }
    }

    return nullptr;
}

static bool clickButton(HTTraQt *app, BrowserLoginWindow *w, int text)
{
    for (QPushButton *b : w->findChildren<QPushButton *>()) {
        if (b->text() == app->translate(text)) {
            b->click();
            return true;
        }
    }

    return false;
}

/// Does the project's login profile hold the cookie the login page set at visit N?
static bool profileHas(HTTraQt *app, int n)
{
    const QByteArray name = "c" + QByteArray::number(n);

    for (const QNetworkCookie &c : loginProfileCookies(app, app->currentProjectDir())) {
        if (c.name() == name) {
            return true;
        }
    }

    return false;
}

static bool waitCookie(HTTraQt *app, int n)
{
    return waitFor([app, n]() {
        return profileHas(app, n);
    });
}

/// Is W the shown re-login window, now and once the event loop has run?
static bool staysOpen(HTTraQt *app, const QPointer<BrowserLoginWindow> &w)
{
    const bool now = w && shownLogin(app) == w;
    waitFor([]() {
        return false;
    }, 500);
    return now && w && shownLogin(app) == w;
}

static void noSetup(wizard::Page)
{
}

/// Makes project NAME in BASE with the bundle of an old login, plus the bundle line EXTRA, then starts its mirror
/// through the wizard. Returns the project folder.
static QString startMirror(HTTraQt *app, const QString &base, const QString &name, quint16 port,
                           const QByteArray &extra = QByteArray())
{
    const QString project = base + "/" + name;
    LoginBundle old;
    old.url = QString("http://127.0.0.1:%1/").arg(port);
    old.hosts = "127.0.0.1";
    old.paste = "127.0.0.1\tFALSE\t/\tFALSE\t0\tsid\told\n";
    const LoginBundleResult check = loginBundleCheck(old);
    expect(check.ok && loginWriteBundles({old}, project).isEmpty(), "the old login's bundle is written");

    if (!extra.isEmpty()) {
        QFile f(project + "/" + check.name + ".hts");
        QByteArray text = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        f.close();
        text.insert(text.indexOf('\n') + 1, extra);
        expect(f.open(QIODevice::WriteOnly) && f.write(text) == text.size(), "the old bundle gets its extra line");
    }

    // The previous mirror leaves the wizard on its last page.
    expect(waitFor([app]() {
        if (app->currentTab != Start) {
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
        }

        return app->currentTab == Start;
    }), "the wizard is back on its first page");
    wizard::app = app;
    wizard::step = wizard::ClickStart;
    wizard::sinceStep.start();
    const QByteArray projectName = name.toUtf8();
    expect(waitFor([&]() {
        wizard::fillWizard(check.url, base, projectName.constData(), noSetup);
        return wizard::step == wizard::MirrorStarted && app->currentTab != wizard::Confirm;
    }, 60000), "the mirror starts");
    return project;
}

static bool waitEnd(HTTraQt *app)
{
    return waitFor([app]() {
        return app->currentTab == Final;
    }, 90000);
}

#endif

int main(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    (void) argc;
    (void) argv;
    std::printf("reloginclear: the login browser needs a display on macOS\n");
    return 77;
#else
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    QTcpServer server;
    expect(server.listen(QHostAddress::LocalHost), "the test server listens");
    QObject::connect(&server, &QTcpServer::newConnection, [&server]() {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
                if (s->peek(s->bytesAvailable()).contains("\r\n\r\n")) {
                    s->write(reply(s->readAll()));
                    s->disconnectFromHost();
                }
            });
        }
    });

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->show();
    hts_init();

    if (!hts_has_feature("challenge-hook") || !hts_has_feature("live-login") || !hts_has_feature("bundle-login")
            || !hts_has_feature("challenge-target")) {
        std::printf("reloginclear: the engine has no re-login\n");
        return 77;
    }

    QStringList boxes;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [app, &boxes]() {
        QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());

        if (m == nullptr) {
            return;
        }

        if (m->text().startsWith(app->translate(_RELOGIN_ASK))) {
            reloginAsks++;
        } else {
            boxes << m->text();
        }

        QAbstractButton *yes = m->button(QMessageBox::Yes);

        if (yes != nullptr) {
            yes->click();
        } else {
            m->accept();
        }
    });
    answer.start(50);
    QTemporaryDir base;

    // Clear twice, then Done: the crawl resumes with the newest login, merged into the bundle as any login is.
    const int first = loginHits + 1;
    QString project = startMirror(app, base.path(), "done", server.serverPort(),
                                  "header Authorization: Basic b2xkOm9sZA==\nscope 127.0.0.1\n");
    expect(fileText(project + "/127.0.0.1.hts").contains("Authorization"),
           "the old bundle holds a header line");
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the login wall opens the re-login window");
    QPointer<BrowserLoginWindow> win = shownLogin(app);
    expect(waitCookie(app, first), "the re-login window signs in");
    QPointer<QWebEngineProfile> oldProfile = findLoginProfile(app, project);
    const int privateHits = requests.filter("/private.html").size();

    if (win) {
        expect(clickButton(app, win, _LOGIN_CLEAR), "the re-login window has Clear login");
    }

    expect(staysOpen(app, win), "Clear login keeps the re-login window open");
    expect(oldProfile.isNull() && findLoginProfile(app, project) != nullptr, "Clear login gives the window a new profile");
    expect(waitCookie(app, first + 1) && !profileHas(app, first), "Clear login reloads the page signed out");
    const QByteArray suffixed = HTTraQt::profileValue(project, "CurrentUrl").toUtf8();
    expect(suffixed.contains("#httrack-bundle=127.0.0.1"), "the start address has the bundle suffix");
    expect(fileText(project + "/127.0.0.1.hts").contains("\tsid\t"), "Clear login keeps the project's bundle");
    expect(HTTraQt::profileValue(project, "CurrentUrl").toUtf8() == suffixed, "Clear login keeps the bundle suffix");
    expect(reloginAsks == 1 && boxes.isEmpty(), "Clear login asks nothing");

    if (win) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(staysOpen(app, win), "a second Clear login keeps the window open");
    expect(waitCookie(app, first + 2) && !profileHas(app, first + 1), "a second Clear login reloads the page signed out");
    expect(requests.filter("/private.html").size() == privateHits, "the crawl stays paused while the window is open");

    if (win) {
        clickButton(app, win, _LOGIN_DONE);
    }

    expect(waitEnd(app), "the mirror ends after Done");
    const QString fresh = QString("c%1=%1").arg(first + 2);
    expect(!requests.filter(QRegularExpression("^/private\\.html .*\\b" + fresh + "\\b")).isEmpty(),
           "Done resumes the crawl with the new login");
    const QByteArray bundle = fileText(project + "/127.0.0.1.hts");
    const QByteArray freshLine = cookieName(first + 2);
    expect(bundle.contains(freshLine), "the bundle Done rewrote stays after the mirror");
    expect(!bundle.contains(cookieName(first)) && !bundle.contains(cookieName(first + 1)),
           "the bundle holds no cookie of the cleared browser");
    expect(bundle.contains("Authorization"), "Done after Clear merges into the old bundle, so its header line stays");
    expect(fileText(project + "/cookies.txt").contains(freshLine), "cookies.txt keeps the new login's cookie");
    expect(HTTraQt::profileValue(project, "CurrentUrl").contains("#httrack-bundle=127.0.0.1"),
           "the start address keeps the bundle suffix");

    // Clear, then Cancel: the crawl goes on, and the bundle, its cookies and its suffix stay.
    reloginAsks = 0;
    int hits = loginHits;
    project = startMirror(app, base.path(), "cancel", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the second mirror opens the re-login window");
    win = shownLogin(app);
    expect(waitCookie(app, hits + 1), "the second re-login window signs in");

    if (win) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(staysOpen(app, win), "Clear login keeps the second re-login window open");
    expect(waitCookie(app, hits + 2), "the second window reloads its page");

    if (win) {
        win->close();
    }

    expect(waitEnd(app), "the mirror ends after Cancel");
    expect(fileText(project + "/127.0.0.1.hts").contains("\tsid\t"), "the bundle stays after Clear and Cancel");
    expect(fileText(project + "/cookies.txt").contains("\tsid\t"), "cookies.txt keeps the bundle's cookie after Clear");
    expect(HTTraQt::profileValue(project, "CurrentUrl").contains("#httrack-bundle=127.0.0.1"),
           "the start address keeps the bundle suffix after Clear");

    // Clear, then Done with no new cookie: the bundle stays, rewritten as after any login.
    reloginAsks = 0;
    hits = loginHits;
    project = startMirror(app, base.path(), "empty", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the empty-login mirror opens the re-login window");
    win = shownLogin(app);
    expect(waitCookie(app, hits + 1), "the empty-login window signs in");
    loginSetsCookie = false;

    if (win) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(staysOpen(app, win), "Clear login keeps the empty-login window open");
    expect(waitFor([hits]() {
        return loginHits >= hits + 2;
    }) && !profileHas(app, hits + 1), "the empty-login window reloads its page signed out");

    if (win) {
        clickButton(app, win, _LOGIN_DONE);
    }

    expect(waitEnd(app), "the mirror ends after Done with no login");
    loginSetsCookie = true;
    expect(QFile::exists(project + "/127.0.0.1.hts"), "the bundle survives a Done with no login");
    expect(HTTraQt::profileValue(project, "CurrentUrl").contains("#httrack-bundle=127.0.0.1"),
           "the start address keeps the suffix after a Done with no login");

    // Clear, then the mirror stops with the window open: the window closes and no login is applied.
    reloginAsks = 0;
    hits = loginHits;
    project = startMirror(app, base.path(), "stop", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the third mirror opens the re-login window");
    win = shownLogin(app);
    expect(waitCookie(app, hits + 1), "the third re-login window signs in");

    if (win) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(staysOpen(app, win), "Clear login keeps the third re-login window open");
    expect(waitCookie(app, hits + 2), "the third window reloads its page");
    const int resumed = requests.filter("/private.html").size();
    QMetaObject::invokeMethod(app, "onStopAll");
    expect(waitEnd(app), "the mirror ends on Stop");
    expect(waitFor([&win]() {
        return win.isNull();
    }), "the end of the mirror closes the re-login window");
    expect(requests.filter("/private.html").size() == resumed, "the stopped mirror does not resume");
    expect(fileText(project + "/127.0.0.1.hts").contains("\tsid\t"), "the bundle stays when the stopped mirror ends");
    expect(boxes.isEmpty(), "no warning shows");

    for (const QString &b : boxes) {
        std::printf("box: %s\n", qPrintable(b));
    }

    if (failures != 0) {
        for (const QString &r : requests) {
            std::printf("request: %s\n", qPrintable(r));
        }
    }

    std::printf("reloginclear: %s\n", failures == 0 ? "all tests passed" : "FAIL");
    std::fflush(nullptr);
    std::_Exit(exitCode()); // the main window is not torn down
#endif
}
