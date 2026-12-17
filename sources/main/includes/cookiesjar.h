// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef COOKIESJAR_H
#define COOKIESJAR_H

#include <QString>

/// Returns the project's copy of the cookies file, which --cookies-file names
/// because the engine rewrites that file when the mirror ends. Empty when
/// PROJECTDIR is.
QString cookiesJarPath(const QString &projectDir);

/// Copies CHOSEN to JAR, replacing any older copy, and makes JAR's folder.
/// Returns true when JAR then holds the chosen cookies, also when CHOSEN is JAR.
bool copyCookiesJar(const QString &chosen, const QString &jar);

#endif
