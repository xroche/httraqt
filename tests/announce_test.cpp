// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Screen readers are told each pause, resume and stop, the first error, the end of a mirror,
// and the options dialog's hints, but never a refresh that changes nothing.

#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextEdit>
#include "check.h"
#include "httraqt.h"
#include "FinalTab.h"
#include "mirrorend.h"
#include "OptionsDialog.h"
#include "ProgressTab.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
namespace
{
QStringList heardTexts;

void listen(QAccessibleEvent *event)
{
    if (event->type() == QAccessible::Announcement) {
        const auto *a = static_cast<QAccessibleAnnouncementEvent *>(event);
        const bool urgent = a->politeness() == QAccessible::AnnouncementPoliteness::Assertive;
        heardTexts << a->message() + (urgent ? " [urgent]" : "");
    }
}

// Did screen readers hear exactly @p want since the last call? Several texts are joined by " | ".
void heard(const QString &want, const char *what)
{
    const QString got = heardTexts.join(" | ");
    heardTexts.clear();

    if (got != want) {
        std::printf("  heard \"%s\", want \"%s\"\n", qPrintable(got), qPrintable(want));
    }

    expect(got == want, what);
}
}
#endif

int main(int argc, char **argv)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 8, 0)
    Q_UNUSED(argc)
    Q_UNUSED(argv)
    std::printf("announce: skipped, Qt before 6.8 cannot announce\n");
    return 77;
#else
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QAccessible::setActive(true);
    QAccessible::installUpdateHandler(listen);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[HTTraQt::ProgressPage]);
    const QString paused = app.translate(_PAUSED);
    const QString receiving = app.translate(_RECFILES);
    const QString stopping = app.translate(_STOPPING);

    app.global_opt = hts_create_opt();
    app.termine = false;
    app.initSInfo();
    app.SInfo.refresh = 1;
    app.currentTab = HTTraQt::ProgressPage;
    app.show();
    progress->show();

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    heard("", "a running mirror's refreshes");
    app.global_opt->state._hts_in_html_parsing = 1;
    progress->inProcessRefresh();
    expect(progress->inforun->text() != receiving, "the parse changes the status line");
    heard("", "a new phase of a running mirror");
    app.global_opt->state._hts_in_html_parsing = 0;

    hts_setpause(app.global_opt, 1);

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    heard(paused, "a pause, once over three refreshes");
    hts_setpause(app.global_opt, 0);
    progress->inProcessRefresh();
    progress->inProcessRefresh();
    heard(receiving, "the resume, once");

    app.SInfo.stat_errors = 1;
    progress->inProcessRefresh();
    heard(app.translate(_ERRORS) + " 1", "the first error");
    app.SInfo.stat_errors = 2;
    progress->inProcessRefresh();
    heard("", "a second error");

    app.soft_term_requested = 1;

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    heard(stopping, "Stop, once over three refreshes");
    app.soft_term_requested = 0;

    // The page hides when a mirror ends, so the next mirror starts afresh.
    progress->hide();
    progress->show();
    progress->inProcessRefresh();
    heard(app.translate(_ERRORS) + " 2", "the next mirror's first error, and no state change");

    // The options dialog during a mirror: a greyed page and refused rules.
    {
        OptionsDialog d(&app);
        d.show();
        QCoreApplication::processEvents();
        heardTexts.clear();
        QLabel *line = d.findChild<QLabel *>("labelLocked");
        QStringList locked;

        // The dialog opens on page 0, so visit it last.
        for (int i = 1; i <= d.pageList->count(); i++) {
            d.pageList->setCurrentRow(i % d.pageList->count());

            if (line->isVisible()) {
                locked << line->text();
            }
        }

        expect(!locked.isEmpty(), "a mirror greys some pages");
        heard(locked.join(" | "), "each greyed page, and no other");

        QTextEdit *rules = d.findChild<QTextEdit *>("scanList");
        rules->setPlainText("+*.png\n\"+*.jpg\"");
        heardTexts.clear();
        d.findChild<QPushButton *>("buttonOk")->click();
        heard(app.translate(_LIVE_RULES_BAD) + "\n\"+*.jpg\" [urgent]", "a refused rule, at once");
    }

    // Clean URLs greyed by the structure.
    hts_free_opt(app.global_opt);
    app.global_opt = nullptr;
    {
        OptionsDialog d(&app);
        QComboBox *structure = d.findChild<QComboBox *>("label1045");
        structure->setCurrentIndex(1); // before the dialog shows
        d.show();
        QCoreApplication::processEvents();
        heard("", "a dialog that opens with Clean URLs greyed");
        structure->setCurrentIndex(0);
        heardTexts.clear();
        structure->setCurrentIndex(1);
        heard(app.translate(_CLEAN_URLS_BLOCKED), "Clean URLs greyed by the structure");
        structure->setCurrentIndex(2);
        heard("", "a second structure that also greys Clean URLs");
    }

    // The end of the mirror.
    app.global_opt = hts_create_opt();
    app.currentTab = HTTraQt::ProgressPage;
    const MirrorEnd end = readMirrorEnd(app.global_opt);
    heardTexts.clear();
    QMetaObject::invokeMethod(&app, "threadFinished");
    const QString outcome = app.finalTab()->label1176->text();
    expect(!outcome.isEmpty(), "the end page shows the outcome");
    heard(app.translate(mirrorEndTitleId(end)) + "\n" + outcome, "the end of the mirror, with its outcome");

    return exitCode();
#endif
}
