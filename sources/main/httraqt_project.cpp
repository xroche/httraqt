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

#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMimeData>
#include <QSettings>
#include "includes/httraqt.h"
#include "includes/NewProjTab.h"
#include "includes/usersettings.h"
#include "includes/resourcedirs.h"
#include "includes/translator.h"
#include "includes/projectfiles.h"
#include "includes/OptionsTab.h"
#include "includes/ConfirmTab.h"


QString HTTraQt::heldProjectDir() const
{
    return projectChosen ? currentProjectDir() : typedProjectDir;
}


void HTTraQt::newProject()
{
    // As in WinHTTrack, a window where no project name was chosen yet is reused.
    if (heldProjectDir().isEmpty()) {
        newProjTab()->clearEntry();
        activatePage(0);
        return;
    }

    windowStarter({});
}


static QString projectFilter()
{
    return "HTTrack project (*.whtt winprofile.ini linprofile.ini)";
}


/// Returns the project @p path names, or shows "File not found!" and returns nothing.
static std::optional<ProjectRef> findProjectOrWarn(QWidget *parent, const QString &path)
{
    const std::optional<ProjectRef> project = projectFromPath(path);

    if (!project || (!QFileInfo::exists(project->whtt()) && !isProjectDir(*project))) {
        MessageBox::exec(parent, cTranslator::translate(_ERR), cTranslator::translate(_FILENOTFOUND) + "\n" + QDir::toNativeSeparators(path), QMessageBox::Warning);
        return std::nullopt;
    }

    return project;
}


void HTTraQt::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, QString(translate(_OPENPROJ)).remove('&').section('\t', 0, 0),
                         currentWorkDir, projectFilter());

    if (!path.isEmpty()) {
        openProjectPath(path);
    }
}


bool HTTraQt::openProjectPath(const QString &path)
{
    const std::optional<ProjectRef> project = findProjectOrWarn(this, path);

    if (!project) {
        return false;
    }

    // A window that holds a project opens another one in a new window.
    const QString held = heldProjectDir();

    if (!held.isEmpty()) {
        if (QDir::cleanPath(project->dir()) == QDir::cleanPath(held)) {
            return true;
        }

        return windowStarter(QStringList(path));
    }

    newProjTab()->showProject(*project);
    addToRecent(project->whtt());
    activatePage(1);
    activatePage(2);
    return true;
}


bool HTTraQt::takesProjectDrop(const QDropEvent *event) const
{
    const QList<QUrl> urls = event->mimeData()->urls();

    if (urls.isEmpty()) {
        return false;
    }

    // WinHTTrack's main frame takes files only.
    for (const QUrl &url : urls) {
        if (!url.isLocalFile()) {
            return false;
        }
    }

    // The project, URL and progress pages have their own drop target in WinHTTrack.
    if (currentTab != 1 && currentTab != 2 && currentTab != 4) {
        return true;
    }

    const QWidget *page = widgets[currentTab];
    return !page->rect().contains(page->mapFrom(this, event->position().toPoint()));
}


void HTTraQt::dragEnterEvent(QDragEnterEvent *event)
{
    dragMoveEvent(event);
}


void HTTraQt::dragMoveEvent(QDragMoveEvent *event)
{
    if (takesProjectDrop(event)) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}


void HTTraQt::dropEvent(QDropEvent *event)
{
    if (!takesProjectDrop(event)) {
        return;
    }

    QStringList paths;

    for (const QUrl &url : event->mimeData()->urls()) {
        paths << url.toLocalFile();
    }

    event->acceptProposedAction();
    activateWindow();

    // Open after the drop returns, so an error box does not block the drag source.
    QTimer::singleShot(0, this, [this, paths]() {
        for (const QString &path : paths) {
            openProjectPath(path);
        }
    });
}


void HTTraQt::deleteProject()
{
    const QStringList paths = QFileDialog::getOpenFileNames(this, QString(translate(_DELPROJ)).remove('&'), currentWorkDir, projectFilter());

    if (paths.size() == 1) {
        deleteProjectPath(paths.first());
    } else if (!paths.isEmpty()) {
        deleteProjectPaths(paths);
    }
}


bool HTTraQt::projectInUse(const ProjectRef &project)
{
    return currentTab >= 2 && sameFolder(project.dir(), currentProjectDir());
}


bool HTTraQt::deleteRefused(const ProjectRef &project)
{
    return projectInUse(project) || (deleteTakesFolder(project) && protectedFolder(project.dir(), currentWorkDir));
}


void HTTraQt::forgetDeletedProject(const ProjectRef &project)
{
    // Next on the project page, or a save, would make the deleted open project's hts-cache again.
    if (sameFolder(project.dir(), currentProjectDir())) {
        currentProject.clear();
        newProjTab()->clearEntry();
    }
}


void HTTraQt::deleteProjectPath(const QString &path)
{
    const std::optional<ProjectRef> project = findProjectOrWarn(this, path);

    if (!project) {
        return;
    }

    if (deleteRefused(*project)) {
        const QString text = projectInUse(*project) ? QString(translate(_DELETE_OPEN)) : translate(_DELETEERR) + "\n%1";
        MessageBox::exec(this, translate(_ERR), text.arg(QDir::toNativeSeparators(project->dir())), QMessageBox::Warning);
        return;
    }

    const QString shown = QDir::toNativeSeparators(deleteTakesFolder(*project) ? project->dir() : project->whtt());

    if (!MessageBox::confirm(this, translate(_QUEST), translate(_TRASHCONF) + "\n" + shown, translate(_TRASH))) {
        return;
    }

    // A new project at the same path must not find this one's login, and its cookies must not wait in the trash.
    forgetProjectLogin(project->dir());
    QString failed;

    if (trashProject(*project)) {
        forgetDeletedProject(*project);
    } else if (MessageBox::confirm(this, translate(_QUEST), translate(_DELETE_FOREVER) + "\n" + shown, translate(_DELETE))) {
        if (removeProject(*project, &failed)) {
            forgetDeletedProject(*project);
        } else {
            MessageBox::exec(this, translate(_ERR), translate(_DELETEERR) + "\n" + QDir::toNativeSeparators(failed), QMessageBox::Warning);
        }
    }

    // The base folder's index.html must not list the project any more.
    buildTopIndex(project->baseDir);

    rebuildRecentMenu();

    if (currentTab == 1) {
        activatePage(1);
    }
}


void HTTraQt::deleteProjectPaths(const QStringList &paths)
{
    QList<ProjectRef> projects;
    QStringList shown;
    QStringList failed;

    for (const QString &path : paths) {
        const std::optional<ProjectRef> project = projectFromPath(path);

        if (!project || (!QFileInfo::exists(project->whtt()) && !isProjectDir(*project)) || deleteRefused(*project)) {
            failed << QDir::toNativeSeparators(path);
        } else {
            projects << *project;
            shown << QDir::toNativeSeparators(deleteTakesFolder(*project) ? project->dir() : project->whtt());
        }
    }

    if (!projects.isEmpty() && !MessageBox::confirmWords(this, translate(_QUEST), translate(_TRASH_MANY), shown.join('\n'), translate(_TRASH))) {
        return;
    }

    QList<int> noTrash;

    for (int i = 0; i < projects.size(); i++) {
        forgetProjectLogin(projects[i].dir());

        if (trashProject(projects[i])) {
            forgetDeletedProject(projects[i]);
        } else {
            noTrash << i;
        }
    }

    QStringList noTrashShown;

    for (int i : noTrash) {
        noTrashShown << shown[i];
    }

    if (!noTrash.isEmpty()
        && MessageBox::confirmWords(this, translate(_QUEST), translate(_DELETE_FOREVER_MANY), noTrashShown.join('\n'), translate(_DELETE))) {
        for (int i : noTrash) {
            QString file;

            if (removeProject(projects[i], &file)) {
                forgetDeletedProject(projects[i]);
            } else {
                failed << shown[i];
            }
        }
    }

    QStringList bases;

    for (const ProjectRef &p : projects) {
        if (!bases.contains(p.baseDir)) {
            bases << p.baseDir;
            buildTopIndex(p.baseDir);
        }
    }

    if (!failed.isEmpty()) {
        MessageBox::execWords(this, translate(_ERR), translate(_NOT_DELETED) + "\n%1", failed.join('\n'));
    }

    rebuildRecentMenu();

    if (currentTab == 1) {
        activatePage(1);
    }
}


QString HTTraQt::endLine(int textId)
{
    return translate(textId).section('\n', 0, 0);
}


void HTTraQt::showEndTitle(MirrorEnd end)
{
    showTitle(endLine(mirrorEndTitleId(end)));
}


void HTTraQt::showTitle(const QString &text)
{
    const QString project = projectChosen ? currentProject + ".whtt" : translate(_NEWPROJECT);
    setWindowTitle(text + " - [" + project + "]");
}


void HTTraQt::showProjectTitle()
{
    showTitle(PROGRAM_TITLE);
}


void HTTraQt::restartWizard()
{
    newProjTab()->clearEntry();
    optionsTab()->comboAction->setCurrentIndex(0);
    confirmTab()->radioStart->setChecked(true);
    confirmTab()->clearSchedule();

    wizardRestarted = true;
    projectChosen = false;
    typedProjectDir.clear();
    wizardOptionsDir.clear();
    actionProject.clear();
    optionsFromProject = urlPageFromProject = false;
    initOptions();
    readSettings(true);

    activatePage(0);
    showProjectTitle();
}


void HTTraQt::rememberProject()
{
    const ProjectRef project{currentWorkDir, currentProject};

    if (!writeProjectFile(project)) {
        qWarning() << "cannot write" << project.whtt();
        return;
    }

    addToRecent(project.whtt());
}


void HTTraQt::addToRecent(const QString &whtt)
{
    QSettings s = userSettings();
    s.setValue("RecentProjects", addRecentProject(s.value("RecentProjects").toStringList(), QDir::cleanPath(whtt), 4));
    rebuildRecentMenu();
}


void HTTraQt::rebuildRecentMenu()
{
    QSettings s = userSettings();
    QStringList recent;

    for (const QString &whtt : s.value("RecentProjects").toStringList()) {
        if (QFileInfo::exists(whtt)) {
            recent << whtt;
        }
    }

    if (s.contains("RecentProjects")) {
        s.setValue("RecentProjects", recent);
    }

    recentMenu->clear();

    for (int i = 0; i < recent.size(); i++) {
        QAction *act = recentMenu->addAction(QString("&%1 %2").arg(i + 1).arg(QDir::toNativeSeparators(recent.at(i))));
        act->setData(recent.at(i));
    }

    recentMenu->setEnabled(!recent.isEmpty());
    setMenuRoles();
}


void HTTraQt::openRecent(QAction *act)
{
    openProjectPath(act->data().toString());
}


void HTTraQt::browseSites()
{
    // WinHTTrack shows the base path's index, not the open project's.
    const QString base = currentTab == 1 ? newProjTab()->editBasePath->text() : currentWorkDir;
    const QString top = browseIndex(base);
    openInBrowser(QUrl::fromLocalFile(top.isEmpty() ? base : top));
}


void HTTraQt::openTreeItem(const QModelIndex &index)
{
    // fileInfo() can return "//tmp/x", which makes the URL file://tmp/x with "tmp" as the host.
    const QFileInfo info(dModel.filePath(index));

    if (!info.isFile()) {
        return;
    }

    if (info.suffix().compare("whtt", Qt::CaseInsensitive) == 0) {
        openProjectPath(info.filePath());
    } else {
        openInBrowser(QUrl::fromLocalFile(info.filePath()));
    }
}


void HTTraQt::buildTopIndex(const QString &baseDir)
{
    httrackp *opt = hts_create_opt();
    hts_log_off(opt);
    hts_buildtopindex(opt, QFile::encodeName(baseDir.isEmpty() ? currentWorkDir : baseDir).constData(), "");
    hts_free_opt(opt);
}
