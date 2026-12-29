// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Delete moves projects to the trash, refuses folders that hold more than a mirror, and asks once for several projects.

#include <cstdio>
#include <deque>
#include <functional>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QTimer>
#include "buttonPanel.h"
#include "check.h"
#include "httraqt.h"
#include "projectfiles.h"

namespace
{
HTTraQt *app;
// Each modal box takes the next answer.
std::deque<std::function<void(QDialog *)>> answers;
// The text of each box, its word list after a newline.
QStringList seen;

QString boxText(QDialog *d)
{
    if (QMessageBox *box = qobject_cast<QMessageBox *>(d)) {
        return box->text();
    }

    QLabel *above = d->findChild<QLabel *>("wordsAbove");
    QPlainTextEdit *list = d->findChild<QPlainTextEdit *>("wordList");
    return (above != nullptr ? above->text() : QString()) + "\n" + (list != nullptr ? list->toPlainText() : QString());
}

// Clicks the button that is not Cancel: the verb, or OK.
void pressVerb(QDialog *d)
{
    const QList<QAbstractButton *> buttons = d->findChildren<QAbstractButton *>();

    for (QAbstractButton *b : buttons) {
        if (b->text() != cTranslator::translate(_CANCEL) && b->isVisible()) {
            b->click();
            return;
        }
    }

    d->reject();
}

bool touch(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly);
}

QString fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

bool makeProject(const ProjectRef &p)
{
    return QDir().mkpath(p.dir() + "/hts-cache") && touch(p.dir() + "/hts-cache/winprofile.ini") && touch(p.dir() + "/index.html")
           && touch(p.whtt());
}

QString shown(const QString &path)
{
    return QDir::toNativeSeparators(path);
}
}

int main(int argc, char **argv)
{
    // The test writes into the home and its trash, so it runs only in the home run_home.cmake made.
    const QString testDir = qEnvironmentVariable("HTTRAQT_TEST_DIR");

    if (testDir.isEmpty() || !sameFolder(testDir, QDir::homePath())) {
        std::printf("deleteproject: skipped, HOME is not HTTRAQT_TEST_DIR\n");
        return 77;
    }

    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    app->show();

    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [] {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());

        if (d != nullptr && d->isVisible()) {
            seen << boxText(d);

            if (answers.empty()) {
                d->reject();
            } else {
                const std::function<void(QDialog *)> answer = answers.front();
                answers.pop_front();
                answer(d);
            }
        }
    });
    poll.start(50);

    // The trash of the test's home is on the projects' disk.
    const QString home = QDir::homePath();
    const QString base = home + "/work";
    app->currentWorkDir = base;
    const ProjectRef a{base, "a"};
    const ProjectRef b{base, "b"};
    const ProjectRef keep{base, "keep"};
    expect(makeProject(a) && makeProject(b) && makeProject(keep), "three projects are made");
    app->buildTopIndex(base);
    expect(fileText(base + "/index.html").contains("\"a/index.html\""), "the top index lists a project");
    // The home holds a mirror's hts-cache, as after an httrack run there, and must stay.
    expect(QDir().mkpath(home + "/hts-cache"), "the home has an hts-cache");

    answers = {pressVerb, pressVerb};
    seen.clear();
    app->deleteProjectPaths({a.whtt(), home, b.whtt()});
    expect(seen.size() == 2, "Delete asks once and reports once");
    expect(seen.value(0).startsWith(cTranslator::translate(_TRASH_MANY))
           && seen.value(0).contains(shown(a.dir())) && seen.value(0).contains(shown(b.dir()))
           && !seen.value(0).contains(shown(home) + "\n"), "the question lists the two projects, not the home");
    expect(seen.value(1).startsWith(cTranslator::translate(_NOT_DELETED)) && seen.value(1).contains(shown(home)),
           "the report names the home");
    expect(!QFileInfo::exists(a.dir()) && !QFileInfo::exists(b.dir()) && !QFileInfo::exists(a.whtt()), "both projects left");
    expect(QDir(home + "/hts-cache").exists(), "the home stays");
    const QString index = fileText(base + "/index.html");
    expect(!index.contains("\"a/index.html\"") && !index.contains("\"b/index.html\"") && index.contains("\"keep/index.html\""),
           "the top index drops the deleted projects and keeps the other");
#ifdef Q_OS_LINUX
    const QString trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Trash/files/";
    expect(QFile::exists(trash + "a/index.html") && QFile::exists(trash + "b/index.html"), "both projects are in the trash");

    // With no trash, a second question deletes them for good.
    const ProjectRef c{base, "c"};
    const ProjectRef d{base, "d"};
    expect(makeProject(c) && makeProject(d), "two more projects are made");
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    expect(touch(base + "/notrash"), "a file where the trash should be");
    qputenv("XDG_DATA_HOME", (base + "/notrash").toUtf8());
    answers = {pressVerb, pressVerb};
    seen.clear();
    app->deleteProjectPaths({c.whtt(), d.whtt()});
    qputenv("XDG_DATA_HOME", dataHome);
    expect(seen.size() == 2 && seen.value(1).startsWith(cTranslator::translate(_DELETE_FOREVER_MANY))
           && seen.value(1).contains(shown(c.dir())) && seen.value(1).contains(shown(d.dir())),
           "with no trash, Delete asks once more about both");
    expect(!QFileInfo::exists(c.dir()) && !QFileInfo::exists(d.dir()), "and deletes them");
#endif

    // One project gets the single question, and Cancel keeps it.
    const ProjectRef e{base, "e"};
    expect(makeProject(e), "a project to keep");
    answers = {[](QDialog * box) {
        box->reject();
    }
              };
    seen.clear();
    app->deleteProjectPath(e.whtt());
    expect(seen.size() == 1 && seen.value(0).startsWith(cTranslator::translate(_TRASHCONF)), "one project gets the single question");
    expect(QFileInfo::exists(e.whtt()) && QDir(e.dir() + "/hts-cache").exists(), "Cancel keeps it");

    // A protected folder is refused before any question.
    answers = {pressVerb};
    seen.clear();
    app->deleteProjectPath(home);
    expect(seen.size() == 1 && seen.value(0).startsWith(cTranslator::translate(_DELETEERR)), "Delete refuses the home");
    expect(QDir(home + "/hts-cache").exists(), "the home stays");

#ifndef Q_OS_WIN
    // The running project is refused through a link to the base path too.
    expect(QFile::link(base, home + "/alias"), "a link to the base path");
    app->currentProject = "e";
    const int startTab = app->currentTab;
    app->currentTab = 2;
    answers = {pressVerb};
    seen.clear();
    app->deleteProjectPath(home + "/alias/e.whtt");
    app->currentTab = startTab;
    expect(seen.size() == 1 && seen.value(0).startsWith(QString(cTranslator::translate(_DELETE_OPEN)).section('\n', 0, 0)),
           "Delete refuses the running project by another name");
    expect(QDir(e.dir() + "/hts-cache").exists(), "the running project stays");
#endif

    // Before page 2 the open project is deleted and closed, so Next on the project page cannot make it again.
    QComboBox *name = app->findChild<QComboBox *>("comboProjName");
    QLineEdit *basePath = app->findChild<QLineEdit *>("editBasePath");
    expect(name != nullptr && basePath != nullptr, "the project page has a name box and a base path");

    if (name == nullptr || basePath == nullptr) {
        return exitCode();
    }

    basePath->setText(base);

    // Page 0, then Next twice: the project page has no name to make.
    expect(app->currentTab == 0, "the wizard starts on page 0");
    app->currentProject = keep.name;
    answers = {pressVerb};
    seen.clear();
    app->deleteProjectPath(keep.whtt());
    expect(seen.size() == 1 && !QFileInfo::exists(keep.dir()) && app->currentProject.isEmpty(), "Delete takes and closes the open project on page 0");
    app->buttonsWidget->nextButton->click();
    answers = {pressVerb};
    app->buttonsWidget->nextButton->click();
    expect(app->currentTab == 1 && !QFileInfo::exists(keep.dir()), "Next does not make it again");

    // Page 1, with the project's name typed.
    name->setEditText(e.name);
    app->currentProject = e.name;
    answers = {pressVerb};
    seen.clear();
    app->deleteProjectPath(e.whtt());
    expect(seen.size() == 1 && !QFileInfo::exists(e.dir()) && app->currentProject.isEmpty() && name->currentText().isEmpty(),
           "Delete takes the open project on page 1 and empties its name");
    answers = {pressVerb};
    app->buttonsWidget->nextButton->click();
    expect(app->currentTab == 1 && !QFileInfo::exists(e.dir()), "Next on page 1 does not make it again");

    expect(!fileText(base + "/index.html").contains("\"keep/index.html\""), "the top index drops a project deleted alone");

    delete app;

    if (failures == 0) {
        std::printf("deleteproject: all checks passed\n");
    }

    return exitCode();
}
