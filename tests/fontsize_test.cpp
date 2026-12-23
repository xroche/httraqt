// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// With a 20 pt desktop font, every window must use it, show each text widget at its full size and fit a 1366x768 screen.

#include <cstdio>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabBar>
#include <QTableWidget>
#include <QTimer>
#include "httraqt.h"
#include "AboutDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "OptionsDialog.h"
#include "fitscreen.h"

static const int pt = 20;
static const QSize screen(1366, 768);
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

static void settle()
{
    for (int i = 0; i < 3; i++) {
        QCoreApplication::sendPostedEvents();
        QApplication::processEvents();
    }
}

// Is each shown text widget of @p top as large as its text needs, in its own font?
static void checkShown(QWidget *top, const QString &where)
{
    settle();
    const QList<QWidget *> all = top->findChildren<QWidget *>();

    for (QWidget *w : all) {
        const QString what = where + "/" + w->objectName();
        expect(w->font().pointSize() == pt, what + " font", QString::number(w->font().pointSize()) + " pt");

        if (!w->isVisibleTo(top) || w->objectName().startsWith("qt_")) {
            continue;
        }

        QLabel *label = qobject_cast<QLabel *>(w);
        QAbstractButton *button = qobject_cast<QAbstractButton *>(w);
        const bool field = qobject_cast<QComboBox *>(w) != nullptr || qobject_cast<QLineEdit *>(w) != nullptr;

        // An editable combo box sizes its own line edit.
        if (qobject_cast<QComboBox *>(w->parentWidget()) != nullptr) {
            continue;
        }

        if ((!button && !label && !field) || (label && label->text().isEmpty()) || (button && button->text().isEmpty())) {
            continue;
        }

        sized++;
        const QSize got = w->size();
        const QSize hint = w->sizeHint();

        if (label && label->wordWrap()) {
            expect(got.height() >= label->heightForWidth(got.width()), what + " height",
                   sizeText(got) + " < " + QString::number(label->heightForWidth(got.width())));
            continue;
        }

        expect(got.height() >= hint.height(), what + " height", sizeText(got) + " < hint " + sizeText(hint));

        // A field may be narrower than its hint, and scrolls its text.
        if (!field) {
            expect(got.width() >= hint.width(), what + " width", sizeText(got) + " < hint " + sizeText(hint));
        }
    }
}

static void checkFits(QWidget *top, const QString &where)
{
    expect(top->width() <= screen.width() && top->height() <= screen.height(), where + " window", sizeText(top->size()));
    const QSize min = top->minimumSizeHint().expandedTo(top->minimumSize());
    expect(min.width() <= screen.width() && min.height() <= screen.height(), where + " minimum", sizeText(min));
}

// Do the fields in one column of an options page line up?
static void checkColumn(QWidget *page, const QStringList &names)
{
    const int width = page->findChild<QWidget *>(names[0])->width();

    for (const QString &name : names) {
        const int w = page->findChild<QWidget *>(name)->width();
        expect(w == width, page->objectName() + "/" + name + " column", QString("%1 != %2").arg(w).arg(width));
    }
}

static void checkNoScroll(QScrollArea *area, const QString &where)
{
    settle();
    expect(!area->verticalScrollBar()->isVisible() && !area->horizontalScrollBar()->isVisible(), where + " at 9 pt",
           QString("scrolls, %1 in %2").arg(sizeText(area->widget()->size()), sizeText(area->viewport()->size())));
}

static void checkModal(const QString &where)
{
    QTimer::singleShot(0, [where]() {
        QWidget *box = QApplication::activeModalWidget();
        expect(box != nullptr, where, "not shown");

        if (box != nullptr) {
            checkShown(box, where);
            box->close();
        }
    });
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    QFont big = QApplication::font();
    big.setPointSize(pt);
    QApplication::setFont(big);

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->setLangGUI();
    app->show();
    settle();

    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            app->widgets[j]->setVisible(i == j);
        }

        // The real screen is larger: lower the minimum first, then grow from a small window.
        fitScrollArea(app->pagesScroll, screen);
        app->resize(640, 480);
        fitScrollArea(app->pagesScroll, screen);
        checkShown(app, QString("page%1").arg(i));
        checkFits(app, QString("page%1").arg(i));
    }

    QTableWidget *rows = app->findChild<QTableWidget *>("progressSheet");
    expect(rows->rowHeight(0) >= rows->fontMetrics().height(), "progress row",
           QString::number(rows->rowHeight(0)));

    app->initOptions();
    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");

        for (int i = 0; i < dialog.tabBar->count(); i++) {
            dialog.tabBar->setCurrentIndex(i);
            fitScrollArea(area, screen);
            dialog.resize(640, 480);
            fitScrollArea(area, screen);
            checkShown(&dialog, "options " + dialog.tabBar->tabText(i));
            checkFits(&dialog, "options " + dialog.tabBar->tabText(i));
        }

        checkColumn(dialog.findChild<QWidget *>("flowForm"), {"labelConn", "labelTimeout", "labelRetries", "label1055"});
        checkColumn(dialog.findChild<QWidget *>("limitsForm"), {"comboMaxDep", "comboMaxExtDep", "editMaxHtml", "editMaxNHtml",
                    "editMaxSize", "editPause", "comboMaxTime", "comboMaxTransf", "comboMaxConn", "comboMaxLinks"
                                                                  });
    }

    {
        AboutDialog about(app);
        about.show();
        fitWindow(&about, screen);
        checkShown(&about, "about");
        checkFits(&about, "about");
        InsertUrlDialog url(app);
        url.show();
        fitWindow(&url, screen);
        checkShown(&url, "inserturl");
        checkFits(&url, "inserturl");
        BuildStringDialog build(app);
        build.show();
        settle();
        fitScrollArea(build.findChild<QScrollArea *>("label_2Scroll"), screen);
        checkShown(&build, "buildstring");
        checkFits(&build, "buildstring");
    }

    checkModal("messagebox");
    MessageBox::exec(app, "Title", "Some text", QMessageBox::Question);

    // At a common desktop size on a common screen, nothing should need to scroll.
    const QSize hd(1920, 1080);
    QFont normal = QApplication::font();
    normal.setPointSize(9);
    QApplication::setFont(normal);

    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            app->widgets[j]->setVisible(i == j);
        }

        fitScrollArea(app->pagesScroll, hd);
        checkNoScroll(app->pagesScroll, QString("page%1").arg(i));
    }

    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");

        for (int i = 0; i < dialog.tabBar->count(); i++) {
            dialog.tabBar->setCurrentIndex(i);
            fitScrollArea(area, hd);
            checkNoScroll(area, "options " + dialog.tabBar->tabText(i));
        }
    }

    expect(sized > 200, "widgets checked", QString::number(sized));

    if (failures == 0) {
        std::printf("PASS\n");
    }

    delete app;
    return failures == 0 ? 0 : 1;
}
