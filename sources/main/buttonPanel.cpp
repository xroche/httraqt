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
#include "./includes/buttonPanel.h"


extern HTTraQt* mainWidget;

buttonPanel::buttonPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    connect(saveButton, SIGNAL(clicked()), this, SLOT(onSave()));
    connect(backButton, SIGNAL(clicked()), this, SLOT(onBack()));
    connect(nextButton, SIGNAL(clicked()), this, SLOT(onNext()));
    connect(stopButton, SIGNAL(clicked()), this, SLOT(onStop()));
    connect(helpButton, SIGNAL(clicked()), this, SLOT(onHelp()));
}

void buttonPanel::onStop()
{

#if 0
    switch (mainWidget->currentTab) {
        case 0:
            break;
        case 1:
            break;
        case 2:
            break;
        case 3:
            break;
        case 4:
            break;
        default:
            break;
    }
#endif
}


void buttonPanel::translate()
{
    saveButton->setToolTip(translateString("Save prefs"));
    backButton->setToolTip(translateString("Previous"));
    nextButton->setToolTip(translateString("Next"));
    stopButton->setToolTip(translateString("Stop the mirroring operation"));
    helpButton->setToolTip(translateString("Help"));
}

void buttonPanel::onBack()
{
    mainWidget->activatePage(mainWidget->currentTab - 1);
}


void buttonPanel::onHelp()
{
}


void buttonPanel::onSave()
{
    mainWidget->getOptions();
    mainWidget->getMainOptionsFromGUI();
    mainWidget->writeSettings(false);//, mainWidget->currentOptions);
//   qDebug("options: %s", mainWidget->currentOptionsFile);
}

void buttonPanel::onNext()
{

    mainWidget->activatePage(mainWidget->currentTab + 1);

    if (mainWidget->currentTab == 2) {
        mainWidget->getOptions();
    }
}
