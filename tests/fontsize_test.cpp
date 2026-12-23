// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// With a 20 pt desktop font, the windows must use it, show each text widget at its full size and fit a 1366x768 screen.

#include <cstdio>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStyle>
#include <QTabBar>
#include <QTimer>
#include "httraqt.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "ProgressTab.h"
#include "TransferDialog.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include "browserlogin.h"
#endif
#include "fitscreen.h"

static const int pt = 20;
static const QSize screenSize(1366, 768);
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

// Is each shown text widget of @p top as large as its text needs, in the application font?
static void checkShown(QWidget *top, const QString &where)
{
    settle();
    const int want = QApplication::font().pointSize();
    const QList<QWidget *> all = top->findChildren<QWidget *>();

    for (QWidget *w : all) {
        const QString what = where + "/" + w->objectName();
        expect(w->font().pointSize() == want, what + " font", QString::number(w->font().pointSize()) + " pt");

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

            // Wrapping may break between words, never inside one.
            if (label->textFormat() == Qt::PlainText || !Qt::mightBeRichText(label->text())) {
                for (const QString &word : label->text().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
                    const int need = label->fontMetrics().horizontalAdvance(word) + 2 * label->margin();
                    expect(label->contentsRect().width() >= need, what + " word", word + " in " + sizeText(got));
                }
            }

            continue;
        }

        expect(got.height() >= hint.height(), what + " height", sizeText(got) + " < hint " + sizeText(hint));

        // A text field may be narrower than its hint, and scrolls its text.
        QComboBox *combo = qobject_cast<QComboBox *>(w);

        if (qobject_cast<QLineEdit *>(w) == nullptr && (combo == nullptr || !combo->isEditable())) {
            expect(got.width() >= hint.width(), what + " width", sizeText(got) + " < hint " + sizeText(hint));
        }
    }
}

// Does the window @p top lie on the screen, frame included?
static void checkFits(QWidget *top, const QString &where)
{
    const QRect avail = top->screen()->availableGeometry();
    const QRect frame = top->frameGeometry();
    expect(avail.contains(frame), where + " window", QString("frame %1 at %2,%3").arg(sizeText(frame.size())).arg(frame.x()).arg(frame.y()));
    const QSize min = top->minimumSizeHint().expandedTo(top->minimumSize());
    expect(min.width() <= avail.width() && min.height() <= avail.height(), where + " minimum", sizeText(min));
}

// Does @p area scroll only in a direction where its window already fills the screen?
static void checkScroll(QScrollArea *area, const QString &where)
{
    settle();
    const QSize frame = area->window()->frameGeometry().size();
    const QSize avail = area->screen()->availableGeometry().size();
    const QString detail = QString("%1 in %2, window %3").arg(sizeText(area->widget()->size()), sizeText(area->viewport()->size()),
                           sizeText(frame));
    expect(!area->verticalScrollBar()->isVisible() || frame.height() >= avail.height(), where + " scrolls down", detail);
    expect(!area->horizontalScrollBar()->isVisible() || frame.width() >= avail.width(), where + " scrolls across", detail);
}

static void checkNoScroll(QScrollArea *area, const QString &where)
{
    settle();
    expect(!area->verticalScrollBar()->isVisible() && !area->horizontalScrollBar()->isVisible(), where + " scrolls",
           QString("%1 in %2").arg(sizeText(area->widget()->size()), sizeText(area->viewport()->size())));
}

// Does the shown page in @p pages start at the top, with no spacer asking for height to sit under it?
static void checkTop(QWidget *pages, const QString &where)
{
    settle();
    const int margin = 2 * pages->style()->pixelMetric(QStyle::PM_LayoutTopMargin);
    int top = pages->height();

    for (QWidget *page : pages->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)) {
        for (QWidget *w : page->findChildren<QWidget *>()) {
            if (w->isVisibleTo(pages) && !w->objectName().startsWith("qt_")) {
                top = qMin(top, w->mapTo(page, QPoint(0, 0)).y());
            }
        }
    }

    expect(top <= margin, where + " top", QString("content starts at %1").arg(top));

    for (QLayout *layout : pages->findChildren<QLayout *>()) {
        for (int i = 0; i < layout->count(); i++) {
            QSpacerItem *spacer = layout->itemAt(i)->spacerItem();

            if (spacer != nullptr && (spacer->expandingDirections() & Qt::Vertical)) {
                expect(spacer->sizeHint().height() == 0, where + " spacer", QString::number(spacer->sizeHint().height()));
            }
        }
    }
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

static void checkDialog(QWidget *dialog, const QString &where)
{
    dialog->show();
    checkShown(dialog, where);
    checkFits(dialog, where);
}

static void checkModal(const QString &where)
{
    QTimer::singleShot(0, [where]() {
        QWidget *box = QApplication::activeModalWidget();
        expect(box != nullptr, where, "not shown");

        if (box != nullptr) {
            checkShown(box, where);
            checkFits(box, where);
            box->close();
        }
    });
}

// Shrinks the window of @p area past a corner of the screen, for the next fit to undo.
static void unfit(QScrollArea *area)
{
    static bool topLeft = false;
    topLeft = !topLeft;
    area->setMinimumSize(0, 0);
    area->window()->resize(640, 480);
    area->window()->move(topLeft ? QPoint(-300, -200) : QPoint(700, 280));
    settle();
}

// Shows wizard page @p page as the mirror would, without starting one.
static void showPage(HTTraQt *app, int page)
{
    unfit(app->pagesScroll);

    if (page == 0 || page == 1 || page == 5) {
        app->activatePage(page);
    } else {
        for (int j = 0; j < 6; j++) {
            app->widgets[j]->setVisible(page == j);
        }

        fitScrollArea(app->pagesScroll);
    }

    // The page switch fits at once, from the new page's needs.
    expect(app->pagesScroll->minimumWidth() >= app->groupMain->minimumSizeHint().width(), QString("page%1 first fit").arg(page),
           QString("%1 < %2").arg(app->pagesScroll->minimumWidth()).arg(app->groupMain->minimumSizeHint().width()));
    settle();
    // A page must take the whole page area, not keep a fixed height.
    expect(app->widgets[page]->height() == app->groupMain->layout()->contentsRect().height(), QString("page%1 height").arg(page),
           QString("%1 != %2").arg(app->widgets[page]->height()).arg(app->groupMain->layout()->contentsRect().height()));
}

static void setPointSize(int size)
{
    QFont font = QApplication::font();
    font.setPointSize(size);
    QApplication::setFont(font);
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);

    if (QApplication::primaryScreen()->availableGeometry().size() != screenSize) {
        std::printf("FAIL: the screen is %s, not %s\n", qPrintable(sizeText(QApplication::primaryScreen()->availableGeometry().size())),
                    qPrintable(sizeText(screenSize)));
        return 1;
    }

    // Another language, such as Deutsch, has longer texts.
    const QString language = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString("English");
    QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").setValue("LANGUAGE", language);

    setPointSize(pt);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->setLangGUI();

    if (app->currentLang != language || (language != "English" && app->translate(_CLOSE) == "Close")) {
        std::printf("FAIL: the %s catalog is not loaded, the language is %s\n", qPrintable(language), qPrintable(app->currentLang));
        return 1;
    }

    app->show();
    settle();

    for (int i = 0; i < 6; i++) {
        showPage(app, i);
        checkShown(app, QString("page%1").arg(i));
        checkFits(app, QString("page%1").arg(i));
        checkScroll(app->pagesScroll, QString("page%1").arg(i));
    }

    // A mirror sets texts after the page is shown.
    showPage(app, 4);
    ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[4]);
    progress->l_rate->setText(progress->l_rate->text().repeated(2).remove(QRegularExpression("\\s")));
    checkShown(app, "progress");
    checkFits(app, "progress");
    checkScroll(app->pagesScroll, "progress");

    app->initOptions();
    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");
        dialog.tabBar->setCurrentIndex(dialog.tabBar->count() - 1);

        for (int i = 0; i < dialog.tabBar->count(); i++) {
            const QString where = "options " + dialog.tabBar->tabText(i);
            unfit(area);
            dialog.tabBar->setCurrentIndex(i);
            checkShown(&dialog, where);
            checkFits(&dialog, where);
            checkScroll(area, where);
            expect(!area->horizontalScrollBar()->isVisible(), where + " scrolls across", "at the screen width");
        }

        checkColumn(dialog.findChild<QWidget *>("flowForm"), {"labelConn", "labelTimeout", "labelRetries", "label1055"});
        checkColumn(dialog.findChild<QWidget *>("limitsForm"), {"comboMaxDep", "comboMaxExtDep", "editMaxHtml", "editMaxNHtml",
                    "editMaxSize", "editPause", "comboMaxTime", "comboMaxTransf", "comboMaxConn", "comboMaxLinks"
                                                                  });
    }

    {
        AboutDialog about(app);
        about.show();
        checkShown(&about, "about");
        checkFits(&about, "about");
        checkScroll(about.findChild<QScrollArea *>("labelScroll"), "about");
        InsertUrlDialog url(app);
        checkDialog(&url, "inserturl");
        BuildStringDialog build(app);
        build.show();
        checkShown(&build, "buildstring");
        checkFits(&build, "buildstring");
        checkNoScroll(build.findChild<QScrollArea *>("label_2Scroll"), "buildstring");
        LinkDialog link("a.html", LinkDialog::hostScopes("www.example.com"), app);
        checkDialog(&link, "link");
        LogDialog log(QDir::tempPath(), false, app);
        checkDialog(&log, "log");
        TransferDialog transfers([]() {
            return QVector<t_StatsBuffer>();
        }, QString(), app);
        checkDialog(&transfers, "transfers");
        AcceptDialog accept(app, QMap<QString, QString>());
        checkDialog(&accept, "accept");
#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
        BrowserLoginWindow login(QUrl("about:blank"), "Log in", "Done", "tls", "crash", "Help", QUrl("about:blank"), app);
        checkDialog(&login, "login");
#endif
    }

    checkModal("messagebox");
    MessageBox::exec(app, "Title", "Some text", QMessageBox::Question);

    // At a common desktop size nothing scrolls, and the options keep one size from tab to tab.
    setPointSize(9);

    for (int i = 0; i < 6; i++) {
        showPage(app, i);
        checkNoScroll(app->pagesScroll, QString("9 pt page%1").arg(i));
    }

    {
        // A window that is large enough keeps its designed size.
        InsertUrlDialog url(app);
        const QSize designed = url.size().expandedTo(url.minimumSizeHint());
        url.show();
        settle();
        expect(url.size() == designed, "9 pt inserturl size", sizeText(url.size()) + " != " + sizeText(designed));
    }

    {
        QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
        s.remove("sizeSettings");
        s.remove("posSettings");
    }

    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");
        const QSize start = dialog.size();

        for (int i = 0; i < dialog.tabBar->count(); i++) {
            const QString where = "9 pt options " + dialog.tabBar->tabText(i);
            dialog.tabBar->setCurrentIndex(i);
            checkNoScroll(area, where);
            checkTop(area->widget(), where);
            checkFits(&dialog, where);
            expect(dialog.size() == start, where + " size", sizeText(dialog.size()) + " != " + sizeText(start));

            // The page, not the tabs or the buttons, takes the spare height.
            for (QWidget *w : {static_cast<QWidget *>(dialog.buttonOk), dialog.findChild<QWidget *>("stackedWidget")}) {
                expect(w->height() <= w->sizeHint().height(), where + "/" + w->objectName() + " grows", sizeText(w->size()));
            }
        }
    }

    expect(sized > 200, "widgets checked", QString::number(sized));

    if (failures == 0) {
        std::printf("PASS\n");
    }

    delete app;
    return failures == 0 ? 0 : 1;
}
