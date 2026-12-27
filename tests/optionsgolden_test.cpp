// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Pins what each profile in tests/profiles loads to, and what it sends the engine.
// HTTRAQT_GOLDEN_WRITE=1 rewrites the .golden files.

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include "options.h"
#include "wini.h"

static QString escaped(QString s)
{
    s.replace('\\', "\\\\").replace('\r', "\\r").replace('\n', "\\n").replace('\t', "\\t");
    return s;
}

static QString valueText(const QVariant &v)
{
    return v.typeId() == QMetaType::Double ? QString::number(v.toDouble(), 'g', 17) : v.toString();
}

// The build's OS, engine version and UI language change these, so they print as names.
static QString portable(QString s)
{
    // Only the osID value: a profile can hold the same OS text in its own BrowserID.
    const QString os = cOptions::defaultOption("osID").toString();
    s.replace("osID=" + os, "osID=@OS@");
    s.replace("osID\tQString\t" + os, "osID\tQString\t@OS@");
    s.replace(HTS_DEFAULT_USER_AGENT, "@AGENT@");
    s.replace(HTS_DEFAULT_FOOTER, "@FOOTER@");
    return s;
}

// The engine's own defaults move with httrack master, so they print as @ENGINE@.
static QStringList engineMasked(QStringList l)
{
    httrackp *def = hts_create_opt();
    const QStringList defaults = {"-c" + QString::number(def->maxsoc), "-T" + QString::number(def->timeout),
                                  "-J" + QString::number(def->rateout), "-R" + QString::number(def->retry),
                                  "-A" + QString::number(def->maxrate), "-%c" + QString::number(def->maxconn)
                                 };
    hts_free_opt(def);

    for (QString &a : l) {
        for (const QString &d : defaults) {
            if (a == d) {
                a = a.left(a.indexOf(QRegularExpression("[0-9]"))) + "@ENGINE@";
            }
        }
    }

    return l;
}

static QString list(const QStringList &l)
{
    QString out;

    for (const QString &w : l) {
        out += escaped(w) + "\n";
    }

    return out;
}

static QString dump(const QString &ini, QSettings::Format format, const QString &savePath)
{
    cOptions o;
    QString out;
    cOptions::prOptions.clear();
    {
        QSettings s(ini, format);
        o.loadOptions(&s);
    }

    out += "== loaded map\n";

    for (auto it = cOptions::prOptions.cbegin(); it != cOptions::prOptions.cend(); ++it) {
        out += it.key() + "\t" + it.value().typeName() + "\t" + escaped(valueText(it.value())) + "\n";
    }

    out += "== profileText\n" + escaped(QString::fromUtf8(o.profileText())) + "\n";
    {
        QSettings s(savePath, format);
        o.saveOptions(&s, false);
    }
    QFile saved(savePath);
    out += "== saved\n" + (saved.open(QIODevice::ReadOnly) ? escaped(QString::fromUtf8(saved.readAll())) : "(not saved)") + "\n";
    out += "== liveOptionArgs\n" + list(engineMasked(o.liveOptionArgs()));
    out += "== liveOptionKeys\n" + list(o.liveOptionKeys());

    // Without a URL the engine gets nothing.
    if (cOptions::prOptions["CurrentUrl"].toString().trimmed().isEmpty() && cOptions::prOptions["CurrentURLList"].toString().trimmed().isEmpty()) {
        cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    }

    for (int n = 0; n <= 6; n++) {
        out += QString("== engineArguments(%1)\n").arg(n) + list(o.engineArguments(n));
    }

    return portable(out);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::printf("usage: %s <profiles dir>\n", argv[0]);
        return 2;
    }

    const QSettings::Format format = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);
    const bool write = qEnvironmentVariableIntValue("HTTRAQT_GOLDEN_WRITE") == 1;
    QTemporaryDir tmp;
    const QDir dir(QString::fromLocal8Bit(argv[1]));
    const QStringList inis = dir.entryList({"*.ini"}, QDir::Files, QDir::Name);
    int failures = 0;
    int count = 0;

    for (const QString &name : inis) {
        const QString got = dump(dir.filePath(name), format, tmp.filePath(QString("saved%1.ini").arg(count++)));
        QFile golden(dir.filePath(QString(name).replace(".ini", ".golden")));

        if (write) {
            if (!golden.open(QIODevice::WriteOnly) || golden.write(got.toUtf8()) < 0) {
                qWarning("cannot write %s", qPrintable(golden.fileName()));
                return 1;
            }
            continue;
        }

        const QByteArray want = golden.open(QIODevice::ReadOnly) ? golden.readAll() : QByteArray();

        if (got.toUtf8() != want) {
            const QStringList g = got.split('\n');
            const QStringList w = QString::fromUtf8(want).split('\n');
            int i = 0;

            while (i < g.size() && i < w.size() && g[i] == w[i]) {
                i++;
            }

            std::printf("FAIL: %s line %d (HTTRAQT_GOLDEN_WRITE=1 refreshes the .golden files)\n  got:  %s\n  want: %s\n", qPrintable(name), i + 1,
                        qPrintable(g.value(i)), qPrintable(w.value(i)));
            failures++;
        }
    }

    if (inis.size() < 7) {
        std::printf("FAIL: only %d profiles in %s\n", static_cast<int>(inis.size()), argv[1]);
        failures++;
    }

    return failures != 0;
}
