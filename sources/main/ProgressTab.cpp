/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <stdio.h>
#include <stdlib.h>

#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHelpEvent>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <QMutexLocker>
#include <QScrollBar>
#include <QTimer>
#include <QEvent>
#include <QObject>
#include <QStringList>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>




#include "includes/httraqt.h"
#include "includes/ProgressTab.h"
#include "includes/TransferDialog.h"
#include "includes/resourcedirs.h"
#include "includes/transferrow.h"
#include "includes/progresstext.h"
#include "includes/announce.h"
#include "includes/droppedurls.h"
#include "includes/stoprequest.h"

// Last, because the engine's concat() macro breaks <filesystem>.
#ifdef __cplusplus
extern "C" {
#endif


// #include <htscore.h>
#include "httrack-library.h"
#include "htsopt.h"

#ifdef __cplusplus
}
#endif

namespace
{
// Draws the progress column as bars, and shows an elided text in full as a tooltip.
class TransferDelegate : public QStyledItemDelegate
{
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
        {
            if (index.column() != PROGRESS_COLUMN) {
                QStyledItemDelegate::paint(painter, option, index);
                return;
            }

            QStyleOptionViewItem cell(option);
            initStyleOption(&cell, index);
            const QWidget *widget = option.widget;
            QStyle *style = widget ? widget->style() : QApplication::style();
            style->drawPrimitive(QStyle::PE_PanelItemViewItem, &cell, painter, widget);

            QStyleOptionProgressBar bar;
            bar.rect = option.rect.adjusted(1, 1, -1, -1);
            bar.direction = option.direction;
            bar.fontMetrics = option.fontMetrics;
            bar.palette = option.palette;
            bar.state = (option.state & QStyle::State_Enabled) | QStyle::State_Horizontal;

            if (index.data(BarPausedRole).toBool()) {
                bar.state &= ~QStyle::State_Enabled;
                bar.palette.setCurrentColorGroup(QPalette::Disabled);
            }

            bar.minimum = 0;
            bar.maximum = index.data(BarMaximumRole).toInt();
            bar.progress = index.data(BarValueRole).toInt();
            bar.textVisible = false;
            style->drawControl(QStyle::CE_ProgressBar, &bar, painter, widget);
        }

    protected:
        void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
        {
            QStyledItemDelegate::initStyleOption(option, index);

            // Isolated with its own direction, so a URL reads left to right in a right-to-left layout.
            if (index.column() == FILENAME_COLUMN && !option->text.isEmpty()) {
                option->text = QChar(0x2068) + option->text + QChar(0x2069);
            }
        }

    public:
        bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                       const QModelIndex &index) override
        {
            const QString text = index.data(Qt::DisplayRole).toString();

            if (event->type() == QEvent::ToolTip && index.data(Qt::ToolTipRole).toString().isEmpty() && !text.isEmpty()
                    && sizeHint(option, index).width() > option.rect.width()) {
                QToolTip::showText(event->globalPos(), text, view, option.rect);
                return true;
            }

            return QStyledItemDelegate::helpEvent(event, view, option, index);
        }
};
}


// Sets @p page's tab title in whichever tab widget holds it, since the end page borrows the log tabs.
static void setPageTitle(QWidget *page, const QString &title)
{
    for (QWidget *w = page->parentWidget(); w != nullptr; w = w->parentWidget()) {
        if (QTabWidget *tabs = qobject_cast<QTabWidget *>(w)) {
            tabs->setTabText(tabs->indexOf(page), title);
            return;
        }
    }
}


ProgressTab::ProgressTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    progressSheet->setColumnCount(CANCEL_COLUMN + 1);
    // Tab leaves the tables rather than walking their cells.
    progressSheet->setTabKeyNavigation(false);
    failedSheet->setTabKeyNavigation(false);
    progressSheet->setRowCount(NStatsBuffer);
    logView->setMaximumBlockCount(EngineLog::capacity);
    pauseEmphasis = new Emphasis(inforun, 500); // ms
    pauseEmphasis->setObjectName("pauseEmphasis");

    UrlDropFilter *drop = new UrlDropFilter(this, UrlDropFilter::PassOtherDrags, [this](const QStringList & urls) {
        // Ask after the drop returns, so the question does not block the drag source.
        QTimer::singleShot(0, this->mainWindow, [p = this->mainWindow, urls]() {
            p->addDroppedUrls(urls);
        });
    });
    drop->enabled = [this]() {
        return mirrorStoppable(this->mainWindow->engine.opt(), this->mainWindow->engine.ended, this->mainWindow->engine.stopRequested);
    };
    installEventFilter(drop);
    setAcceptDrops(true);
    logView->installEventFilter(this);
    connect(logView, &QPlainTextEdit::textChanged, this, &ProgressTab::describeEmptyLog);

    // The cells are items rather than widgets, because screen readers only read the table's own cells.
    progressSheet->setItemDelegate(new TransferDelegate(progressSheet));
    progressSheet->setWordWrap(false); // a long text elides rather than wraps out of the row
    progressSheet->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    progressSheet->horizontalHeader()->setSectionResizeMode(FILENAME_COLUMN, QHeaderView::Stretch);
    progressSheet->viewport()->installEventFilter(this);

    for (int i = 0; i < NStatsBuffer; i++) {
        for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
            QTableWidgetItem *item = new QTableWidgetItem();
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            progressSheet->setItem(i, column, item);
        }

        setBar(i, 0, 1000);

        // The view shows the cell widget of every visible row, so the button sits in a holder to stay hidden.
        QWidget *holder = new QWidget();
        QHBoxLayout *layout = new QHBoxLayout(holder);
        layout->setContentsMargins(0, 0, 0, 0);
        QPushButton *nb = new QPushButton(holder);
        layout->addWidget(nb);
        nb->setHidden(true);
        cancelButtons << nb;
        nb->installEventFilter(this);

        progressSheet->setCellWidget(i, CANCEL_COLUMN, holder);
        progressSheet->setRowHeight(i, qMax(20, nb->sizeHint().height() + 1)); // the grid line takes one pixel

        connect(nb, &QPushButton::clicked, this, &ProgressTab::cancelDwnload);
    }

    connect(progressSheet, &QTableWidget::cellClicked, this, &ProgressTab::showTransfer);
}


void ProgressTab::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    pauseEmphasis->stop();

    // Hiding the window to the tray or minimizing it does not end the mirror.
    if (!event->spontaneous() && !window()->isHidden()) {
        heardState = HeardState::Running;
        heardErrors = false;
    }
}


void ProgressTab::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);

    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        sizeColumns();
    }
}


void ProgressTab::sizeColumns()
{
    QHeaderView *header = progressSheet->horizontalHeader();
    // The style's minimum can exceed the bar's 3 em floor in fitColumns(), which pushes Skip off screen.
    header->setMinimumSectionSize(3 * progressSheet->fontMetrics().averageCharWidth());
    const int grid = progressSheet->showGrid() ? 1 : 0;
    const auto fit = [this, header, grid](int column, const QStringList & texts) {
        int width = header->sectionSizeHint(column);

        for (const QString &text : texts) {
            QStyleOptionViewItem option;
            option.initFrom(progressSheet);
            option.font = progressSheet->font();
            option.features = QStyleOptionViewItem::HasDisplay;
            option.text = text;
            width = qMax(width, progressSheet->style()->sizeFromContents(QStyle::CT_ItemViewItem, &option, QSize(), progressSheet).width() + grid);
        }

        progressSheet->setColumnWidth(column, width);
    };

    fit(DESCR_COLUMN, {translate(_RECEIVE), translate(_REQUEST), translate(_CONNECT), translate(_SEARCH), translate(_READY),
                       translate(_ERROR), translate(_SCANNING)
                      });
    fittedOperation = progressSheet->columnWidth(DESCR_COLUMN);
    // A bar as wide as a 12-digit number reads well, and the bar gives way first on a narrow table.
    fit(PROGRESS_COLUMN, {QString(12, QLatin1Char('0'))});
    fittedProgress = progressSheet->columnWidth(PROGRESS_COLUMN);
    fit(SIZE_COLUMN, {QStringLiteral("1023,99MiB")});
    progressSheet->setColumnWidth(CANCEL_COLUMN, qMax(header->sectionSizeHint(CANCEL_COLUMN), cancelButtons.first()->sizeHint().width() + grid));
    fitColumns();
}


void ProgressTab::fitColumns()
{
    if (fittedProgress == 0) {
        return; // The viewport can resize before the first sizeColumns().
    }

    const int em = progressSheet->fontMetrics().averageCharWidth();
    const int fixed = fittedOperation + fittedProgress + progressSheet->columnWidth(SIZE_COLUMN) + progressSheet->columnWidth(CANCEL_COLUMN);
    // The file column keeps at least 8 characters.
    int over = qMax(0, fixed + 8 * em - progressSheet->viewport()->width());
    const int progressCut = qMin(over, qMax(0, fittedProgress - 3 * em));
    over -= progressCut;
    const int operationCut = qMin(over, qMax(0, fittedOperation - 4 * em));

    if (progressSheet->columnWidth(PROGRESS_COLUMN) != fittedProgress - progressCut) {
        progressSheet->setColumnWidth(PROGRESS_COLUMN, fittedProgress - progressCut);
    }

    if (progressSheet->columnWidth(DESCR_COLUMN) != fittedOperation - operationCut) {
        progressSheet->setColumnWidth(DESCR_COLUMN, fittedOperation - operationCut);
    }
}


void ProgressTab::setCellText(int row, int column, const QString &text)
{
    progressSheet->item(row, column)->setText(text);
}


void ProgressTab::setBar(int row, int value, int maximum, const QString &busyText)
{
    QTableWidgetItem *item = progressSheet->item(row, PROGRESS_COLUMN);
    item->setData(BarMaximumRole, maximum);
    item->setData(BarValueRole, maximum > 0 ? qBound(0, value, maximum) : value); // a server may send more than it announced
    item->setData(Qt::AccessibleTextRole, maximum > 0 ? QString::number(qint64(item->data(BarValueRole).toInt()) * 100 / maximum) + "%" : busyText);
}


void ProgressTab::nameSkipButton(int row)
{
    const QString file = progressSheet->item(row, FILENAME_COLUMN)->text();
    // The row number tells apart the rows that have no file yet.
    const QString name = translate(_SKIP) + " " + (file.isEmpty() ? QString::number(row + 1) : file);
    QPushButton *skip = cancelButtons[row];

    if (skip->accessibleName() != name) {
        skip->setAccessibleName(name);
    }

    updateSkipCell(row);
}


void ProgressTab::clearRows()
{
    for (int i = 0; i < NStatsBuffer; i++) {
        for (int column = DESCR_COLUMN; column < CANCEL_COLUMN; column++) {
            setCellText(i, column, QString());
            progressSheet->item(i, column)->setToolTip(QString());
        }

        setBar(i, 0, 1000);
        showSkipButton(i, false);
        progressSheet->setRowHidden(i, i > 0);
    }
}


void ProgressTab::showSkipButton(int row, bool shown)
{
    cancelButtons[row]->setHidden(!shown);
    updateSkipCell(row); // A hidden window sends no Show or Hide event.
}


void ProgressTab::updateSkipCell(int row)
{
    const QPushButton *skip = cancelButtons[row];
    // A screen reader must not read a button that is not there.
    progressSheet->item(row, CANCEL_COLUMN)->setData(Qt::AccessibleTextRole, skip->isHidden() ? QString() : skip->accessibleName());
}


void ProgressTab::translateTab()
{
    describeEmptyLog();
    l_process->setText(translate(_INPROGRESS) + " " + mainWindow->currentProject);
    l_saved->setText(translate(_BYTESSAVED));
    l_time->setText(translate(_TIME));
    l_rate->setText(translate(_TRRATE));
    l_actconn->setText(translate(_CONNECTIONS));
    l_scanned->setText(translate(_LINKSSCANNED));
    i2->setToolTip(translate(_LINKSSCANNED_TIP));
    l_scanned->setToolTip(translate(_LINKSSCANNED_TIP));
    l_written->setText(translate(_FILESWR));
    l_updated->setText(translate(_FILESUP));
    l_errors->setText(translate(_ERRORS));
    logView->setPlaceholderText(translate(_LOG_EMPTY));
    tabWidget->setTabText(tabWidget->indexOf(tabWidgetPage1), translate(_PROGR));
    setPageTitle(tabLog, translate(_LOG));
    setPageTitle(tabFailed, translate(_FAILED_LINKS));
    progressSheet->setAccessibleName(translate(_PROGR));
    logView->setAccessibleName(translate(_LOG));
    failedSheet->setAccessibleName(translate(_FAILED_LINKS));
    failedSheet->setHorizontalHeaderLabels({translate(_URL), translate(_REASON)});

    for (int i = 0; i < cancelButtons.count(); i++) {
        cancelButtons[i]->setText(translate(_SKIP));
        nameSkipButton(i);
        cancelButtons[i]->setToolTip(translate(i == 0 ? _SKIP_PARSE_TIP : _SKIP_TIP)); // row 0 also stops a parse
    }

    QStringList horzHeaders;
    horzHeaders << translate(_OP)
                << translate(_FILE)
                << translate(_PROGR)
                << translate(_SIZE)
                << translate(_SKIP);

    progressSheet->setHorizontalHeaderLabels(horzHeaders);
    // The headers come first, because a translation may widen them.
    sizeColumns();
}


void ProgressTab::showTransfer(int row, int column)
{
    if (column == CANCEL_COLUMN) {
        return;
    }

    HTTraQt *const main = mainWindow;
    auto activeRows = [main]() {
        QVector<t_StatsBuffer> rows;
        QMutexLocker lock(&main->engine.mutex);

        for (const t_StatsBuffer &r : main->engine.rows) {
            if (!r.strStatus.isEmpty()) {
                rows << r;
            }
        }

        return rows;
    };

    bool active;
    QString key;
    {
        QMutexLocker lock(&mainWindow->engine.mutex);
        active = !mainWindow->engine.rows[row].strStatus.isEmpty();
        key = transferKey(mainWindow->engine.rows[row]);
    }

    if (!active) {
        return;
    }

    TransferDialog *dialog = new TransferDialog(activeRows, key, this);
    mainWindow->addHelpKey(dialog, guideUrl(mainWindow->helpDirs, wizardHelpTopic(HTTraQt::ProgressPage)));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}


void ProgressTab::cancelDwnload()
{
    if (mainWindow->engine.opt() == nullptr) {
        return;
    }

    QObject *p;
    p = sender();

    for(int i = 0; i < cancelButtons.count(); ++i) {
        if (p == cancelButtons[i]) {
            if (skipParse(mainWindow->engine.opt(), i, scanningShown)) {
                break;
            }

            // A refused cancel needs no action.
            hts_boolean queued = hts_cancel_transfer(mainWindow->engine.opt(), mainWindow->engine.rows[i].slot,
                                                     mainWindow->engine.rows[i].id);
            Q_UNUSED(queued);
            break;
        }
    }
}


bool ProgressTab::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide) {
        const int row = cancelButtons.indexOf(qobject_cast<QPushButton *>(watched));

        if (row >= 0) {
            updateSkipCell(row);
        }
    }

    if (watched == progressSheet->viewport() && event->type() == QEvent::Resize) {
        fitColumns();
    }

    if (watched == logView && event->type() == QEvent::Show) {
        // Showing a log that got text while hidden scrolls it to the end of the longest line.
        QTimer::singleShot(0, logView, [this]() {
            logView->horizontalScrollBar()->setValue(0);
        });
    }

    return QWidget::eventFilter(watched, event);
}

void ProgressTab::showLog()
{
    const EngineLog::Batch batch = mainWindow->engineLog.take();

    for (const EngineLog::Line &line : batch.lines) {
        logView->appendPlainText(EngineLog::format(line));
    }

    for (const EngineLog::FailedLink &link : batch.failed) {
        if (failedSheet->rowCount() >= EngineLog::capacity) {
            failedSheet->removeRow(0);
        }

        const int row = failedSheet->rowCount();
        failedSheet->insertRow(row);
        failedSheet->setItem(row, 0, new QTableWidgetItem(link.url));
        failedSheet->setItem(row, 1, new QTableWidgetItem(link.reason));
    }
}


void ProgressTab::describeEmptyLog()
{
    // Screen readers do not read the placeholder.
    const QString description = logView->document()->isEmpty() ? translate(_LOG_EMPTY) : QString();

    if (logView->accessibleDescription() != description) {
        logView->setAccessibleDescription(description);
    }
}


void ProgressTab::clearLog()
{
    logView->clear();
    failedSheet->setRowCount(0);
}


void ProgressTab::moveLogPages(QTabWidget *from, QTabWidget *to)
{
    for (QWidget *page : {static_cast<QWidget *>(tabLog), static_cast<QWidget *>(tabFailed)}) {
        const int i = from->indexOf(page);

        if (i >= 0) {
            const QString title = from->tabText(i);
            from->removeTab(i);
            to->addTab(page, title);
        }
    }

    to->setVisible(to->count() > 0);
}


void ProgressTab::setTrayToolTip(const QString &text)
{
    // The page refreshes ten times a second, and the tooltip rarely changes.
    if (mainWindow->trayIcon->toolTip() != text) {
        mainWindow->trayIcon->setToolTip(text);
    }
}


// Refresh
void ProgressTab::update()
{
    showLog();

    if (mainWindow->engine.opt() == nullptr) {
        return;
    }

    QMutexLocker lock(&mainWindow->engine.mutex);

    pollEngine(mainWindow->engine);

    if (!mainWindow->engine.ended) {
        if (mainWindow->engine.info.refresh) {
            hts_is_parsing(mainWindow->engine.opt(), 0);        // refresh while parsing

            // while(INFILLMEM_LOCKED) Sleep(10);    // attendre au cas où
            if (!mainWindow->engine.ended) {
                inProcessRefresh();    // on refresh!
            }
        }
    }
}


void ProgressTab::inProcessRefresh()
{
    if (mainWindow->engine.ended) {
        return;
    }

    if (!mainWindow->engine.info.refresh) {
        return;
    }

    QString lnk;

    l_process->setText(translate(_INPROGRESS) + " " + mainWindow->currentProject);


    if (mainWindow->engine.info.stat_back) {
        lnk = QString::asprintf("%d/%d (+%d)", mainWindow->engine.info.lien_n, mainWindow->engine.info.lien_tot - 1, mainWindow->engine.info.stat_back);
    } else {
        lnk = QString::asprintf("%d/%d", mainWindow->engine.info.lien_n, mainWindow->engine.info.lien_tot - 1);
    }


    // trayIcon stays null when the desktop has no system tray.
    bool isIconic = mainWindow->trayIcon != nullptr && mainWindow->trayIcon->isVisible();

    // not Iconmodus
    if (isIconic == false) {
        const bool paused = !mainWindow->engine.stopRequested && hts_setpause(mainWindow->engine.opt(), -1);
        const int parsePercent = updateStatusLine(paused);
        updateCounters(lnk);
        updateTransferRows(parsePercent, paused);
    }

    updateTitle(lnk, isIconic);
}


int ProgressTab::updateStatusLine(bool paused)
{
    const bool stopping = mainWindow->engine.stopRequested;
    const int parsePercent = stopping || paused ? 0 : hts_is_parsing(mainWindow->engine.opt(), -1);
    const bool parsing = parsePercent != 0;
    const int phase = parsing ? hts_is_testing(mainWindow->engine.opt()) : 0;

    const QString status = statusText(stopping, paused, parsing, phase, inforun->text());
    inforun->setText(status);

    // Screen readers hear each pause, resume and stop, but not each new phase of a running mirror.
    const HeardState state = stopping ? HeardState::Stopping : paused ? HeardState::Paused : HeardState::Running;

    if (state != heardState) {
        heardState = state;
        announce(inforun, status);
    }

    if (paused) {
        pauseEmphasis->start();
    } else {
        pauseEmphasis->stop();
    }

    return parsePercent;
}


void ProgressTab::updateCounters(const QString &lnk)
{
    i1->setText(elapsedTimeText(mainWindow->engine.info.stat_time));

    i0->setText(byteCountText(mainWindow->engine.info.stat_bytes));

    i2->setText(lnk);    // scanned

    i3->setText(QString::number(qMax(mainWindow->engine.info.stat_nsocket, 0))); // -1 while waiting for the start hour

    i4->setText(transferRateText(mainWindow->engine.info.irate, mainWindow->engine.info.rate));

    i5->setText(QString::number(mainWindow->engine.info.stat_errors));

    // Only the first error is announced, because the end page gives the outcome.
    if (!heardErrors && mainWindow->engine.info.stat_errors > 0) {
        heardErrors = true;
        announce(i5, l_errors->text() + " " + i5->text());
    }

    i6->setText(QString::number(mainWindow->engine.info.stat_written));

    QString tempo;
    int pc = 0;

    if (mainWindow->engine.info.stat_written) {
        pc = static_cast<int>((mainWindow->engine.info.stat_updated * 100) / (mainWindow->engine.info.stat_written));
    }


    if (pc) {
        tempo = QString::asprintf("%d (%d%%)", mainWindow->engine.info.stat_updated, pc);
    } else {
        tempo = QString::asprintf("%d", mainWindow->engine.info.stat_updated);
    }

    i7->setText(tempo);
}


void ProgressTab::updateTransferRows(int parsePercent, bool paused)
{
    const bool parsing = parsePercent != 0;
    {
        for (int i = 0; i < NStatsBuffer; i++) {
            t_StatsBuffer &row = mainWindow->engine.rows[i];

            progressSheet->item(i, PROGRESS_COLUMN)->setData(BarPausedRole, paused);

            if (row.sizeTotal > 0) {
                TStamp d = (static_cast<TStamp>(row.size) * 1000);
                d = d / (static_cast<TStamp>(row.sizeTotal));
                row.offset = static_cast<int>(d);
                setCellText(i, SIZE_COLUMN, byteCountText(row.sizeTotal));
            } else {
                row.offset = 0;
                setCellText(i, SIZE_COLUMN, QString());
            }

            // A busy bar of an unknown length reads the bytes received so far.
            setBar(i, row.offset, row.sizeTotal < 0 ? 0 : 1000, byteCountText(row.size));
        }

        scanningShown = parsing != 0;

        // redraw en boucle
        {
            int i = 0;

            if (parsing) {
                i++;
            }

            for( ; i < NStatsBuffer; i++) {
                QString st;
                st = mainWindow->engine.rows[i].strStatus;

                if (st.length() == 0) {
                    showSkipButton(i, false);

                    if (progressSheet->isRowHidden(i) == false) {
                        progressSheet->setRowHidden(i, true);
                    }
                } else {
                    showSkipButton(i, true);

                    if (progressSheet->isRowHidden(i) == true) {
                        progressSheet->setRowHidden(i, false);
                    }

                    setCellText(i, DESCR_COLUMN, st);
                    setCellText(i, FILENAME_COLUMN, mainWindow->engine.rows[i].name);
                    progressSheet->item(i, FILENAME_COLUMN)->setToolTip(mainWindow->engine.rows[i].file);
                    progressSheet->item(i, PROGRESS_COLUMN)->setToolTip(mainWindow->engine.rows[i].file);
                    nameSkipButton(i);
                }
            }
        }
        //
    }

    /* else*/
    if (parsing) {  // parsing
        //
        setBar(0, parsePercent, 100);
        setCellText(0, DESCR_COLUMN, translate(_SCANNING));
        setCellText(0, FILENAME_COLUMN, mainWindow->engine.rows[0].name);
        showSkipButton(0, true); // Skip stops the parse
        progressSheet->setRowHidden(0, false); // a refresh before the parse may have hidden an empty row 0
        nameSkipButton(0);

    }
}


void ProgressTab::updateTitle(const QString &lnk, bool isIconic)
{
    QString info;

    if (mainWindow->engine.info.stat_nsocket == -1) {
        const int wait = qMax(mainWindow->engine.info.ft, 1);
        setCellText(0, DESCR_COLUMN, QString());
        setCellText(0, FILENAME_COLUMN, translate(_WAITSPECHOUR));
        setBar(0, qBound(0, mainWindow->engine.info.ft - mainWindow->engine.info.stat_time, wait), wait);
        showSkipButton(0, false); // there is no transfer to skip yet
        progressSheet->setRowHidden(0, false);

        if (isIconic == true /*&& ( !this_CSplitterFrame->iconifie )*/) {    // minimized, but not to the tray
            info = QString::asprintf("[%d s]", mainWindow->engine.info.stat_time);
            setTrayToolTip(info);
        } else {
            info =  translate(_MIRRWAIT);
            info.replace("%d", QString::number(mainWindow->engine.info.stat_time));
        }

    } else {
        if (isIconic == true ) {    // iconmodus
            info = QString("[" +  lnk + "]");
            setTrayToolTip(info);
        } else {
            info = translate(_MIRRINPROGRESS);
            info.replace("%s,", QString(lnk + ","));
            info.replace("%s", byteCountText(mainWindow->engine.info.stat_bytes));
        }
    }

    if (!info.isEmpty()) {
        mainWindow->showTitle(info);
    }
}



