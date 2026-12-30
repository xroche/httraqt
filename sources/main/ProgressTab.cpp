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

#include <QProgressBar>
#include <QTableView>
#include <QPushButton>
#include <QMutexLocker>
#include <QScrollBar>
#include <QTimer>
#include <QEvent>
#include <QLabel>
#include <QObject>
#include <QResizeEvent>
#include <QStringList>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>

#ifndef NStatsBuffer
#define NStatsBuffer  14
#endif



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
    this->mainWindow->global_opt = nullptr;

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
        return mirrorStoppable(this->mainWindow->global_opt, this->mainWindow->termine, this->mainWindow->soft_term_requested);
    };
    installEventFilter(drop);
    setAcceptDrops(true);
    logView->installEventFilter(this);
    connect(logView, &QPlainTextEdit::textChanged, this, &ProgressTab::describeEmptyLog);

    for (int i = 0; i < NStatsBuffer; i++) {
        QLabel *operation = new QLabel();
        operation->setTextFormat(Qt::PlainText);
        progressSheet->setCellWidget(i, DESCR_COLUMN, operation);

        QLabel *name = new QLabel();
        name->setTextFormat(Qt::PlainText); // a URL is not markup
        progressSheet->setCellWidget(i, FILENAME_COLUMN, name);

        QProgressBar* pb = new QProgressBar();
        pb->setRange(0, 1000);
        pb->setTextVisible(false); // not every style draws bar text, so the name has its own column
        progressSheet->setCellWidget(i, PROGRESS_COLUMN, pb);

        progressSheet->setCellWidget(i, SIZE_COLUMN, new QLabel());

        QPushButton *nb;
        nb = new QPushButton();
        nb->setHidden(true);
        cancelButtons << nb;

        progressSheet->setCellWidget(i, CANCEL_COLUMN, nb);
        progressSheet->setRowHeight(i, qMax(20, nb->sizeHint().height() + 1)); // the grid line takes one pixel

        connect(nb, &QPushButton::pressed, this, &ProgressTab::cancelDwnload);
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


void ProgressTab::resizeEvent(QResizeEvent *)
{
    sizeColumns();
}


void ProgressTab::sizeColumns()
{
    int tableWidth = width();
    progressSheet->setColumnWidth(DESCR_COLUMN, tableWidth * 0.12);
    progressSheet->setColumnWidth(FILENAME_COLUMN, tableWidth * 0.36);
    progressSheet->setColumnWidth(PROGRESS_COLUMN, tableWidth * 0.14);
    progressSheet->setColumnWidth(SIZE_COLUMN, tableWidth * 0.14); // for size, "1023,99MiB" included
    progressSheet->setColumnWidth(CANCEL_COLUMN, qMax(int(tableWidth * 0.10), cancelButtons.first()->sizeHint().width() + 1));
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
        cancelButtons[i]->setAccessibleName(translate(_SKIP) + " " + QString::number(i + 1)); // tells the rows apart
        cancelButtons[i]->setToolTip(translate(i == 0 ? _SKIP_PARSE_TIP : _SKIP_TIP)); // row 0 also stops a parse
    }

    sizeColumns(); // a longer translation of SKIP needs a wider column

    QStringList horzHeaders;
    horzHeaders << translate(_OP)
                << translate(_FILE)
                << translate(_PROGR)
                << translate(_SIZE)
                << "";

    progressSheet->setHorizontalHeaderLabels(horzHeaders);
}


void ProgressTab::showTransfer(int row, int column)
{
    if (column == CANCEL_COLUMN) {
        return;
    }

    HTTraQt *const main = mainWindow;
    auto activeRows = [main]() {
        QVector<t_StatsBuffer> rows;
        QMutexLocker lock(&main->mutex);

        for (const t_StatsBuffer &r : main->StatsBuffer) {
            if (!r.strStatus.isEmpty()) {
                rows << r;
            }
        }

        return rows;
    };

    bool active;
    QString key;
    {
        QMutexLocker lock(&mainWindow->mutex);
        active = !mainWindow->StatsBuffer[row].strStatus.isEmpty();
        key = transferKey(mainWindow->StatsBuffer[row]);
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
    if (mainWindow->global_opt == nullptr) {
        return;
    }

    QObject *p;
    p = sender();

    for(int i = 0; i < cancelButtons.count(); ++i) {
        if (p == cancelButtons[i]) {
            if (skipParse(mainWindow->global_opt, i, scanningShown)) {
                break;
            }

            // A refused cancel needs no action.
            hts_boolean queued = hts_cancel_transfer(mainWindow->global_opt, mainWindow->StatsBuffer[i].slot,
                                                     mainWindow->StatsBuffer[i].id);
            Q_UNUSED(queued);
            break;
        }
    }
}


bool ProgressTab::eventFilter(QObject *watched, QEvent *event)
{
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

    if (mainWindow->global_opt == nullptr) {
        return;
    }

    QMutexLocker lock(&mainWindow->mutex);

    pollEngine();

    if (!mainWindow->termine) {
        if (mainWindow->SInfo.refresh) {
            hts_is_parsing(mainWindow->global_opt, 0);        // refresh while parsing

            // while(INFILLMEM_LOCKED) Sleep(10);    // attendre au cas où
            if (!mainWindow->termine) {
                inProcessRefresh();    // on refresh!
            }
        }
    }
}


void ProgressTab::inProcessRefresh()
{
    if (mainWindow->termine) {
        return;
    }

    if (!mainWindow->SInfo.refresh) {
        return;
    }

    QString lnk;

    l_process->setText(translate(_INPROGRESS) + " " + mainWindow->currentProject);


    if (mainWindow->SInfo.stat_back) {
        lnk = QString::asprintf("%d/%d (+%d)", mainWindow->SInfo.lien_n, mainWindow->SInfo.lien_tot - 1, mainWindow->SInfo.stat_back);
    } else {
        lnk = QString::asprintf("%d/%d", mainWindow->SInfo.lien_n, mainWindow->SInfo.lien_tot - 1);
    }


    // trayIcon stays null when the desktop has no system tray.
    bool isIconic = mainWindow->trayIcon != nullptr && mainWindow->trayIcon->isVisible();

    // not Iconmodus
    if (isIconic == false) {
        const bool paused = !mainWindow->soft_term_requested && hts_setpause(mainWindow->global_opt, -1);
        const int parsePercent = updateStatusLine(paused);
        updateCounters(lnk);
        updateTransferRows(parsePercent, paused);
    }

    updateTitle(lnk, isIconic);
}


int ProgressTab::updateStatusLine(bool paused)
{
    const bool stopping = mainWindow->soft_term_requested;
    const int parsePercent = stopping || paused ? 0 : hts_is_parsing(mainWindow->global_opt, -1);
    const bool parsing = parsePercent != 0;
    const int phase = parsing ? hts_is_testing(mainWindow->global_opt) : 0;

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
    i1->setText(elapsedTimeText(mainWindow->SInfo.stat_time));

    i0->setText(byteCountText(mainWindow->SInfo.stat_bytes));

    i2->setText(lnk);    // scanned

    i3->setText(QString::number(qMax(mainWindow->SInfo.stat_nsocket, 0))); // -1 while waiting for the start hour

    i4->setText(transferRateText(mainWindow->SInfo.irate, mainWindow->SInfo.rate));

    i5->setText(QString::number(mainWindow->SInfo.stat_errors));

    // Only the first error is announced, because the end page gives the outcome.
    if (!heardErrors && mainWindow->SInfo.stat_errors > 0) {
        heardErrors = true;
        announce(i5, l_errors->text() + " " + i5->text());
    }

    i6->setText(QString::number(mainWindow->SInfo.stat_written));

    QString tempo;
    int pc = 0;

    if (mainWindow->SInfo.stat_written) {
        pc = static_cast<int>((mainWindow->SInfo.stat_updated * 100) / (mainWindow->SInfo.stat_written));
    }


    if (pc) {
        tempo = QString::asprintf("%d (%d%%)", mainWindow->SInfo.stat_updated, pc);
    } else {
        tempo = QString::asprintf("%d", mainWindow->SInfo.stat_updated);
    }

    i7->setText(tempo);
}


void ProgressTab::updateTransferRows(int parsePercent, bool paused)
{
    const bool parsing = parsePercent != 0;
    {
        for (int i = 0; i < NStatsBuffer; i++) {
            t_StatsBuffer &row = mainWindow->StatsBuffer[i];
            QProgressBar *p = static_cast<QProgressBar *>(progressSheet->cellWidget(i, PROGRESS_COLUMN));
            QLabel *tsize = static_cast<QLabel *>(progressSheet->cellWidget(i, SIZE_COLUMN));

            p->setEnabled(!paused);

            if (row.sizeTotal > 0) {
                TStamp d = (static_cast<TStamp>(row.size) * 1000);
                d = d / (static_cast<TStamp>(row.sizeTotal));
                row.offset = static_cast<int>(d);
                tsize->setText(byteCountText(row.sizeTotal));
            } else {
                row.offset = 0;
                tsize->setText(QString()); // not clear(), which repaints even when empty
            }

            p->setRange(0, row.sizeTotal < 0 ? 0 : 1000); // 0..0 is a busy bar
            p->setValue(row.offset);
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
                QLabel *ti = static_cast<QLabel *>(progressSheet->cellWidget(i, DESCR_COLUMN));
                st = mainWindow->StatsBuffer[i].strStatus;

                if (st.length() == 0) {
                    progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);

                    if (progressSheet->isRowHidden(i) == false) {
                        progressSheet->setRowHidden(i, true);
                    }
                } else {
                    progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(false);

                    if (progressSheet->isRowHidden(i) == true) {
                        progressSheet->setRowHidden(i, false);
                    }

                    ti->setText(st);

                    QLabel *name = static_cast<QLabel *>(progressSheet->cellWidget(i, FILENAME_COLUMN));
                    name->setText(mainWindow->StatsBuffer[i].name);
                    name->setToolTip(mainWindow->StatsBuffer[i].file);
                    progressSheet->cellWidget(i, PROGRESS_COLUMN)->setToolTip(mainWindow->StatsBuffer[i].file);


                    if ((mainWindow->StatsBuffer[i].strStatus.length() == 0) != (mainWindow->StatsBuffer[i].actived)) {
                        mainWindow->StatsBuffer[i].actived = !mainWindow->StatsBuffer[i].actived;

                        if (!mainWindow->StatsBuffer[i].actived) {
                            progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);
                        } else {
                            progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(false);
                        }
                    }

                    /*      } else {

                              progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);
                          }*/
                }
            }
        }
        //
    }

    /* else*/
    if (parsing) {  // parsing
        //
        QProgressBar *p;
        p = static_cast<QProgressBar *>(progressSheet->cellWidget(0, PROGRESS_COLUMN));
        p->setRange(0, 100);
        p->setValue(parsePercent);

        QLabel *ti = static_cast<QLabel *>(progressSheet->cellWidget(0, DESCR_COLUMN));
        ti->setText(translate(_SCANNING));

        static_cast<QLabel *>(progressSheet->cellWidget(0, FILENAME_COLUMN))->setText(mainWindow->StatsBuffer[0].name);

    }
}


void ProgressTab::updateTitle(const QString &lnk, bool isIconic)
{
    QString info;

    if (mainWindow->SInfo.stat_nsocket == -1) {
        QProgressBar *bar = static_cast<QProgressBar *>(progressSheet->cellWidget(0, PROGRESS_COLUMN));
        static_cast<QLabel *>(progressSheet->cellWidget(0, DESCR_COLUMN))->setText(QString());
        static_cast<QLabel *>(progressSheet->cellWidget(0, FILENAME_COLUMN))->setText(translate(_WAITSPECHOUR));
        bar->setRange(0, qMax(mainWindow->SInfo.ft, 1));
        bar->setValue(qBound(0, mainWindow->SInfo.ft - mainWindow->SInfo.stat_time, bar->maximum()));
        progressSheet->setRowHidden(0, false);

        if (isIconic == true /*&& ( !this_CSplitterFrame->iconifie )*/) {    // minimized, but not to the tray
            info = QString::asprintf("[%d s]", mainWindow->SInfo.stat_time);
            setTrayToolTip(info);
        } else {
            info =  translate(_MIRRWAIT);
            info.replace("%d", QString::number(mainWindow->SInfo.stat_time));
        }

    } else {
        if (isIconic == true ) {    // iconmodus
            info = QString("[" +  lnk + "]");
            setTrayToolTip(info);
        } else {
            info = translate(_MIRRINPROGRESS);
            info.replace("%s,", QString(lnk + ","));
            info.replace("%s", byteCountText(mainWindow->SInfo.stat_bytes));
        }
    }

    if (!info.isEmpty()) {
        mainWindow->showTitle(info);
    }
}



