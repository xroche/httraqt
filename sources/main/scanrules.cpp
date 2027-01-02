// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/scanrules.h"
#include "includes/cmdquote.h"

#include <QByteArray>
#include <QList>
#include <QRegularExpression>

const char rulePresetImages[] = "+*.gif +*.jpg +*.jpeg +*.png +*.tif +*.bmp";
const char rulePresetArchives[] = "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe";
const char rulePresetMovies[] = "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 "
                                "+*.rm +*.wav +*.vob +*.qt +*.vid +*.ac3 +*.wma +*.wmv";

bool isEngineBlank(QChar c)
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


// Can the engine copy @p word? It puts "http://" before an address with no scheme it knows.
static bool copiableAddress(const QString &word)
{
    static const QRegularExpression known("^(http|https|ftp|file):(//)?", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression other("^[A-Za-z][A-Za-z0-9+.-]*://");
    static const QRegularExpression hostAndPort("^(\\[[^\\]]*\\]|[^:\\[\\]]+)(:([0-9]*))?$");
    const QRegularExpressionMatch m = known.match(word);

    if (m.hasMatch() ? m.captured(1).toLower() == "file" : other.match(word).hasMatch()) {
        return m.hasMatch();
    }

    // As the engine reads it: "//host" is "http://host", and the login runs to the last '@' before the first '/'.
    QString rest = word.mid(m.hasMatch() ? m.capturedLength() : word.startsWith("//") ? 2 : 0);
    rest = rest.mid(rest.left(rest.indexOf('/')).lastIndexOf('@') + 1); // left(-1) is the whole string
    const QRegularExpressionMatch host = hostAndPort.match(rest.section(QRegularExpression("[/?#\\\\]"), 0, 0));
    bool ok = false;
    const int port = host.captured(3).toInt(&ok);
    return host.hasMatch() && (host.captured(3).isEmpty() || (ok && port >= 1 && port <= 65535));
}


QString refusedAddress(const QString &box, int *at)
{
    const int n = box.size();
    bool optionValue = false;

    for (int i = 0; i < n;) {
        while (i < n && isEngineBlank(box[i])) {
            i++;
        }

        const int start = i;

        while (i < n && !isEngineBlank(box[i])) {
            i++;
        }

        const QString word = box.mid(start, i - start);
        const bool rule = word.startsWith('+') || word.startsWith('-');

        if (!word.isEmpty() && !rule && !optionValue && !copiableAddress(word)) {
            if (at != nullptr) {
                *at = start;
            }

            return word;
        }

        // A filter holds '*', '/' or '.', so this is an option, and the next word may be its value.
        optionValue = word.startsWith('-') && !word.contains(QRegularExpression("[*/.]"));
    }

    return QString();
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
    QString kept = withoutRules(box, engineWords(preset));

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

    // The engine applies the last matching rule, so new rules go last to win.
    const QString kept = withoutRules(box, drop);
    const QString added = rules.join('\n'); // one rule per line, as WinHTTrack adds them

    return kept.isEmpty() ? added : kept + '\n' + added;
}


// Should a message box show code point u as typed? Any other may be invisible or look like something else.
static bool shownAsTyped(char32_t u)
{
    if (u < 0x80) {
        return u >= 0x20 && u < 0x7F;
    }

    // Hangul fillers are letters that render blank.
    if (u == 0x115F || u == 0x1160 || u == 0x3164 || u == 0xFFA0) {
        return false;
    }

    switch (QChar::category(u)) {
    case QChar::Letter_Uppercase:
    case QChar::Letter_Lowercase:
    case QChar::Letter_Titlecase:
    case QChar::Letter_Modifier:
    case QChar::Letter_Other:
    case QChar::Number_DecimalDigit:
    case QChar::Number_Letter:
    case QChar::Number_Other:
        return true;

    default:
        return false;
    }
}


QString shownLaunchWord(const QString &w, const QString &notShown)
{
    QString shown;
    int count = 0;
    int i = 0;

    for (; i < w.size() && count < 1000; i++, count++) {
        char32_t u = w[i].unicode();

        if (w[i].isHighSurrogate() && i + 1 < w.size() && w[i + 1].isLowSurrogate()) {
            u = QChar::surrogateToUcs4(w[i], w[i + 1]);
        }

        if (shownAsTyped(u)) {
            shown += QString::fromUcs4(&u, 1);
        } else {
            shown += "<U+" + QString::number(u, 16).toUpper().rightJustified(4, '0') + ">";
        }

        if (u > 0xFFFF) {
            i++;
        }
    }

    if (i < w.size()) {
        shown += " " + notShown.arg(QStringView(w).mid(i).toUcs4().size());
    }

    return shown;
}


// The words of @p field as hts_main2() gets them.
static QList<QByteArray> launchedWords(const QString &field)
{
    return commandArgv("httraqt", engineWords(field)).mid(1);
}


QString refusedLaunchWord(const QString &field, const QString &notShown)
{
    for (const QByteArray &w : launchedWords(field)) {
        if (hts_check_option(w.constData()) != HTS_LIVE_OK) {
            return shownLaunchWord(exactUtf8(w.constData()), notShown);
        }
    }

    return QString();
}


QStringList dangerousLaunchWords(const QString &field, const QString &notShown)
{
    const QList<QByteArray> words = launchedWords(field);
    QList<const char *> ptrs;

    for (const QByteArray &w : words) {
        ptrs << w.constData();
    }

    QList<hts_boolean> marks(words.size(), HTS_FALSE);
    hts_init(); // the check may run before any mirror

    if (!hts_words_dangerous(int(ptrs.size()), ptrs.constData(), marks.data())) {
        return QStringList();
    }

    QStringList shown;

    for (int i = 0; i < words.size(); i++) {
        if (marks[i]) {
            shown << shownLaunchWord(exactUtf8(words[i].constData()), notShown);
        }
    }

    // defensive: refuse a flagged box even if no word is marked
    return shown.isEmpty() ? QStringList(shownLaunchWord(field, notShown)) : shown;
}


QString launchWordList(const QStringList &words, const QString &andMore, int max)
{
    QStringList lines;

    // left to right, so a right-to-left letter cannot reorder the word
    for (const QString &w : words.mid(0, max)) {
        lines << QChar(0x202D) + w + QChar(0x202C);
    }

    if (words.size() > max) {
        lines << andMore.arg(words.size() - max);
    }

    // a blank line, so a wrapped word cannot pass for two
    return lines.join("\n\n");
}
