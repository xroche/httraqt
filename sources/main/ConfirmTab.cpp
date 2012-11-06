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

#include "./includes/httraq.h"
#include "./includes/ConfirmTab.h"

// class httraq;
extern httraq* mainWidget;

ConfirmTab::ConfirmTab(QWidget *parent) : QWidget(parent)
{
    setupUi(this);
//   mainWidget = (httraq*) parent->parent();
    guiText[0] = label01->text();
//   guiText.t02 = label02->text();
//   guiText.t03 = label03->text();
    guiText[1] = label04->text();
    guiText[2] = label05->text();
    guiText[3] = label06->text();

//   guiText.g01 = group01->title();
    guiText[4] = group02->title();
//   guiText.l01 = "Do not connect to a provider (already connected)\n";

//   QString tlist = guiText.l01;
//   QStringList lCombo = tlist.split("\n");
//   label10->insertItems(0, lCombo);
}

void ConfirmTab::translate()
{
//   QString tlist = translateString(guiText.l01);
//   QStringList lCombo = tlist.split("\n");
//   label10->insertItems(0, lCombo);

    label01->setText(translateString(guiText[0]));
//   label02->setText(translateString(guiText.t02));
//   label03->setText(translateString(guiText.t03));
    label04->setText(translateString(guiText[1]));
    label05->setText(translateString(guiText[2]));
    label06->setText(translateString(guiText[3]));

//   group01->setTitle(translateString(guiText.g01));
    group02->setTitle(translateString(guiText[4]));
}



