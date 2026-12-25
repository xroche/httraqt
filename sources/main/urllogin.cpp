// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QByteArray>
#include <QRegularExpression>
#include <httrack-library.h>
#include "urllogin.h"

static QString escapeInUrl(const QString &s)
{
    const QByteArray in = s.toUtf8();
    // Each byte grows to at most three ("%hh").
    QByteArray out(in.size() * 3 + 1, '\0');
    const size_t n = escape_in_url(in.constData(), out.data(), static_cast<size_t>(out.size()));
    out.truncate(static_cast<int>(n));
    return QString::fromLatin1(out);
}

QString urlWithLogin(const QString &login, const QString &password, const QString &address)
{
    if (login.isEmpty()) {
        return address;
    }

    static const QRegularExpression scheme("^[A-Za-z][A-Za-z0-9+.-]*://");
    const QString trimmed = address.trimmed();
    const QRegularExpressionMatch m = scheme.match(trimmed);
    const QString userInfo = escapeInUrl(login) + ":" + escapeInUrl(password) + "@";

    if (!m.hasMatch()) {
        // Without a scheme, an escaped login such as "john%2edoe:" reads as an invalid scheme.
        return "http://" + userInfo + trimmed;
    }

    return trimmed.left(m.capturedLength()) + userInfo + trimmed.mid(m.capturedLength());
}
