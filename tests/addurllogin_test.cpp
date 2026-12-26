// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QLineEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"
#include "testperms.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include <QPointer>
#include <QNetworkCookie>
#include <QProcess>
#include <QWebEngineCookieStore>
#include <QWebEngineProfile>
#include "browserlogin.h"
#include "relogin.h"

struct LoginProbe {
    static void openQueue(HTTraQt *app) {
        app->reloginQueue.open();
    }
    static void rewriteRelogin(HTTraQt *app, const ReloginRequest &request, const LoginBundle &login) {
        app->rewriteRelogin(request, login);
    }
};

template <typename F> static bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}
#endif

static int failures = 0;
static QStringList boxes;
static bool deleting = false;  // answers Yes to the Delete question
static int yeses = 0;          // how many questions got Yes
static QString login = "john.doe";
static QString typed = "www.example.com/";

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)

    if (argc == 2 && QByteArray(argv[1]) == "quit-with-login") {
        QTemporaryDir work;
        app->currentWorkDir = work.path();
        app->currentProject = "site";
        app->newLoginWindow(QUrl("data:text/html,<p>signed in</p>"))->open();
        QTimer::singleShot(3000, app, [app]() {
            QMetaObject::invokeMethod(app, "quit");
        });
        return qapp.exec();
    }
#endif
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w); m != nullptr && deleting) {
            yeses++;
            m->button(QMessageBox::Yes)->click();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            boxes << m->text();
            m->accept();
        }
    });
    answer.start(50);

    tab->textEdit->clear();
    expect(QMetaObject::invokeMethod(tab, "onAddURL"), "Add URL slot");
    expect(boxes.isEmpty(), "Add URL takes a login with a dot");
    expect(tab->textEdit->toPlainText() == "http://john%2edoe:pw@www.example.com/\n", "Add URL puts the login before the host");

    // "http://" is a label beside the field, as in WinHTTrack.
    InsertUrlDialog *fresh = new InsertUrlDialog(app);
    expect(fresh->label1234->text().isEmpty() && fresh->labelScheme->text() == "http://", "the URL field starts empty");
    delete fresh;

    const struct {
        QString typed, expected;
    } adds[] = {{"http://www.a.com/", "www.a.com/\n"}, {"https://b.com/", "https://b.com/\n"}, {"", ""}, {"http://", ""},
        {"http://192.168.1.1:8080/", "192.168.1.1:8080/\n"}, {"http://[::1]:8080/", "[::1]:8080/\n"}};
    // No login, so the address goes in as typed.
    login.clear();

    for (const auto &a : adds) {
        typed = a.typed;
        tab->textEdit->clear();
        QMetaObject::invokeMethod(tab, "onAddURL");

        if (tab->textEdit->toPlainText() != a.expected) {
            std::printf("FAIL: Add URL with \"%s\" gives \"%s\"\n", qPrintable(a.typed), qPrintable(tab->textEdit->toPlainText()));
            failures++;
        }
    }

    expect(boxes.isEmpty(), "Add URL shows no error");

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nInsert URL\nInserer une URL\nURL:\nAdresse :\n");
    catalog.close();
    cTranslator tr;
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    fresh = new InsertUrlDialog(app);
    expect(fresh->windowTitle() == "Inserer une URL" && fresh->label1223->text() == "Adresse :", "the title and label are translated");
    delete fresh;

#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
    // Both login buttons open their window through newLoginWindow(), on the open project's profile.
    QTemporaryDir work;
    app->currentWorkDir = work.path();
    app->currentProject = "site";
    const QString project = app->currentProjectDir();
    QDir().mkpath(project + "/hts-cache");
    QDir().mkpath(project + "/hts-bundles");
    QFile bundle(project + "/hts-bundles/site.hts");
    const auto makeBundle = [&bundle]() {
        const bool made = bundle.open(QIODevice::WriteOnly) && bundle.write("cookies\n.example.com\tTRUE\t/\tFALSE\t0\tsid\ts\n") > 0;
        bundle.close();
        return made;
    };
    expect(makeBundle(), "a bundle is made");
    // The engine saves the login's cookies into both cookies.txt files, beside the user's own.
    const QByteArray otherCookie = "other.org\tFALSE\t/\tFALSE\t0\tkeep\t1\nwww.example.com\tFALSE\t/\tFALSE\t0\tsite\t2";
    const auto makeJar = [&project, &otherCookie]() {
        bool made = true;

        for (const QString &name : {
                    QString("/cookies.txt"), QString("/hts-cache/cookies.txt")
                }) {
            QFile jar(project + name);
            made = jar.open(QIODevice::WriteOnly)
                   && jar.write("# kept\n.example.com\tTRUE\t/\tFALSE\t0\tsid\ts\n#HttpOnly_www.example.com\tFALSE\t/"
                                "\tFALSE\t0\ttok\tt\nheld.net\tFALSE\t/\tFALSE\t0\theld\th\n"
                                "second.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n" + otherCookie + "\n") > 0 && made;
        }

        return made;
    };
    const auto jarText = [&project](const QString &name = "/cookies.txt") {
        QFile jar(project + name);
        return jar.open(QIODevice::ReadOnly) ? jar.readAll() : QByteArray();
    };
    // Sets a cookie in the project's login profile, as a sign-in in the login window does.
    const auto profileCookie = [app, &project](const QByteArray & name) {
        QWebEngineProfile *p = findLoginProfile(app, project);

        if (p == nullptr) {
            return false;
        }

        p->cookieStore()->setCookie(QNetworkCookie(name, "p"), QUrl("https://www.example.com/"));
        return waitFor([app, &project, &name]() {
            for (const QNetworkCookie &c : loginProfileCookies(app, project)) {
                if (c.name() == name) {
                    return true;
                }
            }

            return false;
        });
    };
    expect(makeJar(), "a cookies.txt is made");

    // A held login is written when the crawl starts, unless Clear dropped it.
    app->SetProfile("CurrentUrl", QString("https://held.net/#httrack-bundle=held.net"));
    LoginBundle held;
    held.name = "held.net";
    held.url = "https://held.net/";
    held.hosts = "held.net";
    held.paste = "held.net\tFALSE\t/\tFALSE\t0\theld\th\n";
    const QString heldBundle = project + "/hts-bundles/held.net.hts";
    app->holdLogin(held);
    app->writeLoginBundles();
    expect(QFile::remove(heldBundle), "a held login is written at the start");
    app->holdLogin(held);
    const auto clickClear = [app](BrowserLoginWindow *w) {
        for (QPushButton *b : w->findChildren<QPushButton *>()) {
            if (b->text() == app->translate(_LOGIN_CLEAR)) {
                b->click();
                return true;
            }
        }

        return false;
    };

    BrowserLoginWindow *loginWindow = app->newLoginWindow(QUrl("about:blank"));
    QPointer<QWebEngineProfile> profile = findLoginProfile(app, project);
    expect(profile != nullptr, "the login window uses the open project's profile");
    expect(profileCookie("tok"), "the profile holds a cookie");

    // Clear login also drops the project's bundles, and their suffix from the addresses.
    const auto currentUrl = [app]() {
        QString url;
        app->GetProfile("CurrentUrl", url);
        return url;
    };
    QTextEdit *urlBox = static_cast<OptionsTab *>(app->widgets[2])->textEdit;
    const QString suffixed = "https://www.example.com/#httrack-bundle=site\nhttps://held.net/#httrack-bundle=held.net\n"
                             "https://other.org/#httrack-bundle=other.org";
    const QString unsuffixed = "https://www.example.com/\nhttps://held.net/\nhttps://other.org/#httrack-bundle=other.org";
    urlBox->setPlainText(suffixed);
    app->SetProfile("CurrentUrl", suffixed);
    expect(clickClear(loginWindow), "the login window has Clear login");
    expect(urlBox->toPlainText() == unsuffixed, "Clear login takes the suffix of the cleared bundles out of the box");
    expect(currentUrl() == unsuffixed, "Clear login takes the suffix of the cleared bundles out of the project");
    expect(!QFile::exists(bundle.fileName()), "Clear login drops the project's bundles");
    expect(profile.isNull(), "Clear login deletes the project's profile");
    app->writeLoginBundles();
    expect(!QFile::exists(heldBundle), "Clear login drops the held logins");
    const QByteArray cleanJar = "# kept\nsecond.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n" + otherCookie + "\n";
    expect(jarText() == cleanJar, "Clear login drops the cookies of the bundle, the held login and the profile");
    expect(jarText("/hts-cache/cookies.txt") == cleanJar, "Clear login cleans the cookies.txt of hts-cache too");

    // Clear during a mirror drops its queued login walls now, and its bundles and cookies when the mirror ends.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made again");
    app->global_opt = hts_create_opt();
    LoginProbe::openQueue(app);
    yeses = 0;
    deleting = true;
    app->postRelogin(ReloginRequest{"a", "", QUrl("about:blank"), ""});
    app->postRelogin(ReloginRequest{"b", "", QUrl("about:blank"), ""});
    const auto shownLogin = [app]() {
        for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
            if (w->isVisible()) {
                return w;
            }
        }

        return static_cast<BrowserLoginWindow *>(nullptr);
    };
    expect(waitFor([&shownLogin]() {
        return shownLogin() != nullptr;
    }), "a login wall opens a login window");

    expect(profileCookie("tok"), "the login wall's profile holds a cookie");

    if (BrowserLoginWindow *w = shownLogin()) {
        clickClear(w);
    }

    waitFor([]() {
        return false;
    }, 1500);
    deleting = false;
    expect(yeses == 1 && shownLogin() == nullptr, "Clear login drops the queued login walls");
    expect(QFile::exists(bundle.fileName()) && jarText().contains("sid"), "the running mirror keeps its bundles and cookies");
    // A second Clear adds its own cookies to the first one's.
    LoginBundle second;
    second.name = "second.net";
    second.url = "https://second.net/";
    second.hosts = "second.net";
    second.paste = "second.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n";
    app->holdLogin(second);
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a second Clear login during the mirror");
    app->SetProfile("CurrentUrl", QString("https://www.example.com/#httrack-bundle=site"));
    QMetaObject::invokeMethod(app, "threadFinished");
    expect(currentUrl() == "https://www.example.com/", "the suffix of a bundle cleared during the mirror goes when it ends");
    expect(!QFile::exists(bundle.fileName()), "the bundles go when the mirror ends");
    const QByteArray endJar = "# kept\nheld.net\tFALSE\t/\tFALSE\t0\theld\th\n" + otherCookie + "\n";
    expect(jarText() == endJar && jarText("/hts-cache/cookies.txt") == endJar,
           "the cookies of both Clears go when the mirror ends");

    // A new login accepted after Clear, during the same mirror, stays signed in.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a third mirror");
    app->global_opt = hts_create_opt();
    app->bundleDir = project + "/hts-bundles";
    BrowserLoginWindow *third = app->newLoginWindow(QUrl("about:blank"));
    expect(profileCookie("tok"), "the third mirror's profile holds a cookie");
    expect(clickClear(third), "Clear login during the third mirror");
    LoginBundle relogin;
    relogin.name = "site";
    relogin.url = "https://example.com/";
    relogin.hosts = "example.com";
    relogin.paste = ".example.com\tTRUE\t/\tFALSE\t0\tsid\tfresh\n";
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    const QByteArray freshBundle = jarText("/hts-bundles/site.hts");
    QMetaObject::invokeMethod(app, "threadFinished");
    app->bundleDir.clear();
    expect(freshBundle.contains("fresh") && jarText("/hts-bundles/site.hts") == freshBundle,
           "the new login's bundle stays when the mirror ends");
    expect(jarText().contains(".example.com\tTRUE\t/\tFALSE\t0\tsid\t") && !jarText().contains("\ttok\t"),
           "the new login's cookie stays, and the cleared ones go");

    // A new login that writes the bytes of the cleared bundle still keeps it.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a fourth mirror");
    app->global_opt = hts_create_opt();
    app->bundleDir = project + "/hts-bundles";
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    const QByteArray sameBundle = jarText("/hts-bundles/site.hts");
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login during the fourth mirror");
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    expect(jarText("/hts-bundles/site.hts") == sameBundle, "the new login writes the same bytes");
    QMetaObject::invokeMethod(app, "threadFinished");
    app->bundleDir.clear();
    expect(jarText("/hts-bundles/site.hts") == sameBundle, "a new login with the same bytes keeps its bundle");

    // Each Clear adds the bundles it sees, and one Clear cannot read still goes with its cookies.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a fifth mirror");
    app->global_opt = hts_create_opt();
    const QString aside = project + "/site.hts.aside";
#ifndef Q_OS_WIN
    // Windows has no way to take read access away through permissions.
    expect(bundle.setPermissions(QFileDevice::Permissions()), "the bundle is made unreadable");
#endif
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a first Clear login during the fifth mirror");
    expect(bundle.setPermissions(sharedMode) && QFile::rename(bundle.fileName(), aside), "the bundle is moved aside");
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a second Clear login during the fifth mirror");
    expect(QFile::rename(aside, bundle.fileName()), "the bundle is moved back");
    QMetaObject::invokeMethod(app, "threadFinished");
    expect(!QFile::exists(bundle.fileName()), "a bundle the first Clear saw goes, though the second did not see it");
    expect(!jarText().contains("\tsid\t"), "the cookies of a bundle Clear could not read go too");

    // A cookies.txt Clear cannot rewrite is reported, now and at the end of a mirror.
    QFile::remove(project + "/cookies.txt");
    QFile::remove(project + "/hts-cache/cookies.txt");
    // A directory fails to open on every OS, where a link is only a shortcut file on Windows.
    expect(makeBundle() && QDir().mkdir(project + "/cookies.txt") && QDir().mkdir(project + "/hts-cache/cookies.txt"),
           "both cookies.txt are made directories");
    const QStringList notSaved({
        app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(project + "/cookies.txt")),
        app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(project + "/hts-cache/cookies.txt"))
    });
    boxes.clear();
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login with cookies.txt directories");
    expect(waitFor([]() {
        return boxes.size() >= 2;
    }) && boxes == notSaved, "Clear login reports each cookies.txt it cannot rewrite");
    expect(makeBundle(), "a bundle is made for a sixth mirror");
    app->global_opt = hts_create_opt();
    boxes.clear();
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login during the sixth mirror");
    expect(boxes.isEmpty(), "the mirror's cookies.txt is not rewritten yet");
    QMetaObject::invokeMethod(app, "threadFinished");
    expect(waitFor([]() {
        return boxes.size() >= 2;
    }) && boxes == notSaved, "the end of the mirror reports each cookies.txt it cannot rewrite");
    QDir().rmdir(project + "/cookies.txt");
    QDir().rmdir(project + "/hts-cache/cookies.txt");
    boxes.clear();

    // Delete project forgets the login, so a new project at that path starts signed out.
    app->newLoginWindow(QUrl("about:blank"));
    profile = findLoginProfile(app, project);
    expect(profile != nullptr, "a new login makes the profile again");
    QFile whtt(work.path() + "/site.whtt");
    expect(whtt.open(QIODevice::WriteOnly), "a project file is made");
    whtt.close();
    app->currentProject.clear();
    deleting = true;
    app->deleteProjectPath(whtt.fileName());
    deleting = false;
    expect(!QFileInfo::exists(project), "the project is deleted");
    expect(profile.isNull(), "Delete project deletes the project's profile");

    // main() never deletes the main window, and quitting with a login window open must still exit cleanly.
    QProcess child;
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start(QCoreApplication::applicationFilePath(), QStringList("quit-with-login"));
    const bool ended = child.waitForFinished(120000);
    const QByteArray output = child.readAll();
    expect(ended && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0
           && !output.contains("still not deleted"), "quitting with a login window open exits cleanly");
#endif

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
