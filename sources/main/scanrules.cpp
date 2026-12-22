// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/scanrules.h"

#include <QByteArray>
#include <QRegularExpression>

// The bytes hts_scan_token() ends a word on.
static bool isEngineBlank(QChar c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}


QStringList engineWords(const QString &text)
{
    QStringList words;
    const int n = text.size();

    for (int i = 0; i < n;) {
        while (i < n && isEngineBlank(text[i])) {
            i++;
        }

        const int start = i;

        while (i < n && !isEngineBlank(text[i])) {
            i++;
        }

        if (i > start) {
            words << text.mid(start, i - start);
        }
    }

    return words;
}


bool rulesHoldRule(const QString &list, const QString &rule)
{
    return engineWords(list).contains(rule);
}


bool rulesHoldPreset(const QString &box, const QString &preset)
{
    const QStringList rules = engineWords(preset);
    const QStringList held = engineWords(box);

    if (rules.isEmpty()) {
        return false;
    }

    for (const QString &rule : rules) {
        if (!held.contains(rule)) {
            return false;
        }
    }

    return true;
}


// Returns LINE without the rules in DROP, the spacing typed between the others kept.
static QString keepRulesInLine(const QString &line, const QStringList &drop)
{
    const int n = line.size();
    QString kept;
    int i = 0;

    while (i < n && isEngineBlank(line[i])) {
        i++;
    }

    QString gap = line.left(i); // the indent, kept only before the first rule
    bool first = true;

    while (i < n) {
        const int start = i;

        while (i < n && !isEngineBlank(line[i])) {
            i++;
        }

        const QString rule = line.mid(start, i - start);
        const int end = i;

        while (i < n && isEngineBlank(line[i])) {
            i++;
        }

        if (!drop.contains(rule)) {
            if (first || !kept.isEmpty()) {
                kept += gap;
            }

            kept += rule;
        }

        first = false;
        gap = line.mid(end, i - end);
    }

    return kept;
}


QString applyRulePreset(const QString &box, const QString &preset, bool checked)
{
    const QStringList drop = engineWords(preset);
    QStringList lines;

    for (const QString &line : box.split('\n')) {
        const QString kept = keepRulesInLine(line, drop);

        if (!kept.isEmpty()) {
            lines << kept;
        }
    }

    if (checked) {
        lines << preset;
    }

    return lines.join('\n');
}


// Would the engine read ARG, a word starting with '-', as options rather than as a scan rule?
static bool readAsOptions(const QString &arg)
{
#ifdef HTTRACK_VERSION_NUMBER
    return hts_rule_would_be_read_as_opt(arg.toUtf8().constData()) != HTS_FALSE;
#else
    // the engine's own test, for engines that do not export it
    return arg.startsWith('-') && (arg.contains('%') || !(arg.contains('/') || arg.contains('*') || arg.contains('.')));
#endif
}


bool rulesForKeywords(int type, bool accept, const QString &field, QStringList &rules)
{
    const QString sign = accept ? "+" : "-";

    rules.clear();

    if (type == 10) { // every link: no keyword is read
        rules << sign + "*";
        return true;
    }

    static const QRegularExpression separators("[ ,\\t\\n\\v\\f\\r]+");
    const QStringList keywords = field.split(separators, Qt::SkipEmptyParts);
    bool every = !keywords.isEmpty();

    for (const QString &k : keywords) {
        QString rule;

        switch (type) {
            case 0: // file names with extension
                rule = "*." + k;
                break;

            case 1: // file names containing
                rule = "*/*" + k + "*";
                break;

            case 2: // this file name
                rule = "*/" + k;
                break;

            case 3: // folder names containing
                rule = "*/*" + k + "*/*";
                break;

            case 4: // this folder name
                rule = "*/" + k + "/*";
                break;

            case 5: // links on this domain
                rule = "*[name]." + k + "/*";
                break;

            case 6: // links on domains containing
                rule = "*[name].*[name]" + k + "[name].*[name]/*";
                break;

            case 7: // links from this host
                rule = k + "/*";
                break;

            case 8: // links containing
                rule = "*" + k + "*";
                break;

            case 9: // this link, which must not read as options once signed '-'
                if (readAsOptions("-" + k)) {
                    every = false;
                    continue;
                }

                rule = k;
                break;

            default:
                return false;
        }

        rules << sign + rule;
    }

    return every;
}


QString refusedLaunchWord(const QStringList &words)
{
#ifdef HTTRACK_VERSION_NUMBER

    for (const QString &w : words) {
        if (hts_check_option(w.toUtf8().constData()) != HTS_LIVE_OK) {
            return w;
        }
    }

#else
    Q_UNUSED(words);
#endif
    return QString();
}
