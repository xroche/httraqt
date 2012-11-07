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
#include "./includes/FinalTab.h"

extern httraq* mainWidget;

FinalTab::FinalTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);
//   mainWidget = parent;
}

void FinalTab::translate()
{
}


void FinalTab::onViewLog()
{
}

void FinalTab::onBrowseLocalWebsite()
{
}

/*
void FinalTab::onBack()
{
  mainWidget->activateForthPage();
}

void FinalTab::onNext()
{
}

void FinalTab::onFinish()
{
}

void FinalTab::onHelp()
{
}*/






