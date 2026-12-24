// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QApplication>
#include "attention.h"

void (*attentionAlert)(QWidget *window, int msec) = QApplication::alert;
