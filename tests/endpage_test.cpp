// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The end page's log button names and opens the error log when the mirror had errors,
// and Browse says so when the mirror has no index.html.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextEdit>
#include <QThread>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "FinalTab.h"
#include "LogDialog.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets

int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

void write(const QString &name, const char *text)
{
    QFile f(name);
    expect(f.open(QIODevice::WriteOnly) && f.write(text) > 0, "the test writes a log");
}

// Runs the event loop until @p done holds or @p ms pass, and returns @p done.
template <typename F> bool waitFor(F done, int ms)
{
    QElapsedTimer elapsed;
    elapsed.start();

    while (!done() && elapsed.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(5);
    }

    return done();
}

// Waits up to 5 s for @p button's text to vanish and come back.
bool blinks(QPushButton *button)
{
    return waitFor([button] { return button->text().isEmpty(); }, 5000)
           && waitFor([button] { return !button->text().isEmpty(); }, 5000);
}

// Waits up to 2 s for @p button's text to vanish.
bool blank(QPushButton *button)
{
    return waitFor([button] { return button->text().isEmpty(); }, 2000);
}

// Clicks @p button and returns the title of the log window it opens over @p app, or "" when none opens.
QString clickTitle(HTTraQt &app, QPushButton *button)
{
    button->click();
    LogDialog *log = app.findChild<LogDialog *>();
    const QString title = log ? log->windowTitle() : QString();
    delete log;
    return title;
}

// Clicks @p button and returns the text of the message box it opens, or "" when none opens.
QString clickBox(QPushButton *button)
{
    QString text;
    QTimer::singleShot(0, [&text] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            text = box->text();
            box->button(QMessageBox::Yes)->click();
        }
    });
    button->click();
    QCoreApplication::processEvents();
    return text;
}

// Runs a mirror of @p url, whose only page is missing, through the wizard until the end page shows.
void mirrorMissingPage(HTTraQt &app, const QString &base, const QString &url)
{
    int step = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] {
        if (elapsed.elapsed() > 60000) {
            std::printf("FAIL: the mirror did not reach the end page (step %d)\n", step);
            std::_Exit(1);
        }

        if (step == 0) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 1 && app.currentTab == NewProject) {
            app.widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app.widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("endpage");
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 2 && app.currentTab == Options) {
            app.currentWorkDir = base;
            app.widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 3 && app.currentTab == Confirm) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 4 && app.currentTab == Final) {
            qApp->exit();
        }
    });
    timer.start(50);
    qApp->exec();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    QDir(tmp.path()).mkdir("p");
    write(tmp.path() + "/p/hts-log.txt", "12:00:00\tInfo: \tok\n");
    write(tmp.path() + "/p/hts-err.txt", "12:00:00\tError: \tbad\n");

    HTTraQt app(0, Qt::Window);
    app.show();
    app.currentWorkDir = tmp.path();
    app.currentProject = "p";
    FinalTab *end = static_cast<FinalTab *>(app.widgets[Final]);
    QPushButton *button = end->findChild<QPushButton *>("label3");
    const QString log = cTranslator::translate(_VIEWLOG);
    const QString errLog = cTranslator::translate(_VIEWERRLOG);
    const QString logTitle = cTranslator::translate(_VIEW_LOG);

    app.SInfo.stat_errors = 3;
    end->translateTab();
    expect(button->text() == log, "before any mirror ends, the button says View log");
    expect(clickTitle(app, button) == logTitle, "before any mirror ends, it opens hts-log.txt");

    // Stands in for the browser, so the test sees what Browse opens.
    QTextBrowser opened;
    QDesktopServices::setUrlHandler("file", &opened, "setSource");
    QPushButton *browse = end->findChild<QPushButton *>("label4");
    const QString missing = clickBox(browse);
    expect(missing.contains("index.html") && missing.contains(QDir::toNativeSeparators(tmp.path() + "/p")),
           "Browse says the mirror has no index.html");
    expect(opened.source().isEmpty(), "Browse opens nothing when index.html is missing");
    write(tmp.path() + "/p/index.html", "<html></html>");
    expect(clickBox(browse).isEmpty(), "Browse shows no message when index.html exists");
    expect(opened.source() == QUrl::fromLocalFile(tmp.path() + "/p/index.html"), "Browse opens index.html");
    QDesktopServices::unsetUrlHandler("file");

    // The engine counts the 404 just before the mirror ends, so the end page must read the final count.
    QTcpServer server;
    expect(server.listen(QHostAddress::LocalHost), "the test server listens");
    QObject::connect(&server, &QTcpServer::newConnection, [&server] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s] {
                if (s->peek(s->bytesAvailable()).contains("\r\n\r\n")) {
                    s->readAll();
                    s->write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
                    s->disconnectFromHost();
                }
            });
        }
    });
    mirrorMissingPage(app, tmp.path(), QString("http://127.0.0.1:%1/").arg(server.serverPort()));
    expect(app.SInfo.stat_errors > 0, "the engine counted the missing page");
    expect(button->text() == errLog, "a mirror whose page is missing says View error log");

    QTimer *blink = end->findChild<QTimer *>("logBlink");
    const QSize size = button->size();
    const int width = button->sizeHint().width();
    expect(blink != nullptr && blink->isActive() && blink->interval() == 250, "the error log button blinks every 250 ms");
    expect(blinks(button), "the error log button text vanishes and comes back");
    expect(blank(button) && button->size() == size && button->minimumWidth() >= width && button->shortcut() == QKeySequence::mnemonic(errLog), "the blank button keeps its size and shortcut");

    expect(blank(button), "the button goes blank before a language change");
    end->translateTab();
    expect(button->text() == errLog, "a language change shows the text at once");

    expect(blank(button), "the button goes blank before the page is left");
    app.buttonsWidget->nextButton->click();
    expect(app.currentTab != Final && end->isHidden(), "Next leaves the end page");
    expect(!blink->isActive() && button->text() == errLog, "leaving the end page stops the blink with the text shown");
    end->showEndState(MirrorEnd::Complete);
    expect(!blink->isActive(), "a hidden end page with errors does not start the blink");

    end->show();
    expect(blink->isActive(), "showing the end page again restarts the blink");
    expect(blank(button), "the button goes blank before a mirror without errors");
    app.SInfo.stat_errors = 0;
    end->showEndState(MirrorEnd::Complete);
    expect(!blink->isActive() && button->text() == log, "a mirror without errors does not blink");
    end->hide();

    app.currentProject = "p";
    app.SInfo.stat_errors = 0;
    end->showEndState(MirrorEnd::Complete);
    expect(button->text() == log, "a mirror without errors keeps View log");
    expect(clickTitle(app, button) == logTitle, "it opens the log window on hts-log.txt");

    app.SInfo.stat_errors = 3;
    end->showEndState(MirrorEnd::Complete);
    expect(button->text() == errLog, "a mirror with errors says View error log");
    expect(clickTitle(app, button) == errLog, "it opens the log window on hts-err.txt");

    if (failures == 0) {
        std::printf("endpage: all checks passed\n");
    }

    return failures != 0;
}
