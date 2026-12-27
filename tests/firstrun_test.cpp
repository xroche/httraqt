// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The first start asks for the GUI language once: a choice is applied and saved, a dismissal keeps the system one,
// and the next start does not ask. Each start runs the real main() in a child process.

#include <cstdio>
#include <cstdlib>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include "catalogs.h"
#include "usersettings.h"

#define main httraqt_main
#include "../sources/main/main.cpp"
#undef main

extern HTTraQt *mainWidget;

static const char modeVar[] = "HTTRAQT_FIRSTRUN_MODE";

namespace
{
QString mode;
QElapsedTimer clock;
bool answered = false;
QString systemLang;
QString cancelBefore;
QString fileMenuBefore;
int failures = 0;

void fail(const QString &what)
{
    const QSettings s = userSettings();
    std::printf("FAIL: %s (%s): %s [settings %s, LANGUAGE '%s', keys %s]\n", qPrintable(mode),
                qPrintable(qEnvironmentVariable("LC_ALL")), qPrintable(what), qPrintable(s.fileName()),
                qPrintable(s.value("LANGUAGE").toString()), qPrintable(s.allKeys().join(',')));
    failures++;
}

void finish()
{
    std::fflush(stdout);
    QCoreApplication::exit(failures ? 1 : 0);
}

void tick()
{
    QWidget *modal = QApplication::activeModalWidget();
    const bool asked = modal != nullptr && modal->objectName() == "firstRunLanguage";

    if (mode == "again") {
        if (asked) {
            fail("the second start asks again");
            std::fflush(stdout);
            std::_Exit(1); // the dialog's loop would eat exit()
        }

        finish();
        return;
    }

    if (asked && !answered) {
        QComboBox *box = modal->findChild<QComboBox *>();

        const int at = pickCatalog(mainWidget->catalogs, QString(), QLocale::system());
        systemLang = mainWidget->catalogs[at].fileBase;

        if (box->currentData().toString() != systemLang) {
            fail("the preselected language is " + box->currentData().toString() + ", want " + systemLang);
        }

        QDialogButtonBox *buttons = modal->findChild<QDialogButtonBox *>();
        answered = true;

        if (mode == "pick") {
            cancelBefore = cTranslator::translate(_CANCEL);
            fileMenuBefore = mainWidget->menuFile->title();
            box->setCurrentIndex(box->findData("Francais"));
            buttons->button(QDialogButtonBox::Ok)->click();
        } else {
            buttons->button(QDialogButtonBox::Cancel)->click();
        }

        return;
    }

    if (answered && modal == nullptr) {
        const QString want = mode == "pick" ? "Francais" : systemLang;

        if (mainWidget->currentLang != want) {
            fail("the GUI language is " + mainWidget->currentLang + ", want " + want);
        }

        if (mode == "pick" && cTranslator::translate(_CANCEL) == cancelBefore) {
            fail("French is not applied");
        }

        if (mode == "pick" && mainWidget->menuFile->title() == fileMenuBefore) {
            fail("the menus are not retranslated");
        }

        if (userSettings().value("LANGUAGE").toString() != want) {
            fail("the stored language is " + userSettings().value("LANGUAGE").toString());
        }

        finish();
    } else if (clock.elapsed() > 30000) {
        fail("the first start never asked for the language");
        finish();
    }
}

void arm()
{
    mode = qEnvironmentVariable(modeVar);

    if (mode.isEmpty()) {
        return;
    }

    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    clock.start();
    QTimer *timer = new QTimer(QCoreApplication::instance());
    QObject::connect(timer, &QTimer::timeout, timer, tick);
    timer->start(50);
}
}

Q_COREAPP_STARTUP_FUNCTION(arm)

static bool start(const QString &how, const QString &locale)
{
    QProcess child;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(modeVar, how);
    env.insert("LC_ALL", locale);
    env.insert("LANGUAGE", "");
#ifdef Q_OS_MACOS
    // A fixed home keeps each process's preferences apart, so a second start would not see the first one's answer.
    env.remove("CFFIXED_USER_HOME");
#endif
    child.setProcessEnvironment(env);
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start(QCoreApplication::applicationFilePath(), QStringList());

    if (!child.waitForFinished(90000)) {
        child.kill();
        child.waitForFinished();
        std::printf("FAIL: %s: the start did not end\n", qPrintable(how));
        return false;
    }

    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0) {
        std::printf("FAIL: %s: the start exited with %d\n", qPrintable(how), child.exitCode());
        return false;
    }

    return true;
}

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsSet(modeVar)) {
        // On macOS the children's store is not this process's, so a first start clears its own settings.
        if (qEnvironmentVariable(modeVar) != "again") {
            QStandardPaths::setTestModeEnabled(true);
            QSettings s = userSettings();
            s.clear();
            s.sync();
        }

        return httraqt_main(argc, argv);
    }

    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication app(argc, argv);
    bool ok = true;

    // A dismissal keeps the system language, and a kept English must count as an answer too.
    const QStringList runs[] = {{"pick", "de_DE.UTF-8"}, {"dismiss", "de_DE.UTF-8"}, {"dismiss", "en_US.UTF-8"}};

    for (const QStringList &run : runs) {
        ok = start(run[0], run[1]) && start("again", run[1]) && ok;
    }

    if (ok) {
        std::printf("firstrun: all passed\n");
    }

    return ok ? 0 : 1;
}
