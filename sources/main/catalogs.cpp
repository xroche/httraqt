// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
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
        } else if (c != 'r') {
            res += c;
        }
    }

    res.replace("&amp;", "&").replace("&gt;", ">").replace("&lt;", "<");
    // Some catalogs spell it WINHTTrack.
    static const QRegularExpression win("winhttrack", QRegularExpression::CaseInsensitiveOption);
    res.replace(win, "HTTraQt");

    static const QRegularExpression drive("(^|[^A-Za-z])[Cc]:[\\\\/]");
    const QRegularExpressionMatch m = drive.match(res);

    if (m.hasMatch()) {
        res.replace('\\', '/');
        res.replace(m.capturedEnd() - 3, 2, QDir::homePath());
    }

    return res;
}

QHash<QString, QString> readEnginePairs(const QString &file)
{
    const QStringList lines = readLines(file);
    QHash<QString, QString> pairs;

    for (int i = 0; i + 1 < lines.size(); i += 2) {
        const QString key = decodeCatalogText(lines[i]);
        const QString value = decodeCatalogText(lines[i + 1]);

        // An untranslated pair repeats the English. The engine keeps the first of a repeated key.
        if (!value.trimmed().isEmpty() && value != key && !pairs.contains(key)) {
            pairs.insert(key, value);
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
        auto same = std::find_if(list.begin(), list.end(), [&fi](const LangCatalog &c) {
            return c.fileBase == fi.completeBaseName();
        });

        if (same != list.end()) {
            same->utfFile = fi.filePath();
            continue;
        }

        const QStringList head = readLines(fi.filePath(), 16);
        const QString name = headerValue(head, "LANGUAGE_NAME");
        // Some .utf files carry a country code, and "cs" there is Chinese.
        static const QHash<QString, QString> isos = {{"cz", "cs"}, {"cs", "zh"}, {"ct", "zh_TW"}, {"jp", "ja"}, {"si", "sl"}, {"ua", "uk"}};
        const QString iso = headerValue(head, "LANGUAGE_ISO");

        if (!name.isEmpty()) {
            list.append({name, isos.value(iso, iso), fi.completeBaseName(), QString(), fi.filePath()});
        }
    }

    return list;
}

int findCatalog(const QVector<LangCatalog> &catalogs, const QString &saved)
{
    for (int i = 0; i < catalogs.size(); i++) {
        if (catalogs[i].fileBase.compare(saved, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }

    // Older versions saved the menu name.
    for (int i = 0; i < catalogs.size(); i++) {
        if (catalogs[i].name == saved) {
            return i;
        }
    }

    return -1;
}

int pickCatalog(const QVector<LangCatalog> &catalogs, const QString &saved, const QLocale &locale)
{
    int at = findCatalog(catalogs, saved);

    if (at < 0) {
        at = catalogForLocale(catalogs, locale);
    }

    return at < 0 ? findCatalog(catalogs, "English") : at;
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
