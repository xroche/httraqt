/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; you can redistribute it and/or                *
 * modify it under the terms of the GNU Lesser General Public              *
 * License as published by the Free Software Foundation; either            *
 * version 3 of the License, or (at your option) any later version.        *
 *                                                                         *
 * HTTraQt is distributed in the hope that it will be useful, but          *
 * WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.                    *
 *                                                                         *
 * See the GNU Lesser General Public License for more details.             *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QtGui>
#include <QDesktopServices>
#include <QUrl>

#include "./includes/httraqt.h"
#include "./includes/AboutDialog.h"
#include "../icons/btn_donate.h"
// #include "../icons/paypal_d.h"
#include "../icons/httraqt_icon.h"

extern HTTraQt* mainWidget;


AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);

    translate();
    connect(toolButton, SIGNAL(clicked()), this, SLOT(onPayPal()));
    toolButton->setIcon(QIcon(btn_donate_xpm));
    label_2->setPixmap(QPixmap(httraq_xpm));
    label_2->adjustSize();

    adjustSize();
}


void AboutDialog::onPayPal(void)
{
    QDesktopServices::openUrl(QUrl((DONATE_STR)));
}


void AboutDialog::translate()
{
    QString str1 = "\n(Please notify us of any bug or problem)"
                   "\n\nDevelopment:"
                   "\nInterface (Windows): Xavier Roche"
                   "\nInterface (Qt4 based): Eduard Kalinowski"
                   "\nSpider: Xavier Roche"
                   "\nJavaParserClasses: Yann Philippot\n"
                   "\n(C)1998-2003 Xavier Roche and other contributors"
                   "\nMANY THANKS for translation tips to:"
                   "\nRobert Lagadec (rlagadec@yahoo.fr)";

    QString str2 = translateString(str1);
    str2.replace("\n", "<br>");

    QString str3 = "Please visit our Web page";
    QString str4 = translateString(str3);

    QString outStr = QString().sprintf(PROGRAM_FULL_NAME, PROGRAM_VERSION) + "<br>" + str2 + "<br><br>" + str4;
    outStr += QString().sprintf("<br>HTTrack <a href=\"%s\">%s</a>", HTTRACK_STR, HTTRACK_STR);
    outStr += QString().sprintf("<br>HTTraQt <a href=\"%s\">%s</a>", HTTRAQT_STR, HTTRAQT_STR);

    label->setText(outStr);

    label_3->setText("Donate to support HTTraQt development");
}

