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
#include <QGuiApplication>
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
    std::optional<ProjectRef> project = projectFromPath(path);

    if (!project || (!QFileInfo::exists(project->whtt()) && !isProjectDir(*project))) {
        MessageBox::exec(parent, QStringLiteral(PROGRAM_NAME), cTranslator::translate(_FILENOTFOUND) + "\n" + QDir::toNativeSeparators(path), QMessageBox::Warning);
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
        if (sameFolder(project->dir(), held)) {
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
        if (!url.isLocalFile() || isNetworkFile(url)) {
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


namespace
{
// A large mirror takes a while to delete.
struct WaitCursor {
    WaitCursor()
    {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    }
    ~WaitCursor()
    {
        QGuiApplication::restoreOverrideCursor();
    }
};
}


void HTTraQt::deleteProject()
{
    const QString title = cTranslator::withoutEllipsis(QString(translate(_DELPROJ)).remove('&'));
    QFileDialog dialog(this, title, currentWorkDir, projectFilter());
    dialog.setFileMode(QFileDialog::ExistingFiles);
    dialog.setSupportedSchemes({QStringLiteral("file")});
    dialog.setLabelText(QFileDialog::Accept, title);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QStringList paths = dialog.selectedFiles();

    if (paths.size() == 1) {
        deleteProjectPath(paths.first());
    } else if (!paths.isEmpty()) {
        deleteProjectPaths(paths);
    }
}


bool HTTraQt::projectInUse(const ProjectRef &project) const
{
    // This window's project counts from page 2 on, before its mirror is marked.
    return (currentTab >= 2 && folderHolds(project.dir(), currentProjectDir())) || mirrorRunsIn(project.dir());
}


bool HTTraQt::deleteRefused(const ProjectRef &project) const
{
    const QFileInfo whtt(project.whtt());
    const bool takes = deleteTakesFolder(project);
    // A .whtt that is a folder is not a project file, and with no folder and no .whtt nothing would go.
    return projectInUse(project) || (takes && protectedFolder(project.dir(), currentWorkDir)) || (whtt.isDir() && !whtt.isSymLink())
           || (!takes && !whtt.exists() && !whtt.isSymLink());
}


bool HTTraQt::deleteStillAllowed(const ProjectRef &project, bool takes) const
{
    return deleteTakesFolder(project) == takes && !deleteRefused(project);
}


void HTTraQt::projectDeleted(bool wasOpen)
{
    // Next on the project page, or a save, would make the deleted open project's hts-cache again.
    if (wasOpen) {
        currentProject.clear();
        newProjTab()->clearEntry();
    }
}


void HTTraQt::rebuildTopIndexes(QStringList bases)
{
    bases.removeDuplicates();

    // The rebuild overwrites index.html, so it runs only where HTTrack wrote it.
    for (const QString &base : bases) {
        if (isHttrackTopIndex(base)) {
            buildTopIndex(base);
        }
    }
}


void HTTraQt::deleteProjectPath(const QString &path)
{
    const std::optional<ProjectRef> project = findProjectOrWarn(this, path);

    if (!project) {
        return;
    }

    if (deleteRefused(*project)) {
        // _DELETE_OPEN carries its own %1.
        const QString text = projectInUse(*project) ? QString(translate(_DELETE_OPEN)) : translate(_DELETEERR) + "\n%1";
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), text.arg(QDir::toNativeSeparators(project->dir())), QMessageBox::Warning);
        return;
    }

    const bool takes = deleteTakesFolder(*project);
    const bool wasOpen = sameFolder(project->dir(), currentProjectDir());
    const QString shown = QDir::toNativeSeparators(takes ? project->dir() : project->whtt());
    const QString error = translate(_DELETEERR) + "\n";

    if (!MessageBox::confirm(this, QStringLiteral(PROGRAM_NAME), translate(_TRASHCONF) + "\n" + shown, translate(_TRASH))) {
        return;
    }

    // The folder can change while the question is open.
    if (!deleteStillAllowed(*project, takes)) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), error + shown, QMessageBox::Warning);
        return;
    }

    // Before the move, so the login's cookies never wait in the trash.
    forgetProjectLogin(project->dir());
    bool taken = [&] {
        WaitCursor wait;
        return trashProject(*project);
    }();

    if (!taken && MessageBox::confirm(this, QStringLiteral(PROGRAM_NAME), translate(_DELETE_FOREVER) + "\n" + shown, translate(_DELETE))) {
        QString failed = shown;
        const bool allowed = deleteStillAllowed(*project, takes);
        if (allowed) {
            WaitCursor wait;
            taken = projectRemover(*project, &failed);
        }

        if (!taken) {
#ifdef Q_OS_WIN
            const int partial = _DELETE_PARTIAL;
#else
            const int partial = _DELETE_PARTIAL_RIGHTS; // an open file does not block a delete here
#endif
            const QString text = allowed ? QString(translate(partial)).arg(QDir::toNativeSeparators(failed)) : error + shown;
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), text, QMessageBox::Warning);
        }
    }

    if (taken) {
        projectDeleted(wasOpen);
        rebuildTopIndexes({project->baseDir});
    }

    rebuildRecentMenu();

    if (currentTab == 1) {
        activatePage(1);
    }
}


void HTTraQt::deleteProjectPaths(const QStringList &paths)
{
    struct Asked {
        ProjectRef project;
        QString shown;
        bool takes;
        bool wasOpen;
    };
    QList<Asked> asked;
    QStringList askedShown;
    QStringList failed;

    for (const QString &path : paths) {
        const std::optional<ProjectRef> project = projectFromPath(path);

        if (!project || deleteRefused(*project)) {
            failed << QDir::toNativeSeparators(path);
            continue;
        }

        const bool takes = deleteTakesFolder(*project);
        asked << Asked{*project, QDir::toNativeSeparators(takes ? project->dir() : project->whtt()), takes,
                       sameFolder(project->dir(), currentProjectDir())};
        askedShown << asked.last().shown;
    }

    if (!asked.isEmpty() && !MessageBox::confirmWords(this, QStringLiteral(PROGRAM_NAME), translate(_TRASH_MANY), askedShown.join('\n'), translate(_TRASH))) {
        return;
    }

    QList<Asked> noTrash;
    QStringList noTrashShown;
    QStringList bases;

    {
        WaitCursor wait;

        for (const Asked &a : asked) {
            if (!deleteStillAllowed(a.project, a.takes)) {
                failed << a.shown;
                continue;
            }

            forgetProjectLogin(a.project.dir());

            if (trashProject(a.project)) {
                projectDeleted(a.wasOpen);
                bases << a.project.baseDir;
            } else {
                noTrash << a;
                noTrashShown << a.shown;
            }
        }
    }

    if (!noTrash.isEmpty()
        && MessageBox::confirmWords(this, QStringLiteral(PROGRAM_NAME), translate(_DELETE_FOREVER_MANY), noTrashShown.join('\n'), translate(_DELETE))) {
        WaitCursor wait;

        for (const Asked &a : noTrash) {
            QString failedPath;

            if (deleteStillAllowed(a.project, a.takes) && projectRemover(a.project, &failedPath)) {
                projectDeleted(a.wasOpen);
                bases << a.project.baseDir;
            } else {
                failed << a.shown;
            }
        }
    }

    rebuildTopIndexes(bases);

    if (!failed.isEmpty()) {
        MessageBox::execWords(this, QStringLiteral(PROGRAM_NAME), translate(_NOT_DELETED) + "\n%1", failed.join('\n'));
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
    snapshotWizardInput();
    wizardSnapshotDue = true;
}


bool HTTraQt::WizardInput::operator==(const WizardInput &o) const
{
    return urls == o.urls && urlList == o.urlList && action == o.action && options == o.options;
}


HTTraQt::WizardInput HTTraQt::wizardInput() const
{
    WizardInput input;
    // Leaving the page drops blank lines, which loses nothing.
    QStringList urls = optionsTab()->textEdit->toPlainText().split('\n');
    urls.removeAll(QString());
    input.urls = urls.join('\n');
    input.urlList = optionsTab()->label1286->text();
    input.action = optionsTab()->comboAction->currentIndex();
    input.options = prOptions;

    for (const char *key : {"CurrentUrl", "CurrentURLList", "CurrentAction"}) {
        input.options.remove(key);
    }

    return input;
}


void HTTraQt::snapshotWizardInput()
{
    wizardSnapshot = wizardInput();
}


bool HTTraQt::inWizard() const
{
    return currentTab >= 1 && currentTab <= 3;
}


bool HTTraQt::projectNameIsNew() const
{
    const QString base = newProjTab()->editBasePath->text();
    const QString name = usableProjectName(base, newProjTab()->comboProjName->currentText());
    const QString dir = base + "/" + name;
    // Next creates an empty hts-cache, so a cache folder alone does not make a project.
    return !name.isEmpty() && projectProfile(dir).isEmpty() && !hasMirrorCache(dir);
}


bool HTTraQt::urlsOrOptionsChanged() const
{
    return !(wizardInput() == wizardSnapshot);
}


bool HTTraQt::wizardInputChanged() const
{
    return inWizard() && (projectNameIsNew() || urlsOrOptionsChanged());
}


bool HTTraQt::discardWizardInput()
{
    return !wizardInputChanged()
           || MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_DISCARD_CHANGES), QMessageBox::Question, QMessageBox::No,
                               translate(_DISCARD)) == QMessageBox::Yes;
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
        QAction *act = recentMenu->addAction(QString("&%1 %2").arg(i + 1).arg(QDir::toNativeSeparators(recent.at(i)).replace('&', "&&")));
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


// Does a browser or viewer only display @p info? A link may name another file than its target.
static bool opensWithoutAsking(const QFileInfo &info)
{
    static const QStringList harmless = {"html", "htm", "xhtml", "css", "txt", "gif", "png", "jpg", "jpeg", "webp", "svg", "ico", "bmp", "avif"};
    return !info.isSymLink() && harmless.contains(info.suffix(), Qt::CaseInsensitive);
}


void HTTraQt::openTreeItem(const QModelIndex &index)
{
    // fileInfo() can return "//tmp/x", which makes the URL file://tmp/x with "tmp" as the host.
    const QFileInfo info(dModel.filePath(index));

    if (!info.isFile()) {
        return;
    }

    const QString shown = QChar(0x2068) + info.fileName() + QChar(0x2069); // isolated, so a right-to-left mark cannot fake the extension

    if (info.suffix().compare("whtt", Qt::CaseInsensitive) == 0) {
        openProjectPath(info.filePath());
    } else if (opensWithoutAsking(info)
               || MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_OPENFILEQ).arg(shown), QMessageBox::Question,
                                   QMessageBox::No, translate(_OPEN)) == QMessageBox::Yes) {
        openInBrowser(QUrl::fromLocalFile(info.filePath()));
    }
}


void HTTraQt::buildTopIndex(const QString &baseDir)
{
    httrackp *opt = hts_create_opt();
    hts_log_off(opt);
    hts_buildtopindex(opt, QFile::encodeName(baseDir).constData(), "");
    hts_free_opt(opt);
}
