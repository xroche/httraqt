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
#include <QFileDialog>
#include <QFileInfo>
#include <QPoint>
#include <QSettings>
#include <QTimer>
#include <memory>
#include "includes/httraqt.h"
#include "includes/NewProjTab.h"
#include "includes/resourcedirs.h"
#include "includes/httraqt_internal.h"
#include "includes/options.h"
#include "includes/translator.h"
#include "includes/usersettings.h"
#include "includes/wini.h"
#include "includes/projectfiles.h"
#include "includes/OptionsTab.h"
#include "../options/includes/OptionsDialog.h"


const QSettings::Format WIniFormat = QSettings:: registerFormat ("ini", readWIniFile, writeWIniFile);


QString HTTraQt::profileValue(const QString &dir, const QString &key)
{
    QString value = QSettings(projectProfile(dir), WIniFormat).value(key).toString();
    profile_decode(value);
    value.replace("\r\n", "\n"); // as loadOptions() does
    return value;
}


void HTTraQt::loadDefaultOptions()
{
    int ans = MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LOADDEFAULT), QMessageBox::Question, QMessageBox::No,
                               translate(_LOAD_VERB));

    if (ans == QMessageBox::Yes) {
        readSettings(true);
        optionsFromProject = false;
    }
}


void HTTraQt::saveDefaultOptions()
{
    int ans = MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_SAVEDEFAULT), QMessageBox::Question, QMessageBox::No,
                               translate(_SAVE_VERB));

    if (ans == QMessageBox::Yes) {
        writeSettings(true); // global options
    }
}


void HTTraQt::resetToDefault()
{
    int ans = MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_RESETDEFAULT), QMessageBox::Question, QMessageBox::No,
                               translate(_RESET_VERB));

    if (ans == QMessageBox::Yes) {
        initOptions();
        optionsFromProject = false;
        // As in WinHTTrack, the reset becomes the saved defaults, but the base folder and language stay.
        QSettings s = userSettings();
        saveOptions(&s, true);
    }
}



void HTTraQt::loadOptionsFromFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, translate(_OPENFILE),
                       currentWorkDir, "HTTrack settings (*.opt winprofile.ini linprofile.ini);;All files (*)");

    if (fileName.length() == 0) {
        return;
    }

    // As in WinHTTrack, a project's own options file also selects that project, but only before one is chosen.
    const std::optional<ProjectRef> project = projectOfProfile(fileName);

    if (project && currentTab < 2) {
        newProjTab()->showProject(*project);
    }

    QSettings s(fileName, WIniFormat);

    loadOptions(&s);
    optionsFromProject = false; // the user chose these
}


void HTTraQt::saveOptionsAs()
{
    QFileDialog dialog(this, translate(_SAVEFILE), currentWorkDir, "HTTrack settings (*.opt);;All files (*)");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.selectFile(currentProject.isEmpty() ? QString("settings.opt") : currentProject + ".opt");

    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) {
        return;
    }

    saveOptionsTo(dialog.selectedFiles().first());
}


bool HTTraQt::saveOptionsTo(const QString &fileName)
{
    if (!prepareSettingsFile(fileName)) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(fileName)), QMessageBox::Warning);
        return false;
    }

    QSettings s(fileName, WIniFormat);
    saveOptions(&s, false);
    s.sync();

    if (s.status() != QSettings::NoError) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(fileName)), QMessageBox::Warning);
        return false;
    }

    return true;
}


void HTTraQt::getOptions()
{
    if (currentProjectDir() == wizardOptionsDir) {
        return;
    }

    wizardOptionsDir = currentProjectDir();
    currentOptionsFile = projectProfile(currentProjectDir());

    // As in WinHTTrack, a new name after a loaded project starts from the defaults and an empty URL page.
    if (currentOptionsFile.isEmpty() && urlPageFromProject) {
        if (optionsFromProject) {
            readSettings(true);
        }

        SetProfile("CurrentUrl", QString());
        SetProfile("CurrentURLList", QString());
        SetProfile("CurrentAction", 0);
        optionsFromProject = urlPageFromProject = false;
        wizardSnapshotDue = true;
    }

    if (currentOptionsFile.length() > 0) {
        readSettings(false); // project
        optionsFromProject = urlPageFromProject = true;
        wizardSnapshotDue = true;
    }
}


void HTTraQt::writeGUISettings()
{
    QSettings s = userSettings();
    s.setValue("geometry", saveGeometry());
    s.setValue("treeSplitter", splitter_2->saveState());
    s.setValue("WorkDir", currentWorkDir);
    s.setValue("LANGUAGE", currentLang);
    int i = 0;

    for (QStringList::Iterator iDir = lastDirs.begin(); iDir != lastDirs.end(); iDir++, i++) {
        if (i > 8) { // max last dirs
            break;
        }

        s.setValue("LASDIR" + QString::number(i), (*iDir));
    }

    s.sync();
}


bool HTTraQt::writeSettings(bool global)
{
    if (global) {
        QSettings s = userSettings();
        s.setValue("WorkDir", currentWorkDir);
        s.setValue("LANGUAGE", currentLang);
        saveOptions(&s, true);
        return true;
    }

    if (currentProject.isEmpty()) {
        return true;
    }

    QDir().mkpath(currentProjectDir() + "/hts-cache");
    return saveOptionsTo(currentProjectDir() + "/hts-cache/winprofile.ini");
}

void HTTraQt::readGUISettings()
{
#if !defined(Q_OS_WIN) && !defined(Q_OS_DARWIN)
    // It may hold the proxy password. Windows keeps it in the registry, and macOS makes it owner-only.
    const QString conf = userSettings().fileName();
    QDir().mkpath(QFileInfo(conf).absolutePath());
    prepareSettingsFile(conf);
#endif
    // The import may copy the proxy password, so it runs once the file is owner-only.
    importLegacySettings();
    QSettings s = userSettings();
    bool restored = false;

    if (s.contains("geometry")) {
        // Qt refuses a geometry saved on a screen of another width.
        restored = restoreGeometry(s.value("geometry").toByteArray());
    } else if (s.contains("size")) { // saved by older versions
        resize(s.value("size").toSize());
        move(s.value("pos", QPoint(200, 200)).toPoint());
        restored = true;
    }

    if (!restored) {
        // Like WinHTTrack, the first run opens maximized, and un-maximizing still gives a usable size.
        resize(840, 640);
        setWindowState(windowState() | Qt::WindowMaximized);
    }

    // A collapsed page would stay hidden on every start.
    splitter_2->setCollapsible(1, false);
    splitter_2->restoreState(s.value("treeSplitter").toByteArray());
    QTimer::singleShot(0, this, &HTTraQt::updateDirViewFocus); // once the splitter is laid out, a saved closed tree takes no focus
    currentLang = s.value("LANGUAGE").toString();
    endNoticeAct->setChecked(s.value("EndNotice", false).toBool()); // off by default, because WinHTTrack binds no sound
    for (int i = 0; i < 8; i++) {
        QString d = s.value("LASDIR" + QString::number(i)).toString();
        QDir dr;

        if (d.length() == 0) {
            break;
        }

        if (dr.exists(d) == true) {
            lastDirs << d;
        }
    }

    helpDirs = helpRoots(currentAppDir);
}


void HTTraQt::readSettings(bool global)
{
    std::unique_ptr<QSettings> s;
    QString fname;

    QString text;

    if (global == true) {
        // Only the first load picks the base folder, so loading defaults keeps the open project's.
        if (currentWorkDir.isEmpty()) {
            QSettings g = userSettings();
            currentWorkDir = g.value(QString("WorkDir")).toString();

            if (currentWorkDir.isEmpty()) {
                currentWorkDir = defaultWorkDir();
            }
        }
    } else {
        fname = projectProfile(currentProjectDir());
    }

    if (fname.length() == 0) { // file not found, global settings
        s.reset(new QSettings(userSettings()));
    } else {
        // A profile saved by an older version may still be readable by others.
        makePrivateFile(fname);
        s.reset(new QSettings(fname, WIniFormat));
    }

    currentOptionsFile = fname;

    loadOptions(s.get());

    if (fname.isEmpty()) {
        SetProfile("CurrentAction", 0); // older versions saved it in the defaults
    }
}


void HTTraQt::getMainOptionsFromGUI()
{
    QString str;
    QStringList sList;

    str = optionsTab()->textEdit->toPlainText();
    SetProfile("CurrentUrl", str);

    //end of combobox
    str = optionsTab()->urlListFile();
    SetProfile("CurrentURLList", str);
}


void HTTraQt::gOptions(bool dialog)
{
    if (!engine.running()) {
        return;
    }

    // The tray can ask again, and the end of the mirror closes only one dialog.
    if (dialog && optionsWindow) {
        optionsWindow->raise();
        optionsWindow->activateWindow();
        return;
    }

    OptionsDialog *oDia = nullptr;
    QString rulesBefore, rules;
    GetProfile("WildCardFilters", rulesBefore);
    bool accepted = true;

    if (dialog == true) {
        oDia = new OptionsDialog(this);
        optionsWindow = oDia;
        accepted = oDia->exec() == QDialog::Accepted;
    }

    if (engine.opt() != nullptr && accepted) {
        const LiveReport live = applyLiveOptions(engine.opt());
        GetProfile("WildCardFilters", rules);
        const bool rulesSent = sendChangedRules(engine.opt(), rulesBefore, rules);
        QStringList report;

        // only words this edit added, because the launch already named the others
        const QStringList dropped = rulesSent ? newDroppedScanWords(rulesBefore, rules) : QStringList();

        if (!dropped.isEmpty()) {
            report << translate(_RULES_DROPPED) + "\n    " + dropped.join("\n    ");
        }

        if (!live.refused.isEmpty()) {
            report << translate(_LIVE_REFUSED) + "\n    " + live.refused.join("\n    ");
        }

        if (!live.lowered.isEmpty()) {
            report << translate(_LIVE_LOWERED) + "\n    " + live.lowered.join("\n    ") + "\n"
                   + translate(_LIVE_CAPS).arg(engine.opt()->maxsoc).arg(engine.opt()->maxrate).arg(engine.opt()->maxconn);
        }

        // The options can be freed from here on, because the mirror may end while a box is open.
        if (!rulesSent) {
            SetProfile("WildCardFilters", rulesBefore); // the profile must not show rules the mirror lacks
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LIVE_RULES_BAD), QMessageBox::Warning);
        }

        if (!report.isEmpty()) {
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), report.join("\n\n"), QMessageBox::Warning);
        }
    }

    if (dialog == true) {
        delete oDia;
        writeSettings(false);
    }
}


void HTTraQt::setOptions()
{
    gOptions(false); // without dialog
}


void HTTraQt::modifyOptions()
{
    gOptions(true);
}


void HTTraQt::setMainOptionsToGUI()
{
    QString str;

    readSettings(true);
    GetProfile("CurrentUrl", str);
    str.replace(" ", "\n");

    optionsTab()->textEdit->setPlainText(str);

    GetProfile("CurrentURLList", str);
    optionsTab()->label1286->setText(str);
}
