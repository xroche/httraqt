// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ONEWORDFIELD_HEADER
#define ONEWORDFIELD_HEADER

#include <QLineEdit>
#include <QRegularExpressionValidator>
#include <httrack-library.h>

// Limits a field to one word that fits the engine and cannot read as an option, such as a host name, an e-mail address or a URL.
inline void setOneWordField(QLineEdit &edit, int maxLength = HTS_FROMEMAIL_MAXSIZE - 1)
{
    edit.setValidator(new QRegularExpressionValidator(QRegularExpression("(?!-)[^\\s\"]*"), &edit));
    edit.setMaxLength(maxLength); // the engine counts bytes, so it still drops long non-ASCII text
}

#endif
