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
}


void AboutDialog::onPayPal(void)
{
    QDesktopServices::openUrl(QUrl((DONATE_STR)));
}


void AboutDialog::translate()
{
    QString str1 = "\r\n(Please notify us of any bug or problem)"
                   "\r\n\r\nDevelopment:"
                   "\r\nInterface (Windows): Xavier Roche"
                   "\r\nInterface (Qt4 based): Eduard Kalinowski (eduard_kalinowski@yahoo.de)"
                   "\r\nSpider: Xavier Roche"
                   "\r\nJavaParserClasses: Yann Philippot\r\n"
                   "\r\n(C)1998-2003 Xavier Roche and other contributors"
                   "\r\nMANY THANKS for translation tips to:"
                   "\r\nRobert Lagadec (rlagadec@yahoo.fr)";

    QString str2 = translateString(str1);

    QString str3 = "Please visit our Web page";
    QString str4 = translateString(str3);

    QString outStr = QString().sprintf(PROGRAM_FULL_NAME, PROGRAM_VERSION) + "\n" + str2 + "\n\n" + str4 + "\nhttp://httraqt.sourceforge.net/";

    label->setText(outStr);
}

