// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QStandardPaths>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"

static int failures = 0;
static int shown = 0;
static int destroyed = 0;
static bool cancel = false;
static QString typed;

static void expectFreed(QObject *target, const char *slot, int dialogs, const char *what)
{
    shown = destroyed = 0;
    QMetaObject::invokeMethod(target, slot);

    if (shown != dialogs || destroyed != dialogs) {
        std::printf("FAIL: %s shows %d dialogs and frees %d before it returns, want %d\n", what, shown, destroyed, dialogs);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QPointer<QDialog> last;
    QObject::connect(&answer, &QTimer::timeout, &answer, [&last] {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());

        if (d == nullptr) {
            return;
        }

        if (d != last) {
            last = d;
            shown++;
            QObject::connect(d, &QObject::destroyed, d, [] {
                destroyed++;
            });
        }

        if (InsertUrlDialog *u = qobject_cast<InsertUrlDialog *>(d); u != nullptr && !cancel) {
            u->label1234->setText(typed);
            u->onOk();

            if (u->isVisible()) {
                u->reject();
            }
        } else {
            d->reject();
        }
    });
    answer.start(50);

    cancel = true;
    expectFreed(tab, "onAddURL", 1, "Add URL, cancelled");
    cancel = false;
    typed = "";
    expectFreed(tab, "onAddURL", 1, "Add URL with no address");
    // QUrl refuses this address, so the dialog stays open until Cancel.
    typed = "[::1";
    expectFreed(tab, "onAddURL", 1, "Add URL with a wrong address");
    expectFreed(tab, "onSetOptions", 1, "Set options");
    expectFreed(app, "about", 1, "About");

    if (failures == 0) {
        std::printf("dialogfree: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
