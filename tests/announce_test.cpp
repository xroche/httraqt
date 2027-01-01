// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Screen readers are told each pause, resume and stop, the first error, the end of a mirror,
// and the options dialog's hints, but never a refresh that changes nothing.

#include <algorithm>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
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
QList<QObject *> heardFrom;

void listen(QAccessibleEvent *event)
{
    if (event->type() == QAccessible::Announcement) {
        const auto *a = static_cast<QAccessibleAnnouncementEvent *>(event);
        const bool urgent = a->politeness() == QAccessible::AnnouncementPoliteness::Assertive;
        heardTexts << a->message() + (urgent ? " [urgent]" : "");
        heardFrom << event->object();
    }
}

// Did screen readers hear exactly @p want from @p from since the last call? Several texts are joined by " | ".
void expectHeard(const QString &want, const char *what, const QObject *from = nullptr)
{
    const QString got = heardTexts.join(" | ");
    const bool fromRight = std::all_of(heardFrom.cbegin(), heardFrom.cend(), [from](const QObject * o) {
        return o == from;
    });
    heardTexts.clear();
    heardFrom.clear();

    if (got != want) {
        std::printf("  heard \"%s\", want \"%s\"\n", qPrintable(got), qPrintable(want));
    }

    expect(got == want && fromRight, what);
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
    ProgressTab *progress = app.progressTab();
    const QString paused = app.translate(_PAUSED);
    const QString receiving = app.translate(_RECFILES);
    const QString stopping = app.translate(_STOPPING);

    app.engine.setOpt(hts_create_opt());
    app.engine.ended = false;
    app.engine.resetInfo();
    app.engine.info.refresh = 1;
    app.currentTab = HTTraQt::ProgressPage;
    app.show();
    progress->show();

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    expectHeard("", "a running mirror's refreshes");
    app.engine.opt()->state._hts_in_html_parsing = 1;
    progress->inProcessRefresh();
    expect(progress->inforun->text() != receiving, "the parse changes the status line");
    expectHeard("", "a new phase of a running mirror");
    app.engine.opt()->state._hts_in_html_parsing = 0;

    hts_setpause(app.engine.opt(), 1);

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    expectHeard(paused, "a pause, once over three refreshes", progress->inforun);
    hts_setpause(app.engine.opt(), 0);
    progress->inProcessRefresh();
    progress->inProcessRefresh();
    expectHeard(receiving, "the resume, once", progress->inforun);

    app.engine.info.stat_errors = 1;
    progress->inProcessRefresh();
    expectHeard(app.translate(_ERRORS) + " 1", "the first error", progress->i5);
    app.engine.info.stat_errors = 2;
    progress->inProcessRefresh();
    expectHeard("", "a second error");

    hts_setpause(app.engine.opt(), 1);
    progress->inProcessRefresh();
    expectHeard(paused, "a second pause", progress->inforun);
    app.engine.stopRequested = 1;

    for (int i = 0; i < 3; i++) {
        progress->inProcessRefresh();
    }

    expectHeard(stopping, "Stop of a paused mirror, once over three refreshes", progress->inforun);
    app.hide(); // to the tray
    app.show();
    app.showMinimized();
    app.showNormal();
    progress->inProcessRefresh();
    expectHeard("", "a window hidden to the tray or minimized, then restored");
    app.engine.stopRequested = 0;
    hts_setpause(app.engine.opt(), 0);

    // The page hides when a mirror ends, so the next mirror starts afresh.
    progress->hide();
    progress->show();
    progress->inProcessRefresh();
    expectHeard(app.translate(_ERRORS) + " 2", "the next mirror's first error, and no state change", progress->i5);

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
        expectHeard(locked.join(" | "), "each greyed page, and no other", line);

        QTextEdit *rules = d.findChild<QTextEdit *>("scanList");
        rules->setPlainText("+*.png\n\"+*.jpg\""); // the quoted rule is refused
        d.findChild<QPushButton *>("buttonOk")->click();
        expectHeard(app.translate(_LIVE_RULES_BAD) + "\n\"+*.jpg\" [urgent]", "a refused rule, at once",
                    d.findChild<QLabel *>("labelExt"));
    }

    // No mirror runs, so no page is greyed and Clean URLs is tested alone.
    app.engine.freeOpt();
    {
        OptionsDialog d(&app);
        QComboBox *structure = d.findChild<QComboBox *>("label1045");
        structure->setCurrentIndex(1); // before the dialog shows
        d.show();
        QCoreApplication::processEvents();
        expectHeard("", "a dialog that opens with Clean URLs greyed");
        structure->setCurrentIndex(0);
        structure->setCurrentIndex(1);
        expectHeard(app.translate(_CLEAN_URLS_BLOCKED), "Clean URLs greyed by the structure", d.findChild<QLabel *>("labelCleanUrlsBlocked"));
        structure->setCurrentIndex(2);
        expectHeard("", "a second structure that also greys Clean URLs");
    }

    // The end of a mirror that never started, then of one refused by the server: the title follows the outcome.
    hts_init();
#ifdef _WIN32
    expect(hts_winsock_start(), "Winsock does not start");
#endif
    QTemporaryDir out;
    const std::string outPath = out.path().toStdString();
    const char *refused[] = {"announce_test", "http://127.0.0.1:1/", "-O", outPath.c_str(), "-q", "-Q", nullptr};
    QList<MirrorEnd> ends;

    for (int run = 0; run < 2; run++) {
        app.engine.setOpt(hts_create_opt());

        if (run == 1) {
            (void) hts_main2(6, const_cast<char **>(refused), app.engine.opt());
        }

        app.currentTab = HTTraQt::ProgressPage;
        const MirrorEnd end = readMirrorEnd(app.engine.opt());
        ends << end;
        QMetaObject::invokeMethod(&app, "threadFinished");
        const QString outcome = app.finalTab()->label1176->text();
        expect(!outcome.isEmpty(), "the end page shows the outcome");
        expectHeard(app.translate(mirrorEndTitleId(end)) + "\n" + outcome, "the end of the mirror, with its outcome", app.finalTab()->label1176);
    }

    expect(ends.size() == 2 && mirrorEndTitleId(ends[0]) != mirrorEndTitleId(ends[1]), "the two mirrors end with different titles");

    return exitCode();
#endif
}
