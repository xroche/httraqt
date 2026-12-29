// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Walks the wizard on a demo site and saves one PNG per screen: shoot OUTDIR URL.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStyle>
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "FinalTab.h"
#include "version.h"

namespace
{
// Wizard pages, as HTTraQt::currentTab and HTTraQt::widgets number them.
enum Page { Start, NewProject, Options, Confirm, Progress, Final };

struct Step {
    QString what;
    std::function<bool()> ready; // polled until true, then act runs once
    std::function<void()> act;
};

HTTraQt *app;
QString outDir;
QString siteUrl;
std::vector<Step> steps;
size_t current;
QElapsedTimer sinceLastStep;

[[noreturn]] void fail(const QString &why)
{
    std::fprintf(stderr, "shoot: %s\n", qPrintable(why));

    if (QWidget *w = QApplication::activeModalWidget()) {
        w->grab().save(outDir + "/FAILED.png");
    } else {
        app->grab().save(outDir + "/FAILED.png");
    }

    // A modal loop may still be running, and it would swallow QApplication::exit.
    std::fflush(nullptr);
    std::_Exit(1);
}

template <class T> T *find(QObject *root, const char *name)
{
    T *w = root->findChild<T *>(name);

    if (w == nullptr) {
        fail(QString("no widget named %1").arg(name));
    }

    return w;
}

QDialog *modal()
{
    return qobject_cast<QDialog *>(QApplication::activeModalWidget());
}

bool onTop(const char *cls)
{
    return modal() != nullptr && qstrcmp(modal()->metaObject()->className(), cls) == 0;
}

QWidget *logDialog()
{
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (w->isVisible() && qstrcmp(w->metaObject()->className(), "LogDialog") == 0) {
            return w;
        }
    }

    return nullptr;
}

bool onPage(Page p)
{
    return app->currentTab == p;
}

void shoot(QWidget *w, const QString &stem)
{
    QString file = outDir + "/" + stem + ".png";

    if (!w->grab().save(file)) {
        fail("cannot write " + file);
    }

    std::printf("shot %s\n", qPrintable(stem));
    std::fflush(stdout);
}

// Clicks later, so a modal exec() does not block the walk.
void clickLater(QAbstractButton *b)
{
    QTimer::singleShot(0, b, &QAbstractButton::click);
}

// Wait 400 ms so layouts settle before the shot.
bool settled()
{
    return sinceLastStep.elapsed() >= 400;
}

void add(const QString &what, std::function<bool()> ready, std::function<void()> act)
{
    steps.push_back({what, std::move(ready), std::move(act)});
}

// Runs act on the next tick.
void add(const QString &what, std::function<void()> act)
{
    add(what, [] { return true; }, std::move(act));
}

void addDialogShot(const char *cls, const QString &stem)
{
    add(stem, [cls] { return onTop(cls) && settled(); }, [stem] { shoot(modal(), stem); });
}

void buildWalk()
{
    // OptionsDialog tabs in order. A file's number is not its tab position.
    static const struct {
        int name;
        const char *stem;
    } optionTabs[] = {
        {_PROXY, "08_options_proxy"},
        {_SCANRULEZ, "06_options_scan_rules"},
        {_LIMITS, "07_options_limits"},
        {_FLOWCONTROL, "11_options_flow_control"},
        {_LINKS, "04_options_links"},
        {_BUILD, "05_options_build"},
        {_SPIDER, "12_options_spider"},
        {_MIMETYPES, "10_options_mime_types"},
        {_BROWSERID, "13_options_browser_id"},
        {_LOGINDEX, "14_options_log_index_cache"},
        {_EXPERTS, "09_options_experts_only"},
    };
    const int tabCount = int(sizeof(optionTabs) / sizeof(*optionTabs));

    add("01_startup", settled, [] {
        shoot(app, "01_startup");
        clickLater(app->buttonsWidget->nextButton);
    });
    add("02_project_name", [] { return onPage(NewProject) && settled(); }, [] {
        find<QComboBox>(app->widgets[NewProject], "comboProjName")->setEditText("Example");
        shoot(app, "02_project_name");
        QMetaObject::invokeMethod(app, "quit", Qt::QueuedConnection);
    });
    addDialogShot("QMessageBox", "02b_confirm_quit");
    add("answer no", [] {
        clickLater(static_cast<QMessageBox *>(modal())->button(QMessageBox::No));
    });
    add("leave the project name", [] { return modal() == nullptr && onPage(NewProject); }, [] {
        clickLater(app->buttonsWidget->nextButton);
    });
    add("03_project_setup", [] { return onPage(Options) && settled(); }, [] {
        find<QTextEdit>(app->widgets[Options], "textEdit")->setText(siteUrl);
        shoot(app, "03_project_setup");
        clickLater(find<QAbstractButton>(app->widgets[Options], "label04")); // Add URL
    });
    add("type the URL", [] { return onTop("InsertUrlDialog"); }, [] {
        find<QLineEdit>(modal(), "label1234")->setText(siteUrl); // the address field
    });
    addDialogShot("InsertUrlDialog", "03b_add_url");
    add("close add URL", [] {
        modal()->reject();
        clickLater(find<QAbstractButton>(app->widgets[Options], "label01")); // Set options
    });

    for (int i = 0; i < tabCount; i++) {
        add(optionTabs[i].stem, [] { return onTop("OptionsDialog"); }, [i] {
            QTabBar *bar = find<QTabBar>(modal(), "tabBar");
            QString name = bar->tabText(i);

            // A new or moved tab would give every later shot the wrong name.
            const QString want = cTranslator::translate(optionTabs[i].name);

            if (bar->count() != tabCount || name.isEmpty() || name != want) {
                fail(QString("options tab %1 is \"%2\" of %3, expected \"%4\" of %5")
                     .arg(i).arg(name).arg(bar->count()).arg(want).arg(tabCount));
            }

            bar->setCurrentIndex(i);
        });
        addDialogShot("OptionsDialog", optionTabs[i].stem);

        if (optionTabs[i].name == _BROWSERID) {
            add("open accept headers", [] {
                clickLater(find<QAbstractButton>(modal(), "buttonAcceptHeaders"));
            });
            addDialogShot("AcceptDialog", "13b_options_accept_headers");
            add("close accept headers", [] { modal()->reject(); });
        }

#ifndef Q_OS_MACOS // TODO: the walk crashed here on macOS CI
        if (optionTabs[i].name == _BUILD) {
            add("open build string", [] {
                clickLater(find<QAbstractButton>(modal(), "label1209"));
            });
            addDialogShot("BuildStringDialog", "05b_options_build_string");
            add("close build string", [] { return onTop("BuildStringDialog"); }, [] { modal()->reject(); });
        }
#endif
    }

    add("close options", [] { return onTop("OptionsDialog"); }, [] {
        modal()->reject();
        clickLater(app->buttonsWidget->nextButton);
    });
    add("15_ready_to_start", [] { return onPage(Confirm) && settled(); }, [] {
        shoot(app, "15_ready_to_start");
        clickLater(app->buttonsWidget->nextButton);
    });
    // The counters need a few seconds to move.
    add("16_mirror_progress", [] {
        if (onPage(Final)) {
            fail("the mirror ended before the progress shot");
        }

        return onPage(Progress) && sinceLastStep.elapsed() >= 5000;
    }, [] {
        shoot(app, "16_mirror_progress");
    });
    add("wait for the end", [] { return onPage(Final); }, [] {});
    add("17_mirror_finished", settled, [] {
        std::optional<MirrorEnd> end = static_cast<FinalTab *>(app->widgets[Final])->lastEnd();

        // A failed crawl still reaches the final page.
        if (end != MirrorEnd::Complete && !qEnvironmentVariableIsSet("SHOOT_ALLOW_FAILED_MIRROR")) {
            fail("the mirror did not complete");
        }

        shoot(app, "17_mirror_finished");
    });

#ifndef Q_OS_MACOS // a macOS menu is native, so grab() cannot see it
    static const struct {
        QMenu *Ui::MainWindow::*menu;
        const char *stem;
    } menus[] = {
        {&Ui::MainWindow::menuFile, "18a_menu_file"},
        {&Ui::MainWindow::menuPreferences, "18b_menu_preferences"},
        {&Ui::MainWindow::menuMirror, "18c_menu_mirror"},
        {&Ui::MainWindow::menuLog, "18d_menu_log"},
        {&Ui::MainWindow::menuWindow, "18e_menu_window"},
        {&Ui::MainWindow::menuHelp, "18f_menu_help"},
    };

    for (const auto &m : menus) {
        add(QString("open ") + m.stem, [m] {
            QMenu *menu = app->*m.menu;
            QRect r = app->menuBar()->actionGeometry(menu->menuAction());
            menu->popup(app->menuBar()->mapToGlobal(r.bottomLeft()));
        });
        add(m.stem, settled, [m] {
            QMenu *menu = app->*m.menu;
            shoot(menu, m.stem);
            menu->hide();
        });
    }
#endif

    add("open about", [] { QMetaObject::invokeMethod(app, "about", Qt::QueuedConnection); });
    addDialogShot("AboutDialog", "19_about");
    add("close about", [] { return onTop("AboutDialog"); }, [] {
        modal()->reject();
        QMetaObject::invokeMethod(app, "viewLog", Qt::QueuedConnection);
    });
    add("20_log", [] { return logDialog() != nullptr && settled(); }, [] {
        shoot(logDialog(), "20_log");
        logDialog()->close();
        QApplication::exit(0);
    });
}

void tick()
{
    // exit() lets the loop dispatch a few more events before it stops.
    if (current >= steps.size()) {
        return;
    }

    // Only the walk's own dialogs may open, so any other box is a failure.
    if (QWidget *m = QApplication::activeModalWidget()) {
        static const QStringList expected = {"InsertUrlDialog", "OptionsDialog", "AcceptDialog", "BuildStringDialog",
                                               "AboutDialog", "QMessageBox"
                                              };

        if (!expected.contains(QString(m->metaObject()->className()))) {
            fail(QString("unexpected dialog \"%1\" during step \"%2\"").arg(m->windowTitle(), steps[current].what));
        }
    }

    if (sinceLastStep.elapsed() > 120000) {
        fail(QString("timed out in step \"%1\"").arg(steps[current].what));
    }

    if (steps[current].ready()) {
        steps[current].act();
        current++;
        sinceLastStep.restart();
    }
}
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);

    if (argc != 3) {
        std::fprintf(stderr, "usage: %s OUTDIR URL\n", argv[0]);
        return 2;
    }

    outDir = QString::fromLocal8Bit(argv[1]);
    siteUrl = QString::fromLocal8Bit(argv[2]);

    if (!QDir().mkpath(outDir)) {
        std::fprintf(stderr, "shoot: cannot create %s\n", argv[1]);
        return 1;
    }

    app = new HTTraQt(0, Qt::Window);
    app->setLangGUI();
    app->setWindowTitle(QString(PROGRAM_NAME) + " v." + QString(HTTQTVERSION));
    // Match the 1024 px width of the other GUI sets. A maximized window ignores resize().
    app->setWindowState(app->windowState() & ~Qt::WindowMaximized);
    app->resize(1024, 720);
    app->show();
    std::printf("style %s\n", qPrintable(QApplication::style()->name()));

    buildWalk();
    sinceLastStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, tick);
    timer.start(100);

    return qapp.exec();
}
