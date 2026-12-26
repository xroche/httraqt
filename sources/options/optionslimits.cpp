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

#include <cfloat>
#include <climits>
#include <QRegularExpressionValidator>

#include "includes/OptionsDialog.h"
#include "includes/optionslimits.h"
#include "../main/includes/httraqt.h"
#include "../main/includes/engineinfo.h"
#include "includes/limitfield.h"

optionsLimits::optionsLimits(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), Ui::limitsForm()
{
    setupUi(this);

    this->parent = static_cast<OptionsDialog*>(parent);

    QStringList maxTime;
    maxTime << "" << "180" << "360" << "720" << "1800" << "3600" << "7200"; // WinHTTrack's presets, here and below
    limitsForm::comboMaxTime->insertItems(0, maxTime);    // max time overall
    limitsForm::comboMaxTime->setDuplicatesEnabled(false);

    QStringList connSec;
    connSec << "" << "0.017" << "0.1" << "1" << "2" << "5" << "10";
    limitsForm::comboMaxConn->insertItems(0, connSec);    // max connections/sec
    limitsForm::comboMaxConn->setDuplicatesEnabled(false);

    limitsForm::comboMaxDep->insertItems(0, {"", "0", "1", "2", "3", "4", "5", "10", "20"}); // max depth
    limitsForm::comboMaxDep->setDuplicatesEnabled(false);

    QStringList extD;
    extD << "" << "0" << "1" << "2" << "3";
    limitsForm::comboMaxExtDep->insertItems(0, extD); // max links
    limitsForm::comboMaxExtDep->setDuplicatesEnabled(false);

    QStringList maxLinks;
    maxLinks << "" << "100000" << "200000" << "500000" << "1000000" << "5000000" << "10000000"; // "" leaves it unset
    limitsForm::comboMaxLinks->insertItems(0, maxLinks);    // max links
    limitsForm::comboMaxLinks->setDuplicatesEnabled(true);

    QStringList maxTransferRate;
    maxTransferRate << "" << "0.0001" << "0.001" << "0.01" << "0.1" << "0.5" << "1" << "5" << "20" << "50" << "75" << "100" << "250";
    limitsForm::comboMaxTransf->insertItems(0, maxTransferRate);   // max transfer rate
    limitsForm::comboMaxTransf->setDuplicatesEnabled(false);

    checkWhenTyped({
        {limitsForm::comboMaxTime, 0, 99999, NumberKind::Whole},
        {limitsForm::comboMaxConn, 0, FLT_MAX, NumberKind::Decimal}, // the engine keeps maxconn in a float
        {limitsForm::comboMaxDep, 0, 9999, NumberKind::Whole},
        {limitsForm::comboMaxExtDep, 0, 9999, NumberKind::Whole},
        {limitsForm::comboMaxLinks, 0, INT_MAX, NumberKind::Whole},
        {limitsForm::comboMaxTransf, 0, 1000, NumberKind::Decimal}, // MB/s
    });

    setLimitsCues(*this, *engineDefaults());
    limitsForm::comboMaxTime->setToolTip(this->parent->translate(_MAX_TIME_TIP));
    limitsForm::editMaxHtml->setToolTip(this->parent->translate(_MAX_SIZE_HTML_TIP));
    limitsForm::editMaxNHtml->setToolTip(this->parent->translate(_MAX_SIZE_NHTML_TIP));
    limitsForm::editMaxSize->setToolTip(this->parent->translate(_SIZE_LIMIT_TIP));
    limitsForm::editPause->setToolTip(this->parent->translate(_PAUSE_DOWN_TIP));
    limitsForm::comboMaxConn->setToolTip(this->parent->translate(_MAX_CONN_SEC_TIP));
    limitsForm::comboMaxLinks->setToolTip(this->parent->translate(_MAX_LINKS_TIP));

    opts = &(static_cast<OptionsDialog*>(this->parent))->_tabTextInfos;

    initTextPoints();

    limitsForm::labelMaxHtml->setText("MB");
    limitsForm::labelMaxNHtml->setText("MB");
    limitsForm::labelMaxSize->setText("MB");
    limitsForm::labelMaxTransf->setText("MB/s");

    for (QLineEdit *edit : {limitsForm::editMaxHtml, limitsForm::editMaxNHtml, limitsForm::editMaxSize, limitsForm::comboMaxTransf->lineEdit(), limitsForm::comboMaxConn->lineEdit()}) {
        setLimitValidator(*edit);
    }
    limitsForm::editPause->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]*"), limitsForm::editPause));
}


QLineEdit *optionsLimits::unreadableField() const
{
    for (QLineEdit *edit : {limitsForm::editMaxHtml, limitsForm::editMaxNHtml, limitsForm::editMaxSize, limitsForm::comboMaxTransf->lineEdit(), limitsForm::comboMaxConn->lineEdit()}) {
        if (!edit->text().isEmpty() && readLimit(edit->text()) == -1.0) {
            return edit;
        }
    }

    bool ok;
    limitsForm::editPause->text().toLongLong(&ok); // the pause is saved as 64 bits

    return limitsForm::editPause->text().isEmpty() || ok ? nullptr : limitsForm::editPause;
}


optionsLimits::~optionsLimits()
{
}


void optionsLimits::initTextPoints()
{
    *opts << trWidgets {
        limitsForm::label1141, _MAX_DEPTH, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1143, _MAX_EXT_DEPTH, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1205, _MAX_SIZE_HTML, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1209_2, _MAX_SIZE_NHTML, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1206, _SITE_SIZE_LIMIT, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1210, _PAUSE_DOWN, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1207, _MAX_TIME, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1208, _MAX_RATE, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1211, _MAX_CONN_SEC, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::label1212, _MAX_LINKS, "", LABEL, 0
    };
    *opts << trWidgets {
        limitsForm::comboMaxDep, -1, "Depth", COMBOBOX, 0
    };
    *opts << trWidgets {
        limitsForm::comboMaxExtDep, -1, "ExtDepth", COMBOBOX, 0
    };
    *opts << trWidgets {
        limitsForm::comboMaxTime, -1, "MaxTime", COMBOBOX, 0
    };
    *opts << trWidgets {
        limitsForm::comboMaxTransf, -1, "MaxRate", COMBOBOX, 0.0
    };
    *opts << trWidgets {
        limitsForm::comboMaxConn, -1, "MaxConn", COMBOBOX, 0
    };
    *opts << trWidgets {
        limitsForm::comboMaxLinks, -1, "MaxLinks", COMBOBOX, 0
    };
    *opts << trWidgets {
        limitsForm::editMaxHtml, -1, "MaxHtml", EDITLINE, 0.0
    };
    *opts << trWidgets {
        limitsForm::editMaxNHtml, -1, "MaxOther", EDITLINE, 0.0
    };
    *opts << trWidgets {
        limitsForm::editMaxSize, -1, "MaxAll", EDITLINE, 0.0
    };
    *opts << trWidgets {
        limitsForm::editPause, -1, "MaxWait", EDITLINE, 0
    };
}
