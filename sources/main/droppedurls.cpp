// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <algorithm>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMimeData>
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

// Returns the words of @p s as the engine reads them once the address box holds it. QTextEdit::toPlainText() turns these
// characters into blanks.
static QStringList boxWords(QString s)
{
    for (QChar &c : s) {
        if (c == QChar::Nbsp) {
            c = ' ';
        } else if (c == QChar::LineSeparator || c == QChar::ParagraphSeparator || c == QChar(0xFDD0) || c == QChar(0xFDD1)) {
            c = '\n';
        }
    }

    return engineWords(s);
}

// Returns the words of @p s that do not name a file on another host.
static QStringList localWords(const QString &s)
{
    QStringList res;

    for (const QString &w : boxWords(s)) {
        if (!isNetworkAddress(w)) {
            res << w;
        }
    }

    return res;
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

            res << localWords(s);
        }

        return res;
    }

    return mime->hasText() ? localWords(mime->text()) : res;
}

// Does a drop of @p mime carry an engine option? A dropped address list must never set one. The text counts even
// beside URLs, because the widget inserts it when the filter does not take the drag.
static bool carriesOption(const QMimeData *mime)
{
    QStringList words = droppedWords(mime);

    if (mime != nullptr && mime->hasText()) {
        words << boxWords(mime->text());
    }

    return std::any_of(words.begin(), words.end(), [](const QString & w) {
        return w.startsWith('-');
    });
}

// Does @p mime carry markdown? QTextEdit renders it even as plain text, into words no check here sees.
static bool carriesMarkdown(const QMimeData *mime)
{
    return mime != nullptr && mime->hasFormat("text/markdown");
}

QStringList droppedUrls(const QMimeData *mime)
{
    return carriesOption(mime) ? QStringList() : droppedWords(mime);
}

UrlDropFilter::UrlDropFilter(QObject *parent, OtherDrags other, std::function<void(const QStringList &)> drop)
    : QObject(parent), others(other), onDrop(std::move(drop))
{
}

bool UrlDropFilter::takes(const QMimeData *mime) const
{
    if (mime == nullptr || (enabled && !enabled())) {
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

    const QStringList words = mime->hasText() ? boxWords(mime->text()) : QStringList();

    if (std::any_of(words.begin(), words.end(), isNetworkAddress)) {
        return true;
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
    if (refuseDrag(event, carriesNetworkFile) || refuseDrag(event, carriesOption) || refuseDrag(event, carriesMarkdown)) {
        return true;
    }

    switch (event->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove: {
            QDropEvent *e = static_cast<QDropEvent*>(event);

            if (!takes(e->mimeData())) {
                if (others == BlockOtherDrags) {
                    e->ignore();
                    return true;
                }

                break;
            }

            e->acceptProposedAction();
            return true;
        }

        case QEvent::Drop: {
            QDropEvent *e = static_cast<QDropEvent*>(event);

            if (!takes(e->mimeData())) {
                if (others == BlockOtherDrags) {
                    e->ignore();
                    return true;
                }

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
