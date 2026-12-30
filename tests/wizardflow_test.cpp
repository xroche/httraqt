// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the wizard against WinHTTrack: Back then Next keeps the URLs, Cancel goes back to the welcome page,
// only Start or Finish saves the project, and Cancel, Start and Finish each start a fresh wizard.

#include <QFile>
#include <QPushButton>
#include <QRadioButton>
#include "wizardtest.h"
#include "OptionsDialog.h"
#include "translator.h"
#include "altletter.h"

using namespace wizard;

namespace
{
enum OwnStep {
    ToProject, NameAbandoned, TypeUrl, AbandonedOptionsOk, BackToProject, NextAgain, CheckCancelled,
    NameFirst, FirstOptions, NameSecond, SecondOptions, NameOld, EditOld, OldOptionsOk, CheckOldCancelled,
    NameOldAgain, TypeSavedUrl, SaveOnly, CheckSaved, CheckFreshProject, CheckFinished,
    PickThenType, BackToTyped, CheckTyped, EditOldAgain, RenameOld, CheckReset, SaveCopy, CheckCopy, Done
};

const QString abandonedUrl = "http://127.0.0.1:1/abandoned";
const QString savedUrl = "http://127.0.0.1:1/saved";
const QString renamedUrl = "http://127.0.0.1:1/renamed";
const QString droppedUrl = "http://127.0.0.1:1/dropped";
const QString copiedUrl = "http://127.0.0.1:1/copied";
const QByteArray oldProfile = "Category=Old\nCurrentAction=1\nNear=1\n";
QString base;
QByteArray oldBefore;

void click(QAbstractButton *button)
{
    QTimer::singleShot(0, button, &QAbstractButton::click);
}

QComboBox *projectName()
{
    return app->widgets[NewProject]->findChild<QComboBox *>("comboProjName");
}

QTextEdit *urlBox()
{
    return app->widgets[Options]->findChild<QTextEdit *>("textEdit");
}

QComboBox *action()
{
    return app->widgets[Options]->findChild<QComboBox *>("comboAction");
}

bool saved(const char *project)
{
    return QFile::exists(base + "/" + project + "/hts-cache/winprofile.ini") || QFile::exists(base + "/" + project + ".whtt");
}

QByteArray fileText(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QByteArray profileText(const char *project)
{
    return fileText(base + "/" + project + "/hts-cache/winprofile.ini");
}

QByteArray oldProfileText()
{
    return profileText("old");
}

int nearStart()
{
    int n = -1;
    app->GetProfile("Near", n);
    return n;
}

void expectCancel(const char *why)
{
    if (noAlt(app->buttonsWidget->stopButton->text()) != cTranslator::translate(_CANCEL)) {
        fail(why);
    }
}

/// Fails unless the wizard is back on a fresh welcome page.
void checkFresh(const char *why)
{
    if (app->currentTab != Start || nearStart() != 0 || app->projectChosen
            || !app->widgets[Confirm]->findChild<QRadioButton *>("radioStart")->isChecked()) {
        fail(why);
    }
}

/// Opens "Set options..." on the URL page.
void openOptions()
{
    QMetaObject::invokeMethod(app->widgets[Options], "onSetOptions", Qt::QueuedConnection);
}

/// Presses OK in the options dialog once it shows; returns whether it did.
bool pressOptionsOk()
{
    OptionsDialog *dialog = qobject_cast<OptionsDialog *>(QApplication::activeModalWidget());

    if (dialog == nullptr) {
        return false;
    }

    click(dialog->findChild<QPushButton *>("buttonOk"));
    return true;
}

void tick(const QString &, const QString &dir)
{
    base = dir;

    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    buttonPanel *buttons = app->buttonsWidget;

    switch (step) {
    case ToProject: {
        QFile old(base + "/old/hts-cache/winprofile.ini");

        if (!QDir().mkpath(base + "/old/hts-cache") || !old.open(QIODevice::WriteOnly) || old.write(oldProfile) < 0) {
            fail("cannot write the old project");
        }

        old.close();
        click(buttons->nextButton);
        next();
        break;
    }

    case NameAbandoned:
        if (app->currentTab == NewProject) {
            expectCancel("the project page has no Cancel");
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            projectName()->setEditText("abandoned");
            click(buttons->nextButton);
            next();
        }

        break;

    case TypeUrl:
        if (app->currentTab == Options) {
            app->currentWorkDir = base;
            urlBox()->setText(abandonedUrl);
            action()->setCurrentIndex(1);
            app->SetProfile("Near", 1);
            openOptions();
            next();
        }

        break;

    case AbandonedOptionsOk:
        if (pressOptionsOk()) {
            click(buttons->backButton);
            next();
        }

        break;

    case BackToProject:
        if (app->currentTab == NewProject) {
            if (saved("abandoned")) {
                fail("the project was saved before Finish");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case NextAgain:
        if (app->currentTab == Options) {
            if (urlBox()->toPlainText().trimmed() != abandonedUrl || nearStart() != 1) {
                fail("Back then Next lost the URL or the options");
            }

            expectCancel("the URL page has no Cancel");
            cancelAndDiscard();
            next();
        }

        break;

    case CheckCancelled:
        if (app->currentTab == Start) {
            checkFresh("Cancel kept the options");

            if (!discardAsked) {
                fail("Cancel with typed URLs did not ask to discard them");
            }

            if (saved("abandoned")) {
                fail("Cancel left a saved project");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case NameFirst:
        if (app->currentTab == NewProject) {
            if (!projectName()->currentText().isEmpty()) {
                fail("Cancel kept the project name");
            }

            if (buttons->nextButton->isEnabled()) {
                fail("Next is enabled with no project name after Cancel");
            }

            if (projectName()->findText("old") < 0) {
                fail("the project page does not list the old project");
            }

            projectName()->setEditText("first");
            click(buttons->nextButton);
            next();
        }

        break;

    case FirstOptions:
        if (app->currentTab == Options) {
            if (!urlBox()->toPlainText().isEmpty() || action()->currentIndex() != 0) {
                fail("Cancel kept the URLs or the action");
            }

            if (nearStart() != 0) {
                fail("the loaded options outlived Cancel");
            }

            urlBox()->setText(renamedUrl);
            app->SetProfile("Near", 1);
            click(buttons->backButton);
            next();
        }

        break;

    case NameSecond:
        if (app->currentTab == NewProject) {
            projectName()->setEditText("second");
            click(buttons->nextButton);
            next();
        }

        break;

    case SecondOptions:
        if (app->currentTab == Options) {
            if (urlBox()->toPlainText().trimmed() != renamedUrl || nearStart() != 1) {
                fail("renaming a new project lost its URLs or options");
            }

            if (!app->wizardInputChanged()) {
                fail("renaming a new project hid its changes from Cancel");
            }

            click(buttons->backButton);
            next();
        }

        break;

    case NameOld:
        if (app->currentTab == NewProject) {
            projectName()->setEditText("old");
            click(buttons->nextButton);
            next();
        }

        break;

    case EditOld:
        if (app->currentTab == Options) {
            if (nearStart() != 1) {
                fail("the old project's options were not loaded");
            }

            if (action()->currentIndex() != 1) {
                fail("the old project's action was not restored");
            }

            if (app->wizardInputChanged()) {
                fail("a project just loaded counts as changed");
            }

            action()->setCurrentIndex(2);
            urlBox()->setText(abandonedUrl);
            openOptions();
            next();
        }

        break;

    case OldOptionsOk:
        if (pressOptionsOk()) {
            cancelAndDiscard();
            next();
        }

        break;

    case CheckOldCancelled:
        if (app->currentTab == Start) {
            if (!discardAsked) {
                fail("Cancel with changed options did not ask to discard them");
            }

            if (oldProfileText() != oldProfile) {
                fail("the options dialog saved the old project before Finish");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case NameOldAgain:
        if (app->currentTab == NewProject) {
            projectName()->setEditText("old");
            click(buttons->nextButton);
            next();
        }

        break;

    case TypeSavedUrl:
        if (app->currentTab == Options) {
            if (nearStart() != 1) {
                fail("the old project's options were not loaded again after Cancel");
            }

            if (action()->currentIndex() != 1) {
                fail("the old project's action was not restored after Cancel");
            }

            urlBox()->setText(savedUrl);
            click(buttons->nextButton);
            next();
        }

        break;

    case SaveOnly:
        if (app->currentTab == Confirm) {
            expectCancel("the confirm page has no Cancel");

            if (noAlt(buttons->nextButton->text()) != cTranslator::withoutEllipsis(cTranslator::translate(_START))) {
                fail("the confirm page's button is not Start");
            }

            if (QFile::exists(base + "/old.whtt") || oldProfileText().contains(savedUrl.toUtf8())) {
                fail("the old project was saved before Finish");
            }

            app->widgets[Confirm]->findChild<QRadioButton *>("radioSave")->setChecked(true);

            if (noAlt(buttons->nextButton->text()) != cTranslator::translate(_FINISH)) {
                fail("saving only does not turn the button into Finish");
            }

            for (QAbstractButton *b : {buttons->backButton, buttons->nextButton, buttons->stopButton}) {
                int letters = 0;

                if (letterAt(b->text(), letters) < 0) {
                    fail("saving only dropped the buttons' Alt letters");
                }
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case CheckSaved:
        if (app->currentTab == Start) {
            if (!oldProfileText().contains(savedUrl.toUtf8()) || !QFile::exists(base + "/old.whtt")) {
                fail("\"save settings only\" did not save the project");
            }

            checkFresh("\"save settings only\" kept the options");

            // A project made after the project page was last shown, as a mirror in this window makes one.
            {
                QFile made(base + "/made/hts-cache/winprofile.ini");

                if (!QDir().mkpath(base + "/made/hts-cache") || !made.open(QIODevice::WriteOnly) || made.write("Category=Made\n") < 0) {
                    fail("cannot make a project");
                }
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case CheckFreshProject:
        if (app->currentTab == NewProject) {
            if (!projectName()->currentText().isEmpty()) {
                fail("\"save settings only\" kept the project name");
            }

            if (projectName()->findText("made") < 0) {
                fail("the project page does not list a project made since it was last shown");
            }

            app->SetProfile("Near", 1);
            app->projectChosen = true; // as after a mirror
            app->activatePage(Final);

            if (app->focusWidget() != buttons->nextButton) {
                fail("the final page did not focus Finish, so Enter would not start a new project");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case CheckFinished:
        if (app->currentTab == Start) {
            checkFresh("Finish kept the options");
            click(buttons->nextButton);
            next();
        }

        break;

    case PickThenType:
        if (app->currentTab == NewProject) {
            projectName()->setCurrentIndex(projectName()->findText("old"));
            QMetaObject::invokeMethod(app->widgets[NewProject], "projectInfoSelected");
            projectName()->setEditText("made");
            click(buttons->nextButton);
            next();
        }

        break;

    case BackToTyped:
        if (app->currentTab == Options) {
            click(buttons->backButton);
            next();
        }

        break;

    case CheckTyped:
        if (app->currentTab == NewProject) {
            if (projectName()->currentText() != "made" || app->widgets[NewProject]->findChild<QComboBox *>("comboProjCat")->currentText() != "Made") {
                fail("Back shows the project picked before, not the one typed");
            }

            projectName()->setEditText("old");
            click(buttons->nextButton);
            next();
        }

        break;

    case EditOldAgain:
        if (app->currentTab == Options) {
            oldBefore = oldProfileText() + fileText(base + "/old.whtt");

            if (nearStart() != 1 || action()->currentIndex() != 1) {
                fail("the old project's options and action are not shown");
            }

            urlBox()->setText(droppedUrl);
            click(buttons->backButton);
            next();
        }

        break;

    case RenameOld:
        if (app->currentTab == NewProject) {
            projectName()->setEditText("copied");
            click(buttons->nextButton);
            next();
        }

        break;

    // As in WinHTTrack, a new name after an existing project starts from the defaults and an empty URL page.
    case CheckReset:
        if (app->currentTab == Options) {
            if (!urlBox()->toPlainText().isEmpty() || nearStart() != 0 || action()->currentIndex() != 0) {
                fail("a new name after an existing project kept its URLs, options or action");
            }

            urlBox()->setText(copiedUrl);
            click(buttons->nextButton);
            next();
        }

        break;

    case SaveCopy:
        if (app->currentTab == Confirm) {
            app->widgets[Confirm]->findChild<QRadioButton *>("radioSave")->setChecked(true);
            click(buttons->nextButton);
            next();
        }

        break;

    case CheckCopy:
        if (app->currentTab == Start) {
            const QByteArray copied = profileText("copied");

            if (!copied.contains(copiedUrl.toUtf8()) || copied.contains(droppedUrl.toUtf8()) || !copied.contains("Near=0")) {
                fail("the new project was not saved with its own URL and the default options");
            }

            if (oldProfileText() + fileText(base + "/old.whtt") != oldBefore) {
                fail("saving the new project changed the old one");
            }

            next();
            QCoreApplication::exit(0);
        }

        break;

    default:
        break;
    }
}

QByteArray serve(const QByteArray &)
{
    return QByteArray();
}

int finish(const QString &)
{
    return step != Done;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "wizardflow", serve, tick, finish);
}
