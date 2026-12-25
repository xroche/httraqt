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

#ifndef OPTIONSPROXY_H
#define OPTIONSPROXY_H

#include <QWidget>
#include <QString>

#include "ui_OptionsProxy.h"
#include "./OptionsDialog.h"

class OptionsDialog;
struct SystemProxy;
struct ProxyParts;

class optionsProxy : public QWidget, private Ui::proxyForm
{
        Q_OBJECT

    public:
        optionsProxy(QWidget* parent = 0, Qt::WindowFlags fl = Qt::WindowType::Widget);
        ~optionsProxy();
        void loadProxy(); // splits the Proxy value into its fields, after setToGUI()
        void saveProxy(); // joins them back into the Proxy value, after getFromGUI()
        /*$PUBLIC_FUNCTIONS$*/
    private:
        void initTextPoints();


    public slots:
        /*$PUBLIC_SLOTS$*/

    protected:
        /*$PROTECTED_FUNCTIONS$*/
        OptionsDialog* parent;

    protected slots:
        void hidePass(bool f);
        /*$PROTECTED_SLOTS$*/
    private:
        QVector<trWidgets>* opts;
        QString loadedProxy; // the Proxy value loadProxy() split
        /// Adds a button to the proxy field that fills the page with @p sys, unless @p sys is empty.
        void offerSystemProxy(const SystemProxy &sys);
        /// Ticks Hide password when @p p has a login or a password, and unticks it otherwise.
        void maskIfLogin(const ProxyParts &p);
};

#endif

