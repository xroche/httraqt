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
#include "./includes/StartTab.h"
#include "../icons/httraqt_icon.h"
#include "./includes/httraqt.h"
#include "../version.h"

extern HTTraQt* mainWidget;


StartTab::StartTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    label->setPixmap(QPixmap(httraq_xpm));
    label->adjustSize();// resize(479, 100);

    guiText = label01->text();
}


void StartTab::translate()
{
    QString v;
    label01->setText(translateString(guiText));
    v = QString().sprintf("%s v.%s (%s)", PROGRAM_NAME, HTTQTVERSION, PROGRAM_DATE);
    l_version->setText(v);
}


bool StartTab::testIt()
{
}
