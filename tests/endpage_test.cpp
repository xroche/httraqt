// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The end page's log button names and opens the error log when the mirror had errors.

#include <cstdio>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include "httraqt.h"
#include "FinalTab.h"
#include "LogDialog.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void write(const QString &name, const char *text)
{
    QFile f(name);
    expect(f.open(QIODevice::WriteOnly) && f.write(text) > 0, "the test writes a log");
}

// Clicks @p button and returns the title of the log window it opens over @p app, or "" when none opens.
static QString clickTitle(HTTraQt &app, QPushButton *button)
{
    button->click();
    LogDialog *log = app.findChild<LogDialog *>();
    const QString title = log ? log->windowTitle() : QString();
    delete log;
    return title;
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    QDir(tmp.path()).mkdir("p");
    write(tmp.path() + "/p/hts-log.txt", "12:00:00\tInfo: \tok\n");
    write(tmp.path() + "/p/hts-err.txt", "12:00:00\tError: \tbad\n");

    HTTraQt app(0, Qt::Window);
    app.currentWorkDir = tmp.path();
    app.currentProject = "p";
    FinalTab *end = static_cast<FinalTab *>(app.widgets[5]);
    QPushButton *button = end->findChild<QPushButton *>("label3");
    const QString log = cTranslator::translate(_VIEWLOG);
    const QString errLog = cTranslator::translate(_VIEWERRLOG);

    app.SInfo.stat_errors = 3;
    end->translateTab();
    expect(button->text() == log, "before any mirror ends, the button says View log");

    app.SInfo.stat_errors = 0;
    end->showEndState(MirrorEnd::Complete);
    expect(button->text() == log, "a mirror without errors keeps View log");
    expect(clickTitle(app, button) == cTranslator::translate(_VIEW_LOG), "it opens the log window on hts-log.txt");

    app.SInfo.stat_errors = 3;
    end->showEndState(MirrorEnd::Complete);
    expect(button->text() == errLog, "a mirror with errors says View error log");
    expect(clickTitle(app, button) == errLog, "it opens the log window on hts-err.txt");

    if (failures == 0) {
        std::printf("endpage: all checks passed\n");
    }

    return failures != 0;
}
