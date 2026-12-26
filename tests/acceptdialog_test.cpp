// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "httraqt.h"
#include <cstdio>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <httrack-library.h>
#include "AcceptDialog.h"
#include "acceptrows.h"

int MessageBox::exec(QWidget *, const QString &, const QString &, QMessageBox::Icon)
{
    return 0;
}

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
    const QString chrome = hts_accept_preset("chrome", "image");
    QMap<QString, QString> in;
    in["AcceptImage"] = chrome;
    in["AcceptFont"] = "x/y";

    AcceptDialog d(nullptr, in, QUrl());
    const QList<QComboBox *> rows = d.findChildren<QComboBox *>();
    expect(rows.size() == acceptRows().size(), "one row per Accept key");
    const QVector<const char *> kinds = acceptRows();
    auto rowOf = [&kinds](const char *kind) {
        for (int i = 1; i < kinds.size(); i++) {
            if (qstrcmp(kinds[i], kind) == 0) {
                return i;
            }
        }
        return -1;
    };
    const int image = rowOf("image");
    const int font = rowOf("font");
    const QString automatic = cTranslator::translate(_ACCEPT_AUTO);

    if (rows.size() == acceptRows().size() && image >= 0 && font >= 0) {
        expect(rows[0]->currentText() == automatic && rows[0]->count() == 2, "an empty Default row shows Automatic and */*");
        expect(rows[image]->currentText() == chrome && rows[image]->toolTip() == "Chrome", "a preset row names its browser");
        expect(rows[font]->currentText() == "x/y" && rows[7]->toolTip().isEmpty(), "custom text names no browser");

        QMap<QString, QString> out = d.values();
        expect(out.size() == acceptRows().size() && out["AcceptDefault"].isEmpty() && out["AcceptImage"] == chrome
               && out["AcceptFont"] == "x/y", "values() keeps each row");
        rows[image]->setCurrentIndex(0);
        expect(d.values()["AcceptImage"].isEmpty(), "Automatic is saved empty");
    }

    bool imagesLabel = false;
    for (QLabel *l : d.findChildren<QLabel *>()) {
        imagesLabel = imagesLabel || l->text() == cTranslator::translate(_ACCEPT_IMAGE);
    }
    expect(imagesLabel, "the image row has its label");

    return failures == 0 ? 0 : 1;
}
