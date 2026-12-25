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

    this->parent = static_cast<HTTraQt*>(parent);
    logTabs->hide();
    label1176->setTextFormat(Qt::PlainText); // the engine's message may hold markup

    connect(label3, SIGNAL(clicked()), this, SLOT(onViewLog()));
    connect(label4, SIGNAL(clicked()), this, SLOT(onBrowseLocalWebsite()));
}


void FinalTab::resizeEvent(QResizeEvent *event)
{
}

void FinalTab::translateTab(void)
{
    // As in WinHTTrack, the button names the error log when the mirror had errors.
    label3->setText(translate(hadErrors() ? _VIEWERRLOG : _VIEWLOG));
    label4->setText(translate(_BROWSEWEBSITE));
    label4->setToolTip(translate(_BROWSE_START_TIP));

    if (endState) {
        QString text = translate(mirrorEndTextId(*endState));

        // A failed mirror explains the engine's reason, or else quotes its message as WinHTTrack does.
        if (*endState == MirrorEnd::Failed || *endState == MirrorEnd::RolledBack) {
            const MirrorReasonText why = mirrorReasonText(endReason);

            if (why.id >= 0) {
                text += "\n\n" + QString(translate(why.id)).replace("%s", why.file != NULL ? why.file : "");
            } else if (!endMessage.isEmpty()) {
                text += "\n\n\"" + endMessage + "\"";
            }
        }

        label1176->setText(text);
    }
}


void FinalTab::showEndState(MirrorEnd end, const QString &message, const QString &reason)
{
    endState = end;
    endMessage = message;
    endReason = reason;
    translateTab();
}


bool FinalTab::hadErrors() const
{
    return endState && parent->SInfo.stat_errors > 0;
}


void FinalTab::onViewLog()
{
    if (hadErrors()) {
        parent->viewErrorLog();
    } else {
        parent->viewLog();
    }
}

void FinalTab::onBrowseLocalWebsite()
{
    const QString dir = parent->currentWorkDir + "/" + parent->currentProject;
    const QString index = dir + "/index.html";

    if (QFile::exists(index)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(index));
        return;
    }

    QString text = translate(_NOINDEXFILE);
    text.replace("%s", QDir::toNativeSeparators(dir));
    MessageBox::exec(this, translate(_ERROR), text, QMessageBox::Warning);
}


