// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The whole browser login against httrack's blserver.py: Log in, Done, then a mirror that saves the protected page.
// Mode nologin mirrors the same address without the login, and must save the login wall instead.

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
#include "check.h"
#include "wizardtest.h"

#ifndef Q_OS_MACOS
static QByteArray script;  // automation.js, which fills and sends the login form
static bool withLogin = true;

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

static bool hasSid(HTTraQt *app)
{
    for (const QNetworkCookie &c : loginProfileCookies(app, app->currentProjectDir())) {
        if (c.name() == "sid") {
            return true;
        }
    }

    return false;
}

/// Logs in with the Log in button of the Options page, then presses Done.
static void logIn(wizard::Page page)
{
    if (page != wizard::Options || !withLogin) {
        return;
    }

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

    QObject::connect(view->page(), &QWebEnginePage::loadFinished, view, [view](bool) {
        view->page()->runJavaScript(QString::fromUtf8(script));
    });
    expect(waitFor([app, view]() {
        return view->url().path() == "/protected" && hasSid(app);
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
    withLogin = argc < 2 || QByteArray(argv[1]) != "nologin";
    const QString dir = argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString();
    const QString python = QStandardPaths::findExecutable("python3");

    if (python.isEmpty() || dir.isEmpty() || !QFile::exists(dir + "/blserver.py")) {
        std::printf("loginflow: needs python3 and httrack's tests/browserlogin, got [%s]\n", qPrintable(dir));
        return 77;
    }

    const QString work = QCoreApplication::applicationDirPath() + "/loginflow-" + (withLogin ? "login" : "nologin");
    QDir(work).removeRecursively();
    QDir().mkpath(work);
    QProcess server;
    server.start(python, {dir + "/blserver.py", "--port", "0", "--tls-port", "0", "--ready-file", work + "/ready"});
    QJsonObject ready;
    expect(waitFor([&]() {
        ready = QJsonDocument::fromJson(fileText(work + "/ready")).object();
        return !ready.isEmpty();
    }, 20000), "blserver.py starts");
    script = fileText(ready.value("automation_script").toString());
    const QString url = ready.value("http_localhost").toString() + "/protected";
    expect(!script.isEmpty() && url.startsWith("http://localhost:"), "blserver.py gives its address and script");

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

    const QString base = work + "/base";
    const QString project = base + "/site";
    wizard::app = app;
    wizard::sinceStep.start();
    expect(waitFor([&]() {
        wizard::fillWizard(url, base, "site", logIn);
        return wizard::step == wizard::MirrorStarted && app->currentTab != wizard::Confirm;
    }, 90000), "the mirror starts");
    expect(waitFor([app]() {
        return app->currentTab == wizard::Final;
    }, 90000), "the mirror ends");

    const QString saved = HTTraQt::profileValue(project, "CurrentUrl");
    const QString name = saved.section("#httrack-bundle=", 1).trimmed();

    if (withLogin) {
        expect(!name.isEmpty() && QFile::exists(project + "/" + name + ".hts"),
               "the bundle named by the address is in the project folder");
        expect(savedHas(project, "PROTECTED-OK"), "the mirror saves the protected page");
    } else {
        expect(name.isEmpty() && QDir(project).entryList({"*.hts"}).isEmpty(), "no login, no bundle");
        expect(savedHas(project, "id=\"login\""), "the mirror saves the login wall");
        expect(!savedHas(project, "PROTECTED-OK"), "the mirror without a login cannot save the protected page");
    }

    for (const QString &b : boxes) {
        std::printf("box: %s\n", qPrintable(b));
    }

    server.kill();
    server.waitForFinished();
    std::printf("loginflow %s: %s\n", withLogin ? "login" : "nologin", failures == 0 ? "all tests passed" : "FAIL");
    std::fflush(nullptr);
    std::_Exit(exitCode()); // the main window is not torn down
#endif
}
