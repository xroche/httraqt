// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef COOKIESJAR_H
#define COOKIESJAR_H

#include <optional>
#include <QString>

/// Copies CHOSEN to PROJECTDIR/hts-cache/cookies.txt for --cookies-file, because
/// the engine rewrites that file when the mirror ends. Choosing that copy keeps it.
/// Returns the copy's path, an empty string when CHOSEN is blank, or no value
/// when the copy failed, its path is too long for the engine, or cookies.txt is a link.
std::optional<QString> copyCookiesIntoProject(const QString &chosen, const QString &projectDir);

#endif
