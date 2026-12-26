// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a "+ questions" mirror of a page with two foreign links. It presses F1 and answers
// the first "Link detected" question, presses Stop at the second, and checks the engine log.

#include <QDialogButtonBox>
#include <QFile>
#include <QKeyEvent>
#include <QLabel>
#include <QRadioButton>
#include "wizardtest.h"
#include "LinkDialog.h"

using namespace wizard;

namespace
{
enum OwnStep { Answer = MirrorStarted, StopAtSecond, WaitEnd, Done };
QList<QUrl> opened;

QByteArray serve(const QByteArray &path)
{
    return path != "/" ? QByteArray() :
           QByteArray("<html><body><a href=\"http://www.sub.example.com/x.html\">x</a>"
                      "<a href=\"http://other.example.org/y.html\">y</a></body></html>");
}

void setup(Page page)
{
    if (page == Options) {
        app->widgets[Options]->findChild<QComboBox *>("comboAction")->setCurrentIndex(1); // "+ questions"
    } else {
        app->SetProfile("Log", 1); // the answers are checked in the log
    }
}

LinkDialog *linkDialog()
{
    return qobject_cast<LinkDialog *>(QApplication::activeModalWidget());
}

QString question(LinkDialog *d)
{
    return d->findChild<QLabel *>()->text();
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "linkwizard", setup);

    switch (step) {
    case Answer:
        if (LinkDialog *d = linkDialog()) {
            if (!question(d).startsWith("www.sub.example.com/x.html")) {
                fail("the first question is not the first link");
            }

            if (QApplication::activeWindow() != d) {
                d->activateWindow(); // F1 needs the question active, so it waits for the next tick
                break;
            }

            app->urlOpener = [](const QUrl & link) {
                opened << link;
                return true;
            };
            QKeyEvent f1(QEvent::KeyPress, Qt::Key_F1, Qt::NoModifier);
            QApplication::sendEvent(d, &f1);

            if (opened.size() != 1 || opened[0].fileName() != "guide.html" || opened[0].fragment() != "qt/step-address") {
                fail("F1 in the link question does not open the address step's help");
            }

            QComboBox *scope = d->findChild<QComboBox *>();
            scope->setCurrentIndex(scope->findText("sub.example.com"));
            d->findChildren<QRadioButton *>()[LinkDialog::IgnoreBelow]->click();
            QTimer::singleShot(0, d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok), &QAbstractButton::click);
            next();
        }

        break;

    case StopAtSecond:
        if (LinkDialog *d = linkDialog()) {
            if (question(d).startsWith("other.example.org/y.html")) {
                QTimer::singleShot(0, app, &HTTraQt::onStopAll);
                next();
            }
        }

        break;

    case WaitEnd:
        if (sinceStep.elapsed() > 10000) {
            fail("Stop left the question open");
        }

        if (linkDialog() == nullptr && app->currentTab == Final) {
            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}

int finish(const QString &base)
{
    QFile log(base + "/linkwizard/hts-log.txt");

    if (!log.open(QIODevice::ReadOnly)) {
        fail("no hts-log.txt");
    }

    const QByteArray text = log.readAll();
    // 2001 ignores sub.example.com and below (scope 1); Stop answers "" (ignore the link).
    const bool ok = text.contains("answer '2001' (n=2001) for www.sub.example.com/x.html: forbidden, filters: -*.sub.example.com/*")
                    && text.contains("answer '' (n=0) for other.example.org/y.html: forbidden");

    if (!ok) {
        std::printf("log:\n%s\n", text.constData());
    }

    return !ok;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "linkwizard", serve, tick, finish);
}
