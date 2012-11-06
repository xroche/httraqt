/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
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
#include "./includes/StartTab.h"
#include "../icons/httraqt_icon.h"
#include "./includes/httraq.h"

// #include <iostream.h>

extern httraq* mainWidget;


StartTab::StartTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    label->setPixmap(QPixmap(httraq_xpm));

    guiText = label01->text();
}


void StartTab::translate()
{
    QString msg = guiText;

    QString tmp = translateString(msg);
//     qDebug() << "start tab" << tmp;
    label01->setText(tmp);

    l_version->setText(PROGRAM_VERSION);
}


bool StartTab::testIt()
{
}
