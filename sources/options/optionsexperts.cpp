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
#include "includes/optionsexperts.h"
#include "../main/includes/httraqt.h"
#include "includes/onewordfield.h"


optionsExperts::optionsExperts(QWidget* parent, Qt::WindowFlags fl)
    : OptionsPage(parent, fl), Ui::expertsForm()
{
    setupUi(this);

    expertsForm::label1046->addItems(cTranslator::translatedList(LISTDEF_4));
    expertsForm::label1047->addItems(cTranslator::translatedList(LISTDEF_5));
    expertsForm::label1048->addItems(cTranslator::translatedList(LISTDEF_6));
    expertsForm::label1049->addItems(cTranslator::translatedList(LISTDEF_11));
    expertsForm::comboTypeCheck->addItems(cTranslator::translatedList(_TYPE_CHECK_LIST));

    initTextPoints();

    expertsForm::label1046->setToolTip(this->dialog->translate(_SAVE_TYPES_TIP));
    expertsForm::label1047->setToolTip(this->dialog->translate(_PARSE_DIR_TIP));
    expertsForm::label1048->setToolTip(this->dialog->translate(_GLOBAL_PARSE_DIR_TIP));
    expertsForm::label1049->setToolTip(this->dialog->translate(_REWRITE_LINKS_TIP));
    expertsForm::label1021_2->setToolTip(this->dialog->translate(_DEBUG_MODE_TIP));
    expertsForm::editStripQuery->setToolTip(this->dialog->translate(_STRIP_QUERY_TIP));
    expertsForm::comboTypeCheck->setToolTip(this->dialog->translate(_TYPE_CHECK_TIP));
    expertsForm::comboTypeCheck->setProperty("helpTopic", "opt-type-check");
    setOneWordField(*expertsForm::editStripQuery, HTS_CDLMAXSIZE - 1);
}


void optionsExperts::initTextPoints()
{
    *opts << trWidgets {
        expertsForm::label1257, _ONLY_EXPERTS, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::label1193, _PRIM_SCAN, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::label1200, _TRAVEL_MODE, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::label1201, _GLOBAL_TRAVEL, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::label1202, _REWRITE_LINKS, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::label1046, -1, "PrimaryScan", COMBOBOX, 0
    };
    *opts << trWidgets {
        expertsForm::label1047, -1, "Travel", COMBOBOX, 0
    };
    *opts << trWidgets {
        expertsForm::label1048, -1, "GlobalTravel", COMBOBOX, 0
    };
    *opts << trWidgets {
        expertsForm::label1049, -1, "RewriteLinks", COMBOBOX, 0
    };
    *opts << trWidgets {
        expertsForm::label1029, _USE_CACHE, "Cache", CHECKBOX, 0
    };
    *opts << trWidgets {
        expertsForm::label1021_2, _DEBUG_MODE, "DebugMode", CHECKBOX, 0
    };
    *opts << trWidgets {
        expertsForm::labelStripQuery, _STRIP_QUERY, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::editStripQuery, -1, "StripQuery", EDITLINE, ""
    };
    *opts << trWidgets {
        expertsForm::labelTypeCheck, _TYPE_CHECK, "", LABEL, 0
    };
    *opts << trWidgets {
        expertsForm::comboTypeCheck, -1, "TypeCheck", COMBOBOX, 1
    };
}
