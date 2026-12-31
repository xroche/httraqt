// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every page and dialog opens with the focus inside it, and Tab reaches every enabled control without getting stuck.

#include <cstdio>
#include <functional>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QTreeView>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include "check.h"
#include "a11ywindows.h"
#include "buttonPanel.h"

// Which controls may Tab miss for now, and why?
static const QMap<QString, QString> keyGaps = {};

// Is @p w the project tree while it is empty? Tab passes over it then, by design.
static bool isEmptyProjectTree(const QWidget *w)
{
    const QTreeView *tree = qobject_cast<const QTreeView *>(w);
    return tree != nullptr && w->objectName() == "dirView" && tree->model() != nullptr
           && tree->model()->rowCount(tree->rootIndex()) == 0;
}

// Reaches the private page switch of HTTraQt.
struct A11yProbe {
    // Shows wizard page @p n as activatePage() does, without running the page's entry actions.
    static void showPage(HTTraQt *app, int n)
    {
        app->buttonsWidget->onButtons(n);
        app->widgets[n]->show();
        app->focusPage(n);

        for (int i = 0; i < HTTraQt::PageCount; i++) {
            if (i != n) {
                app->widgets[i]->hide();
            }
        }
    }

    // Returns where page @p n must open with the focus. Start and Final focus Next, as WinHTTrack does.
    static QWidget *focusHome(HTTraQt *app, int n)
    {
        return n == HTTraQt::StartPage || n == HTTraQt::FinalPage ? app->buttonsWidget->nextButton : app->widgets[n];
    }
};

// Returns the control the user sees for @p w, such as the combo box that owns a line edit or the view of a viewport.
static QWidget *controlOf(QWidget *w)
{
    QWidget *control = w;

    for (QWidget *p = w; p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<QComboBox *>(p) || qobject_cast<QAbstractSpinBox *>(p)) {
            control = p;
        }
    }

    QAbstractItemView *view = control->parentWidget() ? qobject_cast<QAbstractItemView *>(control->parentWidget()) : nullptr;
    return view != nullptr && view->viewport() == control ? view : control;
}

// Is @p w a control the user acts on, which Tab must reach?
static bool isControl(QWidget *w, QWidget *top)
{
    if (w->window() != top || !w->isVisible() || !w->isEnabled() || controlOf(w) != w || w->objectName().startsWith("qt_")
            || qobject_cast<QScrollBar *>(w)) {
        return false;
    }

    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<const QAbstractItemView *>(p) || qobject_cast<const QTabBar *>(p)) {
            return false; // the view or tab bar takes the keys for its parts
        }
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable();
    }

    if (w->testAttribute(Qt::WA_SetCursor) && w->cursor().shape() == Qt::PointingHandCursor) {
        return true; // clickable, so the keyboard must reach it too
    }

    if (const QLabel *l = qobject_cast<const QLabel *>(w)) {
        return l->text().contains("<a ", Qt::CaseInsensitive);
    }

    return qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w)
           || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QAbstractSlider *>(w) || qobject_cast<QAbstractItemView *>(w)
           || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QTabBar *>(w);
}

// Returns what Tab must reach for @p w. An exclusive radio button returns its group, because arrows move inside it.
static const QObject *stopOf(QWidget *w)
{
    QRadioButton *r = qobject_cast<QRadioButton *>(w);

    if (r == nullptr || !r->autoExclusive()) {
        return w;
    }

    return r->group() != nullptr ? static_cast<const QObject *>(static_cast<QObject *>(r->group())) : r->parentWidget();
}

// How many controls of @p top can take the focus from Tab?
static int focusableCount(QWidget *top)
{
    int n = 0;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        n += w->window() == top && w->isVisible() && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus) && controlOf(w) == w;
    }

    return n;
}

// Checks window @p top as it shows now, whose focus must start in @p page, named @p where in the failures. Returns one line per failure, keyed as in keyGaps.
static QStringList checkKeys(QWidget *top, QWidget *page, const QString &where)
{
    QStringList found;
    QWidget *start = QApplication::focusWidget();

    if (start == nullptr || (start != page && !page->isAncestorOf(start))) {
        found << where + ": opens with no focus in it";
        QTest::keyClick(top, Qt::Key_Tab);
        start = QApplication::focusWidget();
    }

    QMap<const QObject *, QWidget *> mustReach;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        if (isControl(w, top) && !mustReach.contains(stopOf(w)) && !isEmptyProjectTree(w)) {
            mustReach[stopOf(w)] = w;
        }
    }

    QSet<const QObject *> reached;

    const int steps = top->findChildren<QWidget *>().size(); // cell widgets take Tab stops too

    for (int i = 0; start != nullptr && i < steps; i++) {
        QWidget *before = QApplication::focusWidget();
        reached << stopOf(controlOf(before));
        QWidget *after = before;

        // Tab first walks the links of a label, so a trap is a control that keeps the focus for many presses.
        for (int press = 0; press < 20 && after == before; press++) {
            QTest::keyClick(before, Qt::Key_Tab);
            after = QApplication::focusWidget();
        }


        if (after == nullptr || after->window() != top) {
            found << a11yKey(controlOf(before)) + ": Tab leaves the window (" + where + ")";
            break;
        }

        if (after == before && focusableCount(top) > 1) {
            found << a11yKey(controlOf(before)) + ": Tab stays in it, a keyboard trap (" + where + ")";
            break;
        }

        if (controlOf(after) == controlOf(start)) {
            break; // back at the start
        }
    }

    for (auto it = mustReach.cbegin(); it != mustReach.cend(); ++it) {
        if (!reached.contains(it.key())) {
            found << a11yKey(it.value()) + ": Tab never reaches it (" + where + ")";
        }
    }

    return found;
}

// Shows and activates @p w, then checks it and each tab of its tab widgets. The focus must start in @p page.
static QStringList openAndCheck(QWidget *w, QWidget *page, const QString &where)
{
    w->show();
    w->activateWindow();
    expect(waitFor([w] { return QApplication::activeWindow() == w; }), qPrintable(where + " becomes active"));
    QStringList found = checkKeys(w, page, where);

    for (QTabWidget *tabs : w->findChildren<QTabWidget *>()) {
        for (int i = 1; tabs->isVisible() && i < tabs->count(); i++) {
            tabs->setCurrentIndex(i);
            found << checkKeys(w, w, where + " tab " + tabs->tabText(i));
        }

        tabs->setCurrentIndex(0);
    }

    return found;
}

// Runs a probe dialog built by @p build through the checker, and returns the keys it flags.
static QStringList flaggedKeys(const std::function<void(QDialog *)> &build)
{
    QDialog d;
    new QHBoxLayout(&d);
    build(&d);
    const QStringList keys = a11yKeysOf(openAndCheck(&d, &d, "probe"));
    d.hide();
    return keys;
}

static QWidget *add(QDialog *d, QWidget *w, const char *name)
{
    w->setObjectName(name);
    d->layout()->addWidget(w);
    return w;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls); // as macOS with full keyboard access

    // Each probe must flag exactly its bad controls.
    const QStringList skipped = flaggedKeys([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QPushButton("Skipped"), "skipped")->setFocusPolicy(Qt::ClickFocus);
        add(d, new QSpinBox, "skippedSpin")->setFocusPolicy(Qt::ClickFocus);
        add(d, new QTreeView, "skippedTree")->setFocusPolicy(Qt::ClickFocus);
        add(d, new QPushButton("Last"), "last");
    });
    expect(skipped == QStringList({"QDialog::skipped", "QDialog::skippedSpin", "QDialog::skippedTree"}), qPrintable("a control with no Tab focus is flagged: " + skipped.join(", ")));
    const QStringList trapped = flaggedKeys([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QPlainTextEdit, "trap");
        add(d, new QPushButton("Last"), "last");
    });
    expect(trapped == QStringList{"QDialog::last", "QDialog::trap"}, qPrintable("a text box that keeps Tab is flagged: " + trapped.join(", ")));
    const QStringList unfocused = flaggedKeys([](QDialog * d) {
        add(d, new QPushButton("Mouse"), "mouse")->setFocusPolicy(Qt::NoFocus);
    });
    expect(unfocused == QStringList{"QDialog::mouse", "probe"} /* the no-focus line is keyed by the window */, qPrintable("a dialog with no focus is flagged: " + unfocused.join(", ")));
    const QStringList clickables = flaggedKeys([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QLabel("<a href=\"https://www.httrack.com/\">Site</a>"), "link");
        add(d, new QLabel("Banner"), "banner")->setCursor(Qt::PointingHandCursor);
    });
    expect(clickables == QStringList{"QDialog::banner", "QDialog::link"}, qPrintable("a link or a clickable label out of Tab's reach is flagged: " + clickables.join(", ")));
    const QStringList radios = flaggedKeys([](QDialog * d) {
        add(d, new QRadioButton("One"), "one");
        add(d, new QRadioButton("Two"), "two");
        add(d, new QPushButton("Last"), "last");
    });
    expect(radios.isEmpty(), qPrintable("Tab may skip the other buttons of a radio group: " + radios.join(", ")));

    const QStringList gapLeft = a11yGapFailures({"A: Tab never reaches it (x)", "A: Tab stays in it (x)", "B: x"},
    {{"A: Tab never reaches it", "kept"}, {"C", "stale"}});
    expect(gapLeft == QStringList({"A: Tab stays in it (x)", "B: x", "C: is in the allowlist, but passes now"}),
           qPrintable("an allowlist entry covers only its own failure: " + gapLeft.join(", ")));

    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();
    const QList<QWidget *> windows = a11yWindows(app, dir.path());
    QStringList found;

    for (QWidget *w : windows) {
        const QString name = w->metaObject()->className();

        if (w == app) {
            app->show();

            for (int n = 0; n < HTTraQt::PageCount; n++) {
                A11yProbe::showPage(app, n);
                found << openAndCheck(app, A11yProbe::focusHome(app, n), name + " page " + QString::number(n));
            }
        } else if (QListWidget *pages = w->findChild<QListWidget *>("pageList")) {
            for (int n = 0; n < pages->count(); n++) {
                pages->setCurrentRow(n);
                found << openAndCheck(w, w, name + " page " + QString::number(n));
            }
        } else {
            found << openAndCheck(w, w, name);
        }

        if (w != app) {
            w->hide();
        }
    }

    a11yExpectGaps(found, keyGaps);

    if (exitCode() == 0) {
        std::printf("a11ykeys: all checks passed (%d gaps left)\n", int(keyGaps.size()));
    }

    return exitCode();
}
