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
#include "includes/optionslinks.h"
#include "../main/includes/httraqt.h"

optionsLinks::optionsLinks(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), Ui::linksForm()
{
    setupUi(this);

    this->parent = static_cast<OptionsDialog*>(parent);

    opts = &(static_cast<OptionsDialog*>(this->parent))->_tabTextInfos;

    initTextPoints();

    linksForm::label1023->setToolTip(this->parent->translate(_PARSE_ALL_TIP));
    linksForm::label1022->setToolTip(this->parent->translate(_GET_NHTML_TIP));
    linksForm::label1021->setToolTip(this->parent->translate(_TEST_LINKS_TIP));
    linksForm::label1024->setToolTip(this->parent->translate(_GET_HTML_FIRST_TIP));
    linksForm::checkKeepWww->setToolTip(this->parent->translate(_KEEP_WWW_TIP));
    linksForm::checkKeepSlashes->setToolTip(this->parent->translate(_KEEP_SLASHES_TIP));
    linksForm::checkKeepQueryOrder->setToolTip(this->parent->translate(_KEEP_QUERY_ORDER_TIP));
}

optionsLinks::~optionsLinks()
{
}

void optionsLinks::initTextPoints()
{
    *opts << trWidgets {
        linksForm::label1023, _CATCH_ALL_URLS, "ParseAll", CHECKBOX, 0
    };

    *opts << trWidgets {
        linksForm::label1022, _GET_NHTML, "Near", CHECKBOX, 0
    };

    *opts << trWidgets {
        linksForm::label1021, _TEST_LINKS, "Test", CHECKBOX, 0
    };

    *opts << trWidgets {
        linksForm::label1024, _GET_HTML_FIRST, "HTMLFirst", CHECKBOX, 0
    };
    *opts << trWidgets {
        linksForm::checkUtf8Links, _UTF8_LINKS, "Utf8Conversion", CHECKBOX, 0
    };
    *opts << trWidgets {
        linksForm::checkKeepWww, _KEEP_WWW, "KeepWww", CHECKBOX, 0
    };
    *opts << trWidgets {
        linksForm::checkKeepSlashes, _KEEP_SLASHES, "KeepSlashes", CHECKBOX, 0
    };
    *opts << trWidgets {
        linksForm::checkKeepQueryOrder, _KEEP_QUERY_ORDER, "KeepQueryOrder", CHECKBOX, 0
    };
}


/*$SPECIALIZATION$*/


