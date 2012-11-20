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

#include "./includes/httraqt.h"
#include "./includes/ConfirmTab.h"

// class httraq;
// extern HTTraQt* mainWidget;

ConfirmTab::ConfirmTab(QWidget *parent) : QWidget(parent)
{
    setupUi(this);

    translate();
}

void ConfirmTab::translate()
{
    label01->setText(translateString(_ADJ));
    label04->setText(translateString(_SHUTD));
    label05->setText(translateString(_TR_SHED));
    label06->setText(translateString(_SAV_SETTINGS));
    group02->setTitle(translateString(_ON_HOLD));
}



