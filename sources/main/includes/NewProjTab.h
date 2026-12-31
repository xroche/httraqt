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

#ifndef NEWPROJECTWIDGET_H
#define NEWPROJECTWIDGET_H

#include "ui_NewProjTab.h"
#include "httraqt.h"


class HTTraQt;
struct ProjectRef;

class NewProjTab : public QWidget, public Ui::NewProjTab, public cTranslator
{
        Q_OBJECT

    public:
        NewProjTab(QWidget* parent = nullptr, Qt::WindowFlags fl = Qt::WindowType::Widget);
        ~NewProjTab() override;
        void translateTab();
        bool testIt();
        void rebuildDirList();
        void selectProj(const QString &name);
        /// Lists project @p name in the current base folder, even with no settings yet, and selects it.
        void showProject(const QString &name);
        /// Makes @p project the current one and shows it in the fields, without changing the page.
        void showProject(const ProjectRef &project);
        /// Empties the name and category, as in a window just opened.
        void clearEntry();
        /// Enables Next only while the name box holds a usable project name.
        void updateNext();

    protected:
        QStringList currentsubdirs;

    protected:
        /// Presses Next on Enter in the name box.
        bool eventFilter(QObject *watched, QEvent *event) override;
        void dragEnterEvent(QDragEnterEvent *event) override;
        void dropEvent(QDropEvent *event) override;

    private:
        QString editedName;
        HTTraQt* mainWindow;
        bool categoryEdited = false; // Did the user change the category since Next last ran?
        /// Shows the saved URL and category of the project Next would open for @p typed, or the "new project" label.
        void showProjectInfo(const QString &typed);
        /// Sets the project name label to catalog text @p textId, with its Alt letter.
        void setNameLabel(int textId);

    private slots:
        void workDirChanged();
        void projectInfoSelected();
        void projectInfoEntered();
        void projectNameEdited(const QString &typed);

        void onBrowseProject();
        void changeProjname(const QString &stl);
};

#endif

