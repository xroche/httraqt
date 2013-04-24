/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2013 by Eduard Kalinowski                            *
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

#include "./includes/httraqt.h"
#include "./includes/NewProjTab.h"
#include "../version.h"


NewProjTab::NewProjTab(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl)
{

    setupUi(this);

    this->parent = (HTTraQt*)parent;

    label02->setEnabled(false);    // project category disabled
    comboProjCat->setEnabled(false);    // selection too

    connect(editBasePath, SIGNAL(textChanged(QString)), this, SLOT(workDirChanged()));
    connect(comboProjName->lineEdit(), SIGNAL(returnPressed()), this, SLOT(projectInfoEntered()));
    connect(comboProjName, SIGNAL(activated(int)), this, SLOT(projectInfoSelected()));
    connect(label1228, SIGNAL(clicked()), this, SLOT(onBrowseProject()));

}


void NewProjTab::translate(void)
{
    label01->setText(translateString(_PROJNAME));
    label02->setText(translateString(_PROJCAT));
    label04->setText(translateString(_BASEPATH));
    label03->setText(translateString(_TYPENEWPROJ));
}


NewProjTab::~NewProjTab()
{
    //   cout << "will be deleted" << endl;
}


bool NewProjTab::testIt()
{
    QString baseDir = editBasePath->text();

    if (baseDir.length() <= 0) {
        QMessageBox* mb;
        mb = new QMessageBox(QMessageBox::Critical, translateString("No directory"), translateString(_TYPENEWPROJ));

        QPushButton *yesButton = mb->addButton(QMessageBox::Ok);
        mb->setFont(parent->systemFont);
        int ans = mb->exec();

        return (false);
    }

    QDir verz(baseDir);

    if (verz.exists() == false) {
        if (verz.mkdir(baseDir) == false) {
            QMessageBox* mb;
            mb = new QMessageBox(QMessageBox::Critical, translateString("Creating error"), translateString("Can not create directory!"));

            QPushButton *yesButton = mb->addButton(QMessageBox::Ok);
            mb->setFont(parent->systemFont);
            int ans = mb->exec();

            return (false);
        }
    }

    parent->currentWorkDir = baseDir;

    QString projName = comboProjName->currentText();

    if (projName.length() <= 0) {
        QMessageBox* mb;
        mb = new QMessageBox(QMessageBox::Critical, translateString("No project"), translateString(_TYPENEWPROJ));

        QPushButton *yesButton = mb->addButton(QMessageBox::Ok);
        mb->setFont(parent->systemFont);
        int ans = mb->exec();

        return (false);
    }

    QString newPrDir = baseDir + "/" + projName + "/hts-cache/";
    parent->currentProject = projName;
    //     qDebug() << "new projtab" << projName;

    QDir dr(newPrDir);

    if (dr.exists() == false) {
        if (dr.mkpath(newPrDir) == false) {
            QMessageBox* mb;
            mb = new QMessageBox(QMessageBox::Critical, translateString("Creating error"), translateString("Can not create directory!"));

            QPushButton *yesButton = mb->addButton(QMessageBox::Ok);
            mb->setFont(parent->systemFont);
            int ans = mb->exec();

            return false;
        }
    }

    parent->getOptions();

    parent->writeSettings(false);

    parent->setWindowTitle(QString(PROGRAM_NAME) +  " v." + HTTQTVERSION + " , " + translateString("Project name") + ": " + parent->currentProject);

    return (true);
}


void NewProjTab::rebuildDirList()
{
    currentsubdirs.clear();
    comboProjName->clear();

    QFileInfoList finfolist;
    QDir dr(parent->currentWorkDir);
    dr.setNameFilters(QStringList("*"));
    dr.setFilter(QDir::Dirs | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    finfolist = dr.entryInfoList();

    for (int i = 0; i < finfolist.size(); ++i) {
        QString tmpNm =  finfolist.at(i).fileName();

        if (QFile::exists(parent->currentWorkDir + "/" + tmpNm + "/linprofile.ini") == true) {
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

        if (ind >= 0) {
            comboProjName->setCurrentIndex(ind);
        }
    }
}


void NewProjTab::onBrowseProject()
{
    QString t = editBasePath->text();

    if (t.length() < 1) {
        t = parent->currentWorkDir;
    }

    QFileDialog fd(this);//, translateString("Select Path"), t);
    fd.setFileMode( QFileDialog::DirectoryOnly );
    //     fd->setViewMode( QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    fd.setFont(parent->systemFont);
    fd.setStyleSheet("QPushButton { font-size: 18px }");
    QString s = fd.getExistingDirectory(this, translateString("Select Path"), t,  
                                        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks |  QFileDialog::DontUseNativeDialog);
//     fd->exec();
        
//     QString s = fd->getExistingDirectory();//QFileDialog::getExistingDirectory(this, translateString("Select Path"), t,  QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    qDebug() << "browse " << s;

    if (s.length() <= 0) {
        return;
    }

    QDir dd(s);

    if (dd.exists() == false) {
        return;
    }

    parent->currentProject = s;

    editBasePath->setText(s);

    parent->dirView->reset();

    parent->dirView->setRootIndex(parent->dModel.index(s));

    editedName = "";

    rebuildDirList();
}

void NewProjTab::workDirChanged()
{
    QString dr = editBasePath->text();
    QDir d(dr);

    if (d.exists() == false) {
        return;
    }

    rebuildDirList();

    parent->dirView->setRootIndex(parent->dModel.index(dr));
}

void NewProjTab::onSelectBatchFile()
{
    QFileDialog* fd;
    fd = new QFileDialog(this, translateString("Choose a file"), parent->currentWorkDir, "Text (*.txt)");
    fd->setFont(parent->systemFont);
    //     fd->exec();
    QString s = fd->getOpenFileName();//QFileDialog::getOpenFileName(this, translateString("Choose a file"), parent->currentWorkDir, "Text (*.txt)");
}


void NewProjTab::projectInfoEntered()
{
    QString temp = comboProjName->currentText();

    editedName = temp;
}

void NewProjTab::selectProj(const QString& name)
{
    int pos = comboProjName->findText(name);

    if (pos >= 0) {
        comboProjName->setCurrentIndex(pos);
        emit projectInfoSelected();
    }
}

void NewProjTab::projectInfoSelected()
{
    bool exists = false;

    //     disconnect(editBasePath, SIGNAL(textChanged (QString)), this, SLOT(projectInfoSelected()));

    QString temp = comboProjName->currentText();

    editedName = temp;

    parent->currentProject = temp;

    QString fileName = parent->currentWorkDir + "/" + temp;
    QDir dir = fileName;

    if (QFile::exists(fileName + "/linprofile.ini")) {
        if (dir.exists() == true) {
            exists = true;
        }
    }

    if (exists == false) {
        //         parent->readSettings(true);
        label03->setText(translateString("New project"));

    } else {
        label03->setText(translateString(_TYPENEWPROJ));
    }

    parent->getOptions();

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
        label03->setText(translateString(_TYPENEWPROJ));
        label01->setText(translateString(_PROJNAME));
    } else {
        st = editBasePath->text(); // current Directory

        tempName = (stl + "/linprofile.ini");

        QFile settings(tempName);

        if ((settings.exists() == true)     // un cache est pr�sent
                && (settings.size()) > 0) {      // taille log contr�le>0
            //       QString strSection       = "OptionsValues";
            //             parent->currentOptions = newOptions;
            //             parent->readSettings(false);//, newOptions);
            parent->GetProfile("CurrentUrl", st);
            parent->GetProfile("Category", stl);
            //
            label03->setText(st);
            label01->setText(translateString(_PROJNAME));

        } else {
            //             parent->readSettings(true);
            label03->setText(translateString("New project"));
            label01->setText(translateString("New project name:"));
        }

    }

    parent->currentOptionsFile = tempName;

    rebuildDirList();
}




