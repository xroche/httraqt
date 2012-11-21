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
    if (mainWidget->currentTab == 4)
        (*(ProgressTab*)mainWidget->widgets[4]).onStopAll();

    if (mainWidget->currentTab == 3 || mainWidget->currentTab == 1)
        mainWidget->onCancelAll();

    if (mainWidget->currentTab == 5 || mainWidget->currentTab == 0)
        mainWidget->onQuit();
}


void buttonPanel::translate()
{
    backButton->setText(translateString(_PREVIOUS));
    helpButton->setText(translateString(_HELP));

    switch (mainWidget->currentTab) {
        case 0: { // start tab
            nextButton->setText(translateString(_NEXT));
            stopButton->setText(translateString(_QUIT));
            break;
        }
        case 1: {
            nextButton->setText(translateString(_NEXT));
            stopButton->setText(translateString(_CANCEL));
            break;
        }
        case 2: { // options tab
            nextButton->setText(translateString(_NEXT));
            stopButton->setText(translateString(_CANCEL));
            break;
        }
        case 3: { // confirm tab
            nextButton->setText(translateString(_READY));
            stopButton->setText(translateString(_CANCEL));
            break;
        }
        case 4: { // progress tab
            nextButton->setText(translateString(_NEXT));
            stopButton->setText(translateString(_STOP));
            break;
        }
        case 5: { // log tab
            nextButton->setText(translateString(_READY));
            stopButton->setText(translateString(_QUIT));
            break;
        }
        default:
            break;
    }
}


void buttonPanel::onPage()
{
    switch (mainWidget->currentTab) {
        case 0: { // start tab
            backButton->setEnabled(false);
            stopButton->setEnabled(false);
            nextButton->setEnabled(true);
            break;
        }
        case 1: { // new project tab
            backButton->setEnabled(true);
            stopButton->setEnabled(true);
            nextButton->setEnabled(true);
            break;
        }
        case 2: { // options tab
            backButton->setEnabled(true);
            stopButton->setEnabled(true);
            nextButton->setEnabled(true);
            break;
        }
        case 3: { // confirm tab
            backButton->setEnabled(true);
            stopButton->setEnabled(true);
            nextButton->setEnabled(true);
            break;
        }
        case 4: { // progress tab
            backButton->setEnabled(false);
            stopButton->setEnabled(true);
            nextButton->setEnabled(false);
            break;
        }
        case 5: { // log tab
            backButton->setEnabled(true);
            stopButton->setEnabled(true);
            nextButton->setEnabled(false);
            break;
        }
        default:
            break;
    }

    translate();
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
    if (mainWidget->currentTab == 5 )
        mainWidget->activatePage(0);
    else
        mainWidget->activatePage(mainWidget->currentTab + 1);
    onPage();
}

