// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The Experts page's file type check list: default, profile round trip and engine flags.

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "check.h"
#include "httraqt.h"
#include "OptionsDialog.h"
#include "resourcedirs.h"
#include "wini.h"
#include "altletter.h"

namespace
{
QTemporaryDir *tmpDir;

void expect(bool ok, const QByteArray &what)
{
    ::expect(ok, what.constData());
}

QStringList engineArgs(HTTraQt *app)
{
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    return app->engineArguments(0);
}

QString profilePath()
{
    static int count = 0;
    return tmpDir->filePath(QString("profile%1.ini").arg(count++));
}

QSettings::Format iniFormat()
{
    static const QSettings::Format format = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);
    return format;
}

// Is "Yes" the default, also for a profile saved before the key existed?
void defaults(HTTraQt *app)
{
    app->initOptions();
    expect(cOptions::prOptions.value("TypeCheck").toInt() == 1, "TypeCheck is 1 by default");
    const QStringList args = engineArgs(app);
    expect(!args.contains("-%N0") && !args.contains("-%D0"), "TypeCheck 1 sends nothing");

    const QString path = profilePath();
    {
        QSettings s(path, iniFormat());
        s.setValue("Depth", 3);
    }
    cOptions::prOptions["TypeCheck"] = 0;
    {
        QSettings s(path, iniFormat());
        app->loadOptions(&s);
    }
    expect(cOptions::prOptions.value("TypeCheck").toInt() == 1, "a profile without TypeCheck loads 1");

    OptionsDialog d(app);
    QComboBox *c = d.findChild<QComboBox *>("comboTypeCheck");
    expect(c != nullptr, "the Experts page has the list");

    if (c == nullptr) {
        return;
    }

    QStringList shown;

    for (int i = 0; i < c->count(); i++) {
        shown << c->itemText(i);
    }

    expect(shown == d.translate(_TYPE_CHECK_LIST).split('\n') && shown.size() == 3, "the entries match the catalog text");
    expect(c->currentIndex() == 1, "the list shows Yes");
    expect(noAlt(d.findChild<QLabel *>("labelTypeCheck")->text()) == d.translate(_TYPE_CHECK), "the list has its label");
    expect(c->toolTip() == d.translate(_TYPE_CHECK_TIP), "the list has its tooltip");
    expect(c->property("helpTopic").toString() == "opt-type-check" && optionHelpTopics().contains("opt-type-check"),
           "the list names its guide section, which is a help target");
}

// Does TypeCheck @p value survive a save and a load, show in the list, and send @p flag?
void roundTrip(HTTraQt *app, int value, const char *flag)
{
    const QByteArray what = "TypeCheck " + QByteArray::number(value) + " ";
    const QString path = profilePath();

    app->initOptions();
    cOptions::prOptions["TypeCheck"] = value;
    {
        QSettings s(path, iniFormat());
        app->saveOptions(&s, false);
    }
    app->initOptions();
    {
        QSettings s(path, iniFormat());
        app->loadOptions(&s);
    }
    expect(cOptions::prOptions.value("TypeCheck").toInt() == value, what + "reloads");

    OptionsDialog d(app);
    QComboBox *c = d.findChild<QComboBox *>("comboTypeCheck");

    if (c == nullptr) {
        expect(false, what + "has its list");
        return;
    }

    expect(c->currentIndex() == value, what + "shows in the list");
    d.getFromGUI();
    const QStringList args = engineArgs(app);
    expect(args.contains(flag), what + "sends " + flag);

    for (const char *other : {"-%N0", "-%D0"}) {
        expect(QByteArray(other) == flag || !args.contains(other), what + "sends no " + other);
    }

    c->setCurrentIndex(1);
    d.getFromGUI();
    expect(cOptions::prOptions.value("TypeCheck").toInt() == 1 && !engineArgs(app).contains(flag), what + "back to Yes saves 1, no flag");
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    tmpDir = &dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    defaults(app);
    roundTrip(app, 0, "-%N0");
    roundTrip(app, 2, "-%D0");

    delete app;
    return exitCode();
}
