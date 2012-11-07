/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; you can redistribute it and/or                *
 * modify it under the terms of the GNU Lesser General Public              *
 * License as published by the Free Software Foundation; either            *
 * version 3 of the License, or (at your option) any later version.        *
 *                                                                         *
 * HTTraQt is distributed in the hope that it will be useful, but          *
 * WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.                    *
 *                                                                         *
 * See the GNU Lesser General Public License for more details.             *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QtGui>

// #include <iostream.h>

#include "./includes/httraq.h"
#include "./includes/NewProjTab.h"

extern httraq* mainWidget;

NewProjTab::NewProjTab(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent/*,name*/, fl)
{

    setupUi(this);
//     mainWidget = (httraq*) parent->parent();

//     guiText[0] = label01->text();
//     guiText[1] = "New project name:";
//     guiText[2] = label02->text();

    label02->setEnabled(false);    // project category disabled
    comboProjCat->setEnabled(false);    // selection too

//     guiText[3] = label04->text();
//     guiText[4] = "Type a new project name, \nor select existing project to update/resume";
//     guiText[5] = "New project";
//     guiText[6] = "Select Path";

//     rebuildDirList();

    connect(editBasePath, SIGNAL(textChanged(QString)), this, SLOT(workDirChanged()));
    connect(comboProjName->lineEdit(), SIGNAL(returnPressed()), this, SLOT(projectInfoEntered()));
    connect(comboProjName, SIGNAL(activated(int)), this, SLOT(projectInfoSelected()));
    connect(label1228, SIGNAL(clicked()), this, SLOT(onBrowseProject()));

}


void NewProjTab::translate()
{
    label01->setText(translateString("Project name:"));
    label02->setText(translateString("Project category:"));
    label04->setText(translateString("Base path:"));
    label03->setText(translateString("Type a new project name, \nor select existing project to update/resume"));
}


NewProjTab::~NewProjTab()
{
//   cout << "will be deleted" << endl;
}


bool NewProjTab::testIt()
{
    QString baseDir = editBasePath->text();

    if (baseDir.length() <= 0) {
        QMessageBox::critical(this, "No directory", translateString("Type a new project name, \nor select existing project to update/resume"));
        return (false);
    }

    QDir verz(baseDir);

    if (verz.exists() == false) {
        if (verz.mkdir(baseDir) == false) {
            QMessageBox::critical(this, "Creating error", "Can not create directory!");
            return (false);
        }
    }

    QString projName = comboProjName->currentText();

    if (projName.length() <= 0) {
        QMessageBox::critical(this, "No project", translateString("Type a new project name, \nor select existing project to update/resume"));
        return (false);
    }

    mainWidget->currentProject = comboProjName->currentText();

    mainWidget->currentWorkDir = editBasePath->text();

    QString newPrDir = baseDir + "/" + projName;
    QDir dr(newPrDir);
    if (dr.exists() == false) {
        if (dr.mkpath(newPrDir) == false) {
            QMessageBox::critical(this, "Creating error", "Can not create directory!");
            return false;
        }

        mainWidget->writeSettings(false);
    }

    mainWidget->rebuildWorkDirView();
    mainWidget->setWindowTitle(QString(PROGRAM_NAME) +  " , " + translateString("Project name") + " : " + mainWidget->currentProject);

    return (true);
}


void NewProjTab::rebuildDirList()
{
    currentsubdirs.clear();
    comboProjName->clear();

    QFileInfoList finfolist;
    QDir dr(mainWidget->currentWorkDir);
    dr.setNameFilters(QStringList("*"));
    dr.setFilter(QDir::Dirs|QDir::NoSymLinks|QDir::NoDotAndDotDot);
    finfolist = dr.entryInfoList();

    for (int i = 0; i < finfolist.size(); ++i) {
        QString tmpNm =  finfolist.at(i).fileName();

        if (QFile::exists(mainWidget->currentWorkDir + "/" + tmpNm + "/hts-cache/linprofile.ini") == true) {
            currentsubdirs << tmpNm;
        }
    }

    if (editedName.size() > 0) {
        if (currentsubdirs.indexOf(editedName) == -1) {
            currentsubdirs << editedName;
        }
    }

    if (currentsubdirs.size() > 0) {
        int ind;
        comboProjName->setDuplicatesEnabled(false);
        comboProjName->addItems(currentsubdirs);
        ind = comboProjName->findText(editedName);
        if (ind >=0) {
            comboProjName->setCurrentIndex(ind);
        }
    }
}


void NewProjTab::onBrowseProject()
{
    QString t = editBasePath->text();

    if (t.length() < 1) {
        t = mainWidget->currentWorkDir;
    }

    QString s = QFileDialog::getExistingDirectory(this, translateString("Select Path"), t,  QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (s.length() <= 0) {
        return;
    }

    QDir dd(s);

    if (dd.exists() == false) {
        return;
    }

    mainWidget->currentProject = s;

    editBasePath->setText(s);

    mainWidget->treeView->reset();

    mainWidget->treeView->setRootIndex(mainWidget->model.index(s));

    editedName = "";

    rebuildDirList();
}

void NewProjTab::workDirChanged()
{
    QString dr = editBasePath->text();
    QDir d(dr);
    if (d.exists() == false)
        return;

    rebuildDirList();

    mainWidget->treeView->setRootIndex(mainWidget->model.index(dr));
}

void NewProjTab::onSelectBatchFile()
{
    QString s = QFileDialog::getOpenFileName(this, tr("Choose a file"), mainWidget->currentWorkDir, "Text (*.txt)");
}


void NewProjTab::projectInfoEntered()
{
    QString temp = comboProjName->currentText();

    editedName = temp;
}

void NewProjTab::projectInfoSelected()
{
    bool exists = false;

//     disconnect(editBasePath, SIGNAL(textChanged (QString)), this, SLOT(projectInfoSelected()));

    QString temp = comboProjName->currentText();

    editedName = temp;

    mainWidget->currentProject = temp;

    QString fileName = mainWidget->currentWorkDir + "/" + temp;
    QDir dir = fileName;

    if (QFile::exists(fileName + "/hts-cache/linprofile.ini")) {
        if (dir.exists() == true) {
            exists = true;
        }
    }

    if (exists == false) {
        mainWidget->readSettings(true);
        label03->setText(translateString("New project"));

    } else {
        label03->setText(translateString("Type a new project name, \nor select existing project to update/resume"));
    }

    changeProjname(fileName);

//     connect(editBasePath, SIGNAL(textChanged (QString)), this, SLOT(projectInfoSelected()));
}

void NewProjTab::onDirChanged()
{
    QString dir = editBasePath->text();
    QDir dd(dir);

    if (dd.exists() == true) {
        // opren dir in file browser
        rebuildDirList();
    }
}


void NewProjTab::changeProjname(QString stl)      //kompletter name
{
    QString st;
    QString tempName;
    //

    if (stl.length() == 0 || stl.length() > HTS_URLMAXSIZE) {
        label03->setText(translateString("Type a new project name, \nor select existing project to update/resume"));
        label01->setText(translateString("Project name:"));
    } else {
        st = editBasePath->text(); // current Directory

        tempName = (stl + "/hts-cache/linprofile.ini");

        QFile settings(tempName);

        if ((settings.exists() == true)     // un cache est pr�sent
                && (settings.size()) > 0) {      // taille log contr�le>0
//       QString strSection       = "OptionsValues";
//             mainWidget->currentOptions = newOptions;
            mainWidget->readSettings(false);//, newOptions);
            mainWidget->GetProfile("CurrentUrl", st);
            mainWidget->GetProfile("Category", stl);
            //
            label03->setText(st);
            label01->setText(translateString("Project name:"));

        } else {
            mainWidget->readSettings(true);
            label03->setText(translateString("New project"));
            label01->setText(translateString("New project name:"));
        }

    }

    mainWidget->currentOptionsFile = tempName;

    rebuildDirList();
}




