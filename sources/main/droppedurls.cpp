// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMimeData>
#include <QRegularExpression>
#include <QUrl>
#include "droppedurls.h"
#include "projectfiles.h"

// Does @p u name a file on another host? Windows opens one with the user's login, even to read its type.
static bool isNetworkFile(const QUrl &u)
{
    return u.isLocalFile() && (!u.host().isEmpty() || u.path().startsWith("//") || u.toLocalFile().startsWith("\\\\"));
}

// Returns the URL= value of a .url file, or "" if none. A drag reads it at every move, so it must be a small local file.
static QString shortcutTarget(const QString &path)
{
    const QFileInfo fi(path);
    QFile f(path);

    if (isLinkFile(path) || !fi.isFile() || fi.size() > 65536 || !f.open(QIODevice::ReadOnly)) {
        return QString();
    }

    // A shortcut is short, so read only 64 lines.
    for (int i = 0; i < 64 && !f.atEnd(); i++) {
        const QString line = QString::fromUtf8(f.readLine(4096)).trimmed();

        if (line.startsWith("URL=", Qt::CaseInsensitive)) {
            return line.mid(4).trimmed();
        }
    }

    return QString();
}

QStringList droppedUrls(const QMimeData *mime)
{
    QStringList res;

    if (mime == nullptr) {
        return res;
    }

    if (mime->hasUrls()) {
        for (const QUrl &u : mime->urls()) {
            if (isNetworkFile(u)) {
                continue;
            }

            const bool shortcut = u.isLocalFile() && u.toLocalFile().endsWith(".url", Qt::CaseInsensitive);
            const QString s = shortcut ? shortcutTarget(u.toLocalFile()) : u.toString(QUrl::FullyEncoded);

            if (!s.isEmpty()) {
                res << s;
            }
        }

        return res;
    }

    if (mime->hasText()) {
        // The engine splits the address list on blanks too.
        res = mime->text().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    }

    return res;
}

UrlDropFilter::UrlDropFilter(QObject *parent, Accepts test, std::function<void(const QStringList &)> drop)
    : QObject(parent), accepts(test), onDrop(std::move(drop))
{
}

bool UrlDropFilter::takes(const QMimeData *mime) const
{
    if (mime == nullptr || (accepts == FilesAndLinks && !mime->hasUrls()) || (enabled && !enabled())) {
        return false;
    }

    return !droppedUrls(mime).isEmpty();
}

bool UrlDropFilter::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove: {
            QDropEvent *e = static_cast<QDropEvent*>(event);

            if (!takes(e->mimeData())) {
                break;
            }

            e->acceptProposedAction();
            return true;
        }

        case QEvent::Drop: {
            QDropEvent *e = static_cast<QDropEvent*>(event);

            if (!takes(e->mimeData())) {
                break;
            }

            e->acceptProposedAction();
            onDrop(droppedUrls(e->mimeData()));
            return true;
        }

        default:
            break;
    }

    return QObject::eventFilter(watched, event);
}
