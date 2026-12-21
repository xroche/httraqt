// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include "catalogs.h"

// The catalogs are pairs of lines, the LANGUAGE_* header included.
static QStringList readLines(const QString &file, int max = -1)
{
    QFile f(file);
    QStringList lines;

    if (!f.open(QIODevice::ReadOnly)) {
        return lines;
    }

    while (!f.atEnd() && (max < 0 || lines.size() < max)) {
        QString l = QString::fromUtf8(f.readLine());

        while (l.endsWith('\n') || l.endsWith('\r')) {
            l.chop(1);
        }

        lines << l;
    }

    return lines;
}

static QString headerValue(const QStringList &lines, const QString &key)
{
    for (int i = 0; i + 1 < lines.size(); i += 2) {
        if (lines[i] == key) {
            return lines[i + 1].trimmed();
        }
    }

    return QString();
}

QString decodeCatalogText(const QString &s)
{
    QString res;
    res.reserve(s.size());

    for (int i = 0; i < s.size(); i++) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            res += s[i];
            continue;
        }

        const QChar c = s[++i];

        if (c == 'n') {
            res += '\n';
        } else if (c == 't') {
            res += '\t';
        } else if (c == 'r') {
            // \r\n is one line break.
        } else {
            res += c;
        }
    }

    res.replace("&amp;", "&").replace("&gt;", ">").replace("&lt;", "<");
    res.replace("WinHTTrack", "HTTraQt").replace("winhttrack", "httraqt");

    const int drive = res.indexOf(":\\");

    if (drive > 0 && (res[drive - 1] == 'C' || res[drive - 1] == 'c')) {
        res.replace('\\', '/');
        res.replace(drive - 1, 2, QDir::homePath());
    }

    return res;
}

QHash<QString, QString> readEnginePairs(const QString &file)
{
    const QStringList lines = readLines(file);
    QHash<QString, QString> pairs;

    for (int i = 0; i + 1 < lines.size(); i += 2) {
        if (!lines[i + 1].trimmed().isEmpty()) {
            pairs.insert(decodeCatalogText(lines[i]), decodeCatalogText(lines[i + 1]));
        }
    }

    return pairs;
}

QVector<LangCatalog> listCatalogs(const QStringList &engineDirs, const QString &utfDir)
{
    QVector<LangCatalog> list;

    for (const QString &dir : engineDirs) {
        const QFileInfoList files = QDir(dir).entryInfoList(QStringList("*.txt"), QDir::Files, QDir::Name);

        for (const QFileInfo &fi : files) {
            const QStringList head = readLines(fi.filePath(), 16);
            const QString name = headerValue(head, "LANGUAGE_NAME");

            if (!name.isEmpty()) {
                list.append({name, headerValue(head, "LANGUAGE_ISO"), fi.completeBaseName(), fi.filePath(), QString()});
            }
        }

        if (!list.isEmpty()) {
            break;
        }
    }

    if (utfDir.isEmpty()) {
        return list;
    }

    const QFileInfoList utfs = QDir(utfDir).entryInfoList(QStringList("*.utf"), QDir::Files, QDir::Name);

    for (const QFileInfo &fi : utfs) {
        const int at = findCatalog(list, fi.completeBaseName());

        if (at >= 0 && list[at].fileBase == fi.completeBaseName()) {
            list[at].utfFile = fi.filePath();
            continue;
        }

        const QStringList head = readLines(fi.filePath(), 16);
        const QString name = headerValue(head, "LANGUAGE_NAME");

        if (!name.isEmpty()) {
            list.append({name, headerValue(head, "LANGUAGE_ISO"), fi.completeBaseName(), QString(), fi.filePath()});
        }
    }

    return list;
}

int findCatalog(const QVector<LangCatalog> &catalogs, const QString &saved)
{
    for (int i = 0; i < catalogs.size(); i++) {
        if (catalogs[i].name == saved) {
            return i;
        }
    }

    // A setting saved before the engine catalogs holds the English name, which is the file base name.
    for (int i = 0; i < catalogs.size(); i++) {
        if (catalogs[i].fileBase.compare(saved, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }

    return -1;
}

int catalogForLocale(const QVector<LangCatalog> &catalogs, const QLocale &locale)
{
    QString full = locale.name();
    QString lang = full.section('_', 0, 0);

    // The catalogs name these two by the macrolanguage.
    if (locale.language() == QLocale::Chinese) {
        full = locale.script() == QLocale::TraditionalChineseScript ? "zh_TW" : "zh";
    } else if (lang == "nb" || lang == "nn") {
        lang = "no";
    }

    for (const QString &want : {full, lang}) {
        for (int i = 0; i < catalogs.size(); i++) {
            if (catalogs[i].iso.compare(want, Qt::CaseInsensitive) == 0) {
                return i;
            }
        }
    }

    return -1;
}
