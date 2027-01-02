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

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QChar>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QPair>
#include <QSettings>
#include "includes/httraqt.h"
#include "includes/usersettings.h"
#include "includes/NewProjTab.h"
#include "includes/buttonPanel.h"
#include "includes/translator.h"
#include "includes/mnemonic.h"
#include "includes/resourcedirs.h"
#include "includes/qtcatalog.h"
#include "includes/StartTab.h"
#include "includes/OptionsTab.h"
#include "includes/ConfirmTab.h"
#include "includes/ProgressTab.h"
#include "includes/FinalTab.h"


bool HTTraQt::readLangDir()
{
    catalogs = listCatalogs(langRoots(currentAppDir));

    const int at = pickCatalog(catalogs, currentLang, QLocale::system());

    // Without catalogs a saved choice is kept, so it comes back once they are installed.
    if (at >= 0) {
        currentLang = catalogs[at].fileBase;
    } else if (!catalogs.isEmpty() || currentLang.isEmpty()) {
        currentLang = "English";
    }

    langMenu = menuPreferences->addMenu(translate(_LANGUAGE));
    langGroup = new QActionGroup(this);

    if (catalogs.isEmpty()) {
        QAction *english = new QAction("English", langPrefAct);
        english->setCheckable(true);
        english->setChecked(true);
        english->setData(QString("English"));
        langGroup->addAction(english);
        langMenu->addAction(english);
        actLangSelect.push_back(english);
    }

    for (const LangCatalog &c : catalogs) {
        QAction *tmpAction = new QAction(c.name, langPrefAct);
        tmpAction->setCheckable(true);
        tmpAction->setData(c.fileBase);
        tmpAction->setChecked(c.fileBase == currentLang);
        langGroup->addAction(tmpAction);
        langMenu->addAction(tmpAction);
        actLangSelect.push_back(tmpAction);
    }

    connect(langGroup, &QActionGroup::triggered, this, &HTTraQt::setLang);

    macPrefsAct = new QAction(this);
    // Ctrl is Cmd on macOS, and QKeySequence::Preferences has no key on the offscreen platform.
    macPrefsAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    connect(macPrefsAct, &QAction::triggered, this, &HTTraQt::chooseLanguage);
#ifdef Q_OS_MACOS
    menuPreferences->addAction(macPrefsAct);
#endif

    return !catalogs.isEmpty();
}


void HTTraQt::setLang(QAction* mnu)
{
    mnu = langGroup->checkedAction();
    currentLang = mnu->data().toString();

    // As at startup, a catalog that fails to load leaves English. With no catalog at all, English is built in.
    const bool failed = !getLangTable() && findCatalog(catalogs, currentLang) >= 0;

    if (failed) {
        currentLang = "English";

        for (QAction *act : actLangSelect) {
            if (act->data().toString() == currentLang) {
                act->setChecked(true);
            }
        }
    }

    setLangGUI();

    if (failed) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LANGFILE_FAILED), QMessageBox::Warning);
    }
}


// Triggers the language menu's entry at @p index, unless it is already checked.
static void pickLanguage(QActionGroup *group, int index)
{
    QAction *act = group->actions().value(index);

    if (act != nullptr && !act->isChecked()) {
        act->trigger();
    }
}


void HTTraQt::chooseLanguage()
{
    const QList<QAction *> acts = langGroup->actions();
    const int current = int(acts.indexOf(langGroup->checkedAction()));

    // Cmd+, reaches the macOS app menu even under a modal dialog, this list included.
    if (QApplication::activeModalWidget() != nullptr || current < 0) {
        return;
    }

    QStringList names;

    for (const QAction *act : acts) {
        names << act->text();
    }

    QInputDialog dialog(this);
    dialog.setWindowTitle(cTranslator::withoutEllipsis(translate(_LANGPREF)));
    dialog.setLabelText(translate(_LANGUAGE));
    dialog.setComboBoxItems(names);
    dialog.setComboBoxEditable(false);
    // Two catalogs may share a name, so the choice is read by index.
    QComboBox *box = dialog.findChild<QComboBox *>();

    if (box == nullptr) {
        return;
    }

    box->setCurrentIndex(current);

    if (dialog.exec() == QDialog::Accepted) {
        pickLanguage(langGroup, box->currentIndex());
    }
}


void HTTraQt::offerLanguage()
{
    // Any stored language, chosen or kept, means the question was asked.
    if (userSettings().contains("LANGUAGE") || langGroup->actions().size() < 2) {
        return;
    }

    QDialog dialog(this);
    dialog.setObjectName("firstRunLanguage");
    dialog.setWindowTitle(cTranslator::withoutEllipsis(translate(_LANGPREF)));

    QComboBox *box = new QComboBox(&dialog);

    for (const QAction *act : langGroup->actions()) {
        box->addItem(act->text(), act->data());
    }

    box->setCurrentIndex(int(langGroup->actions().indexOf(langGroup->checkedAction())));

    QLabel *label = new QLabel(translate(_LANGUAGE), &dialog);
    label->setBuddy(box);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(translate(_OK));
    buttons->button(QDialogButtonBox::Cancel)->setText(translate(_CANCEL));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    QGridLayout *layout = new QGridLayout(&dialog);
    layout->addWidget(label, 0, 0);
    layout->addWidget(box, 0, 1);
    layout->addWidget(buttons, 1, 0, 1, 2);
    giveMnemonics({&dialog});

    if (dialog.exec() == QDialog::Accepted) {
        pickLanguage(langGroup, box->currentIndex());
    }

    QSettings s = userSettings();
    s.setValue("LANGUAGE", currentLang);
    s.sync();
}


bool HTTraQt::getLangTable()
{
    const int at = findCatalog(catalogs, currentLang);
    const bool loaded = at >= 0 && loadTranslation(catalogs[at].engineFile);

    // A failed load leaves the English texts.
    selectedLang = loaded ? catalogs[at].iso : QString("en");

    // Assistive technology reads the GUI language from the default locale.
    QLocale::setDefault(uiLocale(selectedLang, QLocale::system()));

    for (QWidget *w : QApplication::topLevelWidgets()) {
        w->unsetLocale(); // widgets copy the default locale when they are made
    }

    if (!setQtTranslation(selectedLang) && selectedLang != "en") {
        qWarning("httraqt: no Qt catalog for %s, so Qt's own texts stay in English", qPrintable(selectedLang));
    }

    return loaded;
}


void HTTraQt::setLangGUI()
{
    forgetMnemonics(this);
    startTab()->translateTab();
    newProjTab()->translateTab();
    optionsTab()->translateTab();
    confirmTab()->translateTab();
    progressTab()->translateTab();
    finalTab()->translateTab();

    const std::optional<MirrorEnd> end = finalTab()->lastEnd();

    if (currentTab == 5 && end) {
        showEndTitle(*end);
    } else if (currentTab < 4) {
        showProjectTitle(); // the progress page titles itself on its next refresh
    }

    // actions translate
    translateActions();

    rebuildWorkDirView();
}


void HTTraQt::translateActions(QAction* act, int id)
{
    const QString str = translate(id);

    if (str.length() == 0) {
        return;
    }

    act->setText(cTranslator::withoutEllipsis(str.section('\t', 0, 0)));
}


// Gives each item of one menu, in @p actions, an Alt letter, preferring WinHTTrack's English letters (see withMnemonics()).
static void addMnemonics(const QList<QAction *> &actions, const QList<QPair<QAction *, QChar> > &preferred)
{
    QList<QAction *> lettered;
    QList<QPair<QString, QChar> > items;

    for (QAction *a : actions) {
        if (!a->isSeparator()) {
            QChar want;

            for (const QPair<QAction *, QChar> &p : preferred) {
                if (p.first == a) {
                    want = p.second;
                }
            }

            lettered << a;
            items << qMakePair(a->text(), want);
        }
    }

    const QStringList texts = withMnemonics(items);

    for (int i = 0; i < lettered.size(); i++) {
        lettered[i]->setText(texts[i]);
    }
}


void HTTraQt::wizardMnemonics()
{
    QStringList menus;

    for (const QAction *a : menuBar()->actions()) {
        menus << a->text();
    }

    // The buttons serve every page, so the shown page goes last and its letters stay.
    for (int p = 0; p <= PageCount; p++) {
        const int at = p < PageCount ? p : currentTab;

        if (widgets[at] != nullptr) {
            // The progress page's Skip buttons have no letter, as in WinHTTrack.
            giveMnemonics(at != ProgressPage ? QList<QWidget *> {buttonsWidget, widgets[at]} : QList<QWidget *> {buttonsWidget}, menus);
        }
    }
}


void HTTraQt::translateActions()
{
    buttonsWidget->translateButtons();

    dirView->setToolTip(translate(_PROJ_TREE_TIP));
    dirView->setAccessibleName(translate(_PROJECTS));
    menuFile->setTitle(translate(_FILE));

    translateActions(newProjAct, _P18);

    translateActions(openProjAct, _OPENPROJ);
    translateActions(delProjAct, _DELPROJ);
    recentMenu->setTitle(translate(_RECENTPROJ));
    translateActions(browseAct, _P23);
    browsProjAct->setStatusTip ( translate ( _BROWSEEXISTS ) );

    translateActions(exitAct, quitCommandId);

    menuPreferences->setTitle(translate(_PREF));
    translateActions(loadDefOptAct, _LOADDEF);

    translateActions(saveOptAct, _SAVEDEF);

    translateActions(resetOptToDefAct, _RESETTODEF);
    translateActions(endNoticeAct, _END_NOTICE);

    translateActions(loadOptAct,  _LOADOPT);

    translateActions(saveOptAsAct, _SAVEOPTAS);
    langMenu->setTitle(cTranslator::withoutEllipsis(translate(_LANGPREF)));
    translateActions(macPrefsAct, _LANGPREF);

    menuMirror->setTitle(translate(_MIRROR));
    translateActions(modifyOptAct, _MODIFYOPT);

    pauseOptAct->setCheckable(true);
    translateActions(pauseOptAct, _PAUSETRANSF);

    menuLog->setTitle(translate(_LOG));
    translateActions(viewLogAct, _VIEW_LOG);

    translateActions(viewErrLogAct, _VIEWERRLOG);
    translateActions(viewTransferAct, _VIEWFILETRANSFERS);

    menuWindow->setTitle(translate(_WINDOW));
    // httrack's catalogs have no Minimize or Zoom, so Qt's own catalogs translate them.
    minimizeAct->setText(QCoreApplication::translate("QMdiSubWindow", "Minimize"));
    zoomAct->setText(QCoreApplication::translate("QShortcut", "Zoom"));
    translateActions(treeAct, _SHOW_TREE);
    translateActions(hideAct, _HIDE);
    translateActions(restAct, _OPEN);
    translateActions(trayExitAct, quitCommandId);
    translateActions(trayAboutAct, _ABOUTPROG);

    menuHelp->setTitle(translate(_HELP));
    translateActions(checkAct, _CHECK_UPDATES);
    translateActions(stepByStepAct, _STEPBYSTEP);
    translateActions(contentAct, _CONTENTS);
    translateActions(reportBugAct, _REPORT_A_BUG);
    translateActions(suggestAct, _SUGGEST_IMPROVEMENT);
    translateActions(aboutAct, _ABOUTPROG);
    translateActions(aboutQtAct, _ABOUTQT);

    // Only an item that opens a dialog ends with "…", whatever dots the catalog has.
    for (QAction *a : {openProjAct, delProjAct, loadDefOptAct, saveOptAct, resetOptToDefAct, loadOptAct, saveOptAsAct, macPrefsAct}) {
        a->setText(cTranslator::withEllipsis(a->text()));
    }

    // WinHTTrack's letters, which other languages replace with free ones.
    addMnemonics(menuBar()->actions(), {{menuFile->menuAction(), 'F'}, {menuPreferences->menuAction(), 'P'},
        {menuMirror->menuAction(), 'M'}, {menuLog->menuAction(), 'L'}, {menuWindow->menuAction(), 'W'}, {menuHelp->menuAction(), 'H'}});
    addMnemonics(menuFile->actions(), {{newProjAct, 'N'}, {openProjAct, 'O'}, {delProjAct, 'D'}, {browseAct, 'B'}, {exitAct, quitCommandLetter}});
    addMnemonics(menuPreferences->actions(), {});
    addMnemonics(menuMirror->actions(), {{modifyOptAct, 'M'}});
    addMnemonics(menuLog->actions(), {{viewLogAct, 'V'}});
    addMnemonics(menuWindow->actions(), {});
    addMnemonics(menuHelp->actions(), {{aboutAct, 'A'}, {checkAct, 'C'}});
    wizardMnemonics();

    // Here and not in createActions(), which runs before the catalog loads.
    const auto tip = [](int id) {
        return cTranslator::withoutEllipsis(cTranslator::translate(id));
    };

    newProjAct->setStatusTip(tip(_OPENGUI));
    browseAct->setStatusTip(tip(_BROWSEEXISTS));
    loadDefOptAct->setStatusTip(tip(_LOADDEF));
    saveOptAct->setStatusTip(tip(_SAVEDEF));
    resetOptToDefAct->setStatusTip(tip(_RESETTODEF));
    loadOptAct->setStatusTip(tip(_LOADOPT));
    exitAct->setStatusTip(tip(quitCommandId));
    saveOptAsAct->setStatusTip(tip(_SAVEOPTAS));
    langPrefAct->setStatusTip(tip(_LANGPREF));
    modifyOptAct->setStatusTip(tip(_MODIFYOPT));
    pauseOptAct->setStatusTip(tip(_PAUSETRANSF));
    viewLogAct->setStatusTip(tip(_VIEW_LOG));
    viewErrLogAct->setStatusTip(tip(_VIEWERRLOG));
    viewTransferAct->setStatusTip(tip(_VIEWFILETRANSFERS));
    hideAct->setStatusTip(tip(_HIDE));
    checkAct->setStatusTip(tip(_CHECK_UPDATES));
    contentAct->setStatusTip(tip(_CONTENTS));
    stepByStepAct->setStatusTip(tip(_STEPBYSTEP));
    reportBugAct->setStatusTip(tip(_REPORT_A_BUG));
    suggestAct->setStatusTip(tip(_SUGGEST_IMPROVEMENT));
    aboutAct->setStatusTip(tip(_ABOUTPROG));
    aboutQtAct->setStatusTip(tip(_ABOUTQT));
}
