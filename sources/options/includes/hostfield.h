// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HOSTFIELD_HEADER
#define HOSTFIELD_HEADER

#include <QLineEdit>
#include <QRegularExpressionValidator>

// Limits a field to one word that cannot read as an option, such as a host name or an e-mail address.
inline void setHostField(QLineEdit &edit)
{
    edit.setValidator(new QRegularExpressionValidator(QRegularExpression("(?!-)[^\\s\"]*"), &edit));
    edit.setMaxLength(255);
}

#endif
