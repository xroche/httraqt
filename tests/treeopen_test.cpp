// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Which files does a tree double-click open at once, and which ask first?

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeView>
#include <QUrl>
#include "httraqt.h"
#include "translator.h"
#include "testdir.h"

namespace
{
HTTraQt *app;
QList<QUrl> opened;
QStringList asked;
QMessageBox::StandardButton answer;

[[noreturn]] void fail(const QString &why)
{
    std::printf("FAIL: %s\n", qPrintable(why));
    std::fflush(nullptr);
    std::_Exit(1);
}

bool fakeOpener(const QUrl &url)
{
    opened << url;
    return true;
}

void answerBox()
{
    QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());

    if (m == nullptr) {
        return;
    }

    asked << m->text();

    if (m->defaultButton() != m->button(QMessageBox::No)) {
        fail("the question's default is not No");
    }

#ifdef Q_OS_WIN
    const QString accept = cTranslator::translate(_YES), reject = cTranslator::translate(_NO);
#else
    const QString accept = cTranslator::translate(_OPEN), reject = cTranslator::translate(_CANCEL);
#endif

    const QStringList shown{m->windowTitle(), m->button(QMessageBox::Yes)->text().remove('&'),
                            m->button(QMessageBox::No)->text().remove('&')};
#ifdef Q_OS_MACOS
    const QString title; // macOS shows no title
#else
    const QString title = PROGRAM_NAME;
#endif

    if (shown != QStringList{title, accept, reject}) {
        fail("the question has the program name as title, and Open and Cancel outside Windows: " + shown.join(" | "));
    }

    m->button(answer)->click();
}

/// Did double-clicking @p name ask and open? @p reply answers the question. A @p target makes @p name a link to it.
QString open(const QString &dir, const QString &name, QMessageBox::StandardButton reply, const char *target = nullptr)
{
    QFile f(dir + "/" + name);

    if (target != nullptr ? !QFile::link(dir + "/" + target, f.fileName()) : !f.open(QIODevice::WriteOnly)) {
        fail("cannot write " + name);
    }

    f.close();
    opened.clear();
    asked.clear();
    answer = reply;
    emit app->dirView->doubleClicked(app->dModel.index(dir + "/" + name));

    if (!asked.isEmpty() && asked != QStringList{cTranslator::translate(_OPENFILEQ).arg(QChar(0x2068) + name + QChar(0x2069))}) {
        fail("the question does not name " + name + ": " + asked.join("|"));
    }

    if (!opened.isEmpty() && opened != QList<QUrl>{QUrl::fromLocalFile(dir + "/" + name)}) {
        fail("opened something else than " + name);
    }

    return QString(asked.isEmpty() ? "" : "asked ") + (opened.isEmpty() ? "kept" : "opened");
}

void run()
{
    const QString dir = testDir() + "/treeopen";
    QDir(dir).removeRecursively();

    if (!QDir().mkpath(dir)) {
        fail("cannot create the folder");
    }

    app->urlOpener = fakeOpener;
    const struct {
        const char *name;
        QMessageBox::StandardButton reply;
        const char *expected;
    } cases[] = {
        {"index.html", QMessageBox::No, "opened"},
        {"PAGE.HTM", QMessageBox::No, "opened"},
        {"logo.Svg", QMessageBox::No, "opened"},
        {"photo.jpeg", QMessageBox::No, "opened"},
        {"notes.txt", QMessageBox::No, "opened"},
        {"page.v2.html", QMessageBox::No, "opened"},
        {"setup.exe", QMessageBox::No, "asked kept"},
        {"setup.exe", QMessageBox::Yes, "asked opened"},
        {"photo.png.exe", QMessageBox::No, "asked kept"}, // only the last extension counts
        {"run.bat", QMessageBox::No, "asked kept"},
        {"app.desktop", QMessageBox::No, "asked kept"},
        {"script.js", QMessageBox::No, "asked kept"},
        {"README", QMessageBox::No, "asked kept"},
#ifndef Q_OS_WIN // Windows drops the trailing dot
        {"photo.png.", QMessageBox::No, "asked kept"},
#endif
    };

    for (const auto &c : cases) {
        const QString got = open(dir, c.name, c.reply);

        if (got != c.expected) {
            fail(QString("%1 answered %2: %3, expected %4").arg(c.name, c.reply == QMessageBox::Yes ? "Yes" : "No", got, c.expected));
        }
    }

#ifndef Q_OS_WIN // QFile::link makes a .lnk shortcut there
    if (open(dir, "link.html", QMessageBox::No, "setup.exe") != "asked kept") {
        fail("a link named .html opens with no question");
    }
#endif

    std::printf("treeopen: all checks passed\n");
    std::fflush(nullptr);
    std::_Exit(0); // the main window is not torn down
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    app->show();

    QTimer boxes;
    QObject::connect(&boxes, &QTimer::timeout, &boxes, answerBox);
    boxes.start(20);

    QTimer::singleShot(0, app, run);
    return qapp.exec();
}
