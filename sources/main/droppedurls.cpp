// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <algorithm>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMimeData>
#include <QRegularExpression>
#include <QUrl>
#include "droppedurls.h"
#include "projectfiles.h"
#include "scanrules.h"

// Could the engine read dropped address @p s as a file on another host? It skips leading blanks and %20 first.
static bool isNetworkAddress(QString s)
{
    while (s.startsWith("%20") || (!s.isEmpty() && s[0].isSpace())) {
        s.remove(0, s[0] == '%' ? 3 : 1);
    }

    const QString n = QString(s).replace('\\', '/'); // Windows reads either slash, so \/host is //host
    return n.startsWith("//") || n.startsWith("/?\?/") || isNetworkFile(QUrl(s));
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

// Returns the words a drop of @p mime would add to the address box, engine options included.
static QStringList droppedWords(const QMimeData *mime)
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

            if (!s.isEmpty() && !isNetworkAddress(s)) {
                res << engineWords(s);
            }
        }

        return res;
    }

    if (mime->hasText()) {
        for (const QString &w : engineWords(mime->text())) {
            if (!isNetworkAddress(w)) {
                res << w;
            }
        }
    }

    return res;
}

// Does a drop of @p mime carry an engine option? A dropped address list must never set one.
static bool carriesOption(const QMimeData *mime)
{
    const QStringList words = droppedWords(mime);
    return std::any_of(words.begin(), words.end(), [](const QString & w) {
        return w.startsWith('-');
    });
}

QStringList droppedUrls(const QMimeData *mime)
{
    return carriesOption(mime) ? QStringList() : droppedWords(mime);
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

// Does @p mime carry a file on another host? The widget would insert it as text, so the drag is refused whole.
static bool carriesNetworkFile(const QMimeData *mime)
{
    if (mime == nullptr) {
        return false;
    }

    if (!mime->hasUrls()) {
        const QStringList words = mime->text().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        return std::any_of(words.begin(), words.end(), [](const QString & w) {
            return isNetworkAddress(w);
        });
    }

    const QList<QUrl> urls = mime->urls();
    return std::any_of(urls.begin(), urls.end(), [](const QUrl & u) {
        return isNetworkFile(u) || isNetworkAddress(u.toString(QUrl::FullyEncoded));
    });
}

// Refuses @p event if it is a drag and @p refused returns true for its data. Returns true if it did.
static bool refuseDrag(QEvent *event, bool (*refused)(const QMimeData *))
{
    const QEvent::Type t = event->type();

    if ((t != QEvent::DragEnter && t != QEvent::DragMove && t != QEvent::Drop)
            || !refused(static_cast<QDropEvent*>(event)->mimeData())) {
        return false;
    }

    event->ignore();
    return true;
}

bool NetworkDropBlocker::eventFilter(QObject *, QEvent *event)
{
    return refuseDrag(event, carriesNetworkFile);
}

bool UrlDropFilter::eventFilter(QObject *watched, QEvent *event)
{
    // The widget would insert a refused drop as text, so the drag is refused whole.
    if (refuseDrag(event, carriesNetworkFile) || refuseDrag(event, carriesOption)) {
        return true;
    }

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
