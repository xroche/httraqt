// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDropEvent>
#include <QFile>
#include <QMimeData>
#include <QRegularExpression>
#include <QUrl>
#include "droppedurls.h"

// The URL= line of an [InternetShortcut] file, or "" when it has none.
static QString shortcutTarget(const QString &path)
{
    QFile f(path);

    if (!f.open(QIODevice::ReadOnly)) {
        return QString();
    }

    // A shortcut is a few lines, so a large file is not one.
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

    if (mime == NULL) {
        return res;
    }

    if (mime->hasUrls()) {
        for (const QUrl &u : mime->urls()) {
            const bool shortcut = u.isLocalFile() && u.toLocalFile().endsWith(".url", Qt::CaseInsensitive);
            const QString s = shortcut ? shortcutTarget(u.toLocalFile()) : u.toString(QUrl::FullyEncoded);

            if (!s.isEmpty()) {
                res << s;
            }
        }

        return res;
    }

    if (mime->hasText()) {
        for (const QString &l : mime->text().split(QRegularExpression("[\r\n]"), Qt::SkipEmptyParts)) {
            if (!l.trimmed().isEmpty()) {
                res << l.trimmed();
            }
        }
    }

    return res;
}

UrlDropFilter::UrlDropFilter(QObject *parent, bool urlsOnly, std::function<void(const QStringList &)> onDrop)
    : QObject(parent), urlsOnly(urlsOnly), onDrop(std::move(onDrop))
{
}

bool UrlDropFilter::takes(const QMimeData *mime) const
{
    if (mime == NULL || (urlsOnly && !mime->hasUrls()) || (enabled && !enabled())) {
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
