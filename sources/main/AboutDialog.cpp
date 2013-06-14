/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2013 by Eduard Kalinowski                            *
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
// #include <QDesktopServices>
#include <QUrl>

#include "./includes/httraqt.h"
#include "./includes/AboutDialog.h"
#include "../icons/httraqt_icon.h"
#include "../version.h"


AboutDialog::AboutDialog(QWidget *parent, Qt::WFlags fl)
    : QDialog(parent, fl)
{
    setupUi(this);

    this->parent = (HTTraQt*)parent;

    setStyleSheet(this->parent->programStyleSheet);

    translate();
    connect(pushButton, SIGNAL(clicked()), this, SLOT(reject()));
    label_2->setPixmap(QPixmap(httraq_xpm));

    adjustSize();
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

    setStyleSheet(parent->programStyleSheet);

    pushButton->setText(translateString("Close"));

    QString str2 = translateString(str1);
    str2.replace("\n", "<br>");

    QString str3 = "Please visit our Web page";
    QString str4 = translateString(str3);

    QString outStr = QString().sprintf(PROGRAM_FULL_NAME, HTTQTVERSION) + "<br>" + str2 + "<br><br>" + str4;
    outStr += QString().sprintf("<br>HTTrack <a href=\"%s\">%s</a>", HTTRACK_STR, HTTRACK_STR);
    outStr += QString().sprintf("<br>HTTraQt <a href=\"%s\">%s</a>", HTTRAQT_STR, HTTRAQT_STR);

    label->setText(outStr);

    // В знак благодарности вы можете:
    // Поделиться ссылкой на программу
    // Написать о неточностях, ошибках в программе
    // Отблагодарить в денежном эквиваленте
    QString l = QString().sprintf(" <a href=\"%s\">PayPal link</a>", DONATE_STR);
    QString t = "<b>" + translateString("How You can thank a developer:") + "</b><br><br>"
                "- " + translateString("Share the link to this program or to this project") + "<br>"
                "- " + translateString("Report to developer about bugs or mistakes in the program") + "<br>"
                "- " + translateString("Make a donation, click:") + l;

    label_3->setText(t);
    label_3->setTextFormat(Qt::RichText);
    label_3->setTextInteractionFlags(Qt::TextBrowserInteraction);
    label_3->setOpenExternalLinks(true);
}

