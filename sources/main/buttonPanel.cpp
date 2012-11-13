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
    (*(ProgressTab*)mainWidget->widgets[4]).onStopAll();
}


void buttonPanel::translate()
{
    saveButton->setText(translateString("Save"));
    saveButton->setToolTip(translateString("Save prefs"));
    backButton->setText(translateString("Previous"));
    backButton->setToolTip(translateString("Previous"));
    nextButton->setText(translateString("Next"));
    nextButton->setToolTip(translateString("Next"));
    stopButton->setText(translateString("Stop"));
    stopButton->setToolTip(translateString("Stop the mirroring operation"));
    helpButton->setText(translateString("Help"));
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
}


void buttonPanel::onNext()
{
    mainWidget->activatePage(mainWidget->currentTab + 1);

    if (mainWidget->currentTab == 2) {
        mainWidget->getOptions();
    }
}
