// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The Build page's Clean URLs and Keep extension boxes: profile round trip, engine flag, grey-outs and help.

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QListWidget>
#include <QTemporaryDir>
#include "check.h"
#include "httraqt.h"
#include "OptionsDialog.h"
#include "resourcedirs.h"
#include "wini.h"

namespace
{
QTemporaryDir *tmpDir;
QList<QUrl> opened;

void expect(bool ok, const QByteArray &what)
{
    ::expect(ok, what.constData());
}

QSettings::Format iniFormat()
{
    static const QSettings::Format format = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);
    return format;
}

bool recordOpen(const QUrl &url)
{
    opened << url;
    return true;
}

QStringList engineArgs(HTTraQt *app)
{
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    return app->engineArguments(0);
}

// Does @p key survive a save and a load, show in @p box, and send @p flag only when ticked?
void roundTrip(HTTraQt *app, const char *key, const char *box, const char *flag)
{
    static int count = 0;
    const QString path = tmpDir->filePath(QString("profile%1.ini").arg(count++));
    const QByteArray what = QByteArray(key) + " ";

    app->initOptions();
    expect(cOptions::prOptions.value(key).toInt() == 0, what + "is off by default");
    expect(!engineArgs(app).contains(flag), what + "sends nothing by default");
    cOptions::prOptions[key] = 1;
    {
        QSettings s(path, iniFormat());
        app->saveOptions(&s, false);
    }
    app->initOptions();
    {
        QSettings s(path, iniFormat());
        app->loadOptions(&s);
    }
    expect(cOptions::prOptions.value(key).toInt() == 1, what + "reloads as 1");

    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>(box);
    expect(b != nullptr && b->isChecked() && b->isEnabled(), what + "ticks its box");

    if (b == nullptr) {
        return;
    }

    expect(!b->text().isEmpty() && !b->toolTip().isEmpty(), what + "has a label and a tooltip");
    d.getFromGUI();
    expect(engineArgs(app).contains(flag), what + "sends its flag");
    b->setChecked(false);
    d.getFromGUI();
    expect(cOptions::prOptions.value(key).toInt() == 0 && !engineArgs(app).contains(flag), what + "untick saves 0, no flag");
}

// Does the engine take --clean-urls with this structure row? It refuses -N above 0 that is not a multiple of 100.
bool engineTakesCleanUrls(HTTraQt *app, int row)
{
    app->initOptions();
    cOptions::prOptions["Build"] = row;
    static const QRegularExpression n("^-N([0-9]+)$");
    const QRegularExpressionMatch m = n.match(engineArgs(app).filter(n).value(0));
    const int value = m.hasMatch() ? m.captured(1).toInt() : 0;
    return value == 0 || value % 100 == 0;
}

void structureRows(HTTraQt *app)
{
    int refused = 0;

    for (int row = 0; row <= cOptions::userStructureRow; row++) {
        const bool takes = engineTakesCleanUrls(app, row);
        const QByteArray what = "structure row " + QByteArray::number(row);
        refused += takes ? 0 : 1;
        app->initOptions();
        cOptions::prOptions["Build"] = row;
        cOptions::prOptions["CleanUrls"] = 1;
        expect(engineArgs(app).contains("--clean-urls") == takes, what + (takes ? " sends --clean-urls" : " holds back --clean-urls"));
        OptionsDialog d(app);
        QCheckBox *b = d.findChild<QCheckBox *>("checkCleanUrls");
        expect(b->isEnabled() == takes && b->isChecked(), what + (takes ? " keeps Clean URLs" : " greys Clean URLs and keeps its tick"));
        expect(b->toolTip() == d.translate(takes ? _CLEAN_URLS_TIP : _CLEAN_URLS_BLOCKED), what + ": the tooltip says why");
        d.getFromGUI();
        expect(cOptions::prOptions.value("CleanUrls").toInt() == 1, what + " saves the tick");
    }

    expect(refused == 12, "the engine refuses 12 of the 15 structures");
}

// Does ticking @p key grey Clean URLs with the reason and keep its tick, and unticking bring it back?
void conflictBox(HTTraQt *app, const char *key, const char *box)
{
    const QByteArray what = QByteArray(key) + " ";
    app->initOptions();
    cOptions::prOptions[key] = 1;
    cOptions::prOptions["CleanUrls"] = 1;
    expect(!engineArgs(app).contains("--clean-urls"), what + "holds back --clean-urls");
    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>("checkCleanUrls");
    QAbstractButton *other = d.findChild<QAbstractButton *>(box);
    expect(other != nullptr && other->isChecked(), what + "shows ticked");

    if (other == nullptr) {
        return;
    }

    expect(!b->isEnabled() && b->isChecked(), what + "greys Clean URLs from the profile and keeps its tick");
    expect(b->toolTip() == d.translate(_CLEAN_URLS_BLOCKED), what + "gives the greyed tooltip");
    QLabel *reason = d.findChild<QLabel *>("labelCleanUrlsBlocked");
    QWidget *page = d.findChild<QWidget *>("buildForm");
    expect(reason->isVisibleTo(page) && reason->text() == d.translate(_CLEAN_URLS_BLOCKED), what + "shows the reason under the greyed box");
    other->setChecked(false);
    expect(b->isEnabled() && b->isChecked() && b->toolTip() == d.translate(_CLEAN_URLS_TIP), what + "untick brings Clean URLs back ticked");
    expect(!reason->isVisibleTo(page), what + "untick hides the reason");
    d.getFromGUI();
    expect(engineArgs(app).contains("--clean-urls"), what + "untick sends --clean-urls again");
    other->setChecked(true);
    expect(!b->isEnabled() && b->isChecked(), what + "tick greys Clean URLs and keeps its tick");
    d.getFromGUI();
    expect(cOptions::prOptions.value("CleanUrls").toInt() == 1, what + "saves the Clean URLs tick");
    expect(!engineArgs(app).contains("--clean-urls"), what + "tick holds back --clean-urls again");
}

// Does the Experts page's TypeCheck 0 (-%N0) hold back and grey Clean URLs, and its other values keep it?
void typeCheck(HTTraQt *app)
{
    for (int value = 0; value <= 2; value++) {
        const QByteArray what = "TypeCheck " + QByteArray::number(value);
        app->initOptions();
        cOptions::prOptions["TypeCheck"] = value;
        cOptions::prOptions["CleanUrls"] = 1;
        const QStringList args = engineArgs(app);
        expect(args.contains("-%N0") == (value == 0), what + (value == 0 ? " sends -%N0" : " sends no -%N0"));
        expect(args.contains("--clean-urls") == (value != 0), what + (value == 0 ? " holds back --clean-urls" : " sends --clean-urls"));
        OptionsDialog d(app);
        QCheckBox *b = d.findChild<QCheckBox *>("checkCleanUrls");
        expect(b->isEnabled() == (value != 0) && b->isChecked(), what + (value == 0 ? " greys Clean URLs and keeps its tick" : " keeps Clean URLs"));
        expect(b->toolTip() == d.translate(value == 0 ? _CLEAN_URLS_BLOCKED : _CLEAN_URLS_TIP), what + ": the tooltip says why");
        d.getFromGUI();
        expect(cOptions::prOptions.value("CleanUrls").toInt() == 1, what + " saves the tick");
    }

    app->initOptions();
    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>("checkCleanUrls");
    QComboBox *c = d.findChild<QComboBox *>("comboTypeCheck");
    b->setChecked(true);
    c->setCurrentIndex(0);
    expect(!b->isEnabled() && b->isChecked(), "picking TypeCheck No greys Clean URLs and keeps its tick");
    c->setCurrentIndex(2);
    expect(b->isEnabled() && b->isChecked() && b->toolTip() == d.translate(_CLEAN_URLS_TIP), "leaving TypeCheck No brings Clean URLs back ticked");
}

// Does OK on a loaded project with Clean URLs and a conflict save the tick unchanged?
void okKeepsTick(HTTraQt *app)
{
    const QString path = tmpDir->filePath("conflict.ini");
    app->initOptions();
    cOptions::prOptions["CleanUrls"] = 1;
    cOptions::prOptions["Dos"] = 1;
    {
        QSettings s(path, iniFormat());
        app->saveOptions(&s, false);
    }
    app->initOptions();
    {
        QSettings s(path, iniFormat());
        app->loadOptions(&s);
    }
    OptionsDialog d(app);
    d.findChild<QAbstractButton *>("buttonOk")->click();
    expect(d.result() == QDialog::Accepted, "OK closes the dialog");
    expect(cOptions::prOptions.value("CleanUrls").toInt() == 1, "OK on a project with a conflict saves Clean URLs on");
}

// Does the purge box tick when the stored "NoPurgeOldFiles" is not 1, and save that key as before?
void purgeBox(HTTraQt *app)
{
    // An old project file, with the key absent, 0, 1 or junk. The old "Do not purge" box was ticked only for 1.
    const struct {
        const char *line;
        bool ticked;
        int saved;
    } projects[] = {{"", true, 0}, {"NoPurgeOldFiles=0\r\n", true, 0}, {"NoPurgeOldFiles=1\r\n", false, 1}, {"NoPurgeOldFiles=2\r\n", true, 0}};
    int count = 0;

    for (const auto &p : projects) {
        const QByteArray what = QByteArray("project \"") + QByteArray(p.line).trimmed() + "\": ";
        const QString path = tmpDir->filePath(QString("purge%1.ini").arg(count++));
        QFile file(path);
        expect(file.open(QIODevice::WriteOnly) && file.write(QByteArray("Charset=UTF-8\r\nProfileFormat=1\r\n") + p.line) >= 0, what + "written");
        file.close();
        app->initOptions();
        {
            QSettings s(path, iniFormat());
            app->loadOptions(&s);
        }

        OptionsDialog d(app);
        QCheckBox *b = d.findChild<QCheckBox *>("label1036");
        expect(b != nullptr && b->isChecked() == p.ticked, what + (p.ticked ? "purge ticked" : "purge unticked"));

        if (b == nullptr) {
            return;
        }

        d.getFromGUI();
        expect(cOptions::prOptions.value("NoPurgeOldFiles").toInt() == p.saved, what + "saves the value back");
        expect(engineArgs(app).contains("--purge-old=0") == !p.ticked, what + (p.ticked ? "purges" : "does not purge"));
        b->setChecked(!b->isChecked());
        d.getFromGUI();
        expect(cOptions::prOptions.value("NoPurgeOldFiles").toInt() == (p.ticked ? 1 : 0), what + "a flipped box saves the other value");
        expect(engineArgs(app).contains("--purge-old=0") == p.ticked, what + "a flipped box turns purging " + (p.ticked ? "off" : "on"));
    }

    app->initOptions();
    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>("label1036");
    expect(b->isChecked(), "purge is ticked for a new project");
    expect(QString(b->text()).remove(QLatin1Char('&')) == d.translate(_PURGE_OLD) && b->toolTip() == d.translate(_PURGE_OLD_TIP), "purge says what it does");
    d.getFromGUI();
    expect(cOptions::prOptions.value("NoPurgeOldFiles").toInt() == 0, "a new project saves NoPurgeOldFiles=0");
}

// Do get-files mode and options typed in the URL box hold back --clean-urls?
void hiddenConflicts(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["CleanUrls"] = 1;
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    expect(app->engineArguments(0).contains("--clean-urls"), "a plain mirror sends --clean-urls");
    expect(!app->engineArguments(2).contains("--clean-urls"), "get-files mode holds back --clean-urls");

    for (const char *word : {"-%M", "--mht", "-%Z"}) {
        cOptions::prOptions["CurrentUrl"] = QString(QString(word) + " http://example.com/");
        expect(!app->engineArguments(0).contains("--clean-urls"), QByteArray(word) + " in the URL box holds back --clean-urls");
    }

    cOptions::prOptions["CleanUrls"] = 0;
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/ --clean-urls -%M");
    expect(app->engineArguments(0).count("--clean-urls") == 1, "a --clean-urls typed in the URL box reaches the engine, which explains its refusal");
}

// Does F1 on an option open its own guide entry, and elsewhere the page's?
void optionHelp(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    d.show();
    d.findChild<QListWidget *>("pageList")->setCurrentRow(5);
    QAction *f1 = nullptr;

    for (QAction *a : d.actions()) {
        f1 = a->shortcut() == QKeySequence(Qt::Key_F1) ? a : f1;
    }

    expect(f1 != nullptr, "the options dialog has F1");

    if (f1 == nullptr) {
        return;
    }

    const QList<QPair<const char *, const char *> > want = {{"checkCleanUrls", "qt/opt-clean-urls"},
        {"checkKeepExtension", "qt/opt-keep-extension"}, {"label1030", "qt/opt-build"}
    };

    for (const QPair<const char *, const char *> &w : want) {
        d.findChild<QWidget *>(w.first)->setFocus();
        QApplication::processEvents();
        opened.clear();
        f1->trigger();
        expect(opened.size() == 1 && opened.value(0).fragment() == w.second, QByteArray("F1 on ") + w.first + " opens " + w.second);
    }

    for (const char *name : {"checkCleanUrls", "checkKeepExtension"}) {
        const QString topic = d.findChild<QWidget *>(name)->property("helpTopic").toString();
        expect(optionHelpTopics().contains(topic), QByteArray(name) + "'s guide section is in the help targets");
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    tmpDir = &dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->urlOpener = recordOpen;

    roundTrip(app, "CleanUrls", "checkCleanUrls", "--clean-urls");
    roundTrip(app, "KeepExtension", "checkKeepExtension", "-%t");
    structureRows(app);
    conflictBox(app, "Dos", "label1030");
    conflictBox(app, "ISO9660", "label1031");
    conflictBox(app, "SingleFile", "checkSingleFile");
    conflictBox(app, "MailIndex", "checkMailIndex");
    typeCheck(app);
    okKeepsTick(app);
    purgeBox(app);
    hiddenConflicts(app);
    optionHelp(app);

    delete app;
    return exitCode();
}
