// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QTimer>
#include <QPushButton>
#include <QTextEdit>
#include "httraqt.h"
#include "OptionsDialog.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    HTTraQt *w = new HTTraQt(0, Qt::Window);
    const QString saved = "-*<b>* +*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";

    {
        OptionsDialog d(w);
        d.findChild<QTextEdit *>("scanList")->setPlainText(saved);
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    {
        OptionsDialog d(w);
        expect(d.findChild<QTextEdit *>("scanList")->toPlainText() == saved, "saved rules come back as typed");
        expect(d.findChild<QCheckBox *>("label1021_3")->isChecked(), "Images stays ticked when the dialog opens again");
    }
    {
        OptionsDialog d(w);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        QCheckBox *imagesBox = d.findChild<QCheckBox *>("label1021_3");
        const QString typed = "-*<b>*\n+*a&lt;b*";

        box->setPlainText(typed);
        imagesBox->click();
        imagesBox->click();
        expect(box->toPlainText() == typed, "rules that look like HTML stay as typed");
    }

    {
        w->global_opt = hts_create_opt(); // as during a mirror
        OptionsDialog d(w);
        d.show();
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES), "the rules tip says they apply now");
        d.findChild<QTextEdit *>("scanList")->setPlainText("+*.gif nosign");
        QTimer::singleShot(0, [] {
            QApplication::activeModalWidget()->close();
        });
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.isVisible(), "a rule the mirror would refuse keeps the dialog open");
    }

    if (failures == 0) {
        std::printf("optionsdialog: all checks passed\n");
    }

    std::fflush(stdout);
    _exit(failures == 0 ? 0 : 1); // the main window is not torn down
}
