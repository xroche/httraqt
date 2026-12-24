// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/scanrules.h"

#include <QByteArray>
#include <QList>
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


// Drops the DROP rules from LINE, keeping the other spacing.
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


QString withoutRules(const QString &box, const QStringList &rules)
{
    QStringList lines;

    for (const QString &line : box.split('\n')) {
        const QString kept = keepRulesInLine(line, rules);

        if (!kept.isEmpty()) {
            lines << kept;
        }
    }

    return lines.join('\n');
}


QString applyRulePreset(const QString &box, const QString &preset, bool checked)
{
    const QString kept = withoutRules(box, engineWords(preset));

    if (!checked) {
        return kept;
    }

    return kept.isEmpty() ? preset : kept + '\n' + preset;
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
            case 0: // file names with extension, typed with or without "*."
                rule = "*." + (k.startsWith("*.") ? k.mid(2) : k);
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
                rule = "*[name].*[name]" + k + "*[name].*[name]/*";
                break;

            case 7: // links from this host
                rule = k + "/*";
                break;

            case 8: // links containing
                rule = "*" + k + "*";
                break;

            case 9: // this link, which must not read as options once signed '-'
                if (hts_rule_would_be_read_as_opt(("-" + k).toUtf8().constData())) {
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


QString addRules(const QString &box, const QStringList &rules)
{
    QStringList drop;

    for (const QString &r : rules) {
        drop << "+" + r.mid(1) << "-" + r.mid(1);
    }

    const QString kept = withoutRules(box, drop);
    QString added = rules.join(' ');

    if (!kept.isEmpty()) {
        added += " " + kept;
    }

    return added;
}


// Is w[colon] a port separator, as in "host:80/x@y", rather than the start of a password?
static bool isPort(const QString &w, int colon, int at)
{
    int end = w.indexOf('/', colon);
    end = end < 0 ? w.size() : end;

    if (end > at || end == colon + 1) {
        return false;
    }

    for (int i = colon + 1; i < end; i++) {
        if (!w[i].isDigit()) {
            return false;
        }
    }

    return true;
}


QString shownLaunchWord(const QString &word)
{
    QString w = word;
    const int firstAt = w.indexOf('@');
    const int scheme = w.indexOf("://");
    const int start = w.startsWith("//") ? 2 : scheme >= 0 && (firstAt < 0 || scheme < firstAt) ? scheme + 3 : 0;
    const int colon = w.indexOf(':', start);
    const int slash = w.indexOf('/', start);
    const int at = colon < 0 ? -1 : w.indexOf('@', colon);

    if (at > colon && (slash < 0 || slash > colon) && !isPort(w, colon, at)) {
        // a password may hold '@' and '/', so it runs to the last '@' before the host's '/'
        const int end = w.indexOf('/', at);
        const int last = w.lastIndexOf('@', end < 0 ? -1 : end - 1);
        w.replace(colon + 1, last - colon - 1, "***");
    }

    QString shown;

    for (int i = 0; i < w.size(); i++) {
        char32_t u = w[i].unicode();

        if (w[i].isHighSurrogate() && i + 1 < w.size() && w[i + 1].isLowSurrogate()) {
            u = QChar::surrogateToUcs4(w[i], w[i + 1]);
        }

        const QChar::Category cat = QChar::category(u);

        if (cat == QChar::Other_Control || cat == QChar::Other_Format || cat == QChar::Separator_Line
                || cat == QChar::Separator_Paragraph) {
            shown += "<U+" + QString::number(u, 16).toUpper().rightJustified(4, '0') + ">";
        } else {
            shown += QString::fromUcs4(&u, 1);
        }

        if (u > 0xFFFF) {
            i++;
        }
    }

    if (shown.size() <= 80) {
        return shown;
    }

    // keep both ends readable, and never split a surrogate pair
    int left = 40, right = 37;

    if (shown[left - 1].isHighSurrogate()) {
        left--;
    }

    if (shown[shown.size() - right].isLowSurrogate()) {
        right--;
    }

    return shown.left(left) + "..." + shown.right(right);
}


QString wrappableWord(const QString &word)
{
    QString res;
    int run = 0;

    for (int i = 0; i < word.size(); i++) {
        res += word[i];

        if (++run >= 20 && i + 1 < word.size() && !word[i].isHighSurrogate()) {
            res += QChar(0x200B);
            run = 0;
        }
    }

    return res;
}


QString refusedLaunchWord(const QString &field)
{

    for (const QString &w : engineWords(field)) {
        if (hts_check_option(w.toUtf8().constData()) != HTS_LIVE_OK) {
            return shownLaunchWord(w);
        }
    }

    return QString();
}


QStringList dangerousLaunchWords(const QString &field)
{
    const QStringList words = engineWords(field);
    QList<QByteArray> bytes;
    QList<const char *> ptrs;

    for (const QString &w : words) {
        bytes << w.toUtf8();
    }

    for (const QByteArray &b : bytes) {
        ptrs << b.constData();
    }

    QList<hts_boolean> marks(words.size(), HTS_FALSE);

    if (!hts_words_dangerous(int(ptrs.size()), ptrs.constData(), marks.data())) {
        return QStringList();
    }

    QStringList shown;

    for (int i = 0; i < words.size(); i++) {
        if (marks[i]) {
            shown << shownLaunchWord(words[i]);
        }
    }

    // a flagged field must never pass as clean
    return shown.isEmpty() ? QStringList(shownLaunchWord(field)) : shown;
}


QString launchWordList(const QStringList &words, const QString &andMore)
{
    const int max = 10;
    QStringList lines;

    for (const QString &w : words.mid(0, max)) {
        lines << wrappableWord(w);
    }

    if (words.size() > max) {
        lines << andMore.arg(words.size() - max);
    }

    return lines.join('\n');
}
