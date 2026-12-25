// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QFileDialog>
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
#include <QWebEngineProfile>
#include "browserlogin.h"
#endif

static int failures = 0;
static QStringList boxes;
static QString deleting;  // the project file the Delete dialog picks, and then confirms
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
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
            d->onOk();
        } else if (QFileDialog *f = qobject_cast<QFileDialog *>(w)) {
            f->selectFile(deleting);
            QMetaObject::invokeMethod(f, "accept");
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w); m != nullptr && !deleting.isEmpty()) {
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
    expect(bundle.open(QIODevice::WriteOnly), "a bundle is made");
    bundle.close();
    const QString profileDir = loginProfileDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), project);
    const auto liveProfile = [app, &profileDir]() {
        return app->findChild<QWebEngineProfile *>(profileDir, Qt::FindDirectChildrenOnly);
    };
    const auto waitGone = [&profileDir]() {
        QDeadlineTimer deadline(30000);

        while (!deadline.hasExpired() && QFileInfo::exists(profileDir)) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        }

        return !QFileInfo::exists(profileDir);
    };

    BrowserLoginWindow *loginWindow = app->newLoginWindow(QUrl("about:blank"));
    expect(liveProfile() != nullptr && QFileInfo::exists(profileDir), "the login window uses the open project's profile");

    // Clear login also drops the project's bundles.
    QPushButton *clear = nullptr;

    for (QPushButton *b : loginWindow->findChildren<QPushButton *>()) {
        if (b->text() == app->translate(_LOGIN_CLEAR)) {
            clear = b;
        }
    }

    expect(clear != nullptr, "the login window has Clear login");

    if (clear != nullptr) {
        clear->click();
    }

    expect(!QFile::exists(bundle.fileName()), "Clear login drops the project's bundles");
    expect(liveProfile() == nullptr && waitGone(), "Clear login deletes the project's profile");

    // Delete project forgets the login, so a new project at that path starts signed out.
    app->newLoginWindow(QUrl("about:blank"));
    expect(liveProfile() != nullptr && QFileInfo::exists(profileDir), "a new login makes the profile again");
    QFile whtt(work.path() + "/site.whtt");
    expect(whtt.open(QIODevice::WriteOnly), "a project file is made");
    whtt.close();
    app->currentProject.clear();
    deleting = whtt.fileName();
    expect(QMetaObject::invokeMethod(app, "deleteProject"), "Delete project slot");
    deleting.clear();
    expect(!QFileInfo::exists(project), "the project is deleted");
    expect(liveProfile() == nullptr && waitGone(), "Delete project deletes the project's profile");
#endif

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
