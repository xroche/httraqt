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

#include "./includes/OptionsDialog.h"
#include "./includes/optionslog.h"
#include "../main/includes/httraqt.h"

optionsLog::optionsLog(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::logForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    QString t = translateString(LISTDEF_9);
    QStringList sl = t.split("\n");
    label1013->addItems(sl);

    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;

    initTextPoints();
}


optionsLog::~optionsLog()
{
}


void optionsLog::initTextPoints()
{
#ifdef __CXX0X_MODE__
    *opts << {
        {label1013, "", "LogType", COMBOBOX, INTEGER, 0},
        {label1030_2, _STORE_CACHE, "StoreAllInCache", CHECKBOX, BOOLEAN, 0},
        {label1031_3, _NO_REDOWNLOAD, "NoRecatch", CHECKBOX, BOOLEAN, 0},
        {label1054_2, _CREATE_LOG, "Log", CHECKBOX, BOOLEAN, 0},
        {label1025, _MAKE_INDEX, "Index", CHECKBOX, BOOLEAN, 0},
        {label1026, _MAKE_WORD_INDEX, "WordIndex", CHECKBOX, BOOLEAN, 0}
    };
#else
    // in this case we dont need the std=c++0x option to activate
    *opts << (trWidgets) {
        label1013, "", "LogType", COMBOBOX, INTEGER, 0
    }
    << (trWidgets) {
        label1030_2, _STORE_CACHE, "StoreAllInCache", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1031_3, _NO_REDOWNLOAD, "NoRecatch", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1054_2, _CREATE_LOG, "Log", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1025, _MAKE_INDEX, "Index", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1026, _MAKE_WORD_INDEX, "WordIndex", CHECKBOX, BOOLEAN, 0
    };
#endif
}


/*$SPECIALIZATION$*/


