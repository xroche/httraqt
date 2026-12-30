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

#include "includes/httraqt.h"
#include "includes/ConfirmTab.h"
#include "includes/buttonPanel.h"

#include <QRegularExpressionValidator>

ConfirmTab::ConfirmTab(QWidget *parent, Qt::WindowFlags fl) : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    for (QLineEdit *field : {labelHH, labelMM, labelSS}) {
        field->setMaxLength(2);
        field->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]*"), field));
    }

    connect(radioSave, &QRadioButton::toggled, this, &ConfirmTab::onRadio);
    connect(radioStart, &QRadioButton::toggled, this, &ConfirmTab::onRadio);
}


void ConfirmTab::onRadio(bool)
{
    QRadioButton* bu = static_cast<QRadioButton *>(sender());

    disconnect(radioSave, &QRadioButton::toggled, this, &ConfirmTab::onRadio);
    disconnect(radioStart, &QRadioButton::toggled, this, &ConfirmTab::onRadio);

    if (bu == radioSave) {
        bool ch = radioSave->isChecked();
        radioStart->setChecked(!ch);
    }

    if (bu == radioStart) {
        bool ch = radioStart->isChecked();
        radioSave->setChecked(!ch);
    }

    connect(radioSave, &QRadioButton::toggled, this, &ConfirmTab::onRadio);
    connect(radioStart, &QRadioButton::toggled, this, &ConfirmTab::onRadio);

    if (mainWindow->buttonsWidget != nullptr) {
        mainWindow->buttonsWidget->translateButtons(); // Start, or Finish when only saving
    }
}

QString ConfirmTab::scheduleArgument() const
{
    if (labelHH->text().isEmpty()) {
        return QString();
    }

    const int hh = qBound(0, labelHH->text().toInt(), 23);
    const int mm = qBound(0, labelMM->text().toInt(), 59);
    const int ss = qBound(0, labelSS->text().toInt(), 59);
    return "-#u" + QString::number(hh * 3600 + mm * 60 + ss);
}

void ConfirmTab::clearSchedule()
{
    labelHH->clear();
    labelMM->clear();
    labelSS->clear();
}

void ConfirmTab::translateTab()
{
    radioStart->setText(translate(_ADJ));
    label05->setText(translate(_TR_SHED));
    radioSave->setText(translate(_SAV_SETTINGS));
    group02->setTitle(translate(_ON_HOLD));
    labelHH->setToolTip(translate(_SCHEDULE_TIP));
    labelMM->setToolTip(translate(_SCHEDULE_TIP));
    labelSS->setToolTip(translate(_SCHEDULE_TIP));
    // The label ends with "(hh/mm/ss)", so the position names each field.
    const QList<QLineEdit *> time = {labelHH, labelMM, labelSS};

    for (int i = 0; i < time.size(); i++) {
        time[i]->setAccessibleName(QString("%1 %2/%3").arg(translate(_TR_SHED)).arg(i + 1).arg(time.size()));
    }
}



