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
#include "./includes/optionslinks.h"
#include "../main/includes/httraqt.h"

optionsLinks::optionsLinks(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::linksForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;

    initTextPoints();
}

optionsLinks::~optionsLinks()
{
}

void optionsLinks::initTextPoints()
{
#ifdef __CXX0X_MODE__
    *opts << {
        {label1023, _ALL_LINKS_MATCH, "ParseAll", CHECKBOX, BOOLEAN, 0},
        {label1022, _GET_NHTML, "Near", CHECKBOX, BOOLEAN, 0},
        {label1021, _TEST_LINKS, "Test", CHECKBOX, BOOLEAN, 0},
        {label1024, _GET_HTML_FIRST, "HTMLFirst", CHECKBOX, BOOLEAN, 0}
    };
#else
    // in this case we dont need the std=c++0x option to activate
    *opts << (trWidgets) {
        label1023, _ALL_LINKS_MATCH, "ParseAll", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1022, _GET_NHTML, "Near", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1021, _TEST_LINKS, "Test", CHECKBOX, BOOLEAN, 0
    }
    << (trWidgets) {
        label1024, _GET_HTML_FIRST, "HTMLFirst", CHECKBOX, BOOLEAN, 0
    };
#endif
}


/*$SPECIALIZATION$*/


