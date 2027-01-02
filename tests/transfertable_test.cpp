// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A screen reader reads every cell of a transfer row, the Skip button names its file, the bar draws its state, and the columns fit the table.

#include <cstdio>
#include <cstring>
#include <new>
#include <QAccessible>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QHelpEvent>
#include <QImage>
#include <QProxyStyle>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyleOptionViewItem>
#include <QThread>
#include <QToolTip>
#include "httraqt.h"
#include "ProgressTab.h"
#include "progresstext.h"
#include "decimaldot.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what, const QString &got = QString())
{
    if (!ok) {
        std::printf("FAIL: %s: \"%s\"\n", what, qPrintable(got));
        failures++;
    }
}

// The text a screen reader reads for the cell at @p row and @p column.
QString spoken(QTableWidget *sheet, int row, int column)
{
    QAccessibleInterface *table = QAccessible::queryAccessibleInterface(sheet);
    QAccessibleInterface *cell = table && table->tableInterface() ? table->tableInterface()->cellAt(row, column) : nullptr;
    return cell ? cell->text(QAccessible::Name) : QString();
}

// The pixels of the cell at @p row and @p column, as drawn.
QImage drawn(QTableWidget *sheet, int row, int column)
{
    QCoreApplication::processEvents();
    return sheet->viewport()->grab(sheet->visualRect(sheet->model()->index(row, column))).toImage();
}

// Records the text of each item view cell the style draws.
class TextRecorder : public QProxyStyle
{
    public:
        mutable QStringList texts;

        void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                         const QWidget *widget) const override
        {
            if (const QStyleOptionViewItem *item = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
                if (element == CE_ItemViewItem) {
                    texts.append(item->text);
                }
            }

            QProxyStyle::drawControl(element, option, painter, widget);
        }
};

QPushButton *skipButton(QTableWidget *sheet, int row)
{
    return sheet->cellWidget(row, CANCEL_COLUMN)->findChild<QPushButton *>();
}

// The name a screen reader reads for the Skip button of @p row.
QString skipName(QTableWidget *sheet, int row)
{
    QWidget *skip = skipButton(sheet, row);
    QAccessibleInterface *button = skip ? QAccessible::queryAccessibleInterface(skip) : nullptr;
    return button ? button->text(QAccessible::Name) : QString();
}

// Does the Skip cell of @p row read the button's name while the button shows, and nothing otherwise, once events have run?
bool skipCellInStep(QTableWidget *sheet, int row)
{
    QCoreApplication::processEvents();
    return spoken(sheet, row, CANCEL_COLUMN) == (skipButton(sheet, row)->isVisible() ? skipName(sheet, row) : QString());
}

// Switches @p app to @p language through its language menu.
void switchLanguage(HTTraQt *app, const QString &language)
{
    for (QAction *a : app->findChildren<QAction *>()) {
        if (a->actionGroup() != nullptr && a->data().toString() == language) {
            a->trigger();
        }
    }
}

// The tooltip the table shows when the pointer rests on the cell at @p row and @p column.
QString toolTipAt(QTableWidget *sheet, int row, int column)
{
    QToolTip::hideText();
    QElapsedTimer hiding;
    hiding.start();

    while (QToolTip::isVisible() && hiding.elapsed() < 5000) { // the tooltip fades out
        QCoreApplication::processEvents();
        QThread::msleep(20);
    }

    const QPoint pos = sheet->visualRect(sheet->model()->index(row, column)).center();
    QHelpEvent event(QEvent::ToolTip, pos, sheet->viewport()->mapToGlobal(pos));
    QCoreApplication::sendEvent(sheet->viewport(), &event);
    return QToolTip::isVisible() ? QToolTip::text() : QString();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    {
        // A new row must name no transfer, whatever the memory held before.
        alignas(t_StatsBuffer) unsigned char raw[sizeof(t_StatsBuffer)];
        memset(raw, 0xa5, sizeof raw);
        t_StatsBuffer *row = new (raw) t_StatsBuffer;
        expect(row->slot == -1 && row->id == 0, "a new transfer row names no transfer", QString::asprintf("%d %u", row->slot, row->id));
        row->~t_StatsBuffer();
    }

    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);
    QTableWidget *sheet = progress->progressSheet;

    expect(sheet->horizontalHeaderItem(CANCEL_COLUMN) && sheet->horizontalHeaderItem(CANCEL_COLUMN)->text() == app.translate(_SKIP),
           "the Skip column header", sheet->horizontalHeaderItem(CANCEL_COLUMN) ? sheet->horizontalHeaderItem(CANCEL_COLUMN)->text() : QString());

    // The view shows the cell widgets of visible rows only in a shown window.
    app.show();
    progress->show();
    QCoreApplication::processEvents();

    app.engine.newOpt();
    app.engine.ended = false;
    app.engine.resetInfo();
    app.engine.info.refresh = 1;
    app.engine.rows[1].strStatus = app.translate(_RECEIVE);
    app.engine.rows[1].name = "example.com/page.html";
    app.engine.rows[1].file = "http://example.com/dir/page.html";
    app.engine.rows[1].size = 512;
    app.engine.rows[1].sizeTotal = 2048;
    progress->inProcessRefresh();

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        expect(!spoken(sheet, 1, column).isEmpty(), qPrintable(QString("screen reader text of column %1").arg(column)));
    }

    expect(spoken(sheet, 1, DESCR_COLUMN) == app.translate(_RECEIVE), "the operation cell", spoken(sheet, 1, DESCR_COLUMN));
    expect(spoken(sheet, 1, FILENAME_COLUMN) == "example.com/page.html", "the file cell", spoken(sheet, 1, FILENAME_COLUMN));
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == "25%", "the progress cell reads the percent", spoken(sheet, 1, PROGRESS_COLUMN));
    expect(decimalDot(spoken(sheet, 1, SIZE_COLUMN)) == "2.00KiB", "the size cell", spoken(sheet, 1, SIZE_COLUMN));

    expect(skipName(sheet, 1) == app.translate(_SKIP) + " example.com/page.html", "the Skip button names its file", skipName(sheet, 1));
    expect(spoken(sheet, 1, CANCEL_COLUMN) == skipName(sheet, 1), "the Skip cell reads the button's name", spoken(sheet, 1, CANCEL_COLUMN));

    // A row with no file yet tells its Skip button apart by the row number.
    app.engine.rows[2].strStatus = app.translate(_CONNECT);
    progress->inProcessRefresh();
    expect(skipName(sheet, 2) == app.translate(_SKIP) + " 3", "the Skip button of a row with no file", skipName(sheet, 2));
    expect(spoken(sheet, 2, CANCEL_COLUMN) == skipName(sheet, 2), "the Skip cell of a row with no file", spoken(sheet, 2, CANCEL_COLUMN));
    app.engine.rows[2].strStatus.clear();

    // More bytes than the server announced keep the bar full.
    app.engine.rows[1].size = 4096;
    progress->inProcessRefresh();
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == "100%", "a bar past its length", spoken(sheet, 1, PROGRESS_COLUMN));
    expect(sheet->item(1, PROGRESS_COLUMN)->data(BarValueRole).toInt() == 1000, "the value of a bar past its length",
           sheet->item(1, PROGRESS_COLUMN)->data(BarValueRole).toString());
    app.engine.rows[1].size = -512;
    progress->inProcessRefresh();
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == "0%", "a bar below zero", spoken(sheet, 1, PROGRESS_COLUMN));
    app.engine.rows[1].size = 512;

    // The parse row's Skip button names the page being parsed.
    app.engine.rows[0].name = "a.example/next.html";
    app.engine.opt()->state._hts_in_html_parsing = 1;
    progress->inProcessRefresh();
    expect(skipName(sheet, 0) == app.translate(_SKIP) + " a.example/next.html", "the Skip button of the parse row", skipName(sheet, 0));
    app.engine.opt()->state._hts_in_html_parsing = 0;

    // The Skip cell of the row waiting for the start hour follows its button.
    app.engine.clearRows();
    app.engine.info.stat_nsocket = -1;
    app.engine.info.ft = 100;
    app.engine.info.stat_time = 40;
    progress->inProcessRefresh();
    expect(!sheet->isRowHidden(0) && !skipButton(sheet, 0)->isVisible() && spoken(sheet, 0, CANCEL_COLUMN).isEmpty(), "no Skip on the wait row",
           spoken(sheet, 0, CANCEL_COLUMN));
    app.engine.info.stat_nsocket = 0;
    app.engine.rows[1].strStatus = app.translate(_RECEIVE);
    app.engine.rows[1].name = "example.com/page.html";
    app.engine.rows[1].file = "http://example.com/dir/page.html";
    app.engine.rows[1].size = 512;
    app.engine.rows[1].sizeTotal = 2048;
    progress->inProcessRefresh();
    expect(skipCellInStep(sheet, 0) && skipCellInStep(sheet, 1), "the Skip cells after the wait", spoken(sheet, 0, CANCEL_COLUMN));
    // A parse after the wait shows the Skip that stops it.
    app.engine.rows[0].name = "a.example/next.html";
    app.engine.opt()->state._hts_in_html_parsing = 1;
    progress->inProcessRefresh();
    QCoreApplication::processEvents();
    expect(!sheet->isRowHidden(0) && skipButton(sheet, 0)->isVisible()
           && spoken(sheet, 0, CANCEL_COLUMN) == app.translate(_SKIP) + " a.example/next.html",
           "the scanning row after the wait shows a named Skip", spoken(sheet, 0, CANCEL_COLUMN));
    app.engine.opt()->state._hts_in_html_parsing = 0;

    app.engine.rows[1].sizeTotal = -1;
    progress->inProcessRefresh();
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == byteCountText(512), "a busy bar reads the bytes received", spoken(sheet, 1, PROGRESS_COLUMN));

    // An elided operation shows in full as a tooltip, and one that fits shows none.
    const QString longStatus = "ftp: " + QString("transferring a long folder name ").repeated(4);
    app.engine.rows[1].strStatus = longStatus;
    progress->inProcessRefresh();
    expect(toolTipAt(sheet, 1, DESCR_COLUMN) == longStatus, "tooltip of an elided operation", toolTipAt(sheet, 1, DESCR_COLUMN));
    app.engine.rows[1].strStatus = app.translate(_RECEIVE);
    progress->inProcessRefresh();
    expect(toolTipAt(sheet, 1, DESCR_COLUMN).isEmpty(), "tooltip of an operation that fits", toolTipAt(sheet, 1, DESCR_COLUMN));
    expect(toolTipAt(sheet, 1, FILENAME_COLUMN) == "http://example.com/dir/page.html", "tooltip of the file", toolTipAt(sheet, 1, FILENAME_COLUMN));

    // The file column takes the width the other columns leave.
    int others = 0;

    for (int column : {DESCR_COLUMN, PROGRESS_COLUMN, SIZE_COLUMN, CANCEL_COLUMN}) {
        others += sheet->columnWidth(column);
    }

    expect(sheet->columnWidth(FILENAME_COLUMN) == sheet->viewport()->width() - others, "the file column takes the free width",
           QString("%1 != %2 - %3").arg(sheet->columnWidth(FILENAME_COLUMN)).arg(sheet->viewport()->width()).arg(others));

    // A right-to-left layout draws the URL as if isolated.
    sheet->setLayoutDirection(Qt::RightToLeft);
    QTableWidgetItem *file = sheet->item(1, FILENAME_COLUMN);
    const QString before = file->text();
    const QString url = "127.0.0.1:18099/page4.html";
    file->setText(url);
    TextRecorder *recorder = new TextRecorder();
    sheet->setStyle(recorder);
    drawn(sheet, 1, FILENAME_COLUMN);
    sheet->setStyle(nullptr);
    const QString wrapped = QChar(0x2068) + url + QChar(0x2069);
    expect(recorder->texts.contains(wrapped), "a right-to-left layout isolates the file", recorder->texts.join(" | "));
    delete recorder;
    const QImage plain = drawn(sheet, 1, FILENAME_COLUMN);
    file->setText(QChar(0x2068) + url + QChar(0x2069));
    const QImage isolated = drawn(sheet, 1, FILENAME_COLUMN);
    file->setText(QChar(0x2067) + url + QChar(0x2069));
    const QImage reversed = drawn(sheet, 1, FILENAME_COLUMN);
    file->setText(before);
    sheet->unsetLayoutDirection();
    const QString drawing = QString("same as isolated %1, differs from reversed %2").arg(plain == isolated).arg(plain != reversed);
#ifdef Q_OS_WIN
    // TODO: Windows CI draws these cells differently, so only print the result there.
    std::printf("NOTE: right-to-left file drawing: %s\n", qPrintable(drawing));
#else
    expect(!plain.isNull() && plain == isolated && plain != reversed, "a right-to-left layout keeps the file's order", drawing);
#endif

    // The bar shows its value, and greys while the mirror is paused.
    app.engine.rows[1].sizeTotal = 2048;
    app.engine.rows[1].size = 0;
    progress->inProcessRefresh();
    const QImage empty = drawn(sheet, 1, PROGRESS_COLUMN);
    app.engine.rows[1].size = 2048;
    progress->inProcessRefresh();
    const QImage full = drawn(sheet, 1, PROGRESS_COLUMN);
    expect(!empty.isNull() && empty != full, "the bar draws its value");
    app.engine.rows[1].size = 1024;
    progress->inProcessRefresh();
    const QImage running = drawn(sheet, 1, PROGRESS_COLUMN);
    hts_setpause(app.engine.opt(), 1);
    progress->inProcessRefresh();
    const QImage paused = drawn(sheet, 1, PROGRESS_COLUMN);
    hts_setpause(app.engine.opt(), 0);
    progress->inProcessRefresh();
    expect(!running.isNull() && running != paused, "a paused bar is drawn differently");

    // The columns keep their widths across refreshes.
    QList<int> widths;

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        widths << sheet->columnWidth(column);
    }

    app.engine.rows[1].strStatus = longStatus;
    app.engine.rows[1].sizeTotal = 1024 * 1024 * 1000;
    progress->inProcessRefresh();

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        expect(sheet->columnWidth(column) == widths[column], qPrintable(QString("width of column %1 after a refresh").arg(column)),
               QString("%1 != %2").arg(sheet->columnWidth(column)).arg(widths[column]));
    }

    // A long translation at a large font narrows the bar and the operation, so Skip stays on screen.
    QFont large = QApplication::font();
    large.setPointSize(20);
    QApplication::setFont(large);
    app.resize(1366, 700);
    switchLanguage(&app, "Uzbek");
    QCoreApplication::processEvents();
    expect(sheet->isRowHidden(5) && spoken(sheet, 5, CANCEL_COLUMN).isEmpty(), "the Skip cell of a hidden row after a language switch",
           spoken(sheet, 5, CANCEL_COLUMN));
    app.resize(1073, 700); // a narrower window must refit the columns
    QCoreApplication::processEvents();
    const int skipRight = sheet->columnViewportPosition(CANCEL_COLUMN) + sheet->columnWidth(CANCEL_COLUMN);
    // Where even the narrowest columns overflow (offscreen Windows has no fonts), the bar and the operation must be at their narrowest.
    const int em = sheet->fontMetrics().averageCharWidth();
    const bool atFloors = sheet->columnWidth(PROGRESS_COLUMN) <= 3 * em && sheet->columnWidth(DESCR_COLUMN) <= 4 * em;
    expect(app.currentLang == "Uzbek" && (skipRight <= sheet->viewport()->width() || atFloors), "the Skip column on screen in Uzbek at 20 pt",
           QString("%1 > %2, bar %3, operation %4, em %5 (%6)").arg(skipRight).arg(sheet->viewport()->width()).arg(sheet->columnWidth(PROGRESS_COLUMN))
           .arg(sheet->columnWidth(DESCR_COLUMN)).arg(em).arg(app.currentLang));

    app.engine.freeOpt();

    if (failures == 0) {
        std::printf("transfertable: all checks passed\n");
    }

    return failures != 0;
}
