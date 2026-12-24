// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ENGINEPAUSE_H
#define ENGINEPAUSE_H

#include <functional>
#include <QString>

/// Blocks while @p lockFile exists and @p keepWaiting() holds, then removes @p lockFile so the engine resumes.
void waitEnginePause(const QString &lockFile, const std::function<bool()> &keepWaiting);

#endif
