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

#ifndef OPTIONSBUILD_H
#define OPTIONSBUILD_H

#include <QWidget>
#include <QString>
#include "ui_OptionsBuild.h"
#include "./OptionsDialog.h"
#include "optionspage.h"

class OptionsDialog;

class optionsBuild : public OptionsPage, private Ui::buildForm
{
        Q_OBJECT

    public:
        optionsBuild(QWidget* parent = 0, Qt::WindowFlags fl = Qt::WindowType::Widget);
        void loadBuildString(); // call after setToGUI()
        void saveBuildString(); // call after getFromGUI()
        /// Connects the boxes on other pages that Clean URLs cannot go with. Call once, after every page exists.
        void watchCleanUrlsConflicts();
        /// Greys and clears Clean URLs while an option the engine refuses with it is on, and says why in the tooltip.
        void updateCleanUrls();
        /// Stops clearing Clean URLs while setToGUI() flips boxes, then checks it again when @p on is false.
        void holdCleanUrls(bool on);
    private:
        void initTextPoints();

    protected slots:
        virtual void callBuildStringDialog();
        void confirmUserStructure(int row);
    private:
        QString buildString; // saved only on OK
        int shownStructure = 0; // the row the user last kept, restored when they answer No
        bool loading = false;
};

#endif

