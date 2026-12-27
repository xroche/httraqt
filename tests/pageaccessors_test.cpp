// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Each typed page accessor returns the page at its index in HTTraQt::widgets, with its class.

#include <cstdio>
#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include "httraqt.h"
#include "StartTab.h"
#include "NewProjTab.h"
#include "OptionsTab.h"
#include "ConfirmTab.h"
#include "ProgressTab.h"
#include "FinalTab.h"

namespace
{
int failures = 0;

template <class Tab> void expect(HTTraQt *app, Tab *page, int index, const char *name)
{
    if (page == nullptr || static_cast<QWidget *>(page) != app->widgets[index] || qobject_cast<Tab *>(app->widgets[index]) == nullptr) {
        std::printf("FAIL: %s is not widgets[%d]\n", name, index);
        failures++;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)).removeRecursively(); // a clean run
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    expect(app, app->startTab(), 0, "startTab");
    expect(app, app->newProjTab(), 1, "newProjTab");
    expect(app, app->optionsTab(), 2, "optionsTab");
    expect(app, app->confirmTab(), 3, "confirmTab");
    expect(app, app->progressTab(), 4, "progressTab");
    expect(app, app->finalTab(), 5, "finalTab");

    delete app;
    std::printf("%s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
