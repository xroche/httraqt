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
#include "./includes/optionsexperts.h"
#include "../main/includes/httraq.h"

optionsExperts::optionsExperts(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::expertsForm()
{
    QString t;
    QStringList sl;

    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    t = translateString("Just scan\nStore html files\nStore non html files\nStore all files (default)\nStore html files first");
    sl = t.split("\n");
    label1046->addItems(sl);

    t = translateString("Stay in the same directory\nCan go down (default)\nCan go up\nCan both go up &amp; down");
    sl = t.split("\n");
    label1047->addItems(sl);

    t = translateString("Stay on the same address (default)\nStay on the same domain\nStay on the same top level domain\nGo everywhere on the web");
    sl = t.split("\n");
    label1048->addItems(sl);

    t = translateString("Relative URI / Absolute URL (default)\nAbsolute URL / Absolute URL\nAbsolute URI / Absolute URL\nOriginal URL / Original URL");
    sl = t.split("\n");
    label1049->addItems(sl);

    initTextPoints();
}

optionsExperts::~optionsExperts()
{
}


void optionsExperts::initTextPoints()
{
    ((OptionsDialog*)(parentDialog))->_tabTextInfos += {
        { label1257, _ONLY_EXPERTS, "", LABEL, NOTYPE, 0},
        { label1193, _PRIM_SCAN, "", LABEL, NOTYPE, 0},
        { label1200, _TRAVEL_MODE, "", LABEL, NOTYPE, 0},
        { label1201, _GLOBAL_TRAVEL, "", LABEL, NOTYPE, 0},
        { label1202, _REWRITE_LINKS, "", LABEL, NOTYPE, 0},
        { label1046, "", "PrimaryScan", COMBOBOX, INTEGER, 0},
        { label1047, "", "Travel", COMBOBOX, INTEGER, 0},
        { label1048, "", "GlobalTravel", COMBOBOX, INTEGER, 0},
        { label1049, "", "RewriteLinks", COMBOBOX, INTEGER, 0},
        { label1029, _USE_CACHE, "Cache", CHECKBOX, BOOLEAN, 0},
        { label1021_2, _DEBUG_MODE, "Debug", CHECKBOX, BOOLEAN, 0}
    };
}


/*$SPECIALIZATION$*/


