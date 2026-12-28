// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Keyboard use of the Options dialog: first field focused, Tab order, default button, Esc, page keys.

#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QStringList>
#include <QTabBar>
#include <QTest>
#include <QTextEdit>
#include "check.h"
#include "httraqt.h"
#include "OptionsDialog.h"

static const char *forms[OPTION_SITES] = {"proxyForm", "rulezForm", "limitsForm", "flowForm", "linksForm", "buildForm",
                                          "spiderForm", "mimeForm", "browserForm", "logForm", "expertsForm"
                                         };

static void expect(bool ok, const QString &what, const QString &detail = QString())
{
    expect(ok, qPrintable(detail.isEmpty() ? what : what + " (" + detail + ")"));
}

// The named control that holds the focus: an editable combo box for its line edit.
static QWidget *focused()
{
    QWidget *w = QApplication::focusWidget();

    while (w != nullptr && (w->objectName().isEmpty() || w->objectName().startsWith("qt_"))) {
        w = w->parentWidget();
    }

    return w;
}

static QString focusName()
{
    return focused() != nullptr ? focused()->objectName() : QString("none");
}

static void open(OptionsDialog &d)
{
    d.show();
    d.activateWindow();
    expect(waitFor([&d] { return QApplication::activeWindow() == &d; }), "the Options dialog is active");
}

static bool inForm(OptionsDialog &d, int page)
{
    QWidget *form = d.findChild<QWidget *>(forms[page]);
    return focused() != nullptr && form->isAncestorOf(focused());
}

// Clicks tab @p n of the two visible rows, as a mouse does.
static void clickTab(OptionsDialog &d, int n)
{
    const int first = d.findChild<QTabBar *>("tabRowFirst")->count() - 1;
    QTabBar *row = d.findChild<QTabBar *>(n < first ? "tabRowFirst" : "tabRowSecond");
    const int i = n < first ? n : n - first;
    QTest::mouseClick(row, Qt::LeftButton, Qt::NoModifier, row->tabRect(i).center());
}

// Does the dialog open with the first field focused, and does each tab click focus its page's first field?
static void firstField(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    open(d);
    expect(focusName() == "editProxy", "the dialog opens in the proxy address", focusName());

    const QMap<int, QString> first = {{0, "editProxy"}, {2, "comboMaxDep"}, {3, "labelConn"}, {6, "label1237"}, {10, "label1029"}};

    for (int n : {2, 0, 3, 1, 4, 5, 6, 7, 8, 9, 10, 3}) {
        clickTab(d, n);
        QApplication::processEvents();
        expect(d.findChild<QTabBar *>("tabBar")->currentIndex() == n, QString("the click selects tab %1").arg(n));
        expect(inForm(d, n) && (!first.contains(n) || focusName() == first[n]),
               QString("a click on tab %1 focuses its first field").arg(n), focusName());
    }

    // Arrow keys on a tab row keep the focus there, so the next arrow moves on.
    QTabBar *row = d.findChild<QTabBar *>("tabRowFirst");
    clickTab(d, 1);
    row->setFocus(Qt::TabFocusReason);
    QTest::keyClick(row, Qt::Key_Right);
    expect(d.findChild<QTabBar *>("tabBar")->currentIndex() == 2 && QApplication::focusWidget() == row,
           "Right on the tab row selects the next tab and keeps the focus on the row", focusName());
}

// Does Tab go through each page in the order the fields show, then the buttons and the tabs, and skip the scroll area?
static void tabOrder(HTTraQt *app)
{
    const QMap<int, QStringList> want = {
        {0, {"editProxy", "editPort", "comboProxyType", "editLogin", "editPass", "labelHide", "labelFtp"}},
        {2, {"comboMaxDep", "comboMaxExtDep", "editMaxHtml", "editMaxNHtml", "editMaxSize", "editPause", "comboMaxTime", "comboMaxTransf", "comboMaxConn", "comboMaxLinks"}},
        {3, {"labelConn", "label1033", "labelTimeout", "label1031_2", "labelRetries", "label1055", "label1032", "checkCheckCert", "checkNoCompression", "comboIPVersion", "comboMptcp", "editBind", "editPauseFiles", "editMaxRetryAfter"}},
        {6, {"label1237", "label1238", "label1239", "label1033_2", "label1242", "label1243", "editHostAlias", "label1241", "label1240", "editCookiesFile", "browseCookiesFile", "checkSitemap", "editSitemapUrl"}},
        {10, {"label1029", "label1046", "label1047", "label1048", "label1049", "editStripQuery", "label1021_2", "comboTypeCheck"}},
    };

    for (auto it = want.cbegin(); it != want.cend(); ++it) {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QTabBar *>("tabBar")->setCurrentIndex(it.key());
        QApplication::processEvents();
        QStringList fields;

        for (const QString &name : it.value()) {
            if (d.findChild<QWidget *>(name)->isEnabled()) {
                fields << name;
            }
        }

        QStringList seen{focusName()};

        for (int i = 0; i < 40 && (i == 0 || focusName() != fields.first()); i++) {
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
            seen << focusName();
        }

        // The scroll area around the pages would show as widgetOptionsScroll.
        const QStringList want = fields + QStringList{"pushDefault", "buttonHelp", "buttonCancel", "buttonOk", "tabRowFirst", "tabRowSecond", fields.first()};
        expect(seen == want, QString("Tab on %1 goes through the fields, the buttons and the tabs").arg(forms[it.key()]), seen.join(' '));
    }
}

// Does Tab leave the multi-line boxes, with their text left as it was?
static void tabLeavesBoxes(HTTraQt *app)
{
    const struct {
        int page;
        const char *box;
    } boxes[] = {{1, "scanList"}, {6, "editHostAlias"}, {8, "editOtherHeaders"}};

    for (const auto &b : boxes) {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QTabBar *>("tabBar")->setCurrentIndex(b.page);
        QWidget *box = d.findChild<QWidget *>(b.box);
        box->setFocus(Qt::TabFocusReason);
        const QString before = box->property("plainText").toString();
        QTest::keyClick(box, Qt::Key_Tab);
        expect(QApplication::focusWidget() != box && box->property("plainText").toString() == before, QString("Tab leaves %1").arg(b.box), focusName());
        QTest::keyClick(box, Qt::Key_Return);
        expect(box->property("plainText").toString() != before, QString("Enter in %1 still starts a line").arg(b.box));
    }
}

// Do Ctrl+Tab, Ctrl+Shift+Tab, Ctrl+PgDn and Ctrl+PgUp move between pages, wrapping at the ends?
static void pageKeys(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    open(d);
    QTabBar *tabs = d.findChild<QTabBar *>("tabBar");
    const struct {
        int key;
        Qt::KeyboardModifiers mods;
        int page;
        const char *name;
    } steps[] = {
        {Qt::Key_Tab, Qt::ControlModifier, 1, "Ctrl+Tab"},
        {Qt::Key_Tab, Qt::ControlModifier, 2, "Ctrl+Tab from the rule box"},
        {Qt::Key_PageDown, Qt::ControlModifier, 3, "Ctrl+PgDn"},
        {Qt::Key_PageUp, Qt::ControlModifier, 2, "Ctrl+PgUp"},
        {Qt::Key_Backtab, Qt::ControlModifier | Qt::ShiftModifier, 1, "Ctrl+Shift+Tab"},
        {Qt::Key_PageUp, Qt::ControlModifier, 0, "Ctrl+PgUp"},
        {Qt::Key_PageUp, Qt::ControlModifier, OPTION_SITES - 1, "Ctrl+PgUp on the first page"},
        {Qt::Key_PageDown, Qt::ControlModifier, 0, "Ctrl+PgDn on the last page"},
    };

    for (const auto &s : steps) {
        if (QString(s.name).contains("rule box")) {
            d.findChild<QTextEdit *>("scanList")->setFocus(Qt::TabFocusReason);
        }

        QTest::keyClick(QApplication::focusWidget(), Qt::Key(s.key), s.mods);
        expect(tabs->currentIndex() == s.page && inForm(d, s.page), QString("%1 shows page %2 with its field focused").arg(s.name).arg(s.page),
               QString::number(tabs->currentIndex()) + " " + focusName());
    }
}

// Is OK the default, so Enter on a field accepts, while Enter in a limit box only takes the value? Does Esc cancel?
static void enterAndEsc(HTTraQt *app)
{
    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        expect(d.findChild<QPushButton *>("buttonOk")->isDefault(), "OK is the default button");
        expect(!d.findChild<QPushButton *>("label1209")->isDefault(), "the Build page's Options button is not the default");
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        expect(!d.isVisible() && d.result() == QDialog::Accepted, "Enter in a field presses OK");
    }

    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QTabBar *>("tabBar")->setCurrentIndex(2);
        QComboBox *depth = d.findChild<QComboBox *>("comboMaxDep");
        depth->lineEdit()->setFocus(Qt::TabFocusReason);
        depth->lineEdit()->selectAll();
        QTest::keyClicks(depth->lineEdit(), "9");
        QTest::keyClick(depth->lineEdit(), Qt::Key_Return);
        expect(d.isVisible() && depth->findText("9") >= 0, "Enter in a limit box takes the value and leaves the dialog open");
    }

    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        expect(!d.isVisible() && d.result() == QDialog::Rejected, "Esc cancels");
    }
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    firstField(app);
    tabOrder(app);
    tabLeavesBoxes(app);
    pageKeys(app);
    enterAndEsc(app);
    delete app;
    return exitCode();
}
