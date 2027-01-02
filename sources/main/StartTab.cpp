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


#include <QSizePolicy>
#include <QString>
#include <QWidget>
#include "includes/StartTab.h"
#include "includes/heading.h"
#include "includes/httraqt.h"
#include "version.h"
#include "versionlabel.h"


StartTab::StartTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    label01->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    welcomeLayout->setSpacing(fontMetrics().lineSpacing()); // the blank line between title and text

    this->mainWindow->linkBanner(bannerButton);
}


void StartTab::translateTab()
{
    QString v;

    setTitledText(welcomeTitle, label01, translate(_WELCOME));
    v = QString::asprintf("%s v.%s (%s)", PROGRAM_NAME, HTTQTVERSION_LABEL, PROGRAM_DATE);
    l_version->setText(v);
}



