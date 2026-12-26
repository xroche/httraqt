// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFileInfo>
#include "resourcedirs.h"

// Packaged help and catalogs sit next to the .exe on Windows, as in WinHTTrack, and in Resources on macOS.
#ifdef _WIN32
#define PACKAGED_HELP "/html"
#define PACKAGED_LANG "/lang"
#else
#define PACKAGED_HELP "/../Resources/help"
#define PACKAGED_LANG "/../Resources/engine-lang"
#endif

QStringList helpRoots(const QString &appDir)
{
    QStringList roots = QStringList() << appDir + PACKAGED_HELP;
#ifdef HTTRAQT_ENGINE_HTMLDIR
    roots << HTTRAQT_ENGINE_HTMLDIR;
#endif
    return roots;
}

static QStringList langRootsOverride;

void setLangRoots(const QStringList &roots)
{
    langRootsOverride = roots;
}

QStringList langRoots(const QString &appDir)
{
    if (!langRootsOverride.isEmpty()) {
        return langRootsOverride;
    }

    QStringList roots = QStringList() << appDir + PACKAGED_LANG;
#ifdef HTTRAQT_ENGINE_LANGDIR
    roots << HTTRAQT_ENGINE_LANGDIR;
#endif
    return roots;
}

QUrl helpUrl(const QStringList &roots, const QString &page)
{
    const int hash = page.indexOf('#');
    const QString file = page.left(hash);
    QUrl url;

    for (const QString &root : roots) {
        if (QFileInfo(root + "/" + file).isFile()) {
            url = QUrl::fromLocalFile(root + "/" + file);
            break;
        }
    }

    if (url.isEmpty()) {
        url = QUrl("https://www.httrack.com/html/" + file);
    }

    if (hash >= 0) {
        url.setFragment(page.mid(hash + 1));
    }

    return url;
}

QString browseIndex(const QString &workDir)
{
    const QString topIndex = QDir::cleanPath(workDir + "/index.html");

    return QFileInfo(topIndex).isFile() ? topIndex : QString();
}

QUrl guideUrl(const QStringList &roots, const QString &topic)
{
    return helpUrl(roots, QString(helpGuidePage) + "/" + topic);
}

QString wizardHelpTopic(int page)
{
    static const char *const topics[] = {"step-start", "step-project", "step-address", "step-ready", "step-run", "step-done"};

    return page >= 0 && page < static_cast<int>(sizeof(topics) / sizeof(topics[0])) ? topics[page] : "";
}

QString optionsHelpTopic(int tab)
{
    static const char *const topics[] = {"opt-proxy", "opt-scan-rules", "opt-limits", "opt-flow-control", "opt-links",
                                         "opt-build", "opt-spider", "opt-mime-types", "opt-browser-id",
                                         "opt-log-index-cache", "opt-experts-only"
                                        };

    return tab >= 0 && tab < static_cast<int>(sizeof(topics) / sizeof(topics[0])) ? topics[tab] : "";
}

QStringList optionHelpTopics()
{
    return QStringList()
           << "opt-clean-urls"
           << "opt-keep-extension"
           << "opt-warc-max-size"
           << "opt-manifest"
           << "opt-events"
           << "opt-type-check";
}

QStringList helpTargets()
{
    QStringList targets = QStringList() << helpContentsPage << helpGuidePage << helpLoginPage
                          << QString(helpGuidePage) + "/" + helpAcceptTopic;

    for (int i = 0; !wizardHelpTopic(i).isEmpty(); ++i) {
        targets << QString(helpGuidePage) + "/" + wizardHelpTopic(i);
    }

    for (int i = 0; !optionsHelpTopic(i).isEmpty(); ++i) {
        targets << QString(helpGuidePage) + "/" + optionsHelpTopic(i);
    }

    for (const QString &topic : optionHelpTopics()) {
        targets << QString(helpGuidePage) + "/" + topic;
    }

    return targets;
}
