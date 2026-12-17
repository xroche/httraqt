// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TEXTLINES_HEADER
#define TEXTLINES_HEADER

#include <QPlainTextEdit>
#include <QString>

// Reads the box with CR LF line breaks, as WinHTTrack stores them. setPlainText() reads them back.
inline QString textLines(const QPlainTextEdit &edit)
{
    return edit.toPlainText().replace('\n', "\r\n");
}

#endif
