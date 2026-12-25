// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QLineEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include <QPointer>
#include <QProcess>
#include <QWebEngineProfile>
#include "browserlogin.h"
#include "relogin.h"

struct LoginProbe {
    static void openQueue(HTTraQt *app) {
        app->reloginQueue.open();
    }
};

template <typename F> static bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}
#endif

static int failures = 0;
static QStringList boxes;
static bool deleting = false;  // answers Yes to the Delete question
static int yeses = 0;          // how many questions got Yes
static QString login = "john.doe";
static QString typed = "www.example.com/";

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)

    if (argc == 2 && QByteArray(argv[1]) == "quit-with-login") {
        QTemporaryDir work;
        app->currentWorkDir = work.path();
        app->currentProject = "site";
        app->newLoginWindow(QUrl("data:text/html,<p>signed in</p>"))->open();
        QTimer::singleShot(3000, app, [app]() {
            QMetaObject::invokeMethod(app, "quit");
        });
        return qapp.exec();
    }
#endif
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w); m != nullptr && deleting) {
            yeses++;
            m->button(QMessageBox::Yes)->click();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            boxes << m->text();
            m->accept();
        }
    });
    answer.start(50);

    tab->textEdit->clear();
    expect(QMetaObject::invokeMethod(tab, "onAddURL"), "Add URL slot");
    expect(boxes.isEmpty(), "Add URL takes a login with a dot");
    expect(tab->textEdit->toPlainText() == "http://john%2edoe:pw@www.example.com/\n", "Add URL puts the login before the host");

    // "http://" is a label beside the field, as in WinHTTrack.
    InsertUrlDialog *fresh = new InsertUrlDialog(app);
    expect(fresh->label1234->text().isEmpty() && fresh->labelScheme->text() == "http://", "the URL field starts empty");
    delete fresh;

    const struct {
        QString typed, expected;
    } adds[] = {{"http://www.a.com/", "www.a.com/\n"}, {"https://b.com/", "https://b.com/\n"}, {"", ""}, {"http://", ""},
        {"http://192.168.1.1:8080/", "192.168.1.1:8080/\n"}, {"http://[::1]:8080/", "[::1]:8080/\n"}};
    // No login, so the address goes in as typed.
    login.clear();

    for (const auto &a : adds) {
        typed = a.typed;
        tab->textEdit->clear();
        QMetaObject::invokeMethod(tab, "onAddURL");

        if (tab->textEdit->toPlainText() != a.expected) {
            std::printf("FAIL: Add URL with \"%s\" gives \"%s\"\n", qPrintable(a.typed), qPrintable(tab->textEdit->toPlainText()));
            failures++;
        }
    }

    expect(boxes.isEmpty(), "Add URL shows no error");

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nInsert URL\nInserer une URL\nURL:\nAdresse :\n");
    catalog.close();
    cTranslator tr;
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    fresh = new InsertUrlDialog(app);
    expect(fresh->windowTitle() == "Inserer une URL" && fresh->label1223->text() == "Adresse :", "the title and label are translated");
    delete fresh;

#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
    // Both login buttons open their window through newLoginWindow(), on the open project's profile.
    QTemporaryDir work;
    app->currentWorkDir = work.path();
    app->currentProject = "site";
    const QString project = app->currentProjectDir();
    QDir().mkpath(project + "/hts-cache");
    QDir().mkpath(project + "/hts-bundles");
    QFile bundle(project + "/hts-bundles/site.hts");
    const auto makeBundle = [&bundle]() {
        const bool made = bundle.open(QIODevice::WriteOnly);
        bundle.close();
        return made;
    };
    expect(makeBundle(), "a bundle is made");
    const auto clickClear = [app](BrowserLoginWindow *w) {
        for (QPushButton *b : w->findChildren<QPushButton *>()) {
            if (b->text() == app->translate(_LOGIN_CLEAR)) {
                b->click();
                return true;
            }
        }

        return false;
    };

    BrowserLoginWindow *loginWindow = app->newLoginWindow(QUrl("about:blank"));
    QPointer<QWebEngineProfile> profile = findLoginProfile(app, project);
    expect(profile != nullptr, "the login window uses the open project's profile");

    // Clear login also drops the project's bundles.
    expect(clickClear(loginWindow), "the login window has Clear login");
    expect(!QFile::exists(bundle.fileName()), "Clear login drops the project's bundles");
    expect(waitFor([&profile]() {
        return profile.isNull();
    }), "Clear login deletes the project's profile");

    // Clear during a mirror drops its queued login walls now, and its bundles when the mirror ends.
    expect(makeBundle(), "a bundle is made again");
    app->global_opt = hts_create_opt();
    LoginProbe::openQueue(app);
    yeses = 0;
    deleting = true;
    app->postRelogin(ReloginRequest{"a", "", QUrl("about:blank"), ""});
    app->postRelogin(ReloginRequest{"b", "", QUrl("about:blank"), ""});
    const auto shownLogin = [app]() {
        for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
            if (w->isVisible()) {
                return w;
            }
        }

        return static_cast<BrowserLoginWindow *>(nullptr);
    };
    expect(waitFor([&shownLogin]() {
        return shownLogin() != nullptr;
    }), "a login wall opens a login window");

    if (BrowserLoginWindow *w = shownLogin()) {
        clickClear(w);
    }

    waitFor([]() {
        return false;
    }, 1500);
    deleting = false;
    expect(yeses == 1 && shownLogin() == nullptr, "Clear login drops the queued login walls");
    expect(QFile::exists(bundle.fileName()), "the running mirror keeps its bundles");
    QMetaObject::invokeMethod(app, "threadFinished");
    expect(!QFile::exists(bundle.fileName()), "the bundles go when the mirror ends");

    // Delete project forgets the login, so a new project at that path starts signed out.
    app->newLoginWindow(QUrl("about:blank"));
    profile = findLoginProfile(app, project);
    expect(profile != nullptr, "a new login makes the profile again");
    QFile whtt(work.path() + "/site.whtt");
    expect(whtt.open(QIODevice::WriteOnly), "a project file is made");
    whtt.close();
    app->currentProject.clear();
    deleting = true;
    app->deleteProjectPath(whtt.fileName());
    deleting = false;
    expect(!QFileInfo::exists(project), "the project is deleted");
    expect(waitFor([&profile]() {
        return profile.isNull();
    }), "Delete project deletes the project's profile");

    // main() never deletes the main window, and quitting with a login window open must still exit cleanly.
    QProcess child;
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start(QCoreApplication::applicationFilePath(), QStringList("quit-with-login"));
    const bool ended = child.waitForFinished(120000);
    const QByteArray output = child.readAll();
    expect(ended && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0
           && !output.contains("still not deleted"), "quitting with a login window open exits cleanly");
#endif

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
