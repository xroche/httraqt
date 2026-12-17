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

#ifndef OPTIONSBROWSER_H
#define OPTIONSBROWSER_H

#include <QWidget>

#include "./OptionsDialog.h"
#include "ui_OptionsBrowser.h"

class OptionsDialog;

class optionsBrowser : public QWidget, private Ui::browserForm
{
        Q_OBJECT

    public:
        optionsBrowser(QWidget* parent = 0, Qt::WindowFlags fl = Qt::WindowType::Widget);
        ~optionsBrowser();
        /*$PUBLIC_FUNCTIONS$*/
        void loadAccept(); // from the profile, with setToGUI()
        void saveAccept(); // to the profile, with getFromGUI()
    private:
        void initTextPoints();


    public slots:
        /*$PUBLIC_SLOTS$*/
    protected:
        void selectOnCombo(QComboBox &cb, QStringList &sl, QString vari);

    protected:
        /*$PROTECTED_FUNCTIONS$*/
        OptionsDialog* parent;

    protected slots:
        /*$PROTECTED_SLOTS$*/
        void brwserChanged(int n);
        void editAcceptHeaders();

    private:
        QVector<trWidgets>* opts;
        QStringList brws_list[7];
        QMap<QString, QString> accept; // the Accept rows, saved with the other options
};

#endif

