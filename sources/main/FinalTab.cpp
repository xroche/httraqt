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

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QUrl>

#include "includes/httraqt.h"
#include "includes/FinalTab.h"


FinalTab::FinalTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);
    logTabs->hide();
    label1176->setTextFormat(Qt::PlainText); // the engine's message may hold markup

    connect(label3, &QPushButton::clicked, this, &FinalTab::onViewLog);
    connect(label4, &QPushButton::clicked, this, &FinalTab::onBrowseLocalWebsite);

    logMinSize = label3->minimumSize();

    // WinHTTrack's rate.
    logBlink = new QTimer(this);
    logBlink->setObjectName("logBlink");
    logBlink->setInterval(250);
    connect(logBlink, &QTimer::timeout, this, &FinalTab::onBlink);
}


// Counts the failed links and lists the first ones, as WinHTTrack's end message does.
static QString failedLinksText(const EngineLog::FailedSummary &failed)
{
    // WinHTTrack cuts at 100 bytes; this cuts at 100 UTF-16 units.
    const int entryMax = 100;

    if (failed.count <= 0) {
        return QString();
    }

    QString text = "\n\n" + QString(cTranslator::translate(_LINKS_FAILED)).replace("%d", QString::number(failed.count));

    for (const EngineLog::FailedLink &link : failed.first) {
        QString entry = link.url + " (" + link.reason + ")";

        if (entry.size() > entryMax) {
            int cut = entryMax - 3;

            if (entry.at(cut).isLowSurrogate()) {
                cut--;
            }

            entry = entry.left(cut) + "...";
        }

        text += "\n  " + entry;
    }

    if (failed.count > failed.first.size()) {
        text += "\n  " + QString(cTranslator::translate(_LINKS_FAILED_MORE)).replace("%d", QString::number(failed.count - failed.first.size()));
    }

    return text;
}


void FinalTab::translateTab(void)
{
    updateLogButton();
    label4->setText(translate(_BROWSEWEBSITE));
    label4->setToolTip(translate(_BROWSE_START_TIP));

    if (endState) {
        QString text = translate(mirrorEndTextId(*endState));

        // Explain the engine's reason, or else quote a failed mirror's message as WinHTTrack does.
        if (*endState == MirrorEnd::Failed || *endState == MirrorEnd::RolledBack) {
            const QString why = mirrorReasonText(endReason);

            if (!why.isEmpty()) {
                text += "\n\n" + why;
            } else if (*endState == MirrorEnd::Failed && !endMessage.isEmpty()) {
                text += "\n\n\"" + endMessage + "\"";
            }
        }

        text += failedLinksText(failedLinks);

        // WinHTTrack checks hts-err.txt, but HTTraQt asks the engine for a single log.
        if (hadErrors()) {
            text += translate(_TIP_VIEW_LOG);
        }

        label1176->setText(text);
    }
}


void FinalTab::showEndState(MirrorEnd end, const QString &message, const QString &reason)
{
    endState = end;
    endMessage = message;
    endReason = reason;
    failedLinks = mainWindow->engineLog.failedSummary();
    translateTab();
}


void FinalTab::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateLogButton();
}


void FinalTab::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    logBlink->stop();
    showLogText(true);
}


void FinalTab::updateLogButton()
{
    // As in WinHTTrack, the button names the error log when the mirror had errors.
    showLogText(true);

    if (hadErrors() && isVisible()) {
        if (!logBlink->isActive()) {
            logBlink->start();
        }
    } else {
        logBlink->stop();
    }
}


void FinalTab::onBlink()
{
    showLogText(!logTextShown);
}


void FinalTab::showLogText(bool shown)
{
    const QString text = translate(hadErrors() ? _VIEWERRLOG : _VIEWLOG);
    logTextShown = shown;

    if (shown) {
        label3->setText(text);

        if (isVisible()) {
            mainWindow->wizardMnemonics(); // a hidden page gets its letters when shown
        }

        // The blank phase must not shrink the button.
        label3->setMinimumSize(label3->sizeHint().expandedTo(logMinSize));
        return;
    }

    const QString lettered = label3->text();
    label3->setText(QString());
    label3->setShortcut(QKeySequence::mnemonic(lettered));
}


bool FinalTab::hadErrors() const
{
    return endState && mainWindow->SInfo.stat_errors > 0;
}


void FinalTab::onViewLog()
{
    if (hadErrors()) {
        mainWindow->viewErrorLog();
    } else {
        mainWindow->viewLog();
    }
}

void FinalTab::onBrowseLocalWebsite()
{
    const QString dir = mainWindow->currentProjectDir();
    const QString index = dir + "/index.html";

    if (QFile::exists(index)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(index));
        return;
    }

    QString text = translate(_NOINDEXFILE);
    text.replace("%s", QDir::toNativeSeparators(dir));
    MessageBox::exec(this, translate(_ERROR), text, QMessageBox::Warning);
}


