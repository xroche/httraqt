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

#ifndef BUILDSTRING_H
#define BUILDSTRING_H

#include "../../main/includes/httraqt.h"
#include "ui_BuildStringDialog.h"

class BuildStringDialog: public QDialog, public Ui::BuildStringDialog, public cTranslator
{
        Q_OBJECT
    public:
        /// Opens on @p text. Cancel discards the edit.
        BuildStringDialog(QWidget *parent, const QString &text);
        void initTextPoints();
        /// Returns the build string as typed.
        QString text() const;

        QPushButton *okButton;
        QPushButton *pushButton; ///< Cancel
};

#endif
