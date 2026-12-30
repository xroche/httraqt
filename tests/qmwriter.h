// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QMWRITER_H
#define QMWRITER_H

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QString>

// Writes Qt .qm files by hand, because CI has no lrelease.
namespace qmwriter
{
const char context[] = "QPlatformTheme"; // the context of Qt's standard button texts

inline void put32(QByteArray &b, quint32 v)
{
    for (int shift = 24; shift >= 0; shift -= 8) {
        b.append(char((v >> shift) & 0xff));
    }
}

inline void putSection(QByteArray &b, char tag, const QByteArray &data)
{
    b.append(tag);
    put32(b, quint32(data.size()));
    b.append(data);
}

/// Writes a .qm file at @p path that translates @p source to @p translation in context @p ctx.
/// Returns false when the file cannot be written.
inline bool write(const QString &path, const QByteArray &source, const QString &translation, const QByteArray &ctx = context)
{
    enum : char { TagEnd = 1, TagTranslation = 3, TagSource = 6, TagContext = 7, SectionHashes = 0x42, SectionMessages = 0x69 };
    QByteArray msg;
    QByteArray utf16;

    for (QChar c : translation) {
        utf16.append(char(c.unicode() >> 8));
        utf16.append(char(c.unicode() & 0xff));
    }

    msg.append(TagTranslation);
    put32(msg, quint32(utf16.size()));
    msg.append(utf16);
    msg.append(TagSource);
    put32(msg, quint32(source.size()));
    msg.append(source);
    msg.append(TagContext);
    put32(msg, quint32(ctx.size()));
    msg.append(ctx);
    msg.append(TagEnd);

    // Qt's elfHash of the source text and the empty comment.
    quint32 h = 0;

    for (char c : source) {
        h = (h << 4) + uchar(c);
        const quint32 g = h & 0xf0000000;

        if (g != 0) {
            h ^= g >> 24;
        }

        h &= ~g;
    }

    QByteArray hashes;
    put32(hashes, h ? h : 1);
    put32(hashes, 0);

    QByteArray qm = QByteArray::fromHex("3cb86418caef9c95cd211cbf60a1bddd"); // the .qm magic
    putSection(qm, SectionHashes, hashes);
    putSection(qm, SectionMessages, msg);

    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(qm) == qm.size();
}

/// Returns Qt's translation of the standard button text @p source.
inline QString qt(const char *source)
{
    return QCoreApplication::translate(context, source);
}
}

#endif
