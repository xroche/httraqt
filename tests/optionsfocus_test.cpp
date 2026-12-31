// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Keyboard use of the Options dialog: first field focused, Tab order, default button, Esc, page keys.

#include <algorithm>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QStringList>
#include <QListWidget>
#include <QStackedWidget>
#include <QTest>
#include <QTextEdit>
#include "check.h"
#include "httraqt.h"
#include "OptionsDialog.h"

static const char *forms[OPTION_SITES] = {"proxyForm", "rulezForm", "limitsForm", "flowForm", "linksForm", "buildForm",
                                          "spiderForm", "mimeForm", "browserForm", "logForm", "expertsForm"
                                         };
static const char *firstFields[OPTION_SITES] = {"editProxy", "label1021_3", "comboMaxDep", "labelConn", "label1023", "label1045",
                                                "label1238", "ident01", "label1053_1", "checkStoreAll", "label1029"
                                               };

static void expect(bool ok, const QString &what, const QString &detail = QString())
{
    expect(ok, qPrintable(detail.isEmpty() ? what : what + " (" + detail + ")"));
}

// focused() returns the named control that holds the focus, so an editable combo box stands for its line edit.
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

// Clicks page @p n in the page list, as a mouse does.
static void clickPage(OptionsDialog &d, int n)
{
    QListWidget *list = d.findChild<QListWidget *>("pageList");
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(n)).center());
}

// Returns the names of the dialog buttons, from left to right as the platform places them.
static QStringList buttonsInView(OptionsDialog &d)
{
    QList<QPushButton *> buttons = {d.buttonOk, d.buttonCancel, d.buttonHelp, d.pushDefault};
    std::sort(buttons.begin(), buttons.end(), [](const QPushButton * a, const QPushButton * b) {
        return a->mapToGlobal(QPoint()).x() < b->mapToGlobal(QPoint()).x();
    });
    QStringList names;

    for (const QPushButton *b : buttons) {
        names << b->objectName();
    }

    return names;
}

// Does the dialog open with the first field focused, and does each page click focus its page's first field?
static void firstField(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    open(d);
    expect(focusName() == "editProxy", "the dialog opens in the proxy address", focusName());

    for (int n : {2, 0, 3, 1, 4, 5, 6, 7, 8, 9, 10, 3}) {
        clickPage(d, n);
        QApplication::processEvents();
        expect(d.findChild<QListWidget *>("pageList")->currentRow() == n, QString("the click selects tab %1").arg(n));
        expect(focusName() == firstFields[n], QString("a click on tab %1 focuses %2").arg(n).arg(firstFields[n]), focusName());
    }

    // A click on a page name, made while the list has the focus, still focuses the page.
    QListWidget *list = d.findChild<QListWidget *>("pageList");
    list->setFocus(Qt::TabFocusReason);
    clickPage(d, 2);
    expect(focusName() == "comboMaxDep", "a click from the focused page list focuses the page's first field", focusName());

    // Arrow keys on the list keep the focus there, so the next arrow moves on.
    clickPage(d, 1);
    list->setFocus(Qt::TabFocusReason);
    QTest::keyClick(list, Qt::Key_Down);
    expect(list->currentRow() == 2 && QApplication::focusWidget() == list,
           "Down on the page list selects the next page and keeps the focus on the list", focusName());
    clickPage(d, 3);
    expect(focusName() == "labelConn", "a click after an arrow key still focuses the page's first field", focusName());
}

// Does Tab go through each page in the order the fields show, then the buttons and the page list, and skip the scroll area?
static void tabOrder(HTTraQt *app)
{
    const QMap<int, QStringList> want = {
        {0, {"editProxy", "editPort", "comboProxyType", "editLogin", "editPass", "labelHide", "labelFtp"}},
        {2, {"comboMaxDep", "comboMaxExtDep", "editMaxHtml", "editMaxNHtml", "editMaxSize", "editPause", "comboMaxTime", "comboMaxTransf", "comboMaxConn", "comboMaxLinks"}},
        {3, {"labelConn", "label1033", "comboIPVersion", "comboMptcp", "editBind", "labelTimeout", "label1031_2", "labelRetries", "editMaxRetryAfter", "label1055", "label1032", "editPauseFiles", "checkCheckCert", "checkNoCompression"}},
        {6, {"label1238", "label1239", "label1033_2", "checkSitemap", "editSitemapUrl", "label1237", "editCookiesFile", "browseCookiesFile", "label1241", "label1240", "label1242", "label1243", "editHostAlias"}},
        {10, {"label1029", "label1046", "label1047", "label1048", "label1049", "editStripQuery", "label1021_2", "comboTypeCheck"}},
    };

    for (auto it = want.cbegin(); it != want.cend(); ++it) {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QListWidget *>("pageList")->setCurrentRow(it.key());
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

        // If the scroll area took the focus, widgetOptionsScroll would appear here.
        const QStringList chain = fields + buttonsInView(d) + QStringList{"pageList", fields.first()};
        expect(seen == chain, QString("Tab on %1 goes through the fields, the buttons and the page list").arg(forms[it.key()]), seen.join(' '));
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
        d.findChild<QListWidget *>("pageList")->setCurrentRow(b.page);
        QWidget *box = d.findChild<QWidget *>(b.box);
        box->setFocus(Qt::TabFocusReason);
        const QString before = box->property("plainText").toString();
        QTest::keyClick(box, Qt::Key_Tab);
        expect(QApplication::focusWidget() != box && box->property("plainText").toString() == before, QString("Tab leaves %1").arg(b.box), focusName());
        box->setFocus(Qt::TabFocusReason);
        QTest::keyClick(d.windowHandle(), Qt::Key_Return);
        expect(d.isVisible() && box->property("plainText").toString() != before, QString("Enter in %1 still starts a line").arg(b.box));
    }
}

// Do Ctrl+Tab, Ctrl+Shift+Tab, Ctrl+PgDn and Ctrl+PgUp move between pages, wrapping at the ends?
static void pageKeys(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    open(d);
    QListWidget *list = d.findChild<QListWidget *>("pageList");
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
        expect(list->currentRow() == s.page && focusName() == firstFields[s.page], QString("%1 shows page %2 with its first field focused").arg(s.name).arg(s.page),
               QString::number(list->currentRow()) + " " + focusName());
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
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        expect(!d.isVisible() && d.result() == QDialog::Accepted, "Enter in a field presses OK");
    }

    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QListWidget *>("pageList")->setCurrentRow(2);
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

// Does Enter on a focused button press that button, rather than OK?
static void enterOnButton(HTTraQt *app)
{
    const struct {
        int page;
        const char *button;
    } buttons[] = {{0, "pushDefault"}, {0, "buttonHelp"}, {5, "label1209"}, {6, "browseCookiesFile"}};

    for (const auto &b : buttons) {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QListWidget *>("pageList")->setCurrentRow(b.page);
        QAbstractButton *button = d.findChild<QAbstractButton *>(b.button);
        // Count the clicks, rather than open a file dialog or the help.
        QObject::disconnect(button, &QAbstractButton::clicked, nullptr, nullptr);
        int clicks = 0;
        QObject::connect(button, &QAbstractButton::clicked, &d, [&clicks] { clicks++; });
        button->setFocus(Qt::TabFocusReason);
        QTest::keyClick(d.windowHandle(), Qt::Key_Return);
        expect(clicks == 1 && d.isVisible(), QString("Enter on %1 presses it and the dialog stays open").arg(b.button), focusName());
    }

    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        QAbstractButton *button = d.findChild<QAbstractButton *>("pushDefault");
        QObject::disconnect(button, &QAbstractButton::clicked, nullptr, nullptr);
        int clicks = 0;
        QObject::connect(button, &QAbstractButton::clicked, &d, [&clicks] { clicks++; });
        button->setFocus(Qt::TabFocusReason);
        QTest::keyClick(d.windowHandle(), Qt::Key_Enter, Qt::KeypadModifier);
        expect(clicks == 1 && d.isVisible(), "keypad Enter on pushDefault presses it and the dialog stays open");
    }

    // Enter on a check box or a plain list box presses OK, and leaves the box as it was.
    const struct {
        int page;
        const char *field;
    } fields[] = {{0, "labelHide"}, {9, "checkStoreAll"}, {0, "comboProxyType"}};

    for (const auto &f : fields) {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        d.findChild<QListWidget *>("pageList")->setCurrentRow(f.page);
        QWidget *field = d.findChild<QWidget *>(f.field);
        const QVariant before = field->property(qobject_cast<QComboBox *>(field) != nullptr ? "currentIndex" : "checked");
        field->setFocus(Qt::TabFocusReason);
        QTest::keyClick(d.windowHandle(), Qt::Key_Return);
        expect(!d.isVisible() && d.result() == QDialog::Accepted, QString("Enter on %1 presses OK").arg(f.field));
        expect(field->property(qobject_cast<QComboBox *>(field) != nullptr ? "currentIndex" : "checked") == before, QString("Enter on %1 leaves it as it was").arg(f.field));
    }

    app->initOptions();
    OptionsDialog d(app);
    open(d);
    d.findChild<QPushButton *>("buttonCancel")->setFocus(Qt::TabFocusReason);
    QTest::keyClick(d.windowHandle(), Qt::Key_Return);
    expect(!d.isVisible() && d.result() == QDialog::Rejected, "Enter on Cancel cancels");
}

// During a mirror, does a page with no live field focus the page list, and do clicks and page keys still reach later fields?
static void mirrorFocus(HTTraQt *app)
{
    app->global_opt = hts_create_opt(); // as during a mirror
    {
        app->initOptions();
        OptionsDialog d(app);
        open(d);
        expect(focusName() == "pageList", "a greyed proxy page leaves the focus on the page list", focusName());
        clickPage(d, 3);
        expect(focusName() == "labelConn", "a click on the Flow tab focuses its first live field", focusName());
        clickPage(d, 6);
        expect(focusName() == "pageList", "a greyed Spider page leaves the focus on the page list", focusName());
        QTest::keyClick(d.windowHandle(), Qt::Key_PageUp, Qt::ControlModifier);
        expect(focusName() == "label1034", "Ctrl+PgUp from the page list focuses the Build page's first live field", focusName());
        clickPage(d, 7);
        expect(focusName() == "pageList", "a greyed MIME page leaves the focus on the page list", focusName());
    }
    hts_free_opt(app->global_opt);
    app->global_opt = NULL;
}

// Does the line under the page show the focused control's tooltip, as keyboard users see no tooltip?
static void helpLine(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    open(d);
    QLabel *line = d.findChild<QLabel *>("helpLine");
    const QString proxyTip = d.findChild<QWidget *>("editProxy")->toolTip();
    expect(!proxyTip.isEmpty() && line->text() == proxyTip, "the help line shows the first field's tooltip", line->text());
    const QWidget *page = d.findChild<QStackedWidget *>("pageStack")->currentWidget();
    const int textX = line->mapTo(&d, line->contentsRect().topLeft()).x();
    const int pageX = page->mapTo(&d, page->layout()->contentsRect().topLeft()).x();
    expect(textX == pageX, "the help line lines up with the page text", QString("%1 != %2").arg(textX).arg(pageX));
    expect(line->isVisible() && line->height() >= 2 * line->fontMetrics().lineSpacing(), "the help line shows two lines");

    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    expect(focusName() == "editPort" && line->text() == focused()->toolTip() && line->text() != proxyTip,
           "Tab moves the help to the next field", line->text());

    QComboBox *combo = nullptr;

    for (QComboBox *c : d.findChildren<QComboBox *>()) {
        if (!c->toolTip().isEmpty() && c->view()->toolTip().isEmpty()) {
            combo = c;
            break;
        }
    }

    expect(combo != nullptr, "a combo box has help");

    if (combo != nullptr) {
        for (int n = 0; n < OPTION_SITES; n++) {
            if (d.pageStack->widget(n)->isAncestorOf(combo)) {
                d.findChild<QListWidget *>("pageList")->setCurrentRow(n);
            }
        }

        QApplication::processEvents();
        combo->setFocus(Qt::TabFocusReason);
        line->clear();
        combo->showPopup();
        expect(waitFor([combo] { return QApplication::focusWidget() == combo->view(); }) && line->text() == combo->toolTip(),
               "an open combo box list shows the combo box's help", combo->objectName() + ": " + line->text());
        combo->hidePopup();
    }

    QListWidget *list = d.findChild<QListWidget *>("pageList");
    list->setFocus(Qt::TabFocusReason);
    expect(list->toolTip().isEmpty() && line->text().isEmpty(), "a control with no help clears the line", line->text());

    d.pushDefault->setFocus(Qt::TabFocusReason);
    const QString saveTip = line->text();
    QDialog child(d.pageStack->currentWidget()); // as a file dialog or a message box opens
    QLineEdit other(&child);
    other.setToolTip("elsewhere");
    child.show();
    child.activateWindow();
    expect(QTest::qWaitForWindowActive(&child), "the child dialog is active");
    other.setFocus();
    expect(waitFor([&other] { return QApplication::focusWidget() == &other; }), "the child dialog's field takes the focus");
    expect(!saveTip.isEmpty() && line->text() == saveTip,
           "focus in a child dialog leaves the line alone", line->text());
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
    enterOnButton(app);
    mirrorFocus(app);
    helpLine(app);
    delete app;
    return exitCode();
}
