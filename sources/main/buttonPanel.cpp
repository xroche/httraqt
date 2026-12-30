/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include "includes/httraqt.h"
#include "includes/ConfirmTab.h"
#include "includes/buttonPanel.h"
#include "includes/resourcedirs.h"

#include <QShortcut>

buttonPanel::buttonPanel(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    connect(backButton, &QPushButton::clicked, this, &buttonPanel::onBack);
    connect(nextButton, &QPushButton::clicked, this, &buttonPanel::onNext);
    connect(stopButton, &QPushButton::clicked, this, &buttonPanel::onStop);
    connect(helpButton, &QPushButton::clicked, this, &buttonPanel::onHelp);

    // Mirror > Pause transfer keeps the state.
    QAction *pause = mainWindow->pauseOptAct;
    connect(pauseButton, &QPushButton::clicked, pause, &QAction::trigger);
    connect(pause, &QAction::toggled, this, &buttonPanel::setPauseText);
    connect(pause, &QAction::enabledChanged, pauseButton, &QWidget::setEnabled);
    // Ctrl+P is its key: a letter that changes with its text would move the other buttons' letters.
    pauseButton->setProperty("noMnemonic", true);

    // As in WinHTTrack, Escape presses Stop on the progress page.
    escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, stopButton, &QAbstractButton::click);

    onButtons(0);
}

void buttonPanel::onStop()
{
    // progress tab
    if (mainWindow->currentTab == 4) {
        int ans = MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_STOP_MIRROR), QMessageBox::Question, QMessageBox::Yes,
                                   translate(_STOP_VERB), translate(_CONTINUE));

        if (ans == QMessageBox::Yes) {
            mainWindow->onStopAll();
        }
    } else if (mainWindow->currentTab >= 1 && mainWindow->currentTab <= 3) {
        if (mainWindow->discardWizardInput()) {
            mainWindow->restartWizard();
        }
    } else {
        mainWindow->onQuit();
    }
}


void buttonPanel::translateButtons()
{
    backButton->setText(translate(_PREVIOUS));
    helpButton->setText(translate(_HELP));
    backButton->setToolTip(translate(_PREVIOUS_TIP));
    nextButton->setToolTip(translate(_NEXT_TIP));
    helpButton->setToolTip(translate(_HELP_TIP));

    setPauseText();
    pauseButton->setToolTip(translate(_PAUSETRANSF) + " (" + mainWindow->pauseOptAct->shortcut().toString(QKeySequence::NativeText) + ")");

    switch (mainWindow->currentTab) {
        case 0: { // start tab
            nextButton->setText(translate(_NEXT));
            stopButton->setText(translate(quitCommandText));
            break;
        }

        case 1: { // select proj tab
            nextButton->setText(translate(_NEXT));
            stopButton->setText(translate(_CANCEL));
            break;
        }

        case 2: { // options tab
            nextButton->setText(translate(_NEXT));
            stopButton->setText(translate(_CANCEL));
            break;
        }

        case 3: { // confirm tab
            nextButton->setText(translate(mainWindow->confirmTab()->radioSave->isChecked() ? _FINISH : _START));
            stopButton->setText(translate(_CANCEL));
            break;
        }

        case 4: { // progress tab
            nextButton->setText(translate(_NEXT));
            stopButton->setText(translate(_STOP_VERB));
            break;
        }

        case 5: { // log tab, back to the start page
            nextButton->setText(translate(_FINISH));
            stopButton->setText(translate(quitCommandText));
            break;
        }

        default:
            break;
    }
}


void buttonPanel::setPauseText()
{
    pauseButton->setText(translate(mainWindow->pauseOptAct->isChecked() ? _RESUME : _PAUSE));
}


void buttonPanel::onButtons(int n)
{
    // for: start; select proj; options; delay; progress; log pages
    unsigned char mask[8] = {0x06, 0x07, 0x07, 0x07, 0x02, 0x06, 0x00};
    unsigned char m;

    if (n < 0 || n > 5) {
        return;
    }

    m = mask[n];

    translateButtons();

    backButton->setEnabled((m & 0x01));
    stopButton->setEnabled((m & 0x02));
    pauseButton->setVisible(n == HTTraQt::ProgressPage);
    escape->setEnabled(n == HTTraQt::ProgressPage);
    nextButton->setEnabled((m & 0x04));
}


void buttonPanel::onHelp()
{
    mainWindow->openHelp(guideUrl(mainWindow->helpDirs, wizardHelpTopic(mainWindow->currentTab)));
}


void buttonPanel::onBack()
{
    if (mainWindow->currentTab == 0) {
        return;
    }

    if (mainWindow->currentTab == 2) {
        mainWindow->getMainOptionsFromGUI(); // keeps the typed URLs for Next
    }

    mainWindow->activatePage(mainWindow->currentTab - 1);
}


void buttonPanel::onNext()
{
    if (mainWindow->currentTab == 5) {
        mainWindow->restartWizard();
        return;
    }

    if (mainWindow->currentTab == HTTraQt::ConfirmPage) {
        if (mainWindow->confirmTab()->radioStart->isChecked() == false) {
            mainWindow->getMainOptionsFromGUI();

            if (!mainWindow->writeSettings(false)) {
                return;
            }

            mainWindow->rememberProject();
            mainWindow->writeLoginBundles();
            mainWindow->buildTopIndex(mainWindow->currentWorkDir); // as WinHTTrack does, so the new project shows in the base folder's index
            mainWindow->restartWizard();
            return;
        }
    }

    mainWindow->activatePage(mainWindow->currentTab + 1);
}

