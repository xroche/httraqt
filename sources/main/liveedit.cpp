// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/liveedit.h"

#include <QByteArray>
#include <vector>

#include "includes/options.h"

// Converts the engine's word array to a list and frees it.
static QStringList takeWords(char **argv)
{
    QStringList words;

    for (char **w = argv; w != nullptr && *w != nullptr; w++) {
        words << QString::fromUtf8(*w);
    }

    hts_winprofile_argv_free(argv);
    return words;
}


// Returns the words hts_winprofile_argv() makes of a profile whose only key is WildCardFilters=BOX,
// and in @p dropped, if not null, the words of BOX it refused.
static std::optional<QStringList> winprofileWords(const QString &box, QStringList *dropped = nullptr)
{
    QString value = box;
    cOptions::profile_code(value);
    const QByteArray text = ("Charset=UTF-8\r\nWildCardFilters=" + value + "\r\n").toUtf8(); // else Windows reads ANSI
    char **refused = nullptr;
    char **argv = hts_winprofile_argv_dropped(text.constData(), text.size(), nullptr, &refused);
    const QStringList refusedWords = takeWords(refused);

    if (argv == nullptr) { // a line too long, for example
        return std::nullopt;
    }

    if (dropped != nullptr) {
        *dropped = refusedWords;
    }

    return takeWords(argv);
}


QStringList droppedScanWords(const QString &box)
{
    QStringList dropped;
    (void) winprofileWords(box, &dropped);
    return dropped;
}


QStringList newDroppedScanWords(const QString &before, const QString &after)
{
    const QStringList old = droppedScanWords(before);
    QStringList added;

    for (const QString &w : droppedScanWords(after)) {
        if (!old.contains(w)) {
            added << w;
        }
    }

    return added;
}


std::optional<QStringList> scanRulesOf(const QString &box)
{
    const std::optional<QStringList> defaults = winprofileWords(QString());
    const std::optional<QStringList> words = winprofileWords(box);

    if (!defaults || !words) {
        return std::nullopt;
    }

    QStringList rules;

    for (const QString &w : words->mid(defaults->size())) { // the box's words follow the defaults
        if (w.startsWith('+') || w.startsWith('-')) { // the others are addresses
            rules << w;
        }
    }

    return rules;
}


bool setLiveScanRules(httrackp *opt, const QStringList &rules)
{
    std::vector<QByteArray> bytes;
    std::vector<const char *> list;

    for (const QString &rule : rules) {
        bytes.push_back(rule.toUtf8());
    }

    for (const QByteArray &b : bytes) {
        list.push_back(b.constData());
    }

    list.push_back(nullptr);
    return hts_setfilters(opt, list.data()) != HTS_FALSE;
}


bool sendChangedRules(httrackp *opt, const QString &before, const QString &after)
{
    if (after == before) {
        return true; // untouched, so nothing to send even if unreadable
    }

    const std::optional<QStringList> rules = scanRulesOf(after);

    if (!rules) {
        return false;
    }

    return rules == scanRulesOf(before) || setLiveScanRules(opt, *rules); // hts_setfilters() replaces every rule
}


bool liveRulesUnreadable(const QString &opened, const QString &edited)
{
    return edited != opened && !scanRulesOf(edited); // an untouched box is never sent
}


QString liveRefusedRule(const QString &opened, const QString &edited)
{
    if (edited == opened) {
        return QString(); // an untouched box is never sent
    }

    QByteArray text = edited.toUtf8();
    QByteArray token(text.size() + 1, '\0'); // so hts_scan_token() never truncates a token
    char *cur = text.data();

    while (*cur != '\0') {
        (void) hts_scan_token(&cur, token.data(), token.size());

        if (token[0] != '\0' && !hts_filter_rule_ok(token.constData())) {
            return QString::fromUtf8(token.constData());
        }
    }

    return QString();
}


LiveReport sendChangedOptions(QStringList &applied, const QStringList &after,
                              const std::function<hts_live_result(const QString &)> &set)
{
    LiveReport report;

    applied.resize(after.size());

    for (int i = 0; i < after.size(); i++) {
        if (after[i] == applied[i]) {
            continue;
        }

        switch (set(after[i])) {
            case HTS_LIVE_OK:
                applied[i] = after[i];
                break;

            case HTS_LIVE_NOT_LIVE: // not in the mirror yet, or any more: the next OK sends it again
                break;

            case HTS_LIVE_CLAMPED:
                applied[i] = after[i];
                report.lowered << after[i];
                break;

            case HTS_LIVE_UNKNOWN:
            case HTS_LIVE_BAD_VALUE:
                report.refused << after[i];
                break;
        }
    }

    return report;
}
