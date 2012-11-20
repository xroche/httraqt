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
#include "./includes/buttonPanel.h"


extern HTTraQt* mainWidget;

buttonPanel::buttonPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    connect(backButton, SIGNAL(clicked()), this, SLOT(onBack()));
    connect(nextButton, SIGNAL(clicked()), this, SLOT(onNext()));
    connect(stopButton, SIGNAL(clicked()), this, SLOT(onStop()));
    connect(helpButton, SIGNAL(clicked()), this, SLOT(onHelp()));

    onPage();
}


void buttonPanel::onStop()
{
    (*(ProgressTab*)mainWidget->widgets[4]).onStopAll();
}


void buttonPanel::translate()
{
    saveButton->setText(translateString(_SAVE));
    saveButton->setToolTip(translateString(_SAVE_PREFS));
    backButton->setText(translateString(_PREVIOUS));
    backButton->setToolTip(translateString(_PREVIOUS));
    nextButton->setText(translateString(_NEXT));
    nextButton->setToolTip(translateString(_NEXT));
    stopButton->setText(translateString(_STOP));
    stopButton->setToolTip(translateString(_STOPMIRR));
    helpButton->setText(translateString(_HELP));
    helpButton->setToolTip(translateString(_HELP));
}


void buttonPanel::onPage()
{
    switch (mainWidget->currentTab) {
        case 0: { // start tab
            backButton->setEnabled(false);
            stopButton->setEnabled(false);
            saveButton->setEnabled(false);
            nextButton->setEnabled(true);
            break;
        }
        case 1: { // new project tab
            backButton->setEnabled(true);
            stopButton->setEnabled(false);
            saveButton->setEnabled(false);
            nextButton->setEnabled(true);
            break;
        }
        case 2: { // options tab
            backButton->setEnabled(true);
            saveButton->setEnabled(true);
            stopButton->setEnabled(false);
            nextButton->setEnabled(true);
            break;
        }
        case 3: { // confirm tab
            backButton->setEnabled(true);
            saveButton->setEnabled(true);
            stopButton->setEnabled(false);
            nextButton->setEnabled(true);
            break;
        }
        case 4: { // progress tab
            backButton->setEnabled(true);
            saveButton->setEnabled(true);
            stopButton->setEnabled(true);
            nextButton->setEnabled(false);
            break;
        }
        case 5: { // log tab
            backButton->setEnabled(true);
            stopButton->setEnabled(false);
            saveButton->setEnabled(false);
            nextButton->setEnabled(false);
            break;
        }
        default:
            break;
    }
}


void buttonPanel::onHelp()
{
}


void buttonPanel::onBack()
{
    mainWidget->activatePage(mainWidget->currentTab - 1);
    onPage();
}


void buttonPanel::onNext()
{
    mainWidget->activatePage(mainWidget->currentTab + 1);
    onPage();
}

