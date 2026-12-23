// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// With a 20 pt desktop font, the windows must use it and no button, label or field may be capped below its text.

#include <cstdio>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include "httraqt.h"
#include "OptionsDialog.h"

static int failures = 0;
static int sized = 0;

static void expect(bool ok, const QString &what, const QString &detail = QString())
{
    if (!ok) {
        std::printf("FAIL: %s: %s\n", qPrintable(what), qPrintable(detail));
        failures++;
    }
}

static QString sizeText(const QSize &s)
{
    return QString("%1x%2").arg(s.width()).arg(s.height());
}

static void checkWindow(QWidget *top, int pt)
{
    top->ensurePolished();
    const QList<QWidget *> all = top->findChildren<QWidget *>();

    for (QWidget *w : all) {
        w->ensurePolished();
    }

    for (QWidget *w : all) {
        const QString what = QString(top->metaObject()->className()) + "/" + w->objectName();
        expect(w->font().pointSize() == pt, what + " font", QString::number(w->font().pointSize()) + " pt");

        const bool button = qobject_cast<QAbstractButton *>(w) != nullptr;
        QLabel *label = qobject_cast<QLabel *>(w);

        if (!button && !label && !qobject_cast<QComboBox *>(w) && !qobject_cast<QLineEdit *>(w)) {
            continue;
        }

        if (w->objectName().isEmpty() || (label && label->text().isEmpty())) {
            continue;
        }

        sized++;
        const QSize hint = w->sizeHint();
        const QSize max = w->maximumSize();
        expect(max.height() >= hint.height(), what + " height", "max " + sizeText(max) + " < hint " + sizeText(hint));

        // Fields keep their width caps, since a narrow number field still shows its digits.
        if ((button || (label && !label->wordWrap())) && max.width() < hint.width()) {
            expect(false, what + " width", "max " + sizeText(max) + " < hint " + sizeText(hint));
        }
    }
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    const int pt = 20;
    QFont big = QApplication::font();
    big.setPointSize(pt);
    QApplication::setFont(big);

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->setLangGUI();
    checkWindow(app, pt);

    app->initOptions();
    {
        OptionsDialog dialog(app);
        checkWindow(&dialog, pt);
    }

    expect(sized > 50, "widgets checked", QString::number(sized));

    if (failures == 0) {
        std::printf("PASS\n");
    }

    delete app;
    return failures == 0 ? 0 : 1;
}
