// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstdlib>
#include <QApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMessageBox>
#include <QTimer>
#include <tuple>
#include "includes/smokehook.h"
#include "includes/httraqt.h"
#include "includes/buttonPanel.h"
#include "includes/FinalTab.h"

namespace
{
enum Page { Options = 2, Confirm = 3, Final = 5 }; // order of HTTraQt::widgets
const qint64 timeoutMs = 5 * 60 * 1000;
const qint64 stuckMs = 30 * 1000; // a page that Next does not leave, such as Options with no address

void report(const QString &end)
{
    // stderr rather than qInfo(), which goes to the debugger on Windows.
    fputs(qPrintable("httraqt: smoke mirror " + end + "\n"), stderr);
    fflush(stderr);
}

QString endName(MirrorEnd end)
{
    switch (end) {
        case MirrorEnd::Complete:
            return "complete";

        case MirrorEnd::Capped:
            return "capped";

        case MirrorEnd::Stopped:
            return "stopped";

        case MirrorEnd::RolledBack:
            return "rolled back";

        default:
            return "failed";
    }
}
}


void failSmokeMirror(const QString &why)
{
    report("failed: " + why);
    std::_Exit(1); // a modal loop would eat QCoreApplication::exit()
}


void startSmokeMirror(HTTraQt *window, const QString &dir)
{
    static QElapsedTimer started, clicked;
    static int clickedOn = -1;
    started.start();

    QTimer *poll = new QTimer(window);
    QObject::connect(poll, &QTimer::timeout, window, [window] {
        if (QWidget *modal = QApplication::activeModalWidget()) {
            const QMessageBox *box = qobject_cast<QMessageBox *>(modal);
            failSmokeMirror("a box opened: " + (box != nullptr ? box->text() : modal->windowTitle()));
        }

        if (started.elapsed() > timeoutMs) {
            failSmokeMirror("timed out");
        }

        const int tab = window->currentTab;

        if (tab == clickedOn && clicked.elapsed() > stuckMs) {
            failSmokeMirror("stuck on page " + QString::number(tab));
        }

        if ((tab == Options || tab == Confirm) && tab != clickedOn) {
            clickedOn = tab;
            clicked.start();
            QTimer::singleShot(0, window->buttonsWidget->nextButton, &QAbstractButton::click);
        } else if (tab == Final) {
            if (const std::optional<MirrorEnd> end = static_cast<FinalTab *>(window->widgets[Final])->lastEnd()) {
                report(endName(*end));

                if (*end != MirrorEnd::Complete) {
                    std::_Exit(1);
                }

                QCoreApplication::exit(0);
            }
        }
    });
    poll->start(100);

    QTimer::singleShot(0, window, [window, dir] {
        if (!QFileInfo(dir).isDir()) {
            failSmokeMirror("no project folder " + dir);
        }

        std::ignore = window->openProjectPath(dir); // the poll catches the box it opens on a failure
    });
}
