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

#include <QtGui>
#include <QFileDialog>


#include "includes/NewProjTab.h"
#include "includes/projectfiles.h"
#include "includes/buttonPanel.h"


NewProjTab::NewProjTab(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{

    setupUi(this);

    this->parent = static_cast<HTTraQt*>(parent);

    connect(editBasePath, SIGNAL(textChanged(QString)), this, SLOT(workDirChanged()));
    connect(comboProjName->lineEdit(), SIGNAL(returnPressed()), this, SLOT(projectInfoEntered()));
    connect(comboProjName, SIGNAL(activated(int)), this, SLOT(projectInfoSelected()));
    connect(comboProjName->lineEdit(), SIGNAL(textEdited(QString)), this, SLOT(projectNameEdited(QString)));
    connect(comboProjName, &QComboBox::editTextChanged, this, &NewProjTab::updateNext);
    connect(comboProjCat->lineEdit(), &QLineEdit::textEdited, this, [this] { categoryEdited = true; });
    connect(comboProjCat, &QComboBox::activated, this, [this] { categoryEdited = true; });
    connect(label1228, SIGNAL(clicked()), this, SLOT(onBrowseProject()));
    setAcceptDrops(true);
}


void NewProjTab::translateTab(void)
{
    label01->setText(translate(_PROJNAME));
    label02->setText(translate(_PROJCAT));
    label04->setText(translate(_BASEPATH));
    groupBox->setTitle(translate(_INFO));
    label03->setText(translate(_TYPENEWPROJ));
    comboProjName->setToolTip(translate(_PROJNAME_TIP));
    comboProjCat->setToolTip(translate(_PROJCAT_TIP));
    editBasePath->setToolTip(translate(_BASEPATH_TIP));
    label1228->setToolTip(translate(_SELECT_PATH_TIP));
}


NewProjTab::~NewProjTab()
{
    //   cout << "will be deleted" << endl;
}


void NewProjTab::resizeEvent(QResizeEvent *event)
{
}

bool NewProjTab::testIt()
{
    QString baseDir = editBasePath->text();

    if (baseDir.length() <= 0) {
        MessageBox::exec(this, translate(_NODIR), translate(_TYPENEWPROJ), QMessageBox::Critical);
        return (false);
    }

    QDir verz(baseDir);

    if (verz.exists() == false) {
        if (verz.mkpath(baseDir) == false) {
            MessageBox::exec(this, translate(_CREATEERR), translate(_CANOTCREATEDIR), QMessageBox::Critical);

            return (false);
        }
    }

    parent->currentWorkDir = baseDir;

    const QString projName = usableProjectName(baseDir, comboProjName->currentText());

    if (projName.isEmpty()) {
        MessageBox::exec(this, translate(_NOPROJ), translate(_TYPENEWPROJ), QMessageBox::Critical);

        return (false);
    }

    comboProjName->setEditText(projName);
    QString newPrDir = baseDir + "/" + projName + "/hts-cache/";
    parent->currentProject = projName;
    //     qDebug() << "new projtab" << projName;

    QDir dr(newPrDir);

    if (dr.exists() == false) {
        if (dr.mkpath(newPrDir) == false) {
            MessageBox::exec(this, translate(_CREATEERR), translate(_CANOTCREATEDIR), QMessageBox::Critical);

            return false;
        }
    }

    const bool isNew = projectProfile(baseDir + "/" + projName).isEmpty();
    parent->getOptions();

    // An untouched box may still show the category of the project shown before.
    if (isNew || categoryEdited) {
        parent->SetProfile("Category", comboProjCat->currentText());
    } else {
        QString category;
        parent->GetProfile("Category", category);
        comboProjCat->setCurrentText(category);
    }

    categoryEdited = false;

    parent->showProjectTitle();

    return (true);
}


void NewProjTab::rebuildDirList()
{
    const QString typed = comboProjName->currentText();
    currentsubdirs.clear();
    comboProjName->clear();
    const QString selected = comboProjCat->currentText();
    comboProjCat->clear();

    QFileInfoList finfolist;
    QDir dr(parent->currentWorkDir);
    dr.setNameFilters(QStringList("*"));
    dr.setFilter(QDir::Dirs | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    finfolist = dr.entryInfoList();

    for (int i = 0; i < finfolist.size(); ++i) {
        QString tmpNm =  finfolist.at(i).fileName();

        const QString dir = parent->currentWorkDir + "/" + tmpNm;

        // As in WinHTTrack, a mirror made by the command line has no profile but is listed.
        if (isProjectDir(ProjectRef{parent->currentWorkDir, tmpNm})) {
            currentsubdirs << tmpNm;
            const QString found = HTTraQt::profileValue(dir, "Category");

            if (!found.isEmpty() && comboProjCat->findText(found) < 0) {
                comboProjCat->addItem(found);
            }
        }
    }

    comboProjCat->setCurrentText(selected);

    if (editedName.size() > 0) {
        if (currentsubdirs.indexOf(editedName) == -1) {
            currentsubdirs << editedName;
        }
    }

    if (currentsubdirs.size() > 0) {
        int ind;
        comboProjName->setDuplicatesEnabled(false);
        comboProjName->addItems(currentsubdirs);
        // As in WinHTTrack, a refill keeps the typed name rather than showing the first project.
        ind = comboProjName->findText(typed.isEmpty() ? editedName : typed);

        if (ind >= 0) {
            comboProjName->setCurrentIndex(ind);
            return;
        }
    }

    comboProjName->setEditText(typed);
}


void NewProjTab::onBrowseProject()
{
    QString t = editBasePath->text();

    if (t.length() < 1) {
        t = parent->currentWorkDir;
    }

    QString s = QFileDialog::getExistingDirectory(this, translate(_SELECTPATH), t,
                QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks/* |  QFileDialog::DontUseNativeDialog*/);


    if (s.length() <= 0) {
        return;
    }

    QDir dd(s);

    if (dd.exists() == false) {
        return;
    }

    parent->currentWorkDir = s;

    parent->writeSettings(true);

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

    if (dr.isEmpty() || d.exists() == false) {
        return;
    }

    parent->currentWorkDir = dr;
    rebuildDirList();

    parent->dirView->setRootIndex(parent->dModel.index(dr));
}

#if 0
void NewProjTab::onSelectBatchFile()
{
    QFileDialog* fd;
    int sz = parent->systemFont.pointSize();
    QString sSheet;
    sSheet = QString().sprintf("font-size: %dpt", sz);

    if ( sz == -1) {
        sz = parent->systemFont.pixelSize();
        sSheet = QString().sprintf("font-size: %dpx", sz);
    }

    setStyleSheet(sSheet);

    fd = new QFileDialog(this, translate("Choose a file"), parent->currentWorkDir, "Text (*.txt)");
    //     fd->setFont(parent->systemFont);
    //     fd->exec();
    QString s = fd->getOpenFileName();//QFileDialog::getOpenFileName(this, translate("Choose a file"), parent->currentWorkDir, "Text (*.txt)");
}
#endif

void NewProjTab::projectInfoEntered()
{
    QString temp = comboProjName->currentText();

    editedName = temp;
}

void NewProjTab::dragEnterEvent(QDragEnterEvent *event)
{
    if (droppedProject(event->mimeData()->urls())) {
        event->acceptProposedAction();
    }
}

// Unlike openProjectPath(), a drop only fills the fields, as in WinHTTrack.
void NewProjTab::dropEvent(QDropEvent *event)
{
    const std::optional<ProjectRef> project = droppedProject(event->mimeData()->urls());

    if (!project) {
        return;
    }

    showProject(*project);
    event->acceptProposedAction();
}

void NewProjTab::showProject(const QString &name)
{
    editedName = name;
    rebuildDirList();
    selectProj(name);
}

void NewProjTab::showProject(const ProjectRef &project)
{
    parent->currentWorkDir = project.baseDir;
    parent->currentProject = project.name;
    editBasePath->setText(project.baseDir);
    showProject(project.name);
}

void NewProjTab::selectProj(const QString &name)
{
    int pos = comboProjName->findText(name);

    if (pos >= 0) {
        comboProjName->setCurrentIndex(pos);
        emit projectInfoSelected();
    }
}

void NewProjTab::clearEntry()
{
    editedName.clear();
    comboProjName->setEditText(QString());
    comboProjCat->setEditText(QString());
    categoryEdited = false;
}

void NewProjTab::updateNext()
{
    if (parent->currentTab != 1) {
        return;
    }

    const bool named = !usableProjectName(editBasePath->text(), comboProjName->currentText()).isEmpty();

    if (!named) {
        label03->setText(translate(_TYPENEWPROJ));
        label01->setText(translate(_PROJNAME));
    }

    parent->buttonsWidget->nextButton->setEnabled(named);
}

void NewProjTab::projectNameEdited(const QString &typed)
{
    const QString name = cleanProjectName(typed);

    if (name != typed) {
        QLineEdit *edit = comboProjName->lineEdit();
        const int cursor = edit->cursorPosition();
        edit->setText(name);
        edit->setCursorPosition(cursor);
    }

    showProjectInfo(name);
}

void NewProjTab::showProjectInfo(const QString &typed)
{
    const QString name = usableProjectName(parent->currentWorkDir, typed); // the project Next would open
    const QString dir = parent->currentWorkDir + "/" + name;
    const QString profile = projectProfile(dir);

    if (name.isEmpty()) {
        label03->setText(translate(_TYPENEWPROJ));
        label01->setText(translate(_PROJNAME));
    } else if (!profile.isEmpty() && QFileInfo(profile).size() > 0) {
        label03->setText(HTTraQt::profileValue(dir, "CurrentUrl"));
        comboProjCat->setCurrentText(HTTraQt::profileValue(dir, "Category"));
        label01->setText(translate(_PROJNAME));
    } else {
        label03->setText(translate(_NEWPROJECT));
        label01->setText(translate(_NEWPROJNAME));
    }
}

void NewProjTab::projectInfoSelected()
{
    //     disconnect(editBasePath, SIGNAL(textChanged (QString)), this, SLOT(projectInfoSelected()));

    QString temp = comboProjName->currentText();

    editedName = temp;

    parent->currentProject = temp;

    QString fileName = parent->currentWorkDir + "/" + temp;
    const bool exists = !projectProfile(fileName).isEmpty();

    if (exists == false) {
        //         parent->readSettings(true);
        label03->setText(translate(_NEWPROJECT));

    } else {
        label03->setText(translate(_TYPENEWPROJ));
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
    bool found = false;
    QString tempName;
    //

    if (stl.length() == 0 || stl.length() > HTS_URLMAXSIZE) {
        label03->setText(translate(_TYPENEWPROJ));
        label01->setText(translate(_PROJNAME));
    } else {
        tempName = projectProfile(stl);
        found = !tempName.isEmpty() && QFileInfo(tempName).size() > 0;

        if (found == false) {
            //             parent->readSettings(true);
            label03->setText(translate(_NEWPROJECT));
            label01->setText(translate(_NEWPROJNAME));
            //      parent->m_todo = 0;
        } else {
            // Only shown, as in WinHTTrack: Next applies the profile, so loaded options survive a selection.
            comboProjCat->setCurrentText(HTTraQt::profileValue(stl, "Category"));
            label03->setText(HTTraQt::profileValue(stl, "CurrentUrl"));
            label01->setText(translate(_PROJNAME));
        }

    }

    rebuildDirList();
}




