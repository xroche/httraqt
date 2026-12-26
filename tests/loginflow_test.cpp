// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Tests the browser login against blserver.py, with a no-login control.
// The nodisk mode checks that a login leaves no cookie and no browser profile under the home.

#include <QDeadlineTimer>
#include <QDirIterator>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkCookie>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QTextCursor>
#include <QWebEnginePage>
#include <QWebEngineView>
#include "browserlogin.h"
#include "usersettings.h"
#include "check.h"
#include "wizardtest.h"

#ifndef Q_OS_MACOS
// Markers of httrack's tests/browserlogin/blserver.py: its /protected page, and its LOGIN_FORM.
static const QByteArray protectedMarker = "PROTECTED-OK";
static const QByteArray loginFormMarker = "<form id=\"login\"";
static QByteArray automationJs;  // fills and sends the login form
static bool withLogin = true;
static bool noDisk = false;
static QString home;  // nodisk: the fresh home that HOME and XDG_* point at
static QStringList beforeLogin;
static bool listed = false;

template <typename F> static bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}

static QByteArray fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

/// Does a page the mirror saved in PROJECT hold TEXT?
static bool savedHas(const QString &project, const QByteArray &text)
{
    QDirIterator it(project, {"*.html"}, QDir::Files, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        const QString path = it.next();

        if (!path.contains("/hts-cache/") && fileText(path).contains(text)) {
            return true;
        }
    }

    return false;
}

/// Lists every file and folder under DIR, relative to it.
static QStringList entriesUnder(const QString &dir)
{
    QStringList out;
    QDirIterator it(dir, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        out << QDir(dir).relativeFilePath(it.next());
    }

    out.sort();
    return out;
}

static bool loggedIn(HTTraQt *app)
{
    for (const QNetworkCookie &c : loginProfileCookies(app, app->currentProjectDir())) {
        if (c.name() == "sid") {
            return true;
        }
    }

    return false;
}

static void logIn()
{
    HTTraQt *app = wizard::app;
    QTextEdit *box = app->widgets[wizard::Options]->findChild<QTextEdit *>("textEdit");
    box->moveCursor(QTextCursor::Start);
    app->widgets[wizard::Options]->findChild<QPushButton *>("loginButton")->click();
    QPointer<BrowserLoginWindow> win;

    for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
        if (w->isVisible()) {
            win = w;
        }
    }

    QWebEngineView *view = win ? win->findChild<QWebEngineView *>() : nullptr;
    expect(view != nullptr, "Log in opens a browser window");

    if (view == nullptr) {
        return;
    }

    // automation.js runs on every loadFinished, so it must be idempotent.
    QObject::connect(view->page(), &QWebEnginePage::loadFinished, view, [view](bool) {
        view->page()->runJavaScript(QString::fromUtf8(automationJs));
    });
    expect(waitFor([app, view]() {
        return view->url().path() == "/protected" && loggedIn(app);
    }), "the login form signs in and lands on the protected page");

    for (QPushButton *b : win->findChildren<QPushButton *>()) {
        if (b->text() == app->translate(_LOGIN_DONE)) {
            b->click();
        }
    }

    expect(waitFor([box]() {
        return box->toPlainText().contains("#httrack-bundle=");
    }), "Done adds the bundle suffix to the address");
}

static void setup(wizard::Page p)
{
    if (p == wizard::Options && withLogin) {
        if (noDisk) {
            beforeLogin = entriesUnder(home);
            listed = true;
        }

        logIn();
    }
}
#endif

int main(int argc, char **argv)
{
#ifdef Q_OS_MACOS
    (void) argc;
    (void) argv;
    std::printf("loginflow: the login browser needs a display on macOS\n");
    return 77;
#else
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    const QByteArray mode = argc > 1 ? QByteArray(argv[1]) : QByteArray();

    if (mode != "login" && mode != "nologin" && mode != "nodisk") {
        std::printf("usage: loginflow login|nologin|nodisk BLSERVER_DIR PYTHON3\n");
        return 1;
    }

#ifdef Q_OS_WIN

    if (mode == "nodisk") {
        std::printf("loginflow nodisk: Windows keeps app data in known folders, which HOME does not move\n");
        return 77;
    }

#endif
    withLogin = mode != "nologin";
    noDisk = mode == "nodisk";
    const QString blserverDir = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
    const QString python = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();

    if (python.isEmpty() || !QFile::exists(python) || blserverDir.isEmpty() || !QFile::exists(blserverDir + "/blserver.py")) {
        std::printf("loginflow: needs Python 3 and httrack's tests/browserlogin, got [%s] [%s]\n", qPrintable(python),
                    qPrintable(blserverDir));
        return 77;
    }

    const QString work = QCoreApplication::applicationDirPath() + "/loginflow-" + mode;
    QDir(work).removeRecursively();
    QDir().mkpath(work);

    if (noDisk) {
        home = work + "/home";
        qputenv("HOME", QFile::encodeName(home));
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(home + "/.config"));
        qputenv("XDG_CACHE_HOME", QFile::encodeName(home + "/.cache"));
        qputenv("XDG_DATA_HOME", QFile::encodeName(home + "/.local/share"));
        QDir().mkpath(home);
    }

    QProcess server;
    server.start(python, {blserverDir + "/blserver.py", "--port", "0", "--tls-port", "0", "--ready-file", work + "/ready"});
    QJsonObject ready;
    expect(waitFor([&]() {
        ready = QJsonDocument::fromJson(fileText(work + "/ready")).object();
        return !ready.isEmpty();
    }, 20000), "blserver.py starts");
    automationJs = fileText(ready.value("automation_script").toString());
    const QString url = ready.value("http_localhost").toString() + "/protected";
    expect(!automationJs.isEmpty() && url.startsWith("http://localhost:"), "blserver.py gives its address and script");

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->show();
    hts_init();
    QStringList boxes;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [&boxes]() {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << m->text();
            QAbstractButton *no = m->button(QMessageBox::No);
            no != nullptr ? no->click() : m->accept();
        }
    });
    answer.start(50);

    // nodisk: the mirror goes under the home, where the app puts it by default.
    const QString base = noDisk ? QString(home + "/websites") : QString(work + "/base");
    const QString project = base + "/site";
    wizard::app = app;
    wizard::sinceStep.start();
    expect(waitFor([&]() {
        wizard::fillWizard(url, base, "site", setup);
        return wizard::step == wizard::MirrorStarted;
    }, 90000), "the mirror starts");
    expect(waitFor([app]() {
        return app->currentTab == wizard::Final;
    }, 90000), "the mirror ends");

    const QString savedUrl = HTTraQt::profileValue(project, "CurrentUrl");
    const QString bundle = savedUrl.section("#httrack-bundle=", 1).trimmed();

    if (withLogin) {
        expect(!bundle.isEmpty() && QFile::exists(project + "/" + bundle + ".hts"),
               "the bundle named by the address is in the project folder");
        expect(savedHas(project, protectedMarker), "the mirror saves the protected page");
    } else {
        expect(bundle.isEmpty() && QDir(project).entryList({"*.hts"}).isEmpty(), "no login, no bundle");
        expect(savedHas(project, loginFormMarker), "the mirror saves the login form");
        expect(!savedHas(project, protectedMarker), "the mirror without a login cannot save the protected page");
    }

    if (withLogin) {
        const QString cookies = app->translate(_LOGIN_COOKIES).section("%d", 0, 0);
        expect(boxes.size() == 1 && boxes.value(0).startsWith(cookies), "the only box is the cookie count");
    } else {
        expect(boxes.isEmpty(), "the mirror without a login shows no box");
    }

    for (const QString &b : boxes) {
        std::printf("box: %s\n", qPrintable(b));
    }

    if (noDisk) {
        QByteArray sid;

        for (const QNetworkCookie &c : loginProfileCookies(app, project)) {
            if (c.name() == "sid") {
                sid = c.value();
            }
        }

        expect(sid.size() >= 8, "the login gives a session cookie to look for");
        expect(listed, "the home is listed before the login");
        // Allowed: the settings file, and the mirror's base folder, whose bundle and cookies.txt hold the cookie by design.
        const QString settings = QDir(home).relativeFilePath(userSettings().fileName());
        // The way the app quits: close() asks quit(), which ends exec().
        QTimer::singleShot(0, app, &QWidget::close);
        QTimer::singleShot(60000, []() {
            QCoreApplication::exit(2);
        });
        expect(qapp.exec() == 0, "closing the main window quits the app");
        delete app;

        for (const QString &path : entriesUnder(home)) {
            const bool mirror = path == "websites" || path.startsWith("websites/");
            const bool allowed = mirror || beforeLogin.contains(path) || settings == path || settings.startsWith(path + "/");

            if (path.endsWith("QtWebEngine")) {
                std::printf("FAIL: a QtWebEngine profile folder is under the home: %s\n", qPrintable(path));
                failures++;
            } else if (!allowed && !path.contains("/QtWebEngine/")) {
                std::printf("FAIL: the login left a file under the home: %s\n", qPrintable(path));
                failures++;
            }

            if (!mirror && fileText(home + "/" + path).contains(sid)) {
                std::printf("FAIL: the session cookie is on disk in %s\n", qPrintable(path));
                failures++;
            }
        }
    }

    server.kill();
    server.waitForFinished();
    std::printf("loginflow %s: %s\n", mode.constData(), failures == 0 ? "all tests passed" : "FAIL");
    std::fflush(nullptr);
    std::_Exit(exitCode()); // the main window is not torn down
#endif
}
