// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "../sources/main/includes/qtcatalog.h"

static int failures = 0;

static void expectEq(const QString &got, const QString &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got '%s', want '%s'\n", what, qPrintable(got), qPrintable(want));
        failures++;
    }
}

static void put32(QByteArray &b, quint32 v)
{
    for (int shift = 24; shift >= 0; shift -= 8) {
        b.append(char((v >> shift) & 0xff));
    }
}

static void putSection(QByteArray &b, char tag, const QByteArray &data)
{
    b.append(tag);
    put32(b, quint32(data.size()));
    b.append(data);
}

// Writes a .qm file holding one translation in the QPlatformTheme context.
static void writeQm(const QString &path, const QByteArray &source, const QString &translation)
{
    QByteArray msg;
    QByteArray utf16;

    for (QChar c : translation) {
        utf16.append(char(c.unicode() >> 8));
        utf16.append(char(c.unicode() & 0xff));
    }

    msg.append(char(3)); // translation
    put32(msg, quint32(utf16.size()));
    msg.append(utf16);
    msg.append(char(6)); // source text
    put32(msg, quint32(source.size()));
    msg.append(source);
    msg.append(char(7)); // context
    put32(msg, 14);
    msg.append("QPlatformTheme");
    msg.append(char(1)); // end

    // Qt's elfHash of the source text and the empty comment.
    quint32 h = 0;

    for (char c : source) {
        h = (h << 4) + uchar(c);
        const quint32 g = h & 0xf0000000;

        if (g != 0) {
            h ^= g >> 24;
        }

        h &= ~g;
    }

    QByteArray hashes;
    put32(hashes, h ? h : 1);
    put32(hashes, 0);

    QByteArray qm = QByteArray::fromHex("3cb86418caef9c95cd211cbf60a1bddd");
    putSection(qm, char(0x42), hashes);
    putSection(qm, char(0x69), msg);

    QFile f(path);

    if (!f.open(QIODevice::WriteOnly) || f.write(qm) != qm.size()) {
        std::printf("FAIL: cannot write %s\n", qPrintable(path));
        failures++;
    }
}

static QString qt(const char *source)
{
    return QCoreApplication::translate("QPlatformTheme", source);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    expectEq(qtLocaleName("de"), "de", "de");
    expectEq(qtLocaleName("zh"), "zh_CN", "zh");
    expectEq(qtLocaleName("zh_TW"), "zh_TW", "zh_TW");
    expectEq(qtLocaleName("pt"), "pt_PT", "pt");
    expectEq(qtLocaleName("pt_BR"), "pt_BR", "pt_BR");
    expectEq(qtLocaleName("no"), "nb", "no");

    QTemporaryDir tmp;
    const QDir dir(tmp.path());
    writeQm(dir.filePath("qtbase_de.qm"), "Cancel", "Abbrechen");
    writeQm(dir.filePath("qt_de.qm"), "Cancel", "meta");
    writeQm(dir.filePath("qtbase_fr.qm"), "Close", "Fermer");
    writeQm(dir.filePath("qt_pt_PT.qm"), "Open", "Abrir");
    writeQm(dir.filePath("qtbase_zh_CN.qm"), "Save", QString::fromUtf8("\xe4\xbf\x9d\xe5\xad\x98"));
    QFile bad(dir.filePath("qtbase_ro.qm"));

    if (!bad.open(QIODevice::WriteOnly) || bad.write("not a catalog") < 0) {
        failures++;
    }

    bad.close();

    expectEq(qtCatalogFile("de", tmp.path()), dir.filePath("qtbase_de.qm"), "qtbase wins over qt");
    expectEq(qtCatalogFile("pt", tmp.path()), dir.filePath("qt_pt_PT.qm"), "qt_ fallback");
    expectEq(qtCatalogFile("zh", tmp.path()), dir.filePath("qtbase_zh_CN.qm"), "zh file");
    expectEq(qtCatalogFile("be", tmp.path()), "", "no file");

    if (qt("Cancel") != "Cancel" || qt("Close") != "Close") {
        std::printf("FAIL: the generated catalogs are active before any install\n");
        failures++;
    }

    // Each switch must leave only the new language's translator.
    const struct {
        const char *iso;
        bool installed;
        const char *cancel, *close, *open, *save;
    } steps[] = {
        {"de", true, "Abbrechen", "Close", "Open", "Save"},
        {"fr", true, "Cancel", "Fermer", "Open", "Save"},
        {"pt", true, "Cancel", "Close", "Abrir", "Save"},
        {"zh", true, "Cancel", "Close", "Open", "\xe4\xbf\x9d\xe5\xad\x98"},
        {"ro", false, "Cancel", "Close", "Open", "Save"},
        {"de", true, "Abbrechen", "Close", "Open", "Save"},
        {"en", false, "Cancel", "Close", "Open", "Save"},
    };

    for (const auto &s : steps) {
        if (setQtTranslation(s.iso, tmp.path()) != s.installed) {
            std::printf("FAIL: setQtTranslation(%s) returned %d\n", s.iso, !s.installed);
            failures++;
        }

        const QString at = QString("after ") + s.iso;
        expectEq(qt("Cancel"), QString::fromUtf8(s.cancel), qPrintable(QString(at + " Cancel")));
        expectEq(qt("Close"), QString::fromUtf8(s.close), qPrintable(QString(at + " Close")));
        expectEq(qt("Open"), QString::fromUtf8(s.open), qPrintable(QString(at + " Open")));
        expectEq(qt("Save"), QString::fromUtf8(s.save), qPrintable(QString(at + " Save")));
    }

    // A missing translations folder is harmless.
    if (setQtTranslation("de", dir.filePath("missing"))) {
        std::printf("FAIL: a missing folder installed a translation\n");
        failures++;
    }

    if (failures == 0) {
        std::printf("qtcatalog: all passed\n");
    }

    return failures ? 1 : 0;
}
