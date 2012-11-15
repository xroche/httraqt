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
#include "./includes/optionsbuild.h"
#include "../main/includes/httraq.h"

optionsBuild::optionsBuild(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::buildForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    QString str = translateString(LISTDEF_3);
    QStringList strl = str.split("\n");
//     strl << "Site-structure (default)"
//          << "Html in web/,       images/other files in web/images"
//          << "Html in web/html,   images/other in web/images"
//          << "Html in web/,       images/other in web/"
//          << "Html in web/,       images/other in web/xxx, where xxx is the file extension"
//          << "Html in web/html,   images/other in web/xxx"
//          << "Site-structure, without www.domain.xxx/"
//          << "Html in site_name/, images/other files in site_name/images/"
//          << "Html in site_name/html, images/other in site_name/images"
//          << "Html in site_name/, images/other in site_name/"
//          << "Html in site_name/, images/other in site_name/xxx"
//          << "Html in site_name/html, images/other in site_name/xxx"
//          << "All files in web/, with random names (gadget !)"
//          << "All files in site_name/, with random names (gadget !)"
//          << "User-defined structure..";

    label1045->insertItems(0, strl);

    initTextPoints();

    connect(label1209, SIGNAL(clicked()), this, SLOT(callBuildStringDialog()));
}

optionsBuild::~optionsBuild()
{
}


void optionsBuild::initTextPoints()
{
    ((OptionsDialog*)(parentDialog))->_tabTextInfos += {
        { label1192, _STRUCT_TYPE, "", LABEL, NOTYPE, 0},
        { label1030, _DOS_NAMES, "Dos", CHECKBOX, BOOLEAN, 0},
        { label1034, _NO_ERR_PAG, "NoErrorPages", CHECKBOX, BOOLEAN, 0},
        { label1035, _NO_EXTERAL, "NoExternalPages", CHECKBOX, BOOLEAN, 0},
        { label1037, _HIDE_PASS, "NoPwdInPages", CHECKBOX, BOOLEAN, 0},
        { label1038, _HIDE_QUERY, "NoQueryStrings", CHECKBOX, BOOLEAN, 0},
        { label1036, _NOT_PURGE, "NoPurgeOldFiles", CHECKBOX, BOOLEAN, 0},
        { label1031, _ISO9660_NAMES, "ISO9660", CHECKBOX, BOOLEAN, 0},
        { label1045, "", "Build", COMBOBOX, INTEGER, 0}
    };
}


void optionsBuild::callBuildStringDialog()
{
    // einbauen aufruf vom dialog
}

/*$SPECIALIZATION$*/


