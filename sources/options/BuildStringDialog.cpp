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



#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QMargins>
#include <QPushButton>
#include <QString>
#include <QWidget>
#include "../main/includes/httraqt.h"
#include "includes/BuildStringDialog.h"
#include "../main/includes/mnemonic.h"
#include "../main/includes/fitscreen.h"


BuildStringDialog::BuildStringDialog(QWidget *parent, const QString &text)
    : QDialog(parent)
{
    setupUi(this);
    okButton = buttonBox->button(QDialogButtonBox::Ok);
    okButton->setObjectName("okButton");
    pushButton = buttonBox->button(QDialogButtonBox::Cancel);
    pushButton->setObjectName("pushButton");

    initTextPoints();
    lineEdit->setText(text);

    setWindowTitle(translate(_USERDEFSTRUCT));
    lineEdit->setAccessibleName(translate(_USERDEFSTRUCT));
    optionsLabel->setText(translate(_BUILD_OPTIONS));
    okButton->setText(translate(_OK));
    pushButton->setText(translate(_CANCEL));
    connect(okButton, &QPushButton::clicked, this, &BuildStringDialog::accept);
    connect(pushButton, &QPushButton::clicked, this, &BuildStringDialog::reject);
    giveMnemonics({this});
    fitScrollArea(wrapInScrollArea(label_2));
    lineEdit->setFocus();
}


QString BuildStringDialog::text() const
{
    return lineEdit->text();
}


void BuildStringDialog::initTextPoints()
{
    label->setText(translate(_Q2));
    // Text wider than the screen is cut, so wrap or elide only what does not fit it.
    const QMargins margins = layout()->contentsMargins();
    const int room = screen()->availableGeometry().width() - 2 * (margins.left() + margins.right());
    label->setWordWrap(false);
    label->setWordWrap(label->sizeHint().width() > room);
    const QString text = translate(_Q3);
    label_2->setText(text);
    const int over = label_2->sizeHint().width() - room;

    if (over > 0) {
        const int tab = text.lastIndexOf('\t') + 1;
        const QString path = text.mid(tab);
        const QFontMetrics fm(label_2->font());
        label_2->setText(text.left(tab) + fm.elidedText(path, Qt::ElideMiddle, fm.horizontalAdvance(path) - over));
    }
    lineEdit->setToolTip(translate(_NAME_PATTERN_TIP));
}






