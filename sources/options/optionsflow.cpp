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

#include "includes/optionsflow.h"
#include "includes/OptionsDialog.h"
#include "../main/includes/httraqt.h"
#include "includes/onewordfield.h"
#include "../main/includes/engineinfo.h"
#include "includes/limitfield.h"



optionsFlow::optionsFlow(QWidget* parent, Qt::WindowFlags fl)
    : OptionsPage(parent, fl), Ui::flowForm()
{
    setupUi(this);

    QStringList connections;
    connections << "";

    for (int i = 1; i <= 8; i++) { // WinHTTrack's presets, here and below
        connections << QString::number(i);
    }

    flowForm::labelConn->insertItems(0, connections);
    flowForm::labelConn->setCompleter(nullptr); // a typed 3 must not become 13
    flowForm::labelConn->setValidator(new QRegularExpressionValidator(QRegularExpression("([1-9][0-9]{0,2})?"), this));

    QStringList timeout;
    timeout << "" << "1" << "3" << "6" << "30" << "60" << "300" << "600" << "1200";
    flowForm::labelTimeout->insertItems(0, timeout);

    flowForm::labelTimeout->setDuplicatesEnabled(true);

    QStringList retries;
    retries << "" << "0" << "1" << "2" << "3";
    flowForm::labelRetries->insertItems(0, retries);
    flowForm::labelRetries->setDuplicatesEnabled(true);
    checkWhenTyped({
        {flowForm::labelConn, 1, 999, NumberKind::Whole},
        {flowForm::labelTimeout, 0, 1200, NumberKind::Whole},
        {flowForm::labelRetries, 0, 99, NumberKind::Whole},
    });

    flowForm::comboIPVersion->addItems(cTranslator::translatedList(_IP_VERSION_LIST));
    flowForm::comboMptcp->addItems(cTranslator::translatedList(_MPTCP_LIST));
    flowForm::comboMptcp->setToolTip(this->dialog->translate(_MPTCP_TIP));
    flowForm::labelConn->setToolTip(this->dialog->translate(_CONNECTIONS_TIP));
    flowForm::labelTimeout->setToolTip(this->dialog->translate(_TIMEOUT_TIP));
    flowForm::labelRetries->setToolTip(this->dialog->translate(_RETRIES_TIP));
    flowForm::label1055->setToolTip(this->dialog->translate(_MIN_RATE_TIP));
    flowForm::label1033->setToolTip(this->dialog->translate(_KEEP_ALIVE_TIP));
    flowForm::checkCheckCert->setToolTip(this->dialog->translate(_CHECK_CERT_TIP));
    setOneWordField(*flowForm::editBind);
    flowForm::editPauseFiles->setToolTip(this->dialog->translate(_PAUSE_FILES_TIP));
    flowForm::editPauseFiles->setValidator(new QRegularExpressionValidator(QRegularExpression("([0-9]{1,5}(\\.[0-9]{0,3})?(:[0-9]{1,5}(\\.[0-9]{0,3})?)?)?"), this));
    flowForm::editMaxRetryAfter->setToolTip(this->dialog->translate(_MAX_RETRY_AFTER_TIP));
    flowForm::label1055->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]*"), flowForm::label1055)); // digits only, as WinHTTrack
    flowForm::editMaxRetryAfter->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,4}"), this));
    setFlowCues(*this, *engineDefaults());

    initTextPoints();
}


QLineEdit *optionsFlow::unreadableField() const
{
    bool ok;
    flowForm::label1055->text().toInt(&ok); // the rate is saved as an int

    return flowForm::label1055->text().isEmpty() || ok ? nullptr : flowForm::label1055;
}


void optionsFlow::initTextPoints()
{
    *opts << trWidgets {
        flowForm::groupConnections, _GROUP_CONNECTIONS, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        flowForm::groupTimeouts, _GROUP_TIMEOUTS, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        flowForm::groupSpeed, _GROUP_SPEED, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        flowForm::groupFlowRequests, _GROUP_REQUESTS, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        flowForm::label1201_2, _NR_CONN, "", LABEL,  0
    };
    *opts << trWidgets {
        flowForm::label1290, _TIMEOUTS, "", LABEL,  0
    };
    *opts << trWidgets {
        flowForm::label1203, _RETRIES, "", LABEL,  0
    };
    *opts << trWidgets {
        flowForm::label1202_2, _MIN_RATE, "", LABEL,  0
    };
    *opts << trWidgets {
        flowForm::label1055, -1, "RateOut", EDITLINE,  0
    };
    *opts << trWidgets {
        flowForm::labelConn, -1, "Sockets", COMBOBOX,  0
    };
    *opts << trWidgets {
        flowForm::labelTimeout, -1, "TimeOut", COMBOBOX,  0
    };
    *opts << trWidgets {
        flowForm::labelRetries, -1, "Retry", COMBOBOX,  0
    };
    *opts << trWidgets {
        flowForm::label1033, _KEEP_ALIVE, "KeepAlive", CHECKBOX, 0
    };
    *opts << trWidgets {
        flowForm::label1031_2, _ABANDON_ERROR, "RemoveTimeout", CHECKBOX, 0
    };
    *opts << trWidgets {
        flowForm::label1032, _ABANDON_SLOW, "RemoveRateout", CHECKBOX, 0
    };
    *opts << trWidgets {
        flowForm::checkCheckCert, _CHECK_CERT, "CheckCert", CHECKBOX, 0
    };
    *opts << trWidgets {
        flowForm::checkNoCompression, _NO_COMPRESSION, "NoCompression", CHECKBOX, 0
    };
    *opts << trWidgets {
        flowForm::labelIPVersion, _IP_VERSION, "", LABEL, 0
    };
    *opts << trWidgets {
        flowForm::comboIPVersion, -1, "IPVersion", COMBOBOX, 0
    };
    *opts << trWidgets {
        flowForm::labelMptcp, _MPTCP, "", LABEL, 0
    };
    *opts << trWidgets {
        flowForm::comboMptcp, -1, "Mptcp", COMBOBOX, 0
    };
    *opts << trWidgets {
        flowForm::labelBind, _BIND, "", LABEL, 0
    };
    *opts << trWidgets {
        flowForm::editBind, -1, "BindAddress", EDITLINE, ""
    };
    *opts << trWidgets {
        flowForm::labelPauseFiles, _PAUSE_FILES, "", LABEL, 0
    };
    *opts << trWidgets {
        flowForm::editPauseFiles, -1, "PauseFiles", EDITLINE, ""
    };
    *opts << trWidgets {
        flowForm::labelMaxRetryAfter, _MAX_RETRY_AFTER, "", LABEL, 0
    };
    *opts << trWidgets {
        flowForm::editMaxRetryAfter, -1, "MaxRetryAfter", EDITLINE, ""
    };
}
