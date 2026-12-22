// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QComboBox>
#include <QTemporaryDir>
#include "httraqt.h"
#include "OptionsDialog.h"

static int failures = 0;

static void expect(bool ok, const QString &what, const QString &detail)
{
    if (!ok) {
        std::printf("FAIL: %s: %s\n", qPrintable(what), qPrintable(detail));
        failures++;
    }
}

// Does opening the dialog and pressing OK keep every saved Browser ID value?
static void roundTrip(HTTraQt *app, const QString &name, const QString &agent, const QString &footer)
{
    app->initOptions();
    cOptions::prOptions["BrowserName"] = name;
    cOptions::prOptions["BrowserID"] = agent;
    cOptions::prOptions["Footer"] = footer;

    OptionsDialog dialog(app);
    dialog.getFromGUI();

    const QString what = name + " / " + agent;
    expect(cOptions::prOptions["BrowserName"].toString() == name, what, "BrowserName " + cOptions::prOptions["BrowserName"].toString());
    expect(cOptions::prOptions["BrowserID"].toString() == agent, what, "BrowserID " + cOptions::prOptions["BrowserID"].toString());
    expect(cOptions::prOptions["Footer"].toString() == footer, what, "Footer " + cOptions::prOptions["Footer"].toString());
}

int main(int argc, char *argv[])
{
    QTemporaryDir home;
    qputenv("HOME", home.path().toLocal8Bit());
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    app->initOptions();
    expect(cOptions::prOptions["BrowserID"].toString() == HTS_DEFAULT_USER_AGENT, "new project agent", cOptions::prOptions["BrowserID"].toString());
    roundTrip(app, "Other", HTS_DEFAULT_USER_AGENT, HTS_DEFAULT_FOOTER);

    const char *names[] = {"Firefox", "Chrome", "Opera", "MSIE", "Netscape", "Lynx", "Other"};

    for (const char *name : names) {
        roundTrip(app, name, "Custom/1.0 (%s)", "<!-- legacy %s%s %s -->");
    }

    roundTrip(app, "Chrome", "Custom/1.0 (%s)", HTS_NOPARAM);
    roundTrip(app, "Safari", "Custom/1.0 (%s)", HTS_DEFAULT_FOOTER);

    app->initOptions();
    OptionsDialog dialog(app);
    QComboBox *browser = dialog.findChild<QComboBox *>("label1053_1");
    QComboBox *agents = dialog.findChild<QComboBox *>("label1053");
    expect(browser && browser->count() == 7, "browser names", browser ? QString::number(browser->count()) : "no combo");

    for (const char *name : {"MSIE", "Netscape"}) {
        browser->setCurrentIndex(browser->findText(name));
        expect(agents->count() > 0 && agents->itemText(0).contains(name), QString("presets for ") + name, agents->itemText(0));
    }

    // Never delete app: its destructor asks "really quit?" in a modal box.
    std::printf("%s\n", failures == 0 ? "PASS" : "FAILED");
    return failures == 0 ? 0 : 1;
}
