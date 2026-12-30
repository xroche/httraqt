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

#include "includes/BuildStringDialog.h"
#include "includes/OptionsDialog.h"
#include "includes/optionsbuild.h"
#include "../main/includes/httraqt.h"
#include "../main/includes/resourcedirs.h"
#include "../main/includes/announce.h"

optionsBuild::optionsBuild(QWidget* parent, Qt::WindowFlags fl)
    : OptionsPage(parent, fl), Ui::buildForm()
{
    setupUi(this);

    buildForm::label1045->insertItems(0, cTranslator::translatedList(LISTDEF_3));

    initTextPoints();

    buildForm::label1045->setToolTip(this->dialog->translate(_STRUCT_TYPE_TIP));
    buildForm::label1030->setToolTip(this->dialog->translate(_DOS_NAMES_TIP));
    buildForm::label1209->setText(cTranslator::withEllipsis(this->dialog->translate(_USERDEFSTRUCT)));
    buildForm::label1209->setToolTip(this->dialog->translate(_USER_STRUCT_TIP));
    buildForm::label1031->setToolTip(this->dialog->translate(_ISO9660_NAMES_TIP));
    buildForm::label1034->setToolTip(this->dialog->translate(_NO_ERR_PAG_TIP));
    buildForm::label1035->setToolTip(this->dialog->translate(_NO_EXTERNAL_TIP));
    buildForm::label1037->setToolTip(this->dialog->translate(_HIDE_PASS_TIP));
    buildForm::label1038->setToolTip(this->dialog->translate(_HIDE_QUERY_TIP));
    buildForm::label1036->setToolTip(this->dialog->translate(_PURGE_OLD_TIP));
    buildForm::checkKeepExtension->setToolTip(this->dialog->translate(_KEEP_EXT_TIP));
    buildForm::checkCleanUrls->setProperty("helpTopic", "opt-clean-urls");
    buildForm::labelCleanUrlsBlocked->setText(this->dialog->translate(_CLEAN_URLS_BLOCKED));
    buildForm::checkKeepExtension->setProperty("helpTopic", "opt-keep-extension");

    connect(buildForm::label1209, &QPushButton::clicked, this, &optionsBuild::callBuildStringDialog);
    connect(buildForm::label1045, &QComboBox::activated, this, &optionsBuild::confirmUserStructure);
    connect(buildForm::label1045, &QComboBox::currentIndexChanged, this, &optionsBuild::updateCleanUrls);
    connect(buildForm::label1030, &QCheckBox::toggled, this, &optionsBuild::updateCleanUrls);
    connect(buildForm::label1031, &QCheckBox::toggled, this, &optionsBuild::updateCleanUrls);
    updateCleanUrls();
}


void optionsBuild::watchCleanUrlsConflicts()
{
    for (const char *name : {"checkSingleFile", "checkMailIndex"}) {
        connect(dialog->findChild<QCheckBox *>(name), &QCheckBox::toggled, this, &optionsBuild::updateCleanUrls);
    }

    connect(dialog->findChild<QComboBox *>("comboTypeCheck"), &QComboBox::currentIndexChanged, this, &optionsBuild::updateCleanUrls);

    updateCleanUrls();
}


// The engine refuses --clean-urls with a structure that drops the URL path (-N1 to -N5, -N99, -N101 to -N105, -N199).
static bool structureKeepsPath(int row)
{
    return row == 0 || row == 6 || row == cOptions::userStructureRow;
}


void optionsBuild::updateCleanUrls()
{
    bool refused = !structureKeepsPath(buildForm::label1045->currentIndex());

    for (const QAbstractButton *box : {static_cast<QAbstractButton *>(buildForm::label1030), static_cast<QAbstractButton *>(buildForm::label1031),
                                       dialog->findChild<QAbstractButton *>("checkSingleFile"), dialog->findChild<QAbstractButton *>("checkMailIndex")
                                      }) {
        refused = refused || (box != nullptr && box->isChecked());
    }

    const QComboBox *typeCheck = dialog->findChild<QComboBox *>("comboTypeCheck");
    refused = refused || (typeCheck != nullptr && typeCheck->currentIndex() == 0); // -%N0 guesses the type from the address

    buildForm::checkCleanUrls->setEnabled(!refused);
    buildForm::checkCleanUrls->setToolTip(this->dialog->translate(refused ? _CLEAN_URLS_BLOCKED : _CLEAN_URLS_TIP));

    // Screen readers hear why the box just turned grey, but not when the dialog opens.
    if (refused && buildForm::labelCleanUrlsBlocked->isHidden() && dialog->isVisible()) {
        announce(buildForm::labelCleanUrlsBlocked, buildForm::labelCleanUrlsBlocked->text());
    }

    buildForm::labelCleanUrlsBlocked->setVisible(refused);
}


void optionsBuild::initTextPoints()
{
    *opts << trWidgets {
        buildForm::groupFileNames, _GROUP_FILE_NAMES, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        buildForm::groupPageContent, _GROUP_PAGE_CONTENT, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        buildForm::groupUpdates, _GROUP_UPDATES, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1192, _STRUCT_TYPE, "", LABEL, 0
    };
    *opts << trWidgets {
        buildForm::label1030, _DOS_NAMES, "Dos", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1034, _NO_ERR_PAG, "NoErrorPages", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1035, _NO_EXTERAL, "NoExternalPages", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1037, _HIDE_PASS, "NoPwdInPages", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1038, _HIDE_QUERY, "NoQueryStrings", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1036, _PURGE_OLD, "NoPurgeOldFiles", CHECKBOX_OFF, 0
    };
    *opts << trWidgets {
        buildForm::label1031, _ISO9660_NAMES, "ISO9660", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::label1045, -1, "Build", COMBOBOX, 0
    };
    *opts << trWidgets {
        buildForm::checkCleanUrls, _CLEAN_URLS, "CleanUrls", CHECKBOX, 0
    };
    *opts << trWidgets {
        buildForm::checkKeepExtension, _KEEP_EXT, "KeepExtension", CHECKBOX, 0
    };
}


void optionsBuild::loadBuildString()
{
    buildString = dialog->GetProfile("BuildString").toString();
    shownStructure = buildForm::label1045->currentIndex();
}


void optionsBuild::saveBuildString()
{
    dialog->SetProfile("BuildString", buildString);
}


void optionsBuild::confirmUserStructure(int row)
{
    if (row == cOptions::userStructureRow && shownStructure != row
            && MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), dialog->translate(_USERDEF_CONFIRM), QMessageBox::Question,
                               QMessageBox::Yes, dialog->translate(_USE_VERB)) != QMessageBox::Yes) {
        buildForm::label1045->setCurrentIndex(shownStructure);
        return;
    }

    shownStructure = row;
}


void optionsBuild::callBuildStringDialog()
{
    BuildStringDialog buildDialog(this, buildString);
    dialog->mainWindow->addHelpKey(&buildDialog, guideUrl(dialog->mainWindow->helpDirs, "opt-build"));

    if (buildDialog.exec() != QDialog::Accepted) {
        return;
    }

    buildString = buildDialog.text();

    if (MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), dialog->translate(_USERDEF_SELECT), QMessageBox::Question, QMessageBox::Yes,
                        dialog->translate(_USE_VERB), dialog->translate(_NOT_NOW)) == QMessageBox::Yes) {
        buildForm::label1045->setCurrentIndex(cOptions::userStructureRow);
        shownStructure = cOptions::userStructureRow;
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), dialog->translate(_USERDEF_CHECK), QMessageBox::Information);
    }
}
