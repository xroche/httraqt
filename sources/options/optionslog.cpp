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

#include "includes/OptionsDialog.h"
#include "includes/optionslog.h"
#include "../main/includes/httraqt.h"

#include <QRegularExpressionValidator>

optionsLog::optionsLog(QWidget* parent, Qt::WindowFlags fl)
    : OptionsPage(parent, fl), Ui::logForm()
{
    setupUi(this);

    logForm::comboLogType->addItems(cTranslator::translatedList(LISTDEF_9));

    initTextPoints();

    logForm::checkWarc->setToolTip(this->dialog->translate(_WARC_TIP));
    logForm::editWarcFile->setToolTip(this->dialog->translate(_WARC_NAME_TIP));
    logForm::checkWarcCdx->setToolTip(this->dialog->translate(_WARC_CDX_TIP));
    logForm::checkWacz->setToolTip(this->dialog->translate(_WACZ_TIP));
    logForm::checkStoreAll->setToolTip(this->dialog->translate(_STORE_ALL_TIP));
    logForm::checkNoRecatch->setToolTip(this->dialog->translate(_NO_RECATCH_TIP));
    logForm::checkLogFiles->setToolTip(this->dialog->translate(_LOG_FILES_TIP));
    logForm::comboLogType->setToolTip(this->dialog->translate(_LOG_TYPE_TIP));
    logForm::comboLogType->setAccessibleName(this->dialog->translate(_LOG_TYPE_TIP)); // no label of its own
    logForm::checkMakeIndex->setToolTip(this->dialog->translate(_MAKE_INDEX_TIP));
    logForm::checkMakeWordbase->setToolTip(this->dialog->translate(_WORDBASE_TIP));
    logForm::checkBuildTopIndex->setToolTip(this->dialog->translate(_TOP_INDEX_TIP));
    // A bare file name, since the engine drops a path or an option-like name.
    logForm::editWarcFile->setValidator(new QRegularExpressionValidator(QRegularExpression("(?!-)[^/\\\\:\"]*"), this));
    logForm::editWarcFile->setMaxLength(255);
    logForm::editWarcMaxSize->setToolTip(this->dialog->translate(_WARC_MAX_SIZE_TIP));
    logForm::editWarcMaxSize->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,19}"), this));
    logForm::checkEvents->setToolTip(this->dialog->translate(_EVENTS_TIP));
    logForm::editWarcMaxSize->setProperty("helpTopic", "opt-warc-max-size");
    logForm::checkManifest->setProperty("helpTopic", "opt-manifest");
    logForm::checkEvents->setProperty("helpTopic", "opt-events");
    connect(logForm::checkWarc, &QCheckBox::toggled, this, &optionsLog::warcToggled);
    warcToggled(logForm::checkWarc->isChecked());
    logForm::checkChanges->setToolTip(this->dialog->translate(_CHANGES_TIP));
    logForm::checkSingleFile->setToolTip(this->dialog->translate(_SINGLE_FILE_TIP));
    logForm::editSingleFileMax->setToolTip(this->dialog->translate(_SINGLE_FILE_MAX_TIP));
    logForm::editSingleFileMax->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,19}"), this));
    connect(logForm::checkSingleFile, &QCheckBox::toggled, this, &optionsLog::singleFileToggled);
    singleFileToggled(logForm::checkSingleFile->isChecked());
}


// The engine ignores the name, the index and WACZ without the WARC box.
void optionsLog::warcToggled(bool on)
{
    logForm::labelWarcFile->setEnabled(on);
    logForm::editWarcFile->setEnabled(on);
    logForm::checkWarcCdx->setEnabled(on);
    logForm::checkWacz->setEnabled(on);
    logForm::labelWarcMaxSize->setEnabled(on);
    logForm::editWarcMaxSize->setEnabled(on);
}

// The engine ignores the size without single-file and refuses the manifest and the mail archive with it, so those are greyed but keep their tick, as in WinHTTrack.
void optionsLog::singleFileToggled(bool on)
{
    logForm::labelSingleFileMax->setEnabled(on);
    logForm::editSingleFileMax->setEnabled(on);
    logForm::checkManifest->setEnabled(!on);
    logForm::checkManifest->setToolTip(this->dialog->translate(on ? _MANIFEST_BLOCKED : _MANIFEST_TIP));
    logForm::checkMailIndex->setEnabled(!on);
    logForm::checkMailIndex->setToolTip(this->dialog->translate(on ? _MANIFEST_BLOCKED : _MAIL_INDEX_TIP));
}


void optionsLog::initTextPoints()
{
    *opts << trWidgets {
        logForm::groupCache, _GROUP_CACHE, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        logForm::groupWebArchives, _GROUP_WEB_ARCHIVES, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        logForm::groupIndexes, _GROUP_INDEXES, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        logForm::groupLog, _LOG, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        logForm::comboLogType, -1, "LogType", COMBOBOX, 0
    };
    *opts << trWidgets {
        logForm::checkStoreAll, _STORE_CACHE, "StoreAllInCache", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkNoRecatch, _NO_REDOWNLOAD, "NoRecatch", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkLogFiles, _CREATE_LOG, "Log", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkMakeIndex, _MAKE_INDEX, "Index", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkBuildTopIndex, _MAKE_TOPINDEX, "BuildTopIndex", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkMakeWordbase, _MAKE_WORD_INDEX, "WordIndex", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkWarc, _WARC, "Warc", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::labelWarcFile, _WARC_NAME, "", LABEL, 0
    };
    *opts << trWidgets {
        logForm::editWarcFile, -1, "WarcFile", EDITLINE, ""
    };
    *opts << trWidgets {
        logForm::checkWarcCdx, _WARC_CDX, "WarcCdx", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkWacz, _WACZ, "Wacz", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::labelWarcMaxSize, _WARC_MAX_SIZE, "", LABEL, 0
    };
    *opts << trWidgets {
        logForm::editWarcMaxSize, -1, "WarcMaxSize", EDITLINE, ""
    };
    *opts << trWidgets {
        logForm::checkManifest, _MANIFEST, "Manifest", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkEvents, _EVENTS, "Events", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkMailIndex, _MAIL_INDEX, "MailIndex", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::checkSingleFile, _SINGLE_FILE, "SingleFile", CHECKBOX, 0
    };
    *opts << trWidgets {
        logForm::labelSingleFileMax, _SINGLE_FILE_MAX, "", LABEL, 0
    };
    *opts << trWidgets {
        logForm::editSingleFileMax, -1, "SingleFileMaxSize", EDITLINE, ""
    };
    *opts << trWidgets {
        logForm::checkChanges, _CHANGES, "Changes", CHECKBOX, 0
    };
}
