// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDropEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QPushButton>
#include <QTextEdit>
#include "httraqt.h"
#include "OptionsDialog.h"
#include "NewProjTab.h"
#include "projectfiles.h"

static int failures = 0;

static void expect(bool ok, const QString &what, const QString &detail = QString())
{
    if (!ok) {
        std::printf("FAIL: %s: %s\n", qPrintable(what), qPrintable(detail));
        failures++;
    }
}

// Does opening the dialog and pressing OK keep the saved browser and agent?
static void roundTrip(HTTraQt *app, const QString &name, const QString &agent)
{
    app->initOptions();
    cOptions::prOptions["BrowserName"] = name;
    cOptions::prOptions["BrowserID"] = agent;

    OptionsDialog dialog(app);
    dialog.getFromGUI();

    const QString what = name + " / " + agent;
    expect(cOptions::prOptions["BrowserName"].toString() == name, what, "BrowserName " + cOptions::prOptions["BrowserName"].toString());
    expect(cOptions::prOptions["BrowserID"].toString() == agent, what, "BrowserID " + cOptions::prOptions["BrowserID"].toString());
}

// Does a project dropped on the project page fill its base path and name?
static void dropOnProjectPage(HTTraQt *app)
{
    QTemporaryDir base;
    QDir().mkpath(base.path() + "/dropped/hts-cache");
    NewProjTab *tab = app->findChild<NewProjTab *>();
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(base.path() + "/dropped")});
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    const QPointF at(1, 1); // Newer Qt deprecates the QPoint constructor.
#else
    const QPoint at(1, 1);
#endif
    QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tab, &enter);
    QDropEvent drop(QPointF(1, 1), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tab, &drop);

    const QString path = tab->findChild<QLineEdit *>("editBasePath")->text();
    const QString name = tab->findChild<QComboBox *>("comboProjName")->currentText();
    expect(enter.isAccepted() && drop.isAccepted() && path == base.path() && name == "dropped", "dropped project", path + " " + name);
}

// Does a project named on the command line open at the options page, and is its .whtt saved beside it?
static void openFromPath(HTTraQt *app)
{
    QTemporaryDir base;
    const QString dir = base.path() + "/site";
    QDir().mkpath(dir + "/hts-cache");

    if (!projectFromPath(dir)) {
        expect(false, "project path", dir);
        return;
    }

    expect(app->openProjectPath(dir), "open project", dir);
    expect(app->currentTab == 2, "opened at the options page", QString::number(app->currentTab));
    expect(app->currentWorkDir == base.path() && app->currentProject == "site", "project kept",
           app->currentWorkDir + " " + app->currentProject);

    app->rememberProject();
    const QString whtt = QDir::cleanPath(base.path() + "/site.whtt");
    expect(QFileInfo::exists(whtt), ".whtt beside the project folder", whtt);
    const QStringList recent = QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").value("RecentProjects").toStringList();
    expect(!recent.isEmpty() && recent.first() == whtt, "first recent project", recent.join(" "));
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    app->initOptions();
    expect(cOptions::prOptions["BrowserID"].toString() == HTS_DEFAULT_USER_AGENT, "new project agent", cOptions::prOptions["BrowserID"].toString());
    roundTrip(app, "Other", HTS_DEFAULT_USER_AGENT);

    const char *names[] = {"Firefox", "Chrome", "Opera", "MSIE", "Netscape", "Lynx", "Other"};

    for (const char *name : names) {
        roundTrip(app, name, "Custom/1.0 (%s)");
    }

    roundTrip(app, "Safari", "Custom/1.0 (%s)");

    app->initOptions();
    cOptions::prOptions["BrowserName"] = "Firefox";
    OptionsDialog dialog(app);
    QComboBox *browser = dialog.findChild<QComboBox *>("label1053_1");
    QComboBox *agents = dialog.findChild<QComboBox *>("label1053");
    expect(browser && browser->count() == 7, "browser names", browser ? QString::number(browser->count()) : "no combo");
    expect(agents->count() > 1, "Firefox presets", QString::number(agents->count()));

    for (const char *name : {"MSIE", "Netscape"}) {
        browser->setCurrentIndex(browser->findText(name));
        expect(agents->count() > 0 && agents->itemText(0).contains(name), QString("presets for ") + name, agents->itemText(0));
    }

    const QString saved = "-*<b>* +*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";
    app->initOptions();
    {
        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText(saved);
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    {
        OptionsDialog d(app);
        expect(d.findChild<QTextEdit *>("scanList")->toPlainText() == saved, "saved rules come back as typed");
        expect(d.findChild<QCheckBox *>("label1021_3")->isChecked(), "Images stays ticked when the dialog opens again");
    }
    {
        OptionsDialog d(app);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        QCheckBox *imagesBox = d.findChild<QCheckBox *>("label1021_3");
        const QString typed = "-*<b>*\n+*a&lt;b*";

        box->setPlainText(typed);
        imagesBox->click();
        imagesBox->click();
        expect(box->toPlainText() == typed, "rules that look like HTML stay as typed");
    }

    QAction *open = app->findChild<QAction *>("openProjAct");
    expect(open && open->shortcut() == QKeySequence("Ctrl+O"), "Open shortcut", open ? open->shortcut().toString() : "no action");

    dropOnProjectPage(app);
    openFromPath(app);

    // Never delete app: its destructor asks "really quit?" in a modal box.
    std::printf("%s\n", failures == 0 ? "PASS" : "FAILED");
    std::fflush(stdout);
    _exit(failures == 0 ? 0 : 1);
}
