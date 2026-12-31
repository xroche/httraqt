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

#ifndef OPTIONSSPIDER_H
#define OPTIONSSPIDER_H

#include <QWidget>
#include <QString>

#include "ui_OptionsSpider.h"
#include "./OptionsDialog.h"
#include "optionspage.h"

class OptionsDialog;

class optionsSpider : public OptionsPage, private Ui::spiderForm
{
        Q_OBJECT

    public:
        optionsSpider(QWidget* parent = nullptr, Qt::WindowFlags fl = Qt::WindowType::Widget);
        // Gives the Host aliases box if its whole text takes 1024 UTF-8 bytes or more, or nullptr, as WinHTTrack caps it at 1023.
        QPlainTextEdit *aliasesTooLong() const;
    private:
        void initTextPoints();

    private slots:
        void sitemapToggled(bool on);
        void browseCookiesFile();
};

#endif

