// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A dangerous option in the address box, typed, dropped from a .url file or loaded as CurrentUrl, must refuse
// the start and name the word. Addresses and harmless options must start with no question.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include "httraqt.h"
#include "buttonPanel.h"
#include <QNetworkCookie>
#include "loginbundle.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, FillBox, ConfirmStart, Refused, CheckNotStarted, StartPlain, WaitEnd, Done };

struct Case {
    QString url;
    QString word;
    int action; // the Action combo index
};

HTTraQt *app;
int step = ClickStart;
QElapsedTimer sinceStep;
QList<Case> cases;
int current = 0;
QString plain;   // started after the cases, or alone when there is none
QString started; // doit.log must hold it
bool bundleMode = false;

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

        s->readAll();
        const QByteArray body("<html><body>ok</body></html>");
        s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    });
}

QMessageBox *messageBox()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

void clickNext()
{
    QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
}

void setAction(int action)
{
    app->widgets[Options]->findChild<QComboBox *>("comboAction")->setCurrentIndex(action);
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
                b.paste = loginCookiesText({});
                hts_init();
                const LoginBundleResult r = loginBundleCheck(b);

                if (!r.ok) {
                    fail("the login bundle was refused: " + r.error);
                }

                b.name = r.name;
                app->holdLogin(b);
                plain = started = r.url;
            }

            if (cases.isEmpty()) {
                box->setPlainText(plain);
            } else {
                QMimeData mime;
                mime.setUrls({QUrl::fromLocalFile(base + "/site.url")});
                QDragEnterEvent enter(QPoint(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(box->viewport(), &enter);
                QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(box->viewport(), &drop);

                if (!box->toPlainText().contains(cases[0].word)) {
                    fail("the .url drop did not fill the box: " + box->toPlainText());
                }
            }

            clickNext();
            next();
        }

        break;

    case ConfirmStart:
        if (app->currentTab == Confirm) {
            if (cases.isEmpty()) {
                clickNext();
                next(WaitEnd);
                break;
            }

            if (current > 0) { // as read from the project's winprofile.ini
                app->SetProfile("CurrentUrl", cases[current].url);
            }

            setAction(cases[current].action);
            clickNext();
            next();
        }

        break;

    case Refused:
        if (QMessageBox *q = messageBox()) {
            if (!q->text().remove(QChar(0x200B)).contains("\n" + cases[current].word + "\n")) {
                fail("the message does not name " + cases[current].word + ": " + q->text());
            }

            if (q->buttons().size() != 1) {
                fail("the message offers a choice: " + q->text());
            }

            QTimer::singleShot(0, q->buttons().first(), &QAbstractButton::click);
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
        setAction(0);
        clickNext();
        next();
        break;

    case WaitEnd:
        if (messageBox() != nullptr) {
            fail("harmless words showed a message: " + messageBox()->text());
        }

        if (app->currentTab == Final) {
            QFile log(project + "/hts-cache/doit.log");

            if (!log.open(QIODevice::ReadOnly) || !QString::fromUtf8(log.readAll()).contains(started)) {
                fail("the mirror did not start with " + started);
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
    QApplication qapp(argc, argv);
    const QString mode = argc > 1 ? argv[1] : "refuse";
    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        fail("cannot listen");
    }

    QObject::connect(&server, &QTcpServer::newConnection, [&server] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            serve(s);
        }
    });
    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());

    const QString base = QCoreApplication::applicationDirPath() + "/launchcheck-" + mode;
    const QString project = base + "/launchcheck";
    QDir(base).removeRecursively();
    QDir().mkpath(base);

    if (mode == "refuse") {
        cases = {
            {url + " -V x", "-V", 0}, // the .url drop
            {url + "\n\n\n\n-V x", "-V", 0},
            {url + " -%W x", "-%W", 4},
            {"-O x " + url, "-O", 5},
            {url + " --cookies-file x", "--cookies-file", 2},
            {url + "#httrack-bundle=b.example", url + "#httrack-bundle=b.example", 0}, // another host's login
            {url + " -V x -O y", "-O", 0}, // every word is named, not only the first
        };
        plain = url + "\n+*.png -*.gif\n+127.0.0.1/* -X0 -c2";
        started = url + " +*.png -*.gif +127.0.0.1/* -X0 -c2 ";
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
    } else if (mode == "intranet") {
        plain = "intranet:8000/wiki";
    } else {
        fail("unknown mode " + mode);
    }

    if (started.isEmpty()) { // an address alone must start untouched
        started = plain;
    }

    if (!cases.isEmpty()) {
        QFile shortcut(base + "/site.url");

        if (!shortcut.open(QIODevice::WriteOnly) || shortcut.write(("[InternetShortcut]\r\nURL=" + cases[0].url + "\r\n").toUtf8()) < 0) {
            fail("cannot write site.url");
        }
    }

    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [base, project] {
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
