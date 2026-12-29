// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The Log page's WARC segment size, Manifest and Events: profile round trip, engine flag and grey-outs.

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QValidator>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "check.h"
#include "httraqt.h"
#include "OptionsDialog.h"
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

// Saves the profile to a new file and loads it back.
void saveAndLoad(HTTraQt *app)
{
    static const QSettings::Format format = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);
    static int count = 0;
    const QString path = tmpDir->filePath(QString("profile%1.ini").arg(count++));
    {
        QSettings s(path, format);
        app->saveOptions(&s, false);
    }
    app->initOptions();
    {
        QSettings s(path, format);
        app->loadOptions(&s);
    }
}

// Does @p key survive a save and a load, show in @p box, and send @p flag only when ticked?
void roundTrip(HTTraQt *app, const char *key, const char *box, int label, int tip, const char *flag, const char *topic)
{
    const QByteArray what = QByteArray(key) + " ";

    app->initOptions();
    expect(cOptions::prOptions.value(key).toInt() == 0, what + "is off by default");
    expect(!engineArgs(app).contains(flag), what + "sends nothing by default");
    cOptions::prOptions[key] = 1;
    saveAndLoad(app);
    expect(cOptions::prOptions.value(key).toInt() == 1, what + "reloads as 1");

    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>(box);
    expect(b != nullptr && b->isChecked() && b->isEnabled(), what + "ticks its box");

    if (b == nullptr) {
        return;
    }

    expect(noAlt(b->text()) == d.translate(label) && b->toolTip() == d.translate(tip), what + "has its label and tooltip");
    expect(b->property("helpTopic").toString() == topic, what + "names its guide section");
    d.getFromGUI();
    expect(engineArgs(app).contains(flag), what + "sends its flag");
    b->setChecked(false);
    d.getFromGUI();
    expect(cOptions::prOptions.value(key).toInt() == 0 && !engineArgs(app).contains(flag), what + "untick saves 0, no flag");
}

// Does WarcMaxSize survive a save and a load, show in its field, and send --warc-max-size with WARC on?
void warcMaxSize(HTTraQt *app)
{
    app->initOptions();
    expect(cOptions::prOptions.value("WarcMaxSize").toString().isEmpty(), "WarcMaxSize is empty by default");
    cOptions::prOptions["Warc"] = 1;
    expect(!engineArgs(app).contains("--warc-max-size"), "WarcMaxSize empty sends nothing");
    cOptions::prOptions["WarcMaxSize"] = "1048576";
    saveAndLoad(app);
    expect(cOptions::prOptions.value("WarcMaxSize").toString() == "1048576", "WarcMaxSize reloads its bytes");

    OptionsDialog d(app);
    QLineEdit *e = d.findChild<QLineEdit *>("editWarcMaxSize");
    expect(e != nullptr && e->text() == "1048576" && e->isEnabled(), "WarcMaxSize shows in its field");

    if (e == nullptr) {
        return;
    }

    // Both byte boxes take 19 digits, as WinHTTrack does.
    const QList<QLineEdit *> boxes = {e, d.findChild<QLineEdit *>("editSingleFileMax")};

    for (QLineEdit *box : boxes) {
        for (const QPair<QString, bool> &t : QList<QPair<QString, bool> > {{"1048576", true}, {"", true}, {"12a", false}, {"-1", false},
        {"1.5", false}, {QString(19, '9'), true}, {QString(20, '9'), false}
        }) {
            QString text = t.first;
            int pos = 0;
            const bool ok = box->validator() != nullptr && box->validator()->validate(text, pos) == QValidator::Acceptable;
            expect(ok == t.second, box->objectName().toUtf8() + (t.second ? " takes \"" : " refuses \"") + t.first.toUtf8() + "\"");
        }
    }

    // A 19-digit size past the 64-bit range is dropped at start, as WinHTTrack does.
    e->setText("9223372036854775807");
    d.getFromGUI();
    QStringList args = engineArgs(app);
    expect(args.value(args.indexOf("--warc-max-size") + 1) == "9223372036854775807", "the largest 64-bit size is sent");
    e->setText(QString(19, '9'));
    d.getFromGUI();
    expect(!engineArgs(app).contains("--warc-max-size"), "a size past the 64-bit range sends nothing");
    e->setText("1048576");

    expect(!e->toolTip().isEmpty() && e->toolTip() == d.translate(_WARC_MAX_SIZE_TIP), "WarcMaxSize has its tooltip");
    expect(e->property("helpTopic").toString() == "opt-warc-max-size", "WarcMaxSize names its guide section");
    d.getFromGUI();
    args = engineArgs(app);
    expect(args.value(args.indexOf("--warc-max-size") + 1) == "1048576" && args.contains("--warc-max-size"),
           "WarcMaxSize sends --warc-max-size 1048576");
    e->clear();
    d.getFromGUI();
    expect(!engineArgs(app).contains("--warc-max-size"), "a cleared WarcMaxSize sends nothing");
}

// Is the WARC segment size greyed while WARC is off, and ignored by the engine then?
void warcMaxSizeGreyed(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["WarcMaxSize"] = "1048576";
    expect(!engineArgs(app).contains("--warc-max-size"), "WARC off sends no --warc-max-size");
    OptionsDialog d(app);
    QLineEdit *e = d.findChild<QLineEdit *>("editWarcMaxSize");
    QCheckBox *warc = d.findChild<QCheckBox *>("checkWarc");
    QLabel *label = d.findChild<QLabel *>("labelWarcMaxSize");
    expect(noAlt(label->text()) == d.translate(_WARC_MAX_SIZE), "the segment size has its label");
    expect(!e->isEnabled() && !label->isEnabled(), "WARC off greys the segment size");
    warc->setChecked(true);
    expect(e->isEnabled() && label->isEnabled(), "ticking WARC brings the segment size back");
    warc->setChecked(false);
    expect(!e->isEnabled() && !label->isEnabled(), "unticking WARC greys the segment size");
}

// Does a single-file word in the URL box hold back the profile's --manifest, and a typed --manifest stay?
void manifestHeldBack(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["Manifest"] = 1;
    cOptions::prOptions["MailIndex"] = 1;

    for (const char *word : {"-%Z", "-%Z1", "-q%Z", "--single-file", "--single-file=on", "--single-file-max-size 5000",
                             "--single-file-max-size=5000", "-%Zs 5000"
                            }) {
        cOptions::prOptions["CurrentUrl"] = QString(QString(word) + " http://example.com/");
        const QStringList args = app->engineArguments(0);
        expect(!args.contains("--manifest"), QByteArray(word) + " in the URL box holds back --manifest");
        expect(!args.contains("--mime-html") && !args.contains("-%M"), QByteArray(word) + " in the URL box holds back the mail archive");
    }

    for (const char *word : {"-%Z0", "--single-file=0", "--single-file=off", "-*%Z*"}) {
        cOptions::prOptions["CurrentUrl"] = QString(QString(word) + " http://example.com/");
        const QStringList args = app->engineArguments(0);
        expect(args.contains("--manifest"), QByteArray(word) + " in the URL box keeps --manifest");
        expect(args.contains("--mime-html"), QByteArray(word) + " in the URL box keeps the mail archive");
    }

    cOptions::prOptions["Manifest"] = 0;
    cOptions::prOptions["SingleFile"] = 1;
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/ --manifest");
    expect(app->engineArguments(0).count("--manifest") == 1, "a --manifest typed in the URL box reaches the engine, which explains its refusal");
    cOptions::prOptions["MailIndex"] = 0;
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/ --mime-html");
    expect(app->engineArguments(0).count("--mime-html") == 1, "a --mime-html typed in the URL box reaches the engine, which explains its refusal");
}

// Does single-file grey the mail archive with the reason, keep its tick, and send no -%M?
void mailArchiveGreyed(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["SingleFile"] = 1;
    cOptions::prOptions["MailIndex"] = 1;
    QStringList args = engineArgs(app);
    expect(args.contains("--single-file") && !args.contains("--mime-html") && !args.contains("-%M"),
           "SingleFile holds back the mail archive: " + args.join(' ').toUtf8());
    cOptions::prOptions["SingleFile"] = 0;
    expect(engineArgs(app).contains("--mime-html"), "without SingleFile, the mail archive sends --mime-html");
    cOptions::prOptions["SingleFile"] = 1;
    saveAndLoad(app);
    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>("checkMailIndex");
    QCheckBox *single = d.findChild<QCheckBox *>("checkSingleFile");
    expect(!b->isEnabled() && b->isChecked(), "SingleFile greys the mail archive on load and keeps its tick");
    expect(b->toolTip() == d.translate(_MANIFEST_BLOCKED), "SingleFile gives the greyed mail archive tooltip");
    single->setChecked(false);
    expect(b->isEnabled() && b->isChecked() && b->toolTip() == d.translate(_MAIL_INDEX_TIP),
           "unticking SingleFile brings the mail archive back ticked");
    single->setChecked(true);
    expect(!b->isEnabled() && b->isChecked(), "ticking SingleFile greys the mail archive and keeps its tick");
    d.getFromGUI();
    expect(cOptions::prOptions.value("MailIndex").toInt() == 1, "SingleFile saves the mail archive tick unchanged");
}

// Does single-file grey Manifest with the reason, keep its tick, and hold back --manifest?
void manifestGreyed(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["SingleFile"] = 1;
    cOptions::prOptions["Manifest"] = 1;
    expect(!engineArgs(app).contains("--manifest"), "SingleFile holds back --manifest");
    cOptions::prOptions["SingleFile"] = 0;
    expect(engineArgs(app).contains("--manifest"), "without SingleFile, Manifest sends --manifest");
    cOptions::prOptions["SingleFile"] = 1;
    OptionsDialog d(app);
    QCheckBox *b = d.findChild<QCheckBox *>("checkManifest");
    QCheckBox *single = d.findChild<QCheckBox *>("checkSingleFile");
    expect(single->isChecked(), "SingleFile shows ticked");
    expect(!b->isEnabled() && b->isChecked(), "SingleFile greys Manifest from the profile and keeps its tick");
    expect(b->toolTip() == d.translate(_MANIFEST_BLOCKED), "SingleFile gives the greyed Manifest tooltip");
    single->setChecked(false);
    expect(b->isEnabled() && b->isChecked() && b->toolTip() == d.translate(_MANIFEST_TIP),
           "unticking SingleFile brings Manifest back ticked");
    single->setChecked(true);
    expect(!b->isEnabled() && b->isChecked(), "ticking SingleFile greys Manifest and keeps its tick");
    d.getFromGUI();
    expect(cOptions::prOptions.value("Manifest").toInt() == 1, "SingleFile saves the Manifest tick unchanged");
    single->setChecked(false);
    b->setChecked(false);
    single->setChecked(true);
    d.getFromGUI();
    expect(cOptions::prOptions.value("Manifest").toInt() == 0, "SingleFile saves an unticked Manifest off");
}

// Does a project with both boxes set still save Manifest on after OK?
void manifestKeptOnOk(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["SingleFile"] = 1;
    cOptions::prOptions["Manifest"] = 1;
    saveAndLoad(app);
    expect(cOptions::prOptions.value("Manifest").toInt() == 1, "the project loads with Manifest on");
    OptionsDialog d(app);
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(cOptions::prOptions.value("SingleFile").toInt() == 1, "OK keeps SingleFile on");
    expect(cOptions::prOptions.value("Manifest").toInt() == 1, "OK keeps Manifest on with SingleFile");
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    tmpDir = &dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    roundTrip(app, "Manifest", "checkManifest", _MANIFEST, _MANIFEST_TIP, "--manifest", "opt-manifest");
    roundTrip(app, "Events", "checkEvents", _EVENTS, _EVENTS_TIP, "--events", "opt-events");
    warcMaxSize(app);
    warcMaxSizeGreyed(app);
    manifestGreyed(app);
    manifestKeptOnOk(app);
    mailArchiveGreyed(app);
    manifestHeldBack(app);

    delete app;
    return exitCode();
}
