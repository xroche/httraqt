// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The address box text may be typed or be loaded as CurrentUrl. A dropped .url file never adds an option. If the box holds
// a dangerous or unknown word, or the Scan Rules box holds a dangerous one, the start is refused. The message names the word.

#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QGlyphRun>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScreen>
#include <QTcpServer>
#include <QScrollBar>
#include <QDialogButtonBox>
#include <QTcpSocket>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextLayout>
#include <QTimer>
#include <QUrl>
#include <QStandardPaths>
#include "httraqt.h"
#include "buttonPanel.h"
#include <QNetworkCookie>
#include "loginbundle.h"
#include "cmdquote.h"
#include "testdir.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, FillBox, ConfirmStart, Refused, CheckNotStarted, StartPlain, WaitEnd, Done };

struct Case {
    QString url;
    QStringList words; // the words the message names
    int action;        // the Action combo index
    int message = _LAUNCH_URL_DANGEROUS;
    QString whole{}; // a word the engine command line must hold as it is
    QString rules{}; // the Scan Rules box, if set
};

HTTraQt *app;
int step = ClickStart;
QElapsedTimer sinceStep;
QList<Case> cases;
int current = 0;
QString plain;       // started after the cases, or alone when there is none
QStringList started; // the words after -w in doit.log
bool bundleMode = false;
bool userdefMode = false;
QString decoy;       // a page path the server answers with a fake bundle, in roothts mode
LoginBundle held;    // the login the start writes as a bundle
QString plainRules;  // the Scan Rules box of the plain start, if set
QStringList ruled;   // words of plainRules the engine must get
QString question;    // the plain start must ask it, answered No then Yes
QString warning;     // the plain start must show it once, answered OK, then go on
int warned = 0;
QString forbidden;   // a word the plain start must not pass to the engine
QString forbidden2;  // another one
bool scrolls = false; // the question's list is too long to show whole
int asked = 0;

[[noreturn]] void fail(const QString &why)
{
    std::printf("FAIL: step %d, case %d: %s\n", step, current, qPrintable(why));
    std::fflush(nullptr);
    std::_Exit(1);
}

void next(int to = -1)
{
    step = to < 0 ? step + 1 : to;
    sinceStep.restart();
}

void serve(QTcpSocket *s)
{
    QObject::connect(s, &QTcpSocket::readyRead, s, [s] {
        if (!s->peek(s->bytesAvailable()).contains("\r\n\r\n")) {
            return;
        }

        const bool fake = !decoy.isEmpty() && s->readAll().startsWith(("GET /" + decoy + " ").toUtf8());
        QByteArray type("text/html"), body("<html><body>ok</body></html>");

        if (fake) {
            type = "application/octet-stream";
            body = "# HTTrack bundle 1\n127.0.0.1\tFALSE\t/\tFALSE\t0\tsid\tfake\n";
        } else if (!decoy.isEmpty()) {
            body = "<html><body><a href=\"" + decoy.toUtf8() + "\">x</a></body></html>";
        }

        s->write("HTTP/1.0 200 OK\r\nContent-Type: " + type + "\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    });
}

QWidget *messageBox()
{
    return QApplication::activeModalWidget();
}

// The text of a message box, or of the word list dialog with the words in place of its %1.
QString shownText(QWidget *box)
{
    if (QMessageBox *q = qobject_cast<QMessageBox *>(box)) {
        return q->text();
    }

    QLabel *above = box->findChild<QLabel *>("wordsAbove");
    QLabel *below = box->findChild<QLabel *>("wordsBelow");
    QPlainTextEdit *list = box->findChild<QPlainTextEdit *>("wordList");

    if (above == nullptr || below == nullptr || list == nullptr) {
        fail("a message box without its word list");
    }

    return above->text() + "\n\n" + list->toPlainText().remove(QChar(0x202D)).remove(QChar(0x202C)) + "\n\n" + below->text();
}

// Fails unless each shown line of the word list is drawn left to right, in typed order.
void checkLeftToRight(QWidget *box)
{
    QPlainTextEdit *list = box->findChild<QPlainTextEdit *>("wordList");
    int drawn = 0;

    for (QTextBlock b = list->document()->begin(); b.isValid(); b = b.next()) {
        QTextLayout *layout = b.layout();

        for (int n = 0; layout != nullptr && n < layout->lineCount(); n++) {
            const QTextLine line = layout->lineAt(n);
            drawn++;
            qreal last = -1;

            for (int i = line.textStart(); i < line.textStart() + line.textLength(); i++) {
                const QList<QGlyphRun> glyphs = line.glyphRuns(i, 1);

                if (b.text()[i].category() == QChar::Other_Format || glyphs.isEmpty() || glyphs.first().positions().isEmpty()) {
                    continue;
                }

                if (glyphs.first().positions().first().x() < last) {
                    fail("the list draws [" + b.text() + "] out of order");
                }

                last = glyphs.first().positions().first().x();
            }
        }
    }

    if (drawn == 0) {
        fail("the word list draws no line");
    }
}

void clickNext()
{
    QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
}

void setAction(int action)
{
    app->widgets[Options]->findChild<QComboBox *>("comboAction")->setCurrentIndex(action);
}

// The message box text for c, with the format of translator.cpp and at most 10 words.
QString expectedMessage(const Case &c)
{
    QStringList lines = c.words.mid(0, 10);

    if (c.words.size() > 10) {
        lines << cTranslator::translate(_AND_MORE).arg(c.words.size() - 10);
    }

    return cTranslator::translate(c.message).arg(lines.join("\n\n"));
}

// The words of a command line as hts_main2() gets them, from the first word after -w when afterW is set.
QStringList splitWords(const QByteArray &line, bool afterW)
{
    QStringList words;
    int argc = 0;
    char **argv = hts_split_command("httraqt", line.constData(), &argc);

    for (int i = 1; argv != nullptr && i < argc; i++) {
        if (!afterW || !words.isEmpty() || QByteArray(argv[i - 1]) == "-w") {
            words << exactUtf8(argv[i]);
        }
    }

    hts_free(argv);
    return words;
}

QStringList commandWords(int action)
{
    return splitWords(app->cmdArgumentsOptions(action).toUtf8(), false);
}

// The words doit.log gives after -w.
QStringList loggedWords(const QString &path)
{
    QFile log(path);
    return log.open(QIODevice::ReadOnly) ? splitWords(log.readLine().trimmed(), true) : QStringList();
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Fails unless the bundle keeps the bytes the start wrote, and the page named as it was saved under another name.
void checkBundleKept(const QString &base, const QString &project)
{
    const QString again = base + "/again";
    QDir().mkpath(again);

    if (!loginWriteBundles({held}, again).isEmpty() || readAll(again + "/" + decoy).isEmpty()) {
        fail("cannot write the bundle again");
    }

    if (readAll(project + "/" + decoy) != readAll(again + "/" + decoy)) {
        fail("a downloaded page replaced the login bundle " + decoy + ": " + QString::fromUtf8(readAll(project + "/" + decoy)));
    }

    if (!readAll(project + "/" + decoy + "_").contains("\tsid\tfake")) {
        fail("the page " + decoy + " was not saved as " + decoy + "_");
    }
}

void tick(const QString &base, const QString &project)
{
    if (sinceStep.elapsed() > 60000) {
        fail("timed out");
    }

    switch (step) {
    case ClickStart:
        clickNext();
        next();
        break;

    case NameProject:
        if (app->currentTab == NewProject) {
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("launchcheck");
            clickNext();
            next();
        }

        break;

    case FillBox:
        if (app->currentTab == Options) {
            app->currentWorkDir = base; // page 2 of a new project reloads the stored base folder
            QTextEdit *box = app->widgets[Options]->findChild<QTextEdit *>("textEdit");

            if (bundleMode) { // as the browser login writes it
                LoginBundle b;
                b.url = plain;
                hts_init();
                const LoginBundleResult r = loginBundleCheck(b);

                if (!r.ok) {
                    fail("the login bundle was refused: " + r.error);
                }

                b.name = r.name;
                app->holdLogin(b);

                if (userdefMode) { // a page saved at the root under the bundle's name
                    decoy = r.name + ".hts";
                    held = b;
                }
                plain = r.url;
                started = {r.url};
            }

            if (cases.isEmpty()) {
                box->setPlainText(plain);
            } else {
                const auto dropShortcut = [box](const QString & path) {
                    QMimeData mime;
                    mime.setUrls({QUrl::fromLocalFile(path)});
                    // Newer Qt deprecates the QPoint constructor for one taking QPointF.
                    using Pos = std::conditional_t<std::is_constructible_v<QDragEnterEvent, QPointF, Qt::DropActions,
                          const QMimeData *, Qt::MouseButtons, Qt::KeyboardModifiers>, QPointF, QPoint>;
                    QDragEnterEvent enter(Pos(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(box->viewport(), &enter);
                    QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(box->viewport(), &drop);
                };

                dropShortcut(base + "/site.url");

                if (box->toPlainText().contains(cases[0].words[0])) {
                    fail("the .url drop put an engine option in the box: " + box->toPlainText());
                }

                dropShortcut(base + "/clean.url");

                if (!box->toPlainText().contains(cases[0].url.section(' ', 0, 0))) {
                    fail("the clean .url drop did not fill the box: " + box->toPlainText());
                }

                box->setPlainText(cases[0].url); // as typed
            }

            clickNext();
            next();
        }

        break;

    case ConfirmStart:
        if (app->currentTab == Confirm) {
            if (cases.isEmpty()) {
                if (userdefMode) {
                    app->SetProfile("Build", cOptions::userStructureRow);
                    // The engine drops -x, an option name. %n.%t saves pages at the root.
                    app->SetProfile("BuildString", QString(bundleMode ? "%n.%t" : "-x"));
                }

                if (!plainRules.isEmpty()) {
                    app->SetProfile("WildCardFilters", plainRules);
                }

                clickNext();
                next(WaitEnd);
                break;
            }

            if (current > 0) { // as read from the project's winprofile.ini
                app->SetProfile("CurrentUrl", cases[current].url);
            }

            if (!cases[current].rules.isEmpty()) {
                app->SetProfile("WildCardFilters", cases[current].rules);
            }

            setAction(cases[current].action);
            clickNext();
            next();
        }

        break;

    case Refused:
        if (QWidget *q = messageBox()) {
            const QString want = expectedMessage(cases[current]);

            if (shownText(q) != want) {
                fail("the message is not [" + want + "]: " + shownText(q));
            }

            checkLeftToRight(q);

            if (QScrollBar *bar = q->findChild<QPlainTextEdit *>("wordList")->verticalScrollBar(); bar->maximum() > 0 && !bar->isVisible()) {
                fail("the list cannot be scrolled to its end");
            }

            const QList<QAbstractButton *> buttons = q->findChildren<QAbstractButton *>();

            if (buttons.size() != 1) {
                fail("the message offers a choice: " + shownText(q));
            }

            for (QLabel *l : q->findChildren<QLabel *>(QRegularExpression("^words"))) {
                if (l->textFormat() != Qt::PlainText) {
                    fail("the message may show rich text");
                }
            }

            if (!q->screen()->geometry().contains(q->frameGeometry())) {
                fail(QString("the message is %1x%2, larger than the screen").arg(q->frameGeometry().width()).arg(q->frameGeometry().height()));
            }

            if (!cases[current].whole.isEmpty() && !commandWords(cases[current].action).contains(cases[current].whole)) {
                fail("the engine command line changes " + cases[current].whole);
            }

            QTimer::singleShot(0, buttons.first(), &QAbstractButton::click);
            next(CheckNotStarted);
        } else if (app->currentTab != Confirm) {
            fail("started with no message");
        }

        break;

    case CheckNotStarted:
        if (messageBox() == nullptr && sinceStep.elapsed() > 500) {
            if (app->currentTab != Confirm || QFile::exists(project + "/hts-cache/doit.log")) {
                fail("the mirror started");
            }

            current++;
            next(current < cases.size() ? ConfirmStart : StartPlain);
        }

        break;

    case StartPlain:
        app->SetProfile("CurrentUrl", plain);

        if (!plainRules.isEmpty()) {
            app->SetProfile("WildCardFilters", plainRules);
        }

        setAction(0);
        clickNext();
        next();
        break;

    case WaitEnd:
        if (QWidget *q = messageBox()) {
            QMessageBox *box = qobject_cast<QMessageBox *>(q);

            // A warning has one button and no No, so it cannot stop the start.
            if (!warning.isEmpty() && warned == 0 && box != nullptr && box->text() == warning && box->icon() == QMessageBox::Warning && box->buttons().size() == 1
                    && box->button(QMessageBox::No) == nullptr) {
                warned = 1;
                box->buttons().first()->click();
                break;
            }

            QDialogButtonBox *answers = q->findChild<QDialogButtonBox *>();

            if (question.isEmpty() || asked == 2 || box != nullptr || answers == nullptr || shownText(q) != question
                    || answers->buttons().size() != 2) {
                fail("the start showed a message: " + shownText(q));
            }

            for (const QString &line : q->findChild<QPlainTextEdit *>("wordList")->toPlainText().split('\n', Qt::SkipEmptyParts)) {
                if (!line.startsWith(QChar(0x202D)) || !line.endsWith(QChar(0x202C))) {
                    fail("a listed setting is not kept left to right: " + line);
                }
            }

            if (QScrollBar *bar = q->findChild<QPlainTextEdit *>("wordList")->verticalScrollBar(); (bar->maximum() > 0) != scrolls
                    || (scrolls && !bar->isVisible())) {
                fail(scrolls ? "the long list does not scroll" : "the short list scrolls");
            }

            if (!q->screen()->geometry().contains(q->frameGeometry())) {
                fail("the question is larger than the screen");
            }

            if (++asked == 1) {
                answers->button(QDialogButtonBox::No)->click(); // at once, so the next tick cannot see this box again
                QTimer::singleShot(500, app, [project] {
                    if (app->currentTab != Confirm || QFile::exists(project + "/hts-cache/doit.log")) {
                        fail("the mirror started after No");
                    }

                    clickNext();
                });
            } else {
                answers->button(QDialogButtonBox::Yes)->click();
            }
        }

        if (app->currentTab == Final) {
            if (!question.isEmpty() && asked != 2) {
                fail("the start did not ask: " + question);
            }

            if (!warning.isEmpty() && warned != 1) {
                fail("the start did not warn: " + warning);
            }

            const QStringList words = loggedWords(project + "/hts-cache/doit.log");

            for (const QString &f : {forbidden, forbidden2}) {
                if (!f.isEmpty() && words.contains(f)) {
                    fail("the dropped " + f + " reached the engine: [" + words.join("][") + "]");
                }
            }

            for (const QString &w : ruled) {
                if (!words.contains(w)) {
                    fail("the scan rule " + w + " did not reach the engine: [" + words.join("][") + "]");
                }
            }

            if (words.mid(0, started.size()) != started) {
                fail("the mirror did not start with [" + started.join("][") + "]: [" + words.join("][") + "]");
            }

            if (!decoy.isEmpty()) {
                checkBundleKept(base, project);
            }

            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);

    if (QGuiApplication::primaryScreen()->size() != QSize(1024, 768)) {
        fail("the screen is not 1024x768");
    }
    const QString mode = argc > 1 ? argv[1] : "refuse";
    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        fail("cannot listen");
    }

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            serve(s);
        }
    });
    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());

    const QString base = testDir() + "/launchcheck-" + mode;
    const QString project = base + "/launchcheck";
    QDir(base).removeRecursively();
    QDir().mkpath(base);

    if (mode == "refuse") {
        const QString bom(QChar(0xFEFF));
        const QString hebrew(QChar(0x05D0)), arabic(QChar(0x0639));
        QStringList tall;

        for (char c = 'a'; c < 'a' + 10; c++) {
            tall << "-V" + QString(998, c);
        }

        cases = {
            {url + " -V x", {"-V", "x"}, 0}, // typed
            {url + "\n\n\n\n-V x", {"-V", "x"}, 0},
            {url + " -%W x", {"-%W", "x"}, 4},
            {"-O x " + url, {"-O", "x"}, 5},
            {url + " --cookies-file x", {"--cookies-file", "x"}, 2},
            {url + "#httrack-bundle=b.example", {url + "#httrack-bundle=b.example"}, 0}, // another host's login
            {url + " -V x -O y", {"-V", "x", "-O", "y"}, 0},
            {url + " " + bom + "-V x -O y", {"-O", "y"}, 0, _LAUNCH_URL_DANGEROUS, bom + "-V"}, // the check sees the engine's words
            {url + " -V a -V b -V c -V d -V e -V f", {"-V", "a", "-V", "b", "-V", "c", "-V", "d", "-V", "e", "-V", "f"}, 0},
            {url + " --no-such-option", {"--no-such-option"}, 0, _LAUNCH_URL_REFUSED},
            {url + " -V " + QString(1100, 'x'), {QString(1000, 'x') + " (100 more characters not shown)"}, 0, _LAUNCH_URL_REFUSED},
            {url + " -V " + QString(1010, 'x'), {"-V", QString(1000, 'x') + " (10 more characters not shown)"}, 0},
            {url + " " + tall.join(' '), tall, 0}, // the list scrolls in a 1024x768 screen
            {url + " -V " + hebrew + "rm;-rf;~", {"-V", hebrew + "rm;-rf;~"}, 0},
            {url + " -V " + arabic + "/12/34", {"-V", arabic + "/12/34"}, 0},
            {url + " \"" + hebrew + "-V\"", {"\"" + hebrew + "-V\""}, 0, _LAUNCH_URL_REFUSED},
            {url, {"-V", "x"}, 0, _LAUNCH_RULES_DANGEROUS, "", "+*.png\n-V x"},
            {url, {"-O", "y"}, 0, _LAUNCH_RULES_DANGEROUS, "", "+*.png -c7\n-O y"}, // refused, not asked about -c7
        };
        plainRules = "+*.zip\n-*.exe -mime:application/foobar"; // must start with no question
        ruled = {"+*.zip", "-*.exe", "-mime:application/foobar"};
        plain = url + "\n+*.png -*.gif\n+127.0.0.1/* -X0 -c2";
        started = {url, "+*.png", "-*.gif", "+127.0.0.1/*", "-X0", "-c2"};
    } else if (mode == "hostport") {
        plain = QString("localhost:%1/").arg(server.serverPort());
    } else if (mode == "login") {
        plain = QString("bob:pw@localhost:%1/").arg(server.serverPort());
    } else if (mode == "file") {
        plain = QUrl::fromLocalFile(base + "/page.html").toString();
        QFile page(base + "/page.html");

        if (!page.open(QIODevice::WriteOnly) || page.write("<html><body>ok</body></html>") < 0) {
            fail("cannot write page.html");
        }
    } else if (mode == "bundle") {
        plain = url;
        bundleMode = true;
    } else if (mode == "userdef") {
        plain = url;
        userdefMode = true;
        warning = cTranslator::translate(_USERDEF_DROPPED); // WinHTTrack warns, then mirrors
        forbidden = "-N";
    } else if (mode == "roothts") { // a page saved at the root under the bundle's name must not replace it
        plain = url;
        bundleMode = true;
        userdefMode = true;
    } else if (mode == "rules") { // a harmless option word the engine drops from the box is asked about
        plain = url;
        plainRules = "+*.zip\n-c7";
        ruled = {"+*.zip"};
        question = cTranslator::translate(_PROFILE_DROPPED) + "\n\n-c7\n\n" + cTranslator::translate(_START_ANYWAY);
        forbidden = "-c7";
    } else if (mode == "rulesmany") { // 15 dropped words are all listed, past the 10 a refusal shows
        QStringList words;

        for (int i = 1; i <= 15; i++) {
            words << "-c" + QString::number(i);
        }

        plain = url;
        plainRules = "+*.zip\n" + words.join("\n");
        ruled = {"+*.zip"};
        question = cTranslator::translate(_PROFILE_DROPPED) + "\n\n" + words.join("\n\n") + "\n\n" + cTranslator::translate(_START_ANYWAY);
        forbidden = "-c1";
        forbidden2 = "-c15";
        scrolls = true;
    } else if (mode == "profile" || mode == "profileok") { // a project saved with a HostAlias rule at or under the engine cap
        const bool over = mode == "profile";
        const QString rule = "x.com=" + QString(over ? 1014 : 1013, 'a') + ".com";
        QFile ini(project + "/hts-cache/winprofile.ini");

        if (!QDir().mkpath(project + "/hts-cache") || !ini.open(QIODevice::WriteOnly)
                || ini.write(("HostAlias=y.com=z.com " + rule + "\nWildCardFilters=+*.zip -c7\n").toUtf8()) < 0) {
            fail("cannot write the project profile");
        }

        plain = url;
        ruled = {"+*.zip", "y.com=z.com"};
        question = cTranslator::translate(_PROFILE_DROPPED) + (over ? "\n\n" + rule : QString()) + "\n\n-c7\n\n"
                   + cTranslator::translate(_START_ANYWAY);
        forbidden = "-c7";

        if (over) {
            forbidden2 = rule;
            scrolls = true; // the long rule wraps
        } else {
            ruled << rule;
        }
    } else if (mode == "intranet") {
        plain = "intranet:8000/wiki";
    } else {
        fail("unknown mode " + mode);
    }

    if (started.isEmpty()) { // an address alone must start untouched
        started = {plain};
    }

    if (!cases.isEmpty()) {
        for (const QString &target : {cases[0].url, cases[0].url.section(' ', 0, 0)}) {
            QFile shortcut(base + (target == cases[0].url ? "/site.url" : "/clean.url"));

            if (!shortcut.open(QIODevice::WriteOnly) || shortcut.write(("[InternetShortcut]\r\nURL=" + target + "\r\n").toUtf8()) < 0) {
                fail("cannot write " + shortcut.fileName());
            }
        }
    }

    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, [base, project] {
        tick(base, project);
    });
    timer.start(100);

    qapp.exec();

    if (step != Done) {
        fail("the event loop ended early");
    }

    std::printf("launchcheck %s: all checks passed\n", qPrintable(mode));
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
