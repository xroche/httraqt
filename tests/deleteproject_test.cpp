// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Delete moves projects to the trash, refuses folders that hold more than a mirror, and asks once for several projects.

#include <cstdio>
#include <deque>
#include <functional>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include "buttonPanel.h"
#include "check.h"
#include "httraqt.h"
#include "mirrorlock.h"
#include "projectfiles.h"
#include "usersettings.h"

namespace
{
HTTraQt *app;
// Each modal box takes the next answer.
std::deque<std::function<void(QDialog *)>> answers;
// seen holds each box's text, then its word list.
QStringList seen;
// Was the wait cursor up while the trash, then the permanent delete, was tried?
bool trashBusy;
bool removeBusy;

bool waitCursor()
{
    return QGuiApplication::overrideCursor() != nullptr && QGuiApplication::overrideCursor()->shape() == Qt::WaitCursor;
}

QString boxText(QDialog *d)
{
    if (QMessageBox *box = qobject_cast<QMessageBox *>(d)) {
        return box->text();
    }

    QLabel *above = d->findChild<QLabel *>("wordsAbove");
    QPlainTextEdit *list = d->findChild<QPlainTextEdit *>("wordList");
    return (above != nullptr ? above->text() : QString()) + "\n" + (list != nullptr ? list->toPlainText() : QString());
}

// Clicks the button labelled with the text @p id, or fails and cancels.
std::function<void(QDialog *)> press(int id)
{
    return [id](QDialog * d) {
        for (QAbstractButton *b : d->findChildren<QAbstractButton *>()) {
            if (QString(b->text()).remove('&') == cTranslator::translate(id) && b->isVisible()) {
                b->click();
                return;
            }
        }

        expect(false, qPrintable("a box has the button " + QString(cTranslator::translate(id))));
        d->reject();
    };
}

void cancel(QDialog *d)
{
    d->reject();
}

bool touch(const QString &path, const QByteArray &text = QByteArray())
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
}

QByteArray fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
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

// Is @p path a whole line of box @p i?
bool listed(int i, const QString &path)
{
    return seen.value(i).split('\n').contains(shown(path));
}

bool startsBox(int i, int id)
{
    return seen.value(i).startsWith(QString(cTranslator::translate(id)).section('\n', 0, 0));
}
}

int main(int argc, char **argv)
{
    // The other HTTraQt window of the test: it marks a mirror and waits to be killed.
    if (argc == 3 && QByteArray(argv[1]) == "--hold") {
        QCoreApplication core(argc, argv);
        MirrorLock lock;
        lock.hold(QString::fromLocal8Bit(argv[2]));
        std::printf("held\n");
        std::fflush(stdout);
        std::getchar();
        return 0;
    }

    // The test writes projects and a trash, so it runs only in the folder run_home.cmake made.
    const QString testDir = QFileInfo(qEnvironmentVariable("HTTRAQT_TEST_DIR")).canonicalFilePath();

    if (testDir.isEmpty()) {
        std::printf("deleteproject: skipped, no HTTRAQT_TEST_DIR\n");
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
    const QString base = testDir + "/work";
    expect(QDir().mkpath(base), "the base path is made");
    app->currentWorkDir = base;

    // A folder that gains an hts-cache while the question is open is not taken.
    expect(touch(testDir + "/work.whtt"), "a .whtt beside the base path");
    answers = {[&base](QDialog * d) {
        QDir().mkpath(base + "/hts-cache");
        press(_TRASH)(d);
    }, press(_OK)
              };
    seen.clear();
    app->deleteProjectPath(testDir + "/work.whtt");
    expect(seen.size() == 2 && startsBox(1, _DELETEERR) && QDir(base + "/hts-cache").exists() && QFile::exists(testDir + "/work.whtt"),
           "Delete checks the folder again after the question");

    // Several projects: one question, one report, and the base path, now holding an hts-cache, is refused.
    const ProjectRef a{base, "a"};
    const ProjectRef b{base, "b"};
    const ProjectRef keep{base, "keep"};
    expect(makeProject(a) && makeProject(b) && makeProject(keep), "three projects are made");
    app->buildTopIndex(base);
    expect(fileText(base + "/index.html").contains("\"a/index.html\""), "the top index lists a project");
    // A .whtt in a folder with the user's own index.html.
    const QString docs = testDir + "/docs";
    expect(QDir().mkpath(docs) && touch(docs + "/index.html", "mine") && touch(docs + "/old.whtt"), "a user folder with a .whtt");

    bool reportBusy = true;
    answers = {press(_TRASH), [&reportBusy](QDialog * d) {
        reportBusy = waitCursor();
        press(_OK)(d);
    }
              };
    seen.clear();
    app->deleteProjectPaths({a.whtt(), base, b.whtt(), docs + "/old.whtt"});
    expect(!reportBusy, "the report shows without the wait cursor");
    expect(seen.size() == 2 && startsBox(0, _TRASH_MANY) && listed(0, a.dir()) && listed(0, b.dir()) && listed(0, docs + "/old.whtt")
           && !listed(0, base), "the question lists the projects, not the base path");
    expect(startsBox(1, _NOT_DELETED) && listed(1, base) && !listed(1, a.dir()), "the report names the base path alone");
    expect(!QFileInfo::exists(a.dir()) && !QFileInfo::exists(b.dir()) && !QFileInfo::exists(a.whtt())
           && !QFileInfo::exists(docs + "/old.whtt"), "the projects left");
    expect(QDir(base + "/hts-cache").exists(), "the base path stays");
    expect(fileText(docs + "/index.html") == "mine", "the user's index.html is not rebuilt");
    const ProjectRef own{testDir + "/own", "p"};
    expect(makeProject(own) && touch(own.baseDir + "/index.html", "mine"), "a base path with the user's own index.html");
    app->currentWorkDir = own.baseDir;
    answers = {press(_TRASH)};
    app->deleteProjectPath(own.whtt());
    app->currentWorkDir = base;
    expect(!QFileInfo::exists(own.dir()) && fileText(own.baseDir + "/index.html") == "mine", "nor is the base path's");
    const QByteArray index = fileText(base + "/index.html");
    expect(!index.contains("\"a/index.html\"") && !index.contains("\"b/index.html\"") && index.contains("\"keep/index.html\""),
           "the top index drops the deleted projects and keeps the other");
#ifdef Q_OS_LINUX
    const QString trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Trash/files/";
    expect(QFile::exists(trash + "a/index.html") && QFile::exists(trash + "b/index.html"), "both projects are in the trash");
#endif

    // Cancel keeps every project.
    const ProjectRef x{base, "x"};
    const ProjectRef y{base, "y"};
    expect(makeProject(x) && makeProject(y), "two projects to keep");
    answers = {cancel};
    seen.clear();
    app->deleteProjectPaths({x.whtt(), y.whtt()});
    expect(seen.size() == 1 && QFileInfo::exists(x.dir()) && QFileInfo::exists(y.whtt()), "Cancel keeps several projects");

    // With no trash, a second question deletes them for good.
    bool (*const realTrash)(const QString &) = trashMover;
    projectRemover = [](const ProjectRef & p, QString * failed) {
        removeBusy = waitCursor();
        return removeProject(p, failed);
    };
    trashMover = [](const QString &) {
        trashBusy = waitCursor();
        return false;
    };
    bool askedBusy = true;
    answers = {press(_TRASH), [&askedBusy](QDialog * d) {
        askedBusy = waitCursor();
        press(_DELETE)(d);
    }
              };
    seen.clear();
    app->deleteProjectPaths({x.whtt(), y.whtt()});
    expect(trashBusy && removeBusy && !askedBusy, "the wait cursor shows while the projects go, not in a question");
    expect(seen.size() == 2 && startsBox(1, _DELETE_FOREVER_MANY) && listed(1, x.dir()) && listed(1, y.dir()),
           "with no trash, Delete asks once more about both");
    expect(!QFileInfo::exists(x.dir()) && !QFileInfo::exists(y.dir()), "and deletes them");

    const ProjectRef f{base, "f"};
    expect(makeProject(f), "one more project");
    trashBusy = removeBusy = false;
    askedBusy = true;
    answers = {press(_TRASH), [&askedBusy](QDialog * d) {
        askedBusy = waitCursor();
        press(_DELETE)(d);
    }
              };
    seen.clear();
    app->deleteProjectPath(f.whtt());
    expect(trashBusy && removeBusy && !askedBusy && QGuiApplication::overrideCursor() == nullptr, "and while one project goes");
    expect(seen.size() == 2 && startsBox(1, _DELETE_FOREVER) && !QFileInfo::exists(f.dir()), "one project with no trash is asked about too");

#ifndef Q_OS_WIN
    const ProjectRef linked{base, "linked"};
    const ProjectRef target{testDir + "/elsewhere", "t"};
    expect(makeProject(target) && QFile::link(target.dir(), linked.dir()) && touch(linked.whtt()), "a linked project");
    answers = {press(_TRASH), press(_DELETE)};
    seen.clear();
    app->deleteProjectPath(linked.whtt());
    expect(seen.size() == 2 && !QFileInfo(linked.dir()).isSymLink() && !QFileInfo::exists(linked.whtt())
           && QDir(target.dir() + "/hts-cache").exists(), "a linked project with no trash loses its link and .whtt, not its target");

    // A folder the user cannot write keeps its files, so the removal stops half way.
    const ProjectRef locked{base, "locked"};
    const QString stuck = locked.dir() + "/stuck";
    expect(makeProject(locked) && QDir().mkpath(stuck) && touch(stuck + "/page.html")
           && QFile::setPermissions(stuck, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "a project with a read-only folder");
    answers = {press(_TRASH), press(_DELETE)};
    seen.clear();
    app->deleteProjectPath(locked.whtt());
    QFile::setPermissions(stuck, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    // Root ignores the read-only folder.
    expect(geteuid() == 0 || (seen.size() == 3 && startsBox(2, _DELETE_PARTIAL_RIGHTS)), "a removal that stops half way asks to check the rights");
    expect(geteuid() == 0 || seen.value(2) == QString(cTranslator::translate(_DELETE_PARTIAL_RIGHTS)).arg(shown(stuck + "/page.html")),
           "and names the file it could not remove");
#endif
    trashMover = realTrash;
    projectRemover = removeProject;

    // One project gets the single question, and Cancel keeps it.
    const ProjectRef e{base, "e"};
    expect(makeProject(e), "a project to keep");
    answers = {cancel};
    seen.clear();
    app->deleteProjectPath(e.whtt());
    expect(seen.size() == 1 && startsBox(0, _TRASHCONF), "one project gets the single question");
    expect(QFileInfo::exists(e.whtt()) && QDir(e.dir() + "/hts-cache").exists(), "Cancel keeps it");

    // Refusals come before any question.
    answers = {press(_OK)};
    seen.clear();
    app->deleteProjectPath(base);
    expect(seen.size() == 1 && startsBox(0, _DELETEERR) && QDir(base + "/hts-cache").exists(), "Delete refuses the base path");

    const ProjectRef odd{base, "odd"};
    expect(makeProject(odd) && QFile::remove(odd.whtt()) && QDir().mkpath(odd.whtt() + "/data"), "a project whose .whtt is a folder");
    answers = {press(_OK)};
    seen.clear();
    app->deleteProjectPath(odd.dir());
    expect(seen.size() == 1 && startsBox(0, _DELETEERR) && QDir(odd.whtt() + "/data").exists() && QDir(odd.dir()).exists(),
           "Delete refuses a .whtt that is a folder");

    const ProjectRef old{base, "old"};
    expect(QDir().mkpath(old.dir()) && touch(old.dir() + "/linprofile.ini"), "a project with only a linprofile.ini");
    answers = {press(_OK)};
    seen.clear();
    app->deleteProjectPath(old.dir());
    expect(seen.size() == 1 && startsBox(0, _DELETEERR) && QFile::exists(old.dir() + "/linprofile.ini"), "Delete refuses what it cannot take");

#ifndef Q_OS_WIN
    // The running project is refused through a link, and so is a folder that holds it.
    expect(QFile::link(base, testDir + "/alias"), "a link to the base path");
    const ProjectRef outer{testDir + "/arch", "p"};
    expect(makeProject(outer) && QDir().mkpath(outer.dir() + "/sub") && QFile::link(outer.dir() + "/sub", base + "/inner"),
           "a running project linked from another folder");
    const int startTab = app->currentTab;
    app->currentTab = 2;

    for (const auto &[open, path] : {std::pair<QString, QString>{"e", testDir + "/alias/e.whtt"}, {"inner", outer.whtt()}}) {
        app->currentProject = open;
        answers = {press(_OK)};
        seen.clear();
        app->deleteProjectPath(path);
        expect(seen.size() == 1 && startsBox(0, _DELETE_OPEN), qPrintable("Delete refuses " + path + " while " + open + " runs"));
    }

    app->currentTab = startTab;
    expect(QDir(e.dir() + "/hts-cache").exists() && QDir(outer.dir() + "/hts-cache").exists(), "the running projects stay");
#endif

    // A mirror in another process is refused until that process ends, even by a crash.
    const auto holdIn = [&](QProcess & holder, const QString & relative) {
        // It runs in another folder and names the project by a relative path, as a relative base path does.
        holder.setWorkingDirectory(base);
        holder.start(QCoreApplication::applicationFilePath(), {"--hold", relative});
        return holder.waitForReadyRead(10000) && holder.readAll().startsWith("held");
    };
    const auto deleteAnswered = [&](const ProjectRef & p, int button) {
        answers = {press(button)};
        seen.clear();
        app->deleteProjectPath(p.whtt());
        return seen.size() == 1;
    };
    const ProjectRef other{base, "other"};
    const ProjectRef free{base, "free"};
    expect(makeProject(other) && makeProject(free), "a project another window mirrors, and one it does not");
    QProcess holder;
    expect(holdIn(holder, other.name + "/sub"), "the other window marks its mirror inside the project");
    expect(deleteAnswered(other, _OK) && startsBox(0, _DELETE_OPEN) && QDir(other.dir()).exists(),
           "Delete refuses a project that holds another window's mirror");
    expect(deleteAnswered(free, _TRASH) && !QFileInfo::exists(free.dir()), "Delete takes a project no window mirrors");
    holder.kill();
    holder.waitForFinished();
    expect(deleteAnswered(other, _TRASH) && !QFileInfo::exists(other.dir()), "Delete takes it once the other window crashed");

    // A mark whose folder is not written yet blocks nothing.
    const ProjectRef unnamed{base, "unnamed"};
    expect(makeProject(unnamed) && holdIn(holder, unnamed.name), "another window marks a mirror");
    const QString marks = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/mirrors";

    for (const QString &path : QDir(marks).entryList({"*.path"}, QDir::Files)) {
        QFile::remove(marks + "/" + path);
    }

    expect(deleteAnswered(unnamed, _TRASH) && !QFileInfo::exists(unnamed.dir()), "Delete takes a project when the mark names no folder");
    holder.kill();
    holder.waitForFinished();

    // Before page 2 the open project is deleted and closed, so Next on the project page cannot make it again.
    QComboBox *name = app->findChild<QComboBox *>("comboProjName");
    QLineEdit *basePath = app->findChild<QLineEdit *>("editBasePath");
    expect(name != nullptr && basePath != nullptr, "the project page has a name box and a base path");

    if (name == nullptr || basePath == nullptr) {
        return exitCode();
    }

    basePath->setText(base);

    // Page 0, the project picked by another name, then Next twice: the project page has no name to make.
    expect(app->currentTab == 0, "the wizard starts on page 0");
    app->currentProject = keep.name;
#ifdef Q_OS_WIN
    const QString keepPath = keep.whtt();
#else
    const QString keepPath = testDir + "/alias/keep.whtt";
#endif
    answers = {press(_TRASH)};
    seen.clear();
    app->deleteProjectPath(keepPath);
    expect(seen.size() == 1 && !QFileInfo::exists(keep.dir()) && app->currentProject.isEmpty(), "Delete takes and closes the open project on page 0");
    expect(!fileText(base + "/index.html").contains("\"keep/index.html\""), "the top index drops a project deleted alone");
    app->buttonsWidget->nextButton->click();
    answers = {press(_OK)};
    app->buttonsWidget->nextButton->click();
    expect(app->currentTab == 1 && !QFileInfo::exists(keep.dir()), "Next does not make it again");

    // Page 1, with the project's name typed.
    name->setEditText(e.name);
    app->currentProject = e.name;
    answers = {press(_TRASH)};
    seen.clear();
    app->deleteProjectPath(e.whtt());
    expect(seen.size() == 1 && !QFileInfo::exists(e.dir()) && app->currentProject.isEmpty() && name->currentText().isEmpty(),
           "Delete takes the open project on page 1 and empties its name");
    answers = {press(_OK)};
    app->buttonsWidget->nextButton->click();
    expect(app->currentTab == 1 && !QFileInfo::exists(e.dir()), "Next on page 1 does not make it again");

    // The file dialog says Delete and takes several projects.
    const ProjectRef p1{base, "p1"};
    const ProjectRef p2{base, "p2"};
    expect(makeProject(p1) && makeProject(p2), "two projects to pick");
    QStringList buttons;
    bool several = false;
    answers = {[&buttons, &several](QDialog * d) {
        if (QFileDialog *files = qobject_cast<QFileDialog *>(d)) {
            for (QPushButton *button : files->findChildren<QPushButton *>()) {
                buttons << button->text();
            }

            several = files->fileMode() == QFileDialog::ExistingFiles;
            // selectFile() leaves the name box alone while it has the focus.
            if (QWidget *focused = files->focusWidget()) {
                focused->clearFocus();
            }

            files->selectFile("\"p1.whtt\" \"p2.whtt\"");
            QMetaObject::invokeMethod(files, "accept", Qt::QueuedConnection);
        } else {
            d->reject();
        }
    }
              };
    seen.clear();
    app->delProjAct->trigger();
    expect(buttons.contains("Delete") && !buttons.contains("&Open"), "the delete dialog's button is Delete");
    expect(several && seen.size() == 2 && startsBox(1, _TRASH_MANY) && listed(1, p1.dir()) && listed(1, p2.dir())
           && QFileInfo::exists(p1.dir()), "the picked projects are asked about together, and Cancel keeps them");

    // A "&" in a recent path is shown, not taken as an Alt letter.
    const ProjectRef amp{base, "a&b"};
    const ProjectRef gone{base, "gone"};
    expect(makeProject(amp) && makeProject(gone), "a project with & in its name");
    userSettings().setValue("RecentProjects", QStringList{amp.whtt()});
    answers = {press(_TRASH)};
    app->deleteProjectPath(gone.whtt()); // any delete rebuilds the recent menu
    QString recentText;

    for (const QAction *act : app->findChildren<QAction *>()) {
        if (act->data().toString() == amp.whtt()) {
            recentText = act->text();
        }
    }

    expect(recentText == "&1 " + QDir::toNativeSeparators(amp.whtt()).replace('&', "&&"), "the recent path doubles its &");

    delete app;

    if (failures == 0) {
        std::printf("deleteproject: all checks passed\n");
    }

    return exitCode();
}
