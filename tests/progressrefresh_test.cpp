// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The progress page shows the elapsed time, both transfer rates and every byte size with units, the parse percent, the transfer rows, the (+N) tooltip, and the stopping text after Stop.

#include <atomic>
#include <cstdio>
#include <type_traits>
#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QTableWidgetItem>
#include <QThread>
#include "httraqt.h"
#include "ProgressTab.h"
#include "progresstext.h"
#include "decimaldot.h"

// The engine thread sets it while the GUI thread reads it.
static_assert(std::is_same_v<decltype(HTTraQt::engine.ended), std::atomic<bool>>, "engine.ended must be atomic");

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

    app.engine.newOpt();
    app.engine.ended = false;
    app.engine.resetInfo();
    app.engine.info.refresh = 1;
    app.engine.info.stat_time = 3723;
    app.engine.info.stat_bytes = 512 * 1024;
    app.engine.info.irate = 3 * 1024 * 1024;
    app.engine.info.rate = 2 * 1024 * 1024;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "1h,02min03s", "elapsed time");
    expect(decimalDot(progress->i4->text()), "3.00MiB/s (2.00MiB/s)", "current rate, then average");
    expect(decimalDot(progress->i0->text()), "512.00KiB", "bytes saved under 1 MiB");

    app.engine.info.stat_time = 59;
    app.engine.info.irate = 1023;
    app.engine.info.rate = 12583;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "59s", "elapsed time under a minute");
    expect(decimalDot(progress->i4->text()), "1023B/s (12.28KiB/s)", "rates under and above 1 KiB/s");

    // The row size and the window title use the engine's byte format: binary units, truncated.
    const struct {
        qint64 bytes;
        const char *text;
    } sizes[] = {
        {999, "999B"},
        {1000, "1000B"},
        {1023, "1023B"},
        {1024, "1.00KiB"},
        {1000000, "976.56KiB"},
        {1024 * 1024, "1.00MiB"},
    };
    app.engine.info.lien_n = 3;
    app.engine.info.lien_tot = 11;

    for (const auto &size : sizes) {
        app.engine.rows[0].sizeTotal = size.bytes;
        app.engine.info.stat_bytes = size.bytes;
        progress->inProcessRefresh();

        expect(decimalDot(progress->progressSheet->item(0, SIZE_COLUMN)->text()), size.text, "row size");
        QString title = app.translate(_MIRRINPROGRESS); // the title follows the UI language
        title.replace("%s,", "3/10,");
        title.replace("%s", size.text);
        title += " - [" + app.translate(_NEWPROJECT) + "]"; // no project was chosen
        expect(decimalDot(app.windowTitle()), qPrintable(title), "window title");
    }

    // Row 0's bar shows the engine's parse percent, as WinHTTrack does.
    app.engine.opt()->state._hts_in_html_parsing = 1;
    app.engine.opt()->state._hts_in_html_done = 42;
    progress->inProcessRefresh();
    const QTableWidgetItem *bar = progress->progressSheet->item(0, PROGRESS_COLUMN);
    expect(bar->data(BarValueRole).toString() + "/" + bar->data(BarMaximumRole).toString(), "42/100", "parse bar");
    expect(progress->progressSheet->item(0, DESCR_COLUMN)->text(), "scanning", "parse row text");
    app.engine.opt()->state._hts_in_html_parsing = 0;

    const auto cell = [progress](int row, int column) {
        return progress->progressSheet->item(row, column);
    };
    const auto text = [&cell](int row, int column) {
        return cell(row, column)->text();
    };
    const auto range = [&cell](int row) -> QString {
        return "0.." + cell(row, PROGRESS_COLUMN)->data(BarMaximumRole).toString();
    };

    // A paused row marks its bar paused, which the delegate greys, and leaves every cell enabled.
    const auto state = [&cell](int row, int column) {
        const QTableWidgetItem *item = cell(row, column);
        return QString((item->flags() & Qt::ItemIsEnabled) && !item->data(BarPausedRole).toBool() ? "enabled" : "disabled");
    };

    // The name has its own column, so it shows on every style, and a %, & or tag in it stays literal.
    app.engine.rows[1].strStatus = "a&b";
    app.engine.rows[1].name = "example.com/a&b%p<b>x</b>.html";
    app.engine.rows[1].file = "example.com/dir/a&b%p.html";
    app.engine.rows[1].size = 512;
    app.engine.rows[1].sizeTotal = 2048;
    progress->inProcessRefresh();
    expect(text(1, DESCR_COLUMN), "a&b", "row operation");
    expect(text(1, FILENAME_COLUMN), "example.com/a&b%p<b>x</b>.html", "row name");
    // An item draws its text as plain text, where a label could read it as markup.
    expect(QString(progress->progressSheet->cellWidget(1, FILENAME_COLUMN) ? "widget" : "item"), "item", "row name cell");
    expect(cell(1, FILENAME_COLUMN)->toolTip(), "example.com/dir/a&b%p.html", "row name tooltip");
    expect(range(1), "0..1000", "bar of a known length");
    expect(cell(1, PROGRESS_COLUMN)->data(BarValueRole).toString(), "250", "bar value of 512/2048");
    expect(decimalDot(text(1, SIZE_COLUMN)), "2.00KiB", "size of a known length");

    // An unknown length is a busy bar with no size, until the row is reused.
    app.engine.rows[1].sizeTotal = -1;
    progress->inProcessRefresh();
    expect(range(1), "0..0", "bar of an unknown length");
    expect(text(1, SIZE_COLUMN), "", "size of an unknown length");
    app.engine.rows[1].sizeTotal = 0;
    progress->inProcessRefresh();
    expect(range(1), "0..1000", "bar of a row not yet receiving, after a busy one");
    app.engine.rows[1].sizeTotal = -1;
    progress->inProcessRefresh();
    app.engine.rows[1].sizeTotal = 2048;
    progress->inProcessRefresh();
    expect(range(1), "0..1000", "bar of a known length, after a busy one");

    // A click opens the details window, except on the Skip button.
    const auto dialogs = [progress] {
        return QString::number(progress->findChildren<QDialog *>().size());
    };
    progress->showTransfer(1, CANCEL_COLUMN);
    expect(dialogs(), "0", "details windows after a click on Skip");
    progress->showTransfer(1, SIZE_COLUMN);
    expect(dialogs(), "1", "details windows after a click on the size");
    qDeleteAll(progress->findChildren<QDialog *>());

    // A pause greys the bars but not the names, and a Stop during the pause does not.
    hts_setpause(app.engine.opt(), 1);
    progress->inProcessRefresh();
    expect(state(1, PROGRESS_COLUMN), "disabled", "bar while paused");
    expect(state(1, FILENAME_COLUMN), "enabled", "name while paused");
    app.engine.stopRequested = 1;
    progress->inProcessRefresh();
    expect(state(1, PROGRESS_COLUMN), "enabled", "bar after Stop during a pause");
    app.engine.stopRequested = 0;
    hts_setpause(app.engine.opt(), 0);
    progress->inProcessRefresh();
    expect(state(1, PROGRESS_COLUMN), "enabled", "bar after the pause");
    app.engine.clearRows();

    // No open connection, or a wait for the start hour, counts as 0.
    app.engine.info.stat_nsocket = 0;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "0", "no connection");
    app.engine.info.stat_nsocket = -1;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "0", "connections during the start-hour wait");
    app.engine.info.stat_nsocket = 3;
    progress->inProcessRefresh();
    expect(progress->i3->text(), "3", "open connections");

    app.engine.info.lien_n = 2;
    app.engine.info.lien_tot = 6;
    app.engine.info.stat_back = 3;
    progress->inProcessRefresh();
    expect(progress->i2->text(), "2/5 (+3)", "links scanned, with the files waiting");
    expect(progress->i2->toolTip(), "The number in brackets counts the files already downloaded and waiting to be processed.", "links scanned tooltip");
    app.engine.info.stat_back = 0;

    // A pause shows its text at every refresh, blinks for 5 s, then stays bold.
    const auto weight = [progress] { return QString(progress->inforun->font().bold() ? "bold" : "normal"); };
    const Emphasis *emphasis = static_cast<const Emphasis *>(progress->findChild<QObject *>("pauseEmphasis"));
    hts_setpause(app.engine.opt(), 1);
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
    hts_setpause(app.engine.opt(), 0);
    progress->inProcessRefresh();
    expect(weight(), "normal", "status line after the pause");

    hts_setpause(app.engine.opt(), 1);
    progress->inProcessRefresh();
    expect(QString(progress->isVisible() ? "shown" : "hidden"), "shown", "progress page before the hide");
    progress->hide(); // a mirror can end paused before the next refresh
    expect(weight(), "normal", "status line once the page is hidden");
    hts_setpause(app.engine.opt(), 0);

    // Stop lets the current transfers finish, and the status line says so.
    app.engine.stopRequested = 1;

    for (int i = 0; i < 20; i++) {
        progress->inProcessRefresh();
        expect(progress->inforun->text(), "Stopping, finishing the current transfers...", "status line after Stop");
    }

    app.engine.freeOpt();

    if (failures == 0) {
        std::printf("progressrefresh: all checks passed\n");
    }

    return failures != 0;
}
