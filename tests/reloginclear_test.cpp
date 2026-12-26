// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Clear login in the re-login window of a real mirror: Done, Cancel and Stop after it.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDeadlineTimer>
#include <QDir>
#include <QEventLoop>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkCookie>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include <QWebEngineProfile>
#include "httraqt.h"
#include "browserlogin.h"
#include "buttonPanel.h"
#include "loginbundle.h"

enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets

static int failures = 0;
static int reloginAsks = 0;
static QStringList requests;  // "path cookies" of each request the server got
static int loginHits = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        std::fflush(stdout);
        failures++;
    }
}

template <typename F> static bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}

/// "/" links to the private page, which needs a cookie the login page set, else redirects there.
/// Each visit of the login page sets a new cookie, cN=N.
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
        return "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nSet-Cookie: c" + n + "=" + n + "; Path=/\r\n"
               "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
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

/// Makes project NAME in BASE with the bundle of an old login, then starts its mirror through the wizard.
/// Returns the project folder.
static QString startMirror(HTTraQt *app, const QString &base, const QString &name, quint16 port)
{
    const QString project = base + "/" + name;
    LoginBundle old;
    old.url = QString("http://127.0.0.1:%1/").arg(port);
    old.hosts = "127.0.0.1";
    old.paste = "127.0.0.1\tFALSE\t/\tFALSE\t0\tsid\told\n";
    const LoginBundleResult check = loginBundleCheck(old);
    expect(check.ok && loginWriteBundles({old}, project + "/hts-bundles").isEmpty(), "the old login's bundle is written");

    int step = 0;
    QEventLoop loop;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]() {
        if (step == 0) {
            if (app->currentTab == Start) {
                step++;
            }

            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
        } else if (step == 1 && app->currentTab == NewProject) {
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText(name);
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 2 && app->currentTab == Options) {
            app->currentWorkDir = base;
            app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(check.url);
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 3 && app->currentTab == Confirm) {
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 4 && app->currentTab != Confirm) {
            loop.quit();
        }
    });
    QTimer::singleShot(60000, &loop, &QEventLoop::quit);
    timer.start(50);
    loop.exec();
    expect(step == 4, "the mirror starts");
    return project;
}

static bool waitEnd(HTTraQt *app)
{
    return waitFor([app]() {
        return app->currentTab == Final;
    }, 90000);
}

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

    // Clear twice, then Done: the crawl resumes with the newest login, which alone stays.
    const int first = loginHits + 1;
    QString project = startMirror(app, base.path(), "done", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the login wall opens the re-login window");
    BrowserLoginWindow *win = shownLogin(app);
    expect(waitCookie(app, first), "the re-login window signs in");
    QPointer<QWebEngineProfile> oldProfile = findLoginProfile(app, project);
    const int privateHits = requests.filter("/private.html").size();

    if (win != nullptr) {
        expect(clickButton(app, win, _LOGIN_CLEAR), "the re-login window has Clear login");
    }

    expect(shownLogin(app) == win && win != nullptr, "Clear login keeps the re-login window open");
    expect(oldProfile.isNull() && findLoginProfile(app, project) != nullptr, "Clear login gives the window a new profile");
    expect(waitCookie(app, first + 1) && !profileHas(app, first), "Clear login reloads the page signed out");
    expect(QFile::exists(project + "/hts-bundles/127.0.0.1.hts"), "the paused mirror keeps its bundle");

    if (shownLogin(app) == win && win != nullptr) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(shownLogin(app) == win && win != nullptr, "a second Clear login keeps the window open");
    expect(waitCookie(app, first + 2) && !profileHas(app, first + 1), "a second Clear login reloads the page signed out");
    expect(requests.filter("/private.html").size() == privateHits, "the crawl stays paused while the window is open");

    if (shownLogin(app) == win && win != nullptr) {
        clickButton(app, win, _LOGIN_DONE);
    }

    expect(waitEnd(app), "the mirror ends after Done");
    const QString fresh = QString("c%1=%1").arg(first + 2);
    expect(!requests.filter(QRegularExpression("^/private\\.html .*\\b" + fresh + "\\b")).isEmpty(),
           "Done resumes the crawl with the new login");
    const QByteArray bundle = fileText(project + "/hts-bundles/127.0.0.1.hts");
    const QByteArray freshLine = cookieName(first + 2);
    expect(bundle.contains(freshLine), "the bundle Done rewrote stays after the mirror");
    expect(!bundle.contains("\tsid\t") && !bundle.contains(cookieName(first)) && !bundle.contains(cookieName(first + 1)),
           "the bundle holds no cleared cookie");

    for (const QString &jar : {
                QString("/cookies.txt"), QString("/hts-cache/cookies.txt")
            }) {
        expect(!fileText(project + jar).contains("\tsid\t"), "cookies.txt loses the cleared cookie");
    }

    expect(fileText(project + "/cookies.txt").contains(freshLine), "cookies.txt keeps the new login's cookie");
    expect(HTTraQt::profileValue(project, "CurrentUrl").contains("#httrack-bundle=127.0.0.1"),
           "the start address keeps the bundle suffix");

    // Clear, then Cancel: the crawl goes on without a login, and the bundle goes when it ends.
    reloginAsks = 0;
    int hits = loginHits;
    project = startMirror(app, base.path(), "cancel", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the second mirror opens the re-login window");
    win = shownLogin(app);
    expect(waitCookie(app, hits + 1), "the second re-login window signs in");

    if (win != nullptr) {
        clickButton(app, win, _LOGIN_CLEAR);
    }

    expect(shownLogin(app) == win && win != nullptr, "Clear login keeps the second re-login window open");
    expect(waitCookie(app, hits + 2), "the second window reloads its page");

    if (win != nullptr) {
        win->close();
    }

    expect(waitEnd(app), "the mirror ends after Cancel");
    expect(reloginAsks == 1 && shownLogin(app) == nullptr, "Cancel after Clear asks for no other login");
    expect(!QFile::exists(project + "/hts-bundles/127.0.0.1.hts"), "the cleared bundle goes when the mirror ends");
    expect(!fileText(project + "/cookies.txt").contains("\tsid\t"), "the cleared cookie goes when the mirror ends");
    expect(!HTTraQt::profileValue(project, "CurrentUrl").contains("#httrack-bundle="),
           "the start address loses the bundle suffix");

    // Clear, then the mirror stops with the window open: the window closes and no login is applied.
    reloginAsks = 0;
    hits = loginHits;
    project = startMirror(app, base.path(), "stop", server.serverPort());
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }) && reloginAsks == 1, "the third mirror opens the re-login window");
    QPointer<BrowserLoginWindow> open = shownLogin(app);
    expect(waitCookie(app, hits + 1), "the third re-login window signs in");

    if (open) {
        clickButton(app, open, _LOGIN_CLEAR);
    }

    expect(open && open->isVisible(), "Clear login keeps the third re-login window open");
    expect(waitCookie(app, hits + 2), "the third window reloads its page");
    const int resumed = requests.filter("/private.html").size();
    QMetaObject::invokeMethod(app, "onStopAll");
    expect(waitEnd(app), "the mirror ends on Stop");
    expect(waitFor([&open]() {
        return open.isNull();
    }), "the end of the mirror closes the re-login window");
    expect(requests.filter("/private.html").size() == resumed, "the stopped mirror does not resume");
    expect(!QFile::exists(project + "/hts-bundles/127.0.0.1.hts"), "the cleared bundle goes when the stopped mirror ends");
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
    std::_Exit(failures == 0 ? 0 : 1); // the main window is not torn down
#endif
}
