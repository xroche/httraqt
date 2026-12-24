// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/scanrules.h"
#include "includes/cmdquote.h"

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


// Masks the password of a plain "[scheme://]user:password@host" login, and returns any other word whole.
static QString maskedLogin(const QString &word)
{
    static const QString scheme = "(?:[A-Za-z][A-Za-z0-9+.-]*://|//)?";
    static const QString user = "[A-Za-z0-9](?:(?![:/?#\\\\@])[!-~])*";
    static const QString password = "(?:(?![/?#\\\\@%])[!-~])+";
    static const QString host = "@[^@/?#\\\\]*(?:[/?#\\\\].*)?";
    static const QRegularExpression login("^(" + scheme + user + ":)" + password + "(" + host + ")$",
                                          QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = login.match(word);

    return m.hasMatch() ? m.captured(1) + "***" + m.captured(2) : word;
}


// Should a message box show code point u as <U+XXXX>, because it is invisible or looks like a space?
static bool isInvisible(char32_t u)
{
    switch (QChar::category(u)) {
    case QChar::Other_Control:
    case QChar::Other_Format:
    case QChar::Other_Surrogate:
    case QChar::Other_PrivateUse:
    case QChar::Other_NotAssigned:
    case QChar::Separator_Line:
    case QChar::Separator_Paragraph:
        return true;

    case QChar::Separator_Space:
        return u != ' ';

    default:
        break;
    }

    // default-ignorable letters and marks: Hangul fillers, the grapheme joiner, variation selectors
    return u == 0x034F || u == 0x115F || u == 0x1160 || u == 0x17B4 || u == 0x17B5 || u == 0x3164 || u == 0xFFA0
           || (u >= 0x180B && u <= 0x180F) || (u >= 0xFE00 && u <= 0xFE0F) || (u >= 0xE0100 && u <= 0xE01EF);
}


QString shownLaunchWord(const QString &word)
{
    const QString w = maskedLogin(word);
    QString shown;

    for (int i = 0; i < w.size(); i++) {
        char32_t u = w[i].unicode();

        if (w[i].isHighSurrogate() && i + 1 < w.size() && w[i + 1].isLowSurrogate()) {
            u = QChar::surrogateToUcs4(w[i], w[i + 1]);
        }

        if (isInvisible(u)) {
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


// The words of @p field as hts_main2() gets them, after the quoting and the split of the launch.
static QList<QByteArray> launchedWords(const QString &field)
{
    QStringList quoted;

    for (const QString &w : engineWords(field)) {
        quoted << quoteCommandArg(w);
    }

    int argc = 0;
    char **argv = hts_split_command("httraqt", quoted.join(' ').toUtf8().constData(), &argc);
    QList<QByteArray> words;

    if (argv != nullptr) {
        for (int i = 1; i < argc; i++) {
            words << QByteArray(argv[i]);
        }

        hts_free(argv);
    }

    return words;
}


QString refusedLaunchWord(const QString &field)
{
    for (const QByteArray &w : launchedWords(field)) {
        if (hts_check_option(w.constData()) != HTS_LIVE_OK) {
            return shownLaunchWord(exactUtf8(w.constData()));
        }
    }

    return QString();
}


QStringList dangerousLaunchWords(const QString &field)
{
    const QList<QByteArray> words = launchedWords(field);
    QList<const char *> ptrs;

    for (const QByteArray &w : words) {
        ptrs << w.constData();
    }

    QList<hts_boolean> marks(words.size(), HTS_FALSE);

    if (!hts_words_dangerous(int(ptrs.size()), ptrs.constData(), marks.data())) {
        return QStringList();
    }

    QStringList shown;

    for (int i = 0; i < words.size(); i++) {
        if (marks[i]) {
            shown << shownLaunchWord(exactUtf8(words[i].constData()));
        }
    }

    // defensive: an engine that flags the box without marking a word still refuses it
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
