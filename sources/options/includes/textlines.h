// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TEXTLINES_HEADER
#define TEXTLINES_HEADER

#include <QPlainTextEdit>
#include <QString>
#include <QTextCursor>

// Reads the box with CR LF line breaks, as WinHTTrack stores them. setPlainText() reads them back.
inline QString textLines(const QPlainTextEdit &edit)
{
    return edit.toPlainText().replace('\n', "\r\n");
}

// Keeps the box under @p maxBytes UTF-8 bytes, as QLineEdit::setMaxLength() does in characters: the text that does not fit is cut.
inline void setTextLinesCap(QPlainTextEdit &edit, int maxBytes)
{
    QObject::connect(&edit, &QPlainTextEdit::textChanged, &edit, [&edit, maxBytes, kept = QString()]() mutable {
        const QString text = edit.toPlainText();

        if (text.toUtf8().size() < maxBytes) {
            kept = text;
            return;
        }

        // The edit replaced kept[pre, kept.size() - post) with text[pre, end).
        qsizetype pre = 0, post = 0;

        while (pre < kept.size() && pre < text.size() && kept[pre] == text[pre]) {
            pre++;
        }

        if (pre > 0 && text[pre - 1].isHighSurrogate()) {
            pre--;
        }

        while (post < kept.size() - pre && post < text.size() - pre && kept[kept.size() - 1 - post] == text[text.size() - 1 - post]) {
            post++;
        }

        if (post > 0 && text[text.size() - post].isLowSurrogate()) {
            post--;
        }

        const qsizetype room = maxBytes - 1 - (text.left(pre) + text.right(post)).toUtf8().size();
        qsizetype end = text.size() - post;

        while (end > pre && (text.mid(pre, end - pre).toUtf8().size() > room || text[end - 1].isHighSurrogate())) {
            end--;
        }

        QTextCursor cut(edit.document());
        cut.setPosition(static_cast<int>(end));
        cut.setPosition(static_cast<int>(text.size() - post), QTextCursor::KeepAnchor);
        cut.removeSelectedText(); // sends textChanged again, which keeps the text
    });
}

#endif
