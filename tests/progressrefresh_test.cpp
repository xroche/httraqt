// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The progress page shows the elapsed time, both transfer rates and every byte size with units, the parse percent, the transfer rows, and no stop text after Stop.

#include <atomic>
#include <cstdio>
#include <type_traits>
#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QProgressBar>
#include <QStandardPaths>
#include <QThread>
#include "httraqt.h"
#include "ProgressTab.h"
#include "progresstext.h"

// The engine thread sets it while the GUI thread reads it.
static_assert(std::is_same_v<decltype(HTTraQt::termine), std::atomic<bool>>, "termine must be atomic");

namespace
{
int failures = 0;

void expect(const QString &got, const char *want, const char *what)
{
    if (got != QLatin1String(want)) {
        std::printf("FAIL: %s: \"%s\" instead of \"%s\"\n", what, qPrintable(got), want);
        failures++;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);

    app.global_opt = hts_create_opt();
    app.termine = false;
    app.initSInfo();
    app.SInfo.refresh = 1;
    app.SInfo.stat_time = 3723;
    app.SInfo.stat_bytes = 512 * 1024;
    app.SInfo.irate = 3 * 1024 * 1024;
    app.SInfo.rate = 2 * 1024 * 1024;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "1h,02min03s", "elapsed time");
    expect(progress->i4->text(), "3,00MiB/s (2,00MiB/s)", "current rate, then average");
    expect(progress->i0->text(), "512,00KiB", "bytes saved under 1 MiB");

    app.SInfo.stat_time = 59;
    app.SInfo.irate = 1023;
    app.SInfo.rate = 12583;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "59s", "elapsed time under a minute");
    expect(progress->i4->text(), "1023B/s (12,28KiB/s)", "rates under and above 1 KiB/s");

    // The row size and the window title use the engine's byte format: binary units, truncated.
    const struct {
        qint64 bytes;
        const char *text;
    } sizes[] = {
        {999, "999B"},
        {1000, "1000B"},
        {1023, "1023B"},
        {1024, "1,00KiB"},
        {1000000, "976,56KiB"},
        {1024 * 1024, "1,00MiB"},
    };
    app.SInfo.lien_n = 3;
    app.SInfo.lien_tot = 11;

    for (const auto &size : sizes) {
        app.StatsBuffer[0].sizeTotal = size.bytes;
        app.SInfo.stat_bytes = size.bytes;
        progress->inProcessRefresh();

        QLabel *row = static_cast<QLabel *>(progress->progressSheet->cellWidget(0, 3));
        expect(row->text(), size.text, "row size");
        QString title = app.translate(_MIRRINPROGRESS); // the title follows the UI language
        title.replace("%s,", "3/10,");
        title.replace("%s", size.text);
        title += " - [" + app.translate(_NEWPROJECT) + "]"; // no project was chosen
        expect(app.windowTitle(), qPrintable(title), "window title");
    }

    // Row 0's bar shows the engine's parse percent, as WinHTTrack does.
    app.global_opt->state._hts_in_html_parsing = 1;
    app.global_opt->state._hts_in_html_done = 42;
    progress->inProcessRefresh();
    QProgressBar *bar = static_cast<QProgressBar *>(progress->progressSheet->cellWidget(0, 2));
    expect(QString::number(bar->value()) + "/" + QString::number(bar->maximum()), "42/100", "parse bar");
    expect(static_cast<QLabel *>(progress->progressSheet->cellWidget(0, 0))->text(), "scanning", "parse row text");
    app.global_opt->state._hts_in_html_parsing = 0;

    const auto cell = [progress](int row, int column) {
        return progress->progressSheet->cellWidget(row, column);
    };
    const auto text = [&cell](int row, int column) {
        return static_cast<QLabel *>(cell(row, column))->text();
    };
    const auto range = [&cell](int row) {
        const QProgressBar *b = static_cast<QProgressBar *>(cell(row, 2));
        return QString::number(b->minimum()) + ".." + QString::number(b->maximum()) + (b->isTextVisible() ? " text" : "");
    };

    // The name has its own column, so it shows on every style, and a % in it stays literal.
    app.StatsBuffer[1].strStatus = "receive";
    app.StatsBuffer[1].name = "example.com/a&b%p.html";
    app.StatsBuffer[1].file = "example.com/dir/a&b%p.html";
    app.StatsBuffer[1].size = 512;
    app.StatsBuffer[1].sizeTotal = 2048;
    progress->inProcessRefresh();
    expect(text(1, 1), "example.com/a&b%p.html", "row name");
    expect(cell(1, 1)->toolTip(), "example.com/dir/a&b%p.html", "row name tooltip");
    expect(range(1), "0..1000", "bar of a known length");
    expect(text(1, 3), "2,00KiB", "size of a known length");

    // An unknown length is a busy bar with no size.
    app.StatsBuffer[1].sizeTotal = -1;
    progress->inProcessRefresh();
    expect(range(1), "0..0", "bar of an unknown length");
    expect(text(1, 3), "", "size of an unknown length");

    // A pause greys the bars but not the names.
    hts_setpause(app.global_opt, 1);
    progress->inProcessRefresh();
    expect(QString(cell(1, 2)->isEnabled() ? "enabled" : "disabled"), "disabled", "bar while paused");
    expect(QString(cell(1, 1)->isEnabled() ? "enabled" : "disabled"), "enabled", "name while paused");
    hts_setpause(app.global_opt, 0);
    progress->inProcessRefresh();
    expect(QString(cell(1, 2)->isEnabled() ? "enabled" : "disabled"), "enabled", "bar after the pause");
    app.clearStatsBuffer();

    // No open connection, or a wait for the start hour, counts as 0.
    app.SInfo.stat_nsocket = 0;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "0", "no connection");
    app.SInfo.stat_nsocket = -1;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "0", "connections during the start-hour wait");
    app.SInfo.stat_nsocket = 3;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "3", "open connections");

    // A pause shows its text at every refresh, blinks for 5 s, then stays bold.
    const auto weight = [progress] { return QString(progress->inforun->font().bold() ? "bold" : "normal"); };
    const Emphasis *emphasis = static_cast<const Emphasis *>(progress->findChild<QObject *>("pauseEmphasis"));
    hts_setpause(app.global_opt, 1);
    app.show();
    progress->show();
    QElapsedTimer paused;
    paused.start();

    while (paused.elapsed() < 6000) { // 5 s, plus slack
        progress->inProcessRefresh();
        expect(progress->inforun->text(), qPrintable(app.translate(_PAUSED)), "status line while paused");
        qapp.processEvents();
        QThread::msleep(20);
    }

    expect(QString(emphasis->isBlinking() ? "blinking" : "still"), "still", "paused status line after 6 s of refreshes");
    expect(weight(), "bold", "paused status line after the blink");
    hts_setpause(app.global_opt, 0);
    progress->inProcessRefresh();
    expect(weight(), "normal", "status line after the pause");

    hts_setpause(app.global_opt, 1);
    progress->inProcessRefresh();
    expect(QString(progress->isVisible() ? "shown" : "hidden"), "shown", "progress page before the hide");
    progress->hide(); // a mirror can end paused before the next refresh
    expect(weight(), "normal", "status line once the page is hidden");
    hts_setpause(app.global_opt, 0);

    // Stop ends the mirror at once, so the status line must not invite a second press.
    app.soft_term_requested = 1;

    for (int i = 0; i < 20; i++) {
        progress->inProcessRefresh();
        expect(progress->inforun->text(), "", "status line after Stop");
    }

    hts_free_opt(app.global_opt);
    app.global_opt = NULL;

    if (failures == 0) {
        std::printf("progressrefresh: all checks passed\n");
    }

    return failures != 0;
}
