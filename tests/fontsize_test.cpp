// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// With a 20 pt desktop font, the windows must use it, show each text widget at its full size and fit a 1366x768 screen.

#include <cstdio>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFontInfo>
#include <QFontMetrics>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QListWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include "httraqt.h"
#include "usersettings.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "crashdialog.h"
#include "BuildStringDialog.h"
#include "ConfirmTab.h"
#include "FinalTab.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "NewProjTab.h"
#include "OptionsDialog.h"
#include "OptionsTab.h"
#include "ProgressTab.h"
#include "TransferDialog.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include "browserlogin.h"
#endif
#include "fitscreen.h"
#include "progresstext.h"
#include "altletter.h"
#include "decimaldot.h"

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
                for (const QString &word : noAlt(label->text()).split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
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

// Shows @p dialog, opened at the screen's corner when it is one that @p moves back onto the screen.
static void checkDialog(QWidget *dialog, const QString &where, bool moves = false)
{
    if (moves) {
        dialog->move(dialog->screen()->availableGeometry().bottomRight() - QPoint(50, 50));
    }

    dialog->show();
    checkShown(dialog, where);
    checkFits(dialog, where);
}

static void checkModal(const QString &where)
{
    QTimer::singleShot(0, qApp, [where]() {
        QWidget *box = QApplication::activeModalWidget();
        expect(box != nullptr, where, "not shown");

        if (box != nullptr) {
            checkShown(box, where);
            checkFits(box, where);
            box->close();
        }
    });
}

// Does Build String show its help unwrapped, and the example path whole when the screen has room?
static void checkBuildString(BuildStringDialog *build, const QString &where)
{
    QLabel plain(build->label->text());
    plain.setFont(build->label->font());
    expect(build->label->width() >= plain.sizeHint().width(), where + " help wraps", sizeText(build->label->size()));
    QLabel whole(build->translate(_Q3));
    whole.setFont(build->label_2->font());
    const int width = whole.sizeHint().width();
    const int screen = build->screen()->availableGeometry().width();
    expect(width > screen * 3 / 4 || build->label_2->text() == whole.text(), where + " path cut", build->label_2->text());
    expect(width <= screen || build->label_2->text().contains(QChar(0x2026)), where + " path not cut", build->label_2->text());
    // The file name at the end is what the example shows.
    expect(build->label_2->text().endsWith(".gif"), where + " file name", build->label_2->text());
}

// Checks Build String with the home folder @p home, when the language's example shows it.
static void withHome(HTTraQt *app, const QString &home, const QString &where, const std::function<void(BuildStringDialog *)> &more)
{
    const QByteArray saved = qgetenv("HOME");
    const QByteArray profile = qgetenv("USERPROFILE");
    qputenv("HOME", home.toLocal8Bit());
    qputenv("USERPROFILE", home.toLocal8Bit());
    // The catalogs put the home folder in their texts when they load.
    app->getLangTable();

    if (app->translate(_Q3).contains(home)) {
        BuildStringDialog build(app, QString());
        build.show();
        checkBuildString(&build, where);
        checkFits(&build, where);
        checkNoScroll(build.findChild<QScrollArea *>("label_2Scroll"), where);
        more(&build);
    }

    qputenv("HOME", saved);
    qputenv("USERPROFILE", profile);
    app->getLangTable();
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
static void showPage(HTTraQt *app, int page, bool fromUnfit = true)
{
    if (fromUnfit) {
        unfit(app->pagesScroll);
    }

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

// Expects every row of @p grid in @p rows to be no taller than its tallest widget needs.
static void checkRowsPacked(QGridLayout *grid, int rows, const QString &where)
{
    for (int r = 0; r < rows; r++) {
        int need = 0;

        for (int c = 0; c < grid->columnCount(); c++) {
            if (QLayoutItem *item = grid->itemAtPosition(r, c)) {
                const int w = item->geometry().width();
                need = qMax(need, item->hasHeightForWidth() ? item->heightForWidth(w) : item->sizeHint().height());
            }
        }

        expect(grid->cellRect(r, 0).height() <= need, QString("%1 row %2 packed").arg(where).arg(r),
               QString("%1 > %2").arg(grid->cellRect(r, 0).height()).arg(need));
    }
}

// Checks the WinHTTrack layout of the wizard page @p page, where the page has spare height.
static void checkPageLayout(HTTraQt *app, int page, const QString &where)
{
    if (page == 1) {
        NewProjTab *project = static_cast<NewProjTab *>(app->widgets[1]);
        const int top = project->labelInstruction->geometry().top() - project->gridLayout_2->geometry().top();
        const int gap = project->horizontalLayout->geometry().top() - project->labelInstruction->geometry().bottom();
        expect(top <= project->gridLayout_2->verticalSpacing() && gap <= 2 * project->gridLayout_2->verticalSpacing(),
               where + " instruction and fields at the top", QString("%1, %2").arg(top).arg(gap));
        // Known spare height, so the check does not hang on the window's own size.
        const QSize window = app->size();
        const int before = project->height();
        app->resize(window.width(), window.height() + 200);
        settle();
        const int spare = project->height() - before;
        expect(spare >= 100, where + " page grows with the window", QString::number(spare));
        expect(project->groupBox->height() >= project->groupBox->sizeHint().height() + spare / 2,
               where + " Info box takes the free height", sizeText(project->groupBox->size()));
        app->resize(window);
        settle();
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    } else if (page == 2) {
        OptionsTab *urls = static_cast<OptionsTab *>(app->widgets[2]);
        const QRect box = urls->textEdit->geometry();
        QPushButton *button = urls->findChild<QPushButton *>("loginButton");
        const QRect login = button ? button->geometry() : QRect();

        expect(login.top() > box.bottom() && login.right() == box.right(), where + " login button under the URL box",
               QString("%1,%2 vs %3,%4").arg(login.right()).arg(login.top()).arg(box.right()).arg(box.bottom()));
#endif
    } else if (page == 4) {
        checkRowsPacked(static_cast<ProgressTab *>(app->widgets[4])->gridLayout, 4, where + " counters");
    } else if (page == 5) {
        FinalTab *end = static_cast<FinalTab *>(app->widgets[5]);

        const QRect log = end->label3->geometry();
        const QRect browse = end->label4->geometry();
        const int widest = qMax(end->label3->sizeHint().width(), end->label4->sizeHint().width());
        // As in WinHTTrack, the two buttons share one size and sit on the left.
        expect(log.size() == browse.size(), where + " end buttons share one size", sizeText(log.size()) + " vs " + sizeText(browse.size()));
        expect(log.width() <= widest + 4, where + " end buttons keep their width", QString("%1 > %2").arg(log.width()).arg(widest));
        expect(log.left() == browse.left() && log.left() <= end->layout()->contentsRect().left(), where + " end buttons on the left",
               QString("%1, %2").arg(log.left()).arg(browse.left()));
    }
}

static void setPointSize(int size)
{
    QFont font = QApplication::font();
    font.setPointSize(size);
    QApplication::setFont(font);
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);

    if (QApplication::primaryScreen()->availableGeometry().size() != screenSize) {
        std::printf("FAIL: the screen is %s, not %s\n", qPrintable(sizeText(QApplication::primaryScreen()->availableGeometry().size())),
                    qPrintable(sizeText(screenSize)));
        return 1;
    }

    // Another language, such as Deutsch, has longer texts.
    const QString language = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString("English");
    userSettings().setValue("LANGUAGE", language);

    setPointSize(pt);
    // The font in use explains a failure on another platform.
    const QFontInfo info(QApplication::font());
    std::printf("font: %s, %d px, \"Action:\" is %d px wide\n", qPrintable(info.family()), info.pixelSize(),
                QFontMetrics(QApplication::font()).horizontalAdvance("Action:"));
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    // As main() does, so the Log in button shows.
    app->pickDefaultLoginBackend();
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

    // A refit that does not grow the window leaves it where the user moved it.
    app->move(-200, app->y());
    settle();
    const QPoint moved = app->pos();
    const QSize fitted = app->pagesScroll->property("fittedMinimum").toSize();
    progress->l_rate->setText("1");
    settle();
    expect(app->pagesScroll->property("fittedMinimum").toSize() != fitted, "progress refit", "did not run");
    expect(app->pos() == moved, "progress refit position", QString("%1,%2").arg(app->x()).arg(app->y()));

    // A wider page grows the window rather than taking the project tree's width.
    showPage(app, 0, false);
    const int tree = app->dirView->width();

    for (int i = 1; i < 6; i++) {
        showPage(app, i, false);
        const bool full = app->frameGeometry().width() >= app->screen()->availableGeometry().width();
        expect(app->dirView->width() >= tree || full, QString("page%1 tree").arg(i), QString("%1 < %2").arg(app->dirView->width()).arg(tree));
    }

    // Going back and forth to the ready page keeps the window on the screen, and its width after the first visit.
    int ready = 0;

    for (int i = 0; i < 4; i++) {
        showPage(app, 3, false);
        const int width = app->frameGeometry().width();
        expect(width <= app->screen()->availableGeometry().width(), QString("ready visit %1 width").arg(i), QString::number(width));
        expect(i == 0 || width == ready, QString("ready visit %1 grows").arg(i), QString("%1 != %2").arg(width).arg(ready));
        ready = width;
        showPage(app, 0, false);
    }

    // The "On hold" box keeps its fields under its label and leaves the free space below it.
    showPage(app, 3, false);
    {
        ConfirmTab *confirm = static_cast<ConfirmTab *>(app->widgets[3]);
        const int gap = confirm->labelHH->mapTo(confirm, QPoint(0, 0)).y() - confirm->label05->mapTo(confirm, QPoint(0, confirm->label05->heightForWidth(confirm->label05->width()))).y();
        expect(gap >= 0 && gap <= confirm->label05->fontMetrics().height(), "on hold gap", QString::number(gap));
        expect(2 * confirm->group02->height() < confirm->height(), "on hold height",
               QString("%1 of %2").arg(confirm->group02->height()).arg(confirm->height()));
    }

    // A wide project tree must not push a full-width window past the screen.
    app->resize(app->screen()->availableGeometry().width() - (app->frameGeometry().width() - app->width()), app->height());
    app->move(app->screen()->availableGeometry().topLeft());
    settle();
    app->splitter_2->setSizes({app->splitter_2->width() / 2, app->splitter_2->width() / 2});
    settle();
    showPage(app, 3, false);
    checkFits(app, "wide tree");

    app->initOptions();
    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");
        dialog.pageList->setCurrentRow(dialog.pageList->count() - 1);

        for (int i = 0; i < dialog.pageList->count(); i++) {
            const QListWidgetItem *item = dialog.pageList->item(i);
            const QRect where = dialog.pageList->visualItemRect(item);
            const int text = dialog.pageList->fontMetrics().horizontalAdvance(item->text());
            const bool whole = where.width() >= text && dialog.pageList->viewport()->rect().contains(where);
            expect(whole || dialog.frameGeometry().width() >= dialog.screen()->availableGeometry().width(),
                   "options page name " + item->text() + " shows whole, or the dialog is as wide as the screen",
                   QString("%1 in %2").arg(text).arg(dialog.pageList->viewport()->width()));
        }

        for (int i = 0; i < dialog.pageList->count(); i++) {
            const QString where = "options " + dialog.pageList->item(i)->text();
            unfit(area);
            dialog.pageList->setCurrentRow(i);
            checkShown(&dialog, where);
            checkFits(&dialog, where);
            checkScroll(area, where);
            expect(!area->horizontalScrollBar()->isVisible(), where + " scrolls across", "at the screen width");

            QLineEdit *port = dialog.findChild<QLineEdit *>("editPort");

            if (port->isVisible()) {
                // Room for five digits past the empty field's minimum, and not for a sixth.
                const int empty = port->minimumSizeHint().width();
                const int five = port->fontMetrics().horizontalAdvance("65535");
                const int six = port->fontMetrics().horizontalAdvance("655350");
                expect(port->width() >= empty + five && port->width() < empty + six, where + " port fits 65535",
                       QString("%1 px, want %2 to %3").arg(port->width()).arg(empty + five).arg(empty + six - 1));
            }

            QPlainTextEdit *alias = dialog.findChild<QPlainTextEdit *>("editHostAlias");

            if (alias->isVisible()) {
                expect(alias->viewport()->height() >= 3 * alias->fontMetrics().lineSpacing(), where + " host aliases show 3 lines",
                       QString::number(alias->viewport()->height()) + " px");
            }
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
        checkDialog(&url, "inserturl", true);
        BuildStringDialog build(app, QString());
        build.show();
        checkShown(&build, "buildstring");
        checkFits(&build, "buildstring");
        checkNoScroll(build.findChild<QScrollArea *>("label_2Scroll"), "buildstring");
        checkBuildString(&build, "buildstring");
        // A short example must not make the help wrap.
        withHome(app, "/x5h", "short buildstring", [](BuildStringDialog *) {});
        LinkDialog link("a.html", LinkDialog::hostScopes("www.example.com"), app);
        checkDialog(&link, "link", true);
        LogDialog log(QDir::tempPath(), false, app);
        checkDialog(&log, "log");
        TransferDialog transfers([]() {
            return QVector<t_StatsBuffer>();
        }, QString(), app);
        checkDialog(&transfers, "transfers");
        AcceptDialog accept(app, QMap<QString, QString>(), QUrl());
        checkDialog(&accept, "accept", true);
        QTemporaryDir crashDir;
        QFile crashFile(crashDir.filePath("crash-20270101-000000-1.txt"));

        if (crashFile.open(QIODevice::WriteOnly)) {
            crashFile.write("Signal: 11 (SIGSEGV), code 1\nThread: main\n");
            crashFile.close();
        }

        CrashDialog crash(crashFile.fileName(), [](const QUrl &) {}, app);
        checkDialog(&crash, "crash");
#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
        BrowserLoginWindow login(QUrl("about:blank"), "Log in", "Done", "tls", "crash", "Help", QUrl("about:blank"), "Go",
                                 "Clear login", QString(), app);
        checkDialog(&login, "login");
#endif
    }

    checkModal("messagebox");
    MessageBox::exec(app, "Title", "Some text", QMessageBox::Question);

    // At a common desktop size nothing scrolls, and the options keep one size from page to page.
    setPointSize(9);

    for (int i = 0; i < 6; i++) {
        showPage(app, i);
        checkNoScroll(app->pagesScroll, QString("9 pt page%1").arg(i));
        checkPageLayout(app, i, QString("9 pt page%1").arg(i));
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
        AboutDialog about(app);
        about.show();
        settle();
        expect(about.bannerButton->width() >= about.bannerButton->sizeHint().width(), "9 pt about logo", sizeText(about.bannerButton->size()));
        BuildStringDialog build(app, QString());
        build.show();
        checkBuildString(&build, "9 pt buildstring");
        checkFits(&build, "9 pt buildstring");
    }

    {
        // A home path wider than the screen is cut in its middle.
        const QString deep = QDir::tempPath() + "/" + QString("deep/").repeated(100) + "home";
        withHome(app, deep, "9 pt deep buildstring", [deep](BuildStringDialog *build) {
            expect(build->label_2->text().contains(deep.left(deep.indexOf("deep") + 5)), "9 pt deep buildstring start", build->label_2->text());
            expect(!build->label_2->text().contains(deep), "9 pt deep buildstring elided", build->label_2->text());
        });
    }

    {
        QSettings s = userSettings();
        s.remove("sizeSettings");
        s.remove("posSettings");
    }

    {
        OptionsDialog dialog(app);
        dialog.show();
        settle();
        QScrollArea *area = dialog.findChild<QScrollArea *>("widgetOptionsScroll");
        const QSize start = dialog.size();

        for (int i = 0; i < dialog.pageList->count(); i++) {
            const QString where = "9 pt options " + dialog.pageList->item(i)->text();
            dialog.pageList->setCurrentRow(i);
            checkNoScroll(area, where);
            checkTop(area->widget(), where);
            checkFits(&dialog, where);
            expect(dialog.size() == start, where + " size", sizeText(dialog.size()) + " != " + sizeText(start));

            // The page, not the buttons, takes the spare height.
            expect(dialog.buttonOk->height() <= dialog.buttonOk->sizeHint().height(), where + "/buttonOk grows", sizeText(dialog.buttonOk->size()));

            QLabel *line = dialog.helpLine;
            const QWidget *page = dialog.pageStack->currentWidget();
            const int textX = line->mapTo(&dialog, line->contentsRect().topLeft()).x();
            const int pageX = page->mapTo(&dialog, page->layout()->contentsRect().topLeft()).x();
            expect(textX == pageX, where + " help line lines up with the page", QString("%1 != %2").arg(textX).arg(pageX));

            // Each help text fits under the page, so the page never moves.
            for (const QWidget *w : page->findChildren<QWidget *>()) {
                if (w->toolTip().isEmpty()) {
                    continue;
                }

                line->setText(w->toolTip());
                dialog.layout()->activate();
                const QString what = where + " help of " + w->objectName();
                expect(line->height() >= line->heightForWidth(line->width()), what + " is cut", QString("%1 < %2").arg(line->height()).arg(line->heightForWidth(line->width())));
                expect(line->y() >= area->geometry().bottom(), what + " covers the page", QString("%1 < %2").arg(line->y()).arg(area->geometry().bottom()));
                expect(dialog.size() == start, what + " resizes the dialog", sizeText(dialog.size()));
            }
        }
    }

    // Back at the large font, a transfer row shows each operation and the widest size in full.
    {
        QTableWidget *sheet = progress->progressSheet;
        const int smallSize = sheet->columnWidth(SIZE_COLUMN);
        setPointSize(pt);
        showPage(app, 4);
        expect(sheet->columnWidth(SIZE_COLUMN) > smallSize, "progress size column follows the font",
               QString("%1 <= %2").arg(sheet->columnWidth(SIZE_COLUMN)).arg(smallSize));
        app->engine.newOpt();
        app->engine.ended = false;
        app->engine.resetInfo();
        app->engine.info.refresh = 1;
        const qint64 widest = 1023LL * 1024 * 1024 + 1038100;
        expect(decimalDot(byteCountText(widest)) == "1023.99MiB", "progress widest size", byteCountText(widest));
        // QCommonStyle pads the text of an item by this margin.
        const int margin = 2 * (sheet->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, sheet) + 1);
        const auto fits = [sheet, margin](int column) {
            const QString text = sheet->item(0, column)->text();
            const int need = sheet->fontMetrics().horizontalAdvance(text) + margin;
            const int got = sheet->visualRect(sheet->model()->index(0, column)).width();
            expect(!text.isEmpty() && need <= got, "progress row " + text, QString("%1 > %2").arg(need).arg(got));
        };

        for (int key : {_RECEIVE, _REQUEST, _CONNECT, _SEARCH, _READY, _ERROR}) {
            app->engine.rows[0].strStatus = app->translate(key);
            app->engine.rows[0].name = "example.com/index.html";
            app->engine.rows[0].sizeTotal = widest;
            progress->inProcessRefresh();
            settle();
            fits(DESCR_COLUMN);
            fits(SIZE_COLUMN);
        }

        app->engine.opt()->state._hts_in_html_parsing = 1;
        progress->inProcessRefresh();
        settle();
        fits(DESCR_COLUMN);
        app->engine.opt()->state._hts_in_html_parsing = 0;
        checkShown(app, "progress row");
        app->engine.clearRows();
        app->engine.freeOpt();
    }

    expect(sized > 200, "widgets checked", QString::number(sized));

    if (failures == 0) {
        std::printf("PASS\n");
    }

    delete app;
    return failures == 0 ? 0 : 1;
}
