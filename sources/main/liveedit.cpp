// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/liveedit.h"

#include <QByteArray>
#include <vector>

#include "includes/scanrules.h"

QString refusedLiveRule(const QString &rules)
{
    for (const QString &rule : engineWords(rules)) {
        if (!hts_filter_rule_ok(rule.toUtf8().constData())) {
            return rule;
        }
    }

    return QString();
}


bool setLiveScanRules(httrackp *opt, const QString &rules)
{
    std::vector<QByteArray> bytes;
    std::vector<const char *> list;

    for (const QString &rule : engineWords(rules)) {
        bytes.push_back(rule.toUtf8());
    }

    for (const QByteArray &b : bytes) {
        list.push_back(b.constData());
    }

    list.push_back(nullptr);
    return hts_setfilters(opt, list.data()) != HTS_FALSE;
}


#ifdef HTTRACK_VERSION_NUMBER
LiveReport sendChangedOptions(QStringList &applied, const QStringList &after,
                              const std::function<hts_live_result(const QString &)> &set)
{
    LiveReport report;

    while (applied.size() < after.size()) {
        applied << QString();
    }

    for (int i = 0; i < after.size(); i++) {
        if (after[i] == applied[i]) {
            continue;
        }

        switch (set(after[i])) {
            case HTS_LIVE_OK:
            case HTS_LIVE_NOT_LIVE: // the mirror ended meanwhile
                applied[i] = after[i];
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
#endif
