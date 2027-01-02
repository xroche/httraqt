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

#include <QUrl>
#include <QDialog>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include "includes/httraqt.h"
#include "includes/AboutDialog.h"
#include "includes/engineinfo.h"
#include "includes/fitscreen.h"
#include "includes/mnemonic.h"
#include "version.h"
#include "versionlabel.h"


AboutDialog::AboutDialog(QWidget *parent, Qt::WindowFlags fl)
    : QDialog(parent, fl)
{
    setupUi(this);
    pushButton = buttonBox->button(QDialogButtonBox::Close);
    pushButton->setObjectName("pushButton");

    this->mainWindow = static_cast<HTTraQt*>(parent);

    translateDialog();
    connect(pushButton, &QPushButton::clicked, this, &AboutDialog::reject);
    // The href has no query, so the click builds the prefilled URL.
    connect(label_3, &QLabel::linkActivated, this, [this] {
        mainWindow->openInBrowser(bugReportUrl(), this);
    });
    this->mainWindow->linkBanner(bannerButton);

    giveMnemonics({this});
    fitScrollArea(wrapInScrollArea(label));
    pushButton->setFocus();
}


void AboutDialog::keyPressEvent(QKeyEvent *event)
{
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;

    if (focusWidget() == bannerButton && enter && event->isAutoRepeat()) {
        event->accept(); // holding Enter must not close About after opening the site
    } else if (focusWidget() == bannerButton && HTTraQt::isPlainEnter(event)) {
        bannerButton->click();
    } else {
        QDialog::keyPressEvent(event);
    }
}


void AboutDialog::translateDialog()
{
    setWindowTitle(translate(L_K2));
    pushButton->setText(translate(_CLOSE));

    QString str2 = translate(_NOTIFY) + "\n" + translate(_QT_CREDITS);
    str2.replace("\n", "<br>");

    QString str4 = translate(_VISITPAGE);
    const QString engine = "HTTrack engine " + engineVersionText(hts_version(), hts_is_available()).toHtmlEscaped();
    QString outStr = QString::asprintf(PROGRAM_FULL_NAME, HTTQTVERSION_LABEL) + "<br>" + engine + "<br>" + str2 + "<br><br>" + str4;
    outStr += "<br>HTTrack <a href=\"" + QString(HTTRACK_STR) + "\">" + QString(HTTRACK_STR) + "</a>";
    outStr += "<br>HTTraQt <a href=\"" + QString(HTTRAQT_STR) + "\">" + QString(HTTRAQT_STR) + "</a>";

    label->setText(outStr);
    label->setTextInteractionFlags(Qt::TextBrowserInteraction); // Tab reaches the links

    QString t = "<b>" + translate(_HOW_THANK) + "</b><br><br>"
                "- " + translate(_SHARE_LINK) + "<br>"
                "- <a href=\"" + bugReportUrl().toString(QUrl::RemoveQuery) + "\">" + translate(_REPORT_BUG) + "</a><br>"
                "- " + translate(_MAKE_DONATE) + "<br>"
                "- " + translate(_MAKE_TRANSLATION);

    label_3->setText(t);
    label_3->setTextFormat(Qt::RichText);
    label_3->setTextInteractionFlags(Qt::TextBrowserInteraction);
}

