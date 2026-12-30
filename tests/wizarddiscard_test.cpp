// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks which wizard input counts as changed, so that Cancel and Quit ask exactly when they would lose it.

#include <QFile>
#include "wizardtest.h"

using namespace wizard;

namespace
{
enum OwnStep {
    Setup, TypeName, CheckNameCancelled, NameMirrored, MirroredUrls, MirroredConfirm, EditWidgets, CheckKept, NameFresh, FreshUrls, CheckCancelled,
    AfterCancel, AnotherUrls, NameMirroredAgain, MirroredAgain, Done
};

const QString typedUrl = "http://127.0.0.1:1/typed";

void click(QAbstractButton *button)
{
    QTimer::singleShot(0, button, &QAbstractButton::click);
}

QTextEdit *urlBox()
{
    return app->widgets[Options]->findChild<QTextEdit *>("textEdit");
}

QLineEdit *urlList()
{
    return app->widgets[Options]->findChild<QLineEdit *>("label1286");
}

QComboBox *action()
{
    return app->widgets[Options]->findChild<QComboBox *>("comboAction");
}

void nameProject(const QString &base, const char *name)
{
    app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
    app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText(name);
    click(app->buttonsWidget->nextButton);
}

void expectChanged(bool changed, const char *why)
{
    if (app->wizardInputChanged() != changed) {
        fail(why);
    }
}

void expectOptionsChanged(bool changed, const char *why)
{
    if (app->urlsOrOptionsChanged() != changed) {
        fail(why);
    }
}

void tick(const QString &, const QString &base)
{
    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    buttonPanel *buttons = app->buttonsWidget;

    switch (step) {
    case Setup: {
        // A mirrored project whose profile still holds the Download action, and a blank line between its URLs.
        QFile profile(base + "/mirrored/hts-cache/winprofile.ini");
        QFile cache(base + "/mirrored/hts-cache/new.zip");

        if (!QDir().mkpath(base + "/mirrored/hts-cache") || !profile.open(QIODevice::WriteOnly)
                || profile.write("CurrentAction=0\nCurrentUrl=http://127.0.0.1:1/a%0d%0a%0d%0ahttp://127.0.0.1:1/b\n") < 0 || !cache.open(QIODevice::WriteOnly)) {
            fail("cannot write the mirrored project");
        }

        profile.close();
        cache.close();

        // A command-line mirror: a cache and no profile.
        QFile cliCache(base + "/cli/hts-cache/new.zip");

        if (!QDir().mkpath(base + "/cli/hts-cache") || !cliCache.open(QIODevice::WriteOnly)) {
            fail("cannot write the command-line mirror");
        }

        cliCache.close();
        click(buttons->nextButton);
        next();
        break;
    }

    case TypeName:
        if (app->currentTab == NewProject) {
            QComboBox *name = app->widgets[NewProject]->findChild<QComboBox *>("comboProjName");
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            expectChanged(false, "an empty project page counts as changed");
            name->setEditText("mirrored");
            expectChanged(false, "picking an existing project counts as changed");
            name->setEditText("cli");
            expectChanged(false, "picking a command-line mirror counts as changed");
            name->setEditText("...");
            expectChanged(false, "a name that cleans to nothing counts as typed");
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base + "/elsewhere");
            name->setEditText("mirrored");
            expectChanged(true, "a saved project's name in another folder does not count as typed");
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            name->setEditText("typed");
            expectChanged(true, "a typed project name does not count as a change");
            cancelAndDiscard();
            next();
        }

        break;

    case CheckNameCancelled:
        if (discardAnswered && app->currentTab == Start) {
            if (!discardAsked) {
                fail("Cancel with a typed project name did not ask");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case NameMirrored:
        if (app->currentTab == NewProject) {
            nameProject(base, "mirrored");
            next();
        }

        break;

    case MirroredUrls:
        if (app->currentTab == Options) {
            if (action()->currentIndex() != LAST_ACTION) {
                fail("the mirrored project does not offer Update");
            }

            expectChanged(false, "an untouched mirrored project counts as changed");
            click(buttons->nextButton);
            next();
        }

        break;

    case MirroredConfirm:
        if (app->currentTab == Confirm) {
            expectChanged(false, "Next on an untouched mirrored project counts as a change");
            click(buttons->backButton);
            next();
        }

        break;

    case EditWidgets:
        if (app->currentTab == Options) {
            const QString list = urlList()->text();
            urlList()->setText("/nonexistent/list.txt");
            expectChanged(true, "a new URL list file does not count as a change");
            urlList()->setText(list);
            expectChanged(false, "the URL list file still counts as changed when restored");

            action()->setCurrentIndex(0);
            expectChanged(true, "a new action does not count as a change");
            action()->setCurrentIndex(LAST_ACTION);
            expectChanged(false, "the action still counts as changed when restored");

            urlBox()->setText(typedUrl);
            cancelAndAnswer(QMessageBox::No);
            next();
        }

        break;

    case CheckKept:
        if (discardAnswered) {
            if (!discardAsked) {
                fail("Cancel with typed URLs did not ask");
            }

            if (app->currentTab != Options || urlBox()->toPlainText() != typedUrl) {
                fail("answering No to the discard question left the URL page");
            }

            click(buttons->backButton);
            next();
        }

        break;

    case NameFresh:
        if (app->currentTab == NewProject) {
            nameProject(base, "fresh");
            next();
        }

        break;

    case FreshUrls:
        if (app->currentTab == Options) {
            if (!urlBox()->toPlainText().isEmpty()) {
                fail("a new name after a loaded project kept its URLs");
            }

            expectOptionsChanged(false, "a new name after a loaded project counts as changed");
            urlBox()->setText(typedUrl);
            urlList()->setText("/nonexistent/list.txt"); // Cancel leaves it in the hidden page
            cancelAndDiscard();
            next();
        }

        break;

    case CheckCancelled:
        if (discardAnswered && app->currentTab == Start) {
            if (!discardAsked) {
                fail("Cancel with typed URLs did not ask");
            }

            int nearValue = 0;
            app->GetProfile("Near", nearValue);
            app->SetProfile("Near", nearValue + 1);
            expectChanged(false, "the welcome page counts as changed");
            app->SetProfile("Near", nearValue);
            click(buttons->nextButton);
            next();
        }

        break;

    case AfterCancel:
        if (app->currentTab == NewProject) {
            expectChanged(false, "the URLs that Cancel dropped still count as changed");
            nameProject(base, "another");
            next();
        }

        break;

    case AnotherUrls:
        if (app->currentTab == Options) {
            expectOptionsChanged(false, "a new project after Cancel counts as changed");
            click(buttons->backButton);
            next();
        }

        break;

    case NameMirroredAgain:
        if (app->currentTab == NewProject) {
            nameProject(base, "mirrored");
            next();
        }

        break;

    case MirroredAgain:
        if (app->currentTab == Options) {
            expectChanged(false, "a project loaded after another counts as changed");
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
    run(argc, argv, "wizarddiscard", serve, tick, finish);
}
