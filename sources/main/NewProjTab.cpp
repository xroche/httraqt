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

#include <QFileDialog>
#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QMimeData>


#include "includes/droppedurls.h"
#include "includes/NewProjTab.h"
#include "includes/foldericon.h"
#include "includes/projectfiles.h"
#include "includes/usersettings.h"
#include "includes/buttonPanel.h"


NewProjTab::NewProjTab(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{

    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    connect(editBasePath, &QLineEdit::textChanged, this, &NewProjTab::workDirChanged);
    editBasePath->installEventFilter(new NetworkDropBlocker(editBasePath)); // the folder is looked up as text changes
    connect(comboProjName->lineEdit(), &QLineEdit::returnPressed, this, &NewProjTab::projectInfoEntered);
    connect(comboProjName, &QComboBox::activated, this, &NewProjTab::projectInfoSelected);
    connect(comboProjName->lineEdit(), &QLineEdit::textEdited, this, &NewProjTab::projectNameEdited);
    connect(comboProjName, &QComboBox::editTextChanged, this, &NewProjTab::updateNext);
    connect(comboProjCat->lineEdit(), &QLineEdit::textEdited, this, [this] { categoryEdited = true; });
    connect(comboProjCat, &QComboBox::activated, this, [this] { categoryEdited = true; });
    // The name box keeps Enter when the name matches a project, so Next is pressed here, once.
    comboProjName->installEventFilter(this);
    connect(label1228, &QToolButton::clicked, this, &NewProjTab::onBrowseProject);
    setAcceptDrops(true);
    label03->setTextFormat(Qt::PlainText); // a project's URL may hold markup
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    // Here "Foo" and "foo" are two projects, so leaving the box must not switch a typed "Foo" to "foo".
    comboProjName->completer()->setCaseSensitivity(Qt::CaseSensitive);
#endif
}


void NewProjTab::translateTab()
{
    labelInstruction->setText(translate(_TYPENEWPROJ).simplified());
    label01->setText(translate(_PROJNAME));
    label02->setText(translate(_PROJCAT));
    label04->setText(translate(_BASEPATH));
    groupBox->setTitle(translate(_INFO));
    label03->setText(translate(_TYPENEWPROJ));
    comboProjName->setToolTip(translate(_PROJNAME_TIP));
    comboProjCat->setToolTip(translate(_PROJCAT_TIP));
    editBasePath->setToolTip(translate(_BASEPATH_TIP));
    label1228->setToolTip(translate(_SELECT_PATH_TIP));
    label1228->setAccessibleName(translate(_SELECT_PATH_TIP)); // the button only shows "..."
    updateNext();
}


NewProjTab::~NewProjTab()
{
}


bool NewProjTab::testIt()
{
    QString baseDir = editBasePath->text();

    if (baseDir.length() <= 0) {
        MessageBox::exec(this, translate(_NODIR), translate(_BASEPATH_EMPTY), QMessageBox::Warning);
        editBasePath->setFocus(Qt::OtherFocusReason);
        return (false);
    }

    if (!makeBaseFolder(baseDir)) {
        MessageBox::exec(this, translate(_CREATEERR), QString(translate(_MKDIR_FAILED)).arg(QDir::toNativeSeparators(baseDir)),
                         QMessageBox::Warning);
        editBasePath->setFocus(Qt::OtherFocusReason);

        return (false);
    }

    mainWindow->currentWorkDir = baseDir;

    const QString projName = usableProjectName(baseDir, comboProjName->currentText());

    if (projName.isEmpty()) {
        MessageBox::exec(this, translate(_NOPROJ), translate(_TYPENEWPROJ), QMessageBox::Warning);
        comboProjName->setFocus(Qt::OtherFocusReason);

        return (false);
    }

    comboProjName->setEditText(projName);
    QString newPrDir = baseDir + "/" + projName + "/hts-cache/";
    mainWindow->currentProject = projName;

    QDir dr(newPrDir);

    if (dr.exists() == false) {
        if (dr.mkpath(newPrDir) == false) {
            MessageBox::exec(this, translate(_CREATEERR), QString(translate(_MKDIR_FAILED)).arg(QDir::toNativeSeparators(newPrDir)),
                             QMessageBox::Warning);
            comboProjName->setFocus(Qt::OtherFocusReason);

            return false;
        }
    }

    const bool isNew = projectProfile(baseDir + "/" + projName).isEmpty();
    mainWindow->getOptions();

    // An untouched box may still show the category of the project shown before.
    if (isNew || categoryEdited) {
        mainWindow->SetProfile("Category", comboProjCat->currentText());
    } else {
        QString category;
        mainWindow->GetProfile("Category", category);
        comboProjCat->setCurrentText(category);
    }

    categoryEdited = false;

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
    QDir dr(mainWindow->currentWorkDir);
    dr.setNameFilters(QStringList("*"));
    dr.setFilter(QDir::Dirs | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    finfolist = dr.entryInfoList();

    for (int i = 0; i < finfolist.size(); ++i) {
        QString tmpNm =  finfolist.at(i).fileName();

        const QString dir = mainWindow->currentWorkDir + "/" + tmpNm;

        // As in WinHTTrack, a mirror made by the command line has no profile but is listed.
        if (isProjectDir(ProjectRef{mainWindow->currentWorkDir, tmpNm})) {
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
        t = mainWindow->currentWorkDir;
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

    mainWindow->currentWorkDir = s;
    // As in WinHTTrack, only the folder is saved, not the options on screen.
    userSettings().setValue("WorkDir", s);

    editBasePath->setText(s);

    mainWindow->dirView->reset();

    mainWindow->setDirViewRoot(s);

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

    mainWindow->currentWorkDir = dr;
    rebuildDirList();

    mainWindow->setDirViewRoot(dr);
}

void NewProjTab::projectInfoEntered()
{
    QString temp = comboProjName->currentText();

    editedName = temp;
}

bool NewProjTab::eventFilter(QObject *watched, QEvent *event)
{
    QPushButton *next = mainWindow->buttonsWidget->nextButton;

    if (event->type() != QEvent::KeyPress || !HTTraQt::isPlainEnter(static_cast<QKeyEvent *>(event))) {
        return QWidget::eventFilter(watched, event);
    }

    projectInfoEntered(); // the box no longer sees this Enter, so it cannot do it
    next->click();
    return true;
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
    mainWindow->currentWorkDir = project.baseDir;
    mainWindow->currentProject = project.name;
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

void NewProjTab::setNameLabel(int textId)
{
    label01->setText(translate(textId));
    mainWindow->wizardMnemonics();
}

void NewProjTab::updateNext()
{
    if (mainWindow->currentTab != 1) {
        return;
    }

    const bool named = !usableProjectName(editBasePath->text(), comboProjName->currentText()).isEmpty();

    if (!named) {
        label03->setText(translate(_TYPENEWPROJ));
        setNameLabel(_PROJNAME);
    }

    // Next is disabled, so the name field says why.
    comboProjName->setAccessibleDescription(named ? QString() : translate(_TYPENEWPROJ).simplified());
    QPushButton *next = mainWindow->buttonsWidget->nextButton;

    // Qt would pass the focus on to Cancel, where the next Enter cancels the wizard.
    if (!named && mainWindow->focusWidget() == next) {
        comboProjName->setFocus(Qt::OtherFocusReason);
    }

    next->setEnabled(named);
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
    const QString name = usableProjectName(mainWindow->currentWorkDir, typed); // the project Next would open
    const QString dir = mainWindow->currentWorkDir + "/" + name;
    const QString profile = projectProfile(dir);

    if (name.isEmpty()) {
        label03->setText(translate(_TYPENEWPROJ));
        setNameLabel(_PROJNAME);
    } else if (!profile.isEmpty() && QFileInfo(profile).size() > 0) {
        label03->setText(HTTraQt::profileValue(dir, "CurrentUrl"));
        comboProjCat->setCurrentText(HTTraQt::profileValue(dir, "Category"));
        setNameLabel(_PROJNAME);
    } else {
        label03->setText(translate(_NEWPROJECT));
        setNameLabel(_NEWPROJNAME);
    }
}

void NewProjTab::projectInfoSelected()
{
    QString temp = comboProjName->currentText();

    editedName = temp;

    mainWindow->currentProject = temp;

    QString fileName = mainWindow->currentWorkDir + "/" + temp;
    const bool exists = !projectProfile(fileName).isEmpty();

    if (exists == false) {
        label03->setText(translate(_NEWPROJECT));

    } else {
        label03->setText(translate(_TYPENEWPROJ));
    }

    changeProjname(fileName);
}

void NewProjTab::changeProjname(const QString &stl)      //kompletter name
{
    bool found = false;
    QString tempName;
    //

    if (stl.length() == 0 || stl.length() > HTS_URLMAXSIZE) {
        label03->setText(translate(_TYPENEWPROJ));
        setNameLabel(_PROJNAME);
    } else {
        tempName = projectProfile(stl);
        found = !tempName.isEmpty() && QFileInfo(tempName).size() > 0;

        if (found == false) {
            label03->setText(translate(_NEWPROJECT));
            setNameLabel(_NEWPROJNAME);
        } else {
            // Only shown, as in WinHTTrack: Next applies the profile, so loaded options survive a selection.
            comboProjCat->setCurrentText(HTTraQt::profileValue(stl, "Category"));
            label03->setText(HTTraQt::profileValue(stl, "CurrentUrl"));
            setNameLabel(_PROJNAME);
        }

    }

    rebuildDirList();
}




