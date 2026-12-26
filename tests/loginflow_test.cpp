// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Tests the browser login against blserver.py, with a no-login control.
// The nodisk mode checks that a login leaves no browser profile, and no cookie outside the mirror.

#include <QDeadlineTimer>
#include <QDirIterator>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QMessageBox>
#include <QNetworkCookie>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QTextCursor>
#include <QWebEnginePage>
#include <QWebEngineView>
#include "browserlogin.h"
#include "check.h"
#include "wizardtest.h"

#ifndef Q_OS_MACOS
// Markers of httrack's tests/browserlogin/blserver.py: its /protected page, and its LOGIN_FORM.
static const QByteArray protectedMarker = "PROTECTED-OK";
static const QByteArray loginFormMarker = "<form id=\"login\"";
static QByteArray automationJs;  // fills and sends the login form
static bool withLogin = true;
static QString beforeFile;  // nodisk-child: lists its work folder there before the login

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
        if (!beforeFile.isEmpty()) {
            QFile f(beforeFile);
            expect(f.open(QIODevice::WriteOnly) && f.write(entriesUnder(QDir::currentPath()).join('\n').toUtf8()) > 0,
                   "the child lists its work folder before the login");
        }

        logIn();
    }
}

/// Runs the login in a child with its home, temp and working folders in WORK, then scans WORK once it has exited.
static int noDiskCheck(const QString &blserverDir, const QString &python)
{
    const QString work = QCoreApplication::applicationDirPath() + "/loginflow-nodisk";
    const QString home = work + "/home";
    QDir(work).removeRecursively();
    QDir().mkpath(home);
    QDir().mkpath(work + "/tmp");
    QDir().mkpath(work + "/run");
    QFile::setPermissions(work + "/run", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("HOME", home);
    env.insert("TMPDIR", work + "/tmp");
    env.insert("XDG_RUNTIME_DIR", work + "/run");

    // Unset, so that whatever honours them writes under the home.
    for (const char *xdg : {
                "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME"
            }) {
        env.remove(xdg);
    }

    QProcess child;
    child.setProcessEnvironment(env);
    child.setWorkingDirectory(work);
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start(QCoreApplication::applicationFilePath(), {"nodisk-child", blserverDir, python});
    const bool finished = child.waitForFinished(240000);

    if (!finished) {
        child.kill();
        child.waitForFinished();
    }

    expect(finished && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0,
           "the login run passes and exits");

    QMap<QByteArray, QByteArray> cookies;  // name to value

    for (QByteArray line : fileText(home + "/websites/site/cookies.txt").split('\n')) {
        if (line.startsWith("#HttpOnly_")) {
            line = line.mid(10);
        }

        const QList<QByteArray> f = line.trimmed().split('\t');

        if (!line.startsWith('#') && f.size() == 7 && !f[6].isEmpty()) {
            cookies[f[5]] = f[6];
        }
    }

    // Every cookie blserver.py sets on a plain HTTP login.
    for (const char *name : {
                "sid", "persist", "domcookie", "jsvisible", "strict"
            }) {
        if (!cookies.contains(name)) {
            std::printf("FAIL: cookies.txt lacks the login cookie %s\n", name);
            failures++;
        }
    }

    const QString beforePath = "before.txt";
    expect(QFile::exists(work + "/" + beforePath), "the child writes its pre-login list, before.txt");
    const QStringList before = QString::fromUtf8(fileText(work + "/" + beforePath)).split('\n');
    // The mirror keeps the cookie by design, in its bundle and cookies.txt.
    const QString project = "home/websites/site";
    const QStringList topIndex = {
        "home/websites/index.html", "home/websites/backblue.gif", "home/websites/fade.gif",
        "home/websites/site.whtt"
    };

    for (const QString &path : entriesUnder(work)) {
        const bool mirror = path == project || path.startsWith(project + "/");
        const bool allowed = mirror || topIndex.contains(path) || before.contains(path) || path == beforePath;

        if (path.endsWith("QtWebEngine")) {
            std::printf("FAIL: a QtWebEngine profile folder is in the work folder: %s\n", qPrintable(path));
            failures++;
        } else if (!allowed && !path.contains("/QtWebEngine/")) {
            std::printf("FAIL: the login left a file in the work folder: %s\n", qPrintable(path));
            failures++;
        }

        const QByteArray text = mirror ? QByteArray() : fileText(work + "/" + path);

        for (auto c = cookies.cbegin(); c != cookies.cend(); ++c) {
            if (text.contains(c.value())) {
                std::printf("FAIL: the login cookie %s is on disk in %s\n", c.key().constData(), qPrintable(path));
                failures++;
            }
        }
    }

    std::printf("loginflow nodisk: %s\n", failures == 0 ? "all tests passed" : "FAIL");
    return exitCode();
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

    if (mode != "login" && mode != "nologin" && mode != "nodisk" && mode != "nodisk-child") {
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
    const bool child = mode == "nodisk-child";
    const QString blserverDir = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
    const QString python = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();

    if (python.isEmpty() || !QFile::exists(python) || blserverDir.isEmpty() || !QFile::exists(blserverDir + "/blserver.py")) {
        std::printf("loginflow: needs Python 3 and httrack's tests/browserlogin, got [%s] [%s]\n", qPrintable(python),
                    qPrintable(blserverDir));
        return 77;
    }

    if (mode == "nodisk") {
        return noDiskCheck(blserverDir, python);
    }

    const QString work = child ? QDir::currentPath() : QCoreApplication::applicationDirPath() + "/loginflow-" + mode;

    if (child) {
        beforeFile = work + "/before.txt";
    }

    if (!child) {
        QDir(work).removeRecursively();
        QDir().mkpath(work);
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

    // nodisk-child: the mirror goes under the home, where the app puts it by default.
    const QString base = child ? QString(QDir::homePath() + "/websites") : QString(work + "/base");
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

    if (child) {
        // Quit as a user does, because quitting may write files.
        QTimer::singleShot(0, app, &QWidget::close);
        QTimer::singleShot(60000, []() {
            QCoreApplication::exit(2);
        });
        expect(qapp.exec() == 0, "closing the main window quits the app");
        delete app;
    }

    server.kill();
    server.waitForFinished();
    std::printf("loginflow %s: %s\n", mode.constData(), failures == 0 ? "all tests passed" : "FAIL");
    std::fflush(nullptr);

    if (child) {
        return exitCode();
    }

    std::_Exit(exitCode()); // the main window is not torn down
#endif
}
