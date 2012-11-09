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

#include "./includes/httraq.h"
#include "./includes/ConfirmTab.h"

// class httraq;
// extern HTTraQt* mainWidget;

ConfirmTab::ConfirmTab(QWidget *parent) : QWidget(parent)
{
    setupUi(this);
}

void ConfirmTab::translate()
{
    label01->setText(translateString("Please adjust connection parameters if necessary,\n"
                                     "then press FINISH to launch the mirroring operation."));
    label04->setText(translateString("Shutdown PC when finished"));
    label05->setText(translateString("Transfer scheduled for: (hh/mm/ss)"));
    label06->setText(translateString("Save settings only, do not launch download now."));
    group02->setTitle(translateString("On hold"));
}



