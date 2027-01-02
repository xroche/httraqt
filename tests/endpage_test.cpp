// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The end page's log button names and opens the error log when the mirror had errors,
// Browse says so when the mirror has no index.html, and a failed mirror explains the engine's reason.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <QAbstractButton>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextEdit>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include "httraqt.h"
#include "buttonPanel.h"
#include "FinalTab.h"
#include "LogDialog.h"
#include "ProgressTab.h"
#include "check.h"
#include "altletter.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets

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

// Waits up to 2 s for @p button's font to turn @p bold.
bool turns(QPushButton *button, bool bold)
{
    return waitFor([button, bold] { return button->font().bold() == bold; }, 2000);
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
    QObject scope; // cancels the timer before text goes away
    QTimer::singleShot(0, &scope, [&text] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            text = box->text();
            box->button(QMessageBox::Yes)->click();
        }
    });
    button->click();
    QCoreApplication::processEvents();
    return text;
}

// Runs a mirror of @p url as project @p name through the wizard until the end page shows, calling @p beforeStart on the last page.
void mirror(HTTraQt &app, const QString &base, const QString &name, const QString &url, const std::function<void()> &beforeStart = nullptr)
{
    int step = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
        if (elapsed.elapsed() > 60000) {
            std::printf("FAIL: the mirror did not reach the end page (step %d)\n", step);
            std::fflush(stdout);
            std::_Exit(1);
        }

        if (step == 0) {
            if (app.currentTab == Start) {
                step++;
            }

            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click); // Next on the end page goes to Start
        } else if (step == 1 && app.currentTab == NewProject) {
            app.widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app.widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText(name);
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 2 && app.currentTab == Options) {
            app.currentWorkDir = base;
            app.widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 3 && app.currentTab == Confirm) {
            if (beforeStart) {
                beforeStart();
            }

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
    const QString tip = cTranslator::translate(_TIP_VIEW_LOG);

    app.engine.info.stat_errors = 3;
    end->translateTab();
    expect(noAlt(button->text()) == log, "before any mirror ends, the button says View log");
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
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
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
    QStringList status;
    QObject::connect(app.statusBar(), &QStatusBar::messageChanged, &app, [&status](const QString &message) {
        status << message;
    });
    mirror(app, tmp.path(), "endpage", QString("http://127.0.0.1:%1/").arg(server.serverPort()));
    const QString ready = cTranslator::translate(_READY);
    const qsizetype running = status.indexOf(cTranslator::translate(_INPROGRESS) + " endpage");
    expect(running >= 0 && status.indexOf(ready, running) > running && app.statusBar()->currentMessage() == ready,
           "the status bar names the running mirror, then says Ready again");
    expect(app.engine.info.stat_errors > 0, "the engine counted the missing page");
    expect(noAlt(button->text()) == errLog, "a mirror whose page is missing says View error log");
    QLabel *text = end->findChild<QLabel *>("label1176");
    expect(text->text().endsWith(tip), "a mirror that logged errors does not end with the log tip");

    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[Progress]);
    QScrollBar *across = progress->logView->horizontalScrollBar();
    expect(across->value() == 0, "the end page shows the start of each log line");
    end->hide();
    app.engineLog.addLine(LOG_ERROR, std::string(400, 'x').c_str());
    progress->showLog();
    end->show();
    QApplication::processEvents();
    expect(across->maximum() > 0 && across->value() == 0, "a log filled while hidden shows the start of each line");
    expect(progress->logView->accessibleDescription().isEmpty(), "a log with lines is not described as empty");
    expect(keyboardSelects(progress->logView), "the keyboard moves a caret in the log");

    Emphasis *emphasis = static_cast<Emphasis *>(end->findChild<QObject *>("logEmphasis"));
    expect(emphasis != nullptr && emphasis->isBlinking() && button->font().bold(), "the error log button starts blinking bold");
    expect(turns(button, false) && turns(button, true), "the error log button turns normal and bold again");
    const QKeySequence letter = QKeySequence::mnemonic(button->text());
    // macOS has no Alt letters, so mnemonic() is empty there.
    const bool lettered = !letter.isEmpty() || QKeySequence::mnemonic("&x").isEmpty();
    expect(turns(button, false) && noAlt(button->text()) == errLog && lettered && button->shortcut() == letter,
           "the normal phase keeps the text and the Alt letter");
    QElapsedTimer blinking;
    blinking.start();
    expect(waitFor([emphasis] { return !emphasis->isBlinking(); }, 6000) && blinking.elapsed() < 5000 && button->font().bold(),
           "the blink ends within 5 s and the button stays bold");

    end->translateTab();
    expect(noAlt(button->text()) == errLog && emphasis->isOn() && !emphasis->isBlinking() && button->font().bold(),
           "a language change keeps the button bold without a new blink");

    app.buttonsWidget->nextButton->click();
    expect(app.currentTab != Final && end->isHidden(), "Next leaves the end page");
    expect(!emphasis->isOn() && !button->font().bold() && noAlt(button->text()) == errLog, "leaving the end page ends the emphasis");
    end->showEndState(MirrorEnd::Complete);
    expect(!emphasis->isOn(), "a hidden end page with errors does not start the blink");

    end->show();
    expect(emphasis->isBlinking(), "showing the end page again restarts the blink");
    app.engine.info.stat_errors = 0;
    end->showEndState(MirrorEnd::Complete);
    expect(!emphasis->isOn() && !button->font().bold() && noAlt(button->text()) == log, "a mirror without errors is not emphasized");
    end->hide();

    app.currentProject = "p";
    app.engine.info.stat_errors = 0;
    end->showEndState(MirrorEnd::Complete);
    expect(noAlt(button->text()) == log, "a mirror without errors keeps View log");
    expect(clickTitle(app, button) == logTitle, "it opens the log window on hts-log.txt");

    app.engine.info.stat_errors = 3;
    end->showEndState(MirrorEnd::Complete);
    expect(noAlt(button->text()) == errLog, "a mirror with errors says View error log");
    expect(clickTitle(app, button) == errLog, "it opens the log window on hts-err.txt");

    write(tmp.path() + "/page.html", "<html>ok</html>");
    mirror(app, tmp.path(), "clean", QUrl::fromLocalFile(tmp.path() + "/page.html").toString());
    expect(end->lastEnd() == MirrorEnd::Complete && !text->text().contains(tip), "a mirror without errors shows the log tip");

    // A folder in the way of the WARC archive makes the engine fail the mirror and say why.
    mirror(app, tmp.path(), "failed", QUrl::fromLocalFile(tmp.path() + "/page.html").toString(), [&app, &tmp] {
        app.SetProfile("Warc", 1);
        app.SetProfile("WarcFile", QString("a.warc"));
        QDir().mkpath(tmp.path() + "/failed/a.warc");
    });
    expect(end->lastEnd() == MirrorEnd::Failed, "a mirror that lost its WARC archive reads as failed");
    const QString failedText = cTranslator::translate(_MIRROR_FAILED);
    expect(text->text() == failedText + "\n\nThe WARC archive could not be written completely." + tip,
           "the failed mirror does not explain the lost WARC archive with the warc_lost text");

    // The engine refuses this pair before the run, so it gives a message but no reason.
    mirror(app, tmp.path(), "refusedopt", QUrl::fromLocalFile(tmp.path() + "/page.html").toString() + " --clean-urls -%M");
    expect(end->lastEnd() == MirrorEnd::Failed, "a mirror the engine refused does not read as failed");
    expect(text->text().startsWith(failedText + "\n\n\"--clean-urls cannot be used with -%M"), "a mirror the engine refused does not quote its message");

    const QString dns = cTranslator::translate(_REASON_DNS);
    const QString rolledBackText = cTranslator::translate(_MIRROR_ROLLED_BACK);
    mirror(app, tmp.path(), "dns", "http://no-such-host.invalid/");
    expect(end->lastEnd() == MirrorEnd::RolledBack, "a mirror of an unknown host reads as rolled back");
    expect(text->text().startsWith(rolledBackText + "\n\n" + dns + "\n\n") && dns.contains("name could not be found"),
           "a mirror of an unknown host does not say the name was not found");
    expect(text->text().startsWith("Nothing new was downloaded, so no files were changed."), "a first mirror that got nothing claims a restore");

    // Nothing listens on port 1.
    mirror(app, tmp.path(), "refused", "http://127.0.0.1:1/");
    expect(text->text().endsWith("\n\nCould not connect to the server. Check the address and your network."
                                 "\n\nLinks that failed on the network: 1\n  127.0.0.1:1/ (Connect Error)" + tip),
           "a mirror of a refused port does not say it could not connect, then list its one failed link");

    app.engine.info.stat_errors = 0;

    // The end page lists the first five failed links, each cut to 100 characters, and counts the rest.
    app.engineLog.resetFailedSummary();
    const std::string longPath = "/" + std::string(120, 'a');
    app.engineLog.addFailedLink("h", longPath.c_str(), "Not Found");

    for (int i = 1; i < 7; i++) {
        app.engineLog.addFailedLink("h", ("/" + std::to_string(i)).c_str(), "Not Found");
    }

    end->showEndState(MirrorEnd::Complete);
    const QString completeText = cTranslator::translate(mirrorEndTextId(MirrorEnd::Complete));
    expect(text->text() == completeText + "\n\nLinks that failed on the network: 7\n  h/" + QString(95, 'a') + "...\n  h/1 (Not Found)"
           "\n  h/2 (Not Found)\n  h/3 (Not Found)\n  h/4 (Not Found)\n  and 2 more, see the log file.",
           "the end page does not count the failed links and list the first five");
    app.engineLog.resetFailedSummary();

    // One unit over the limit is cut, and the cut never splits a surrogate pair.
    const std::string overByOne = "/" + std::string(87, 'a');
    const std::string pairAtCut = "/" + std::string(94, 'a') + "\xF0\x9F\x98\x80";
    app.engineLog.addFailedLink("h", overByOne.c_str(), "Not Found");
    app.engineLog.addFailedLink("h", pairAtCut.c_str(), "Not Found");
    end->showEndState(MirrorEnd::Complete);
    expect(text->text() == completeText + "\n\nLinks that failed on the network: 2\n  h/" + QString(87, 'a') + " (Not Fo..."
           "\n  h/" + QString(94, 'a') + "...",
           "a link one unit over the limit is not cut, or a cut splits a surrogate pair");
    app.engineLog.resetFailedSummary();

    end->showEndState(MirrorEnd::Failed, "<b>x</b>");
    expect(text->text() == failedText + "\n\n\"<b>x</b>\"", "a failed mirror does not quote its message once, verbatim");
    expect(text->textFormat() == Qt::PlainText, "the end text is not shown as plain text");

    end->showEndState(MirrorEnd::Failed);
    expect(text->text() == failedText, "a failed mirror with no message does not show the bare failed text");

    end->showEndState(MirrorEnd::Failed, "engine says", "dns");
    expect(text->text() == failedText + "\n\n" + dns, "a known reason does not replace the engine's message");

    end->showEndState(MirrorEnd::Failed, "engine says", "from_a_newer_engine");
    expect(text->text() == failedText + "\n\n\"engine says\"", "an unknown reason does not fall back to the engine's message");

    end->showEndState(MirrorEnd::RolledBack, "engine says", "dns");
    expect(text->text() == rolledBackText + "\n\n" + dns, "a rolled-back mirror does not explain a known reason");

    end->showEndState(MirrorEnd::RolledBack, "engine says", "from_a_newer_engine");
    expect(text->text() == rolledBackText, "a rolled-back mirror quotes the engine's message");

    end->showEndState(MirrorEnd::Failed, QString(), "run_write");
    expect(text->text().endsWith("hts-run.json could not be written."), "a write reason does not name its file");

    end->showEndState(MirrorEnd::Failed, QString(), "cache_write");
    expect(text->text().endsWith("hts-cache folder could not be written."), "a cache write reason does not name the hts-cache folder");

    for (MirrorEnd state : {MirrorEnd::Complete, MirrorEnd::Capped, MirrorEnd::Stopped}) {
        end->showEndState(state, "stale", "dns");
        expect(!text->text().contains("stale") && !text->text().contains(dns), "a mirror that did not fail gives a reason");
    }

    // The tip comes from the engine catalog, so another language shows its own text.
    app.engine.info.stat_errors = 3;
    end->showEndState(MirrorEnd::Complete);
    // Switching language is saved, so switch back or the next test starts in French.
    auto pickLanguage = [&app](const QString & name) {
        for (QActionGroup *group : app.findChildren<QActionGroup *>()) {
            for (QAction *a : group->actions()) {
                if (a->data().toString() == name) {
                    a->trigger();
                    return true;
                }
            }
        }

        return false;
    };
    const QString startLang = app.currentLang;
    const bool picked = pickLanguage("Francais");
    expect(picked && text->text().endsWith(QString::fromUtf8("\nConseil: sélectionnez la commande 'Voir le fichier journal' pour visionner les messages d'erreur et d'avertissement")),
           "the French end page does not show the French log tip");

    // The end page borrows the log tabs, and a new mirror carries their titles back.
    const QStringList frenchTabs = {QString::fromUtf8("Fichier journal"), QString::fromUtf8("Liens en échec")};
    auto tabTitles = [](QTabWidget * tabs) {
        QStringList titles;

        for (int i = 0; i < tabs->count(); i++) {
            titles << tabs->tabText(i);
        }

        return titles;
    };
    expect(tabTitles(end->logTabs) == frenchTabs, "the end page's log tabs keep their old language");
    progress->moveLogPages(end->logTabs, progress->tabWidget);
    expect(tabTitles(progress->tabWidget).mid(1) == frenchTabs, "the progress page's log tabs keep their old language");
    expect(pickLanguage(startLang), "the test cannot switch back to its first language");

    // Screen readers skip the placeholder, so an empty log says the same in its description.
    progress->clearLog();
    const QString empty = cTranslator::translate(_LOG_EMPTY);
    expect(progress->logView->placeholderText() == empty && progress->logView->accessibleDescription() == empty,
           "an empty log tells screen readers it has no errors");

    if (failures == 0) {
        std::printf("endpage: all checks passed\n");
    }

    return exitCode();
}
