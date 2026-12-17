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
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include "includes/httraqt.h"
#include "includes/buttonPanel.h"
#include "version.h"

namespace
{
struct Step {
    const char *what;
    std::function<bool()> ready; // polled until true, then act runs once
    std::function<void()> act;
};

HTTraQt *app;
QString outDir;
QString siteUrl;
std::vector<Step> steps;
size_t current;
QElapsedTimer stepClock;
QStringList saved;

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

// Is a dialog of this class on top?
bool onTop(const char *cls)
{
    return modal() != nullptr && qstrcmp(modal()->metaObject()->className(), cls) == 0;
}

void shoot(QWidget *w, const QString &stem)
{
    QString file = outDir + "/" + stem + ".png";

    if (!w->grab().save(file)) {
        fail("cannot write " + file);
    }

    saved << stem;
    std::printf("shot %s\n", qPrintable(stem));
}

// Clicks later, so a modal exec() does not block the walk.
void clickLater(QAbstractButton *b)
{
    QTimer::singleShot(0, b, &QAbstractButton::click);
}

// The page must show for a moment before it is drawn, so layouts settle.
bool settled()
{
    return stepClock.elapsed() >= 400;
}

void add(const char *what, std::function<bool()> ready, std::function<void()> act)
{
    steps.push_back({what, std::move(ready), std::move(act)});
}

// Waits for a dialog of this class on top, then shoots it.
void addDialogShot(const char *cls, const QString &stem)
{
    add(cls, [cls] {
        return onTop(cls) && settled();
    }, [stem] {
        shoot(modal(), stem);
    });
}

void buildWalk()
{
    // Option tabs in OptionsDialog::headers order.
    static const char *optionTabs[] = {
        "04_options_links", "05_options_build", "06_options_scan_rules", "07_options_limits",
        "08_options_proxy", "09_options_experts_only", "10_options_mime_types",
        "11_options_flow_control", "12_options_spider", "13_options_browser_id",
        "14_options_log_index_cache"
    };
    const int browserTab = 9;

    add("start page", settled, [] {
        shoot(app, "01_startup");
        clickLater(app->buttonsWidget->nextButton);
    });
    add("project name", [] { return app->currentTab == 1 && settled(); }, [] {
        QComboBox *name = find<QComboBox>(app->widgets[1], "comboProjName");
        name->setEditText("Example");
        shoot(app, "02_project_name");
        clickLater(app->buttonsWidget->nextButton);
    });
    add("project setup", [] { return app->currentTab == 2 && settled(); }, [] {
        find<QTextEdit>(app->widgets[2], "textEdit")->setText(siteUrl);
        shoot(app, "03_project_setup");
        clickLater(find<QAbstractButton>(app->widgets[2], "label04")); // Add URL
    });
    add("add URL", [] {
        return onTop("InsertUrlDialog");
    }, [] {
        find<QLineEdit>(modal(), "label1234")->setText(siteUrl);
    });
    addDialogShot("InsertUrlDialog", "03b_add_url");
    add("close add URL", [] { return true; }, [] {
        modal()->reject();
        clickLater(find<QAbstractButton>(app->widgets[2], "label01")); // Set options
    });

    for (int i = 0; i < int(sizeof(optionTabs) / sizeof(*optionTabs)); i++) {
        add("options tab", [] {
            return onTop("OptionsDialog");
        }, [i] {
            find<QTabBar>(modal(), "tabBar")->setCurrentIndex(i);
        });
        addDialogShot("OptionsDialog", optionTabs[i]);

        if (i == browserTab) {
            add("accept headers", [] { return true; }, [] {
                clickLater(find<QAbstractButton>(modal(), "buttonAcceptHeaders"));
            });
            addDialogShot("AcceptDialog", "13b_options_accept_headers");
            add("close accept headers", [] { return true; }, [] {
                modal()->reject();
            });
        }
    }

    add("close options", [] {
        return onTop("OptionsDialog");
    }, [] {
        modal()->reject();
        clickLater(app->buttonsWidget->nextButton);
    });
    add("ready", [] { return app->currentTab == 3 && modal() == nullptr && settled(); }, [] {
        shoot(app, "15_ready_to_start");
        clickLater(app->buttonsWidget->nextButton);
    });
    // Five seconds into the slow demo crawl, the counters have moved.
    add("progress", [] {
        if (app->currentTab == 5) {
            fail("the mirror ended before the progress shot");
        }

        return app->currentTab == 4 && stepClock.elapsed() >= 5000;
    }, [] {
        shoot(app, "16_mirror_progress");
    });
    add("finished", [] { return app->currentTab == 5 && settled(); }, [] {
        shoot(app, "17_mirror_finished");
    });
}

void tick()
{
    if (current >= steps.size()) {
        return;
    }

    // Only the walk's own dialogs may open, so any other box is a failure.
    if (QWidget *m = QApplication::activeModalWidget()) {
        static const QStringList expected = {"InsertUrlDialog", "OptionsDialog", "AcceptDialog"};

        if (!expected.contains(QString(m->metaObject()->className()))) {
            fail(QString("unexpected dialog \"%1\" during step \"%2\"").arg(m->windowTitle(), steps[current].what));
        }
    }

    if (stepClock.elapsed() > 120000) {
        fail(QString("timed out in step \"%1\"").arg(steps[current].what));
    }

    if (!steps[current].ready()) {
        return;
    }

    steps[current].act();
    current++;
    stepClock.restart();

    if (current == steps.size()) {
        QFile list(outDir + "/shots.txt");

        if (!list.open(QFile::WriteOnly) || list.write((saved.join("\n") + "\n").toUtf8()) < 0) {
            fail("cannot write shots.txt");
        }

        list.close();
        QApplication::exit(0);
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
    // The other GUI sets are about 1024 pixels wide.
    app->resize(1024, 720);
    app->show();

    buildWalk();
    stepClock.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, tick);
    timer.start(100);

    return qapp.exec();
}
