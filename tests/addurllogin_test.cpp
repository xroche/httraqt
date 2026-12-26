// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstring>
#include <optional>
#include <QApplication>
#include <QDeadlineTimer>
#include <QDesktopServices>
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
#include "htinterface.h"

struct LoginProbe {
    static void openQueue(HTTraQt *app) {
        app->reloginQueue.open();
    }
    static std::optional<ReloginRequest> takeRelogin(HTTraQt *app) {
        return app->reloginQueue.next(false);
    }
    static void closeQueue(HTTraQt *app) {
        app->reloginQueue.close(false);
    }
    static void dropProjectLogins(HTTraQt *app, const QString &projectDir) {
        app->dropProjectLogins(projectDir);
    }
    static void rewriteRelogin(HTTraQt *app, const ReloginRequest &request, const LoginBundle &login) {
        app->rewriteRelogin(request, login);
    }
    static QList<LoginBundle> heldLogins(HTTraQt *app) {
        return app->heldLogins;
    }
    static QString updateBundleDir(HTTraQt *app) {
        app->updateBundleDir();
        return app->bundleDir;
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
static QWidget *boxParent = nullptr;  // the parent of the last box in boxes
static bool deleting = false;  // answers Yes to the Delete question
static int yeses = 0;          // how many questions got Yes
static QStringList questions;  // the other questions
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
        } else if (QMessageBox *del = qobject_cast<QMessageBox *>(w); del != nullptr && deleting) {
            yeses++;
            del->button(QMessageBox::Yes)->click();
        } else if (QMessageBox *ask = qobject_cast<QMessageBox *>(w); ask != nullptr && ask->icon() == QMessageBox::Question) {
            questions << ask->text();
            ask->button(QMessageBox::Yes)->click();
        } else if (QMessageBox *box = qobject_cast<QMessageBox *>(w)) {
            boxes << box->text();
            boxParent = box->parentWidget();
            box->accept();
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
    // A downloaded page in the mirror root is no login, and no Clear or Delete removes it.
    const QString page = project + "/page.hts";
    const auto makePage = [&page]() {
        QFile f(page);
        return f.open(QIODevice::WriteOnly) && f.write("<html>\n") > 0;
    };
    expect(makePage(), "a downloaded page.hts is made");
    expect(LoginProbe::updateBundleDir(app).isEmpty(), "a project folder with no bundle leaves re-login off");
    QFile bundle(project + "/site.hts");
    const auto makeBundle = [&bundle]() {
        const bool made = bundle.open(QIODevice::WriteOnly)
                          && bundle.write("# HTTrack bundle 1\ncookies\n.example.com\tTRUE\t/\tFALSE\t0\tsid\ts\n") > 0;
        bundle.close();
        return made;
    };
    expect(makeBundle(), "a bundle is made");
    // Re-login needs bundleDir, so a bundle WinHTTrack wrote must turn it on.
    expect(LoginProbe::updateBundleDir(app) == project, "a bundle in the project folder turns re-login on");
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

    // A held login is written when the crawl starts.
    app->SetProfile("CurrentUrl", QString("https://held.net/#httrack-bundle=held.net"));
    LoginBundle held;
    held.name = "held.net";
    held.url = "https://held.net/";
    held.hosts = "held.net";
    held.paste = "held.net\tFALSE\t/\tFALSE\t0\theld\th\n";
    const QString heldBundle = project + "/held.net.hts";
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
    const auto clickHelp = [app, loginWindow]() {
        for (QPushButton *b : loginWindow->findChildren<QPushButton *>()) {
            if (b->text() == app->translate(_HELP)) {
                b->click();
            }
        }
    };
    static QList<QUrl> helpOpened;
    app->urlOpener = [](const QUrl & url) {
        helpOpened << url;
        return true;
    };
    boxes.clear();
    clickHelp();
    expect(boxes.isEmpty() && helpOpened.size() == 1, "Help that opens a browser shows no box");
    app->urlOpener = [](const QUrl &) {
        return false;
    };
    clickHelp();
    app->urlOpener = QDesktopServices::openUrl;
    expect(boxes == QStringList(app->translate(_NOHELP)), "Help that opens no browser says so");
    expect(boxParent == loginWindow, "the help error shows over the login window");
    QPointer<QWebEngineProfile> profile = findLoginProfile(app, project);
    expect(profile != nullptr, "the login window uses the open project's profile");
    expect(profileCookie("tok"), "the profile holds a cookie");

    // As in WinHTTrack, Clear login in a window wipes only its browser, and nothing of the project.
    const auto currentUrl = [app]() {
        QString url;
        app->GetProfile("CurrentUrl", url);
        return url;
    };
    QTextEdit *urlBox = static_cast<OptionsTab *>(app->widgets[2])->textEdit;
    const QString suffixed = "https://www.example.com/#httrack-bundle=site\nhttps://held.net/?q%3d1#httrack-bundle=held.net\n"
                             "https://other.org/#httrack-bundle=other.org";
    const QString unsuffixed = "https://www.example.com/\nhttps://held.net/?q%3d1\nhttps://other.org/#httrack-bundle=other.org";
    const auto savedUrl = [&project]() {
        return HTTraQt::profileValue(project, "CurrentUrl");
    };
    const auto suffixAll = [app, urlBox](const QString & urls) {
        urlBox->setPlainText(urls);
        app->SetProfile("CurrentUrl", urls);
        app->SetProfile("Category", QString("saved"));
        const bool saved = app->writeSettings(false);
        app->SetProfile("Category", QString("unsaved"));
        return saved;
    };
    // A mirror ends on the progress page, so the wizard does not reload the addresses.
    const auto endMirror = [app]() {
        app->currentTab = 4;
        QMetaObject::invokeMethod(app, "threadFinished");
    };
    const auto writeFile = [](const QString & path, const QByteArray & text) {
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
    };
    const QByteArray bundleHead = "# HTTrack bundle 1\n";
    const auto fileText = [](const QString & path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto windowCookie = [](BrowserLoginWindow * w, const QByteArray & name) {
        for (const QNetworkCookie &c : w->cookies()) {
            if (c.name() == name) {
                return true;
            }
        }

        return false;
    };
    const QString listFile = work.path() + "/list.txt";
    const QByteArray listSuffixed = "https://www.example.com/#httrack-bundle=site\r\nhttps://plain.org/\r\n";
    const QString otherList = work.path() + "/other-list.txt";
    expect(writeFile(listFile, listSuffixed) && writeFile(otherList, listSuffixed), "two address list files are made");
    tab->label1286->setText(listFile);
    app->SetProfile("CurrentURLList", listFile);
    expect(suffixAll(suffixed), "the project's addresses are saved with their suffix");
    const QByteArray bundleBefore = fileText(bundle.fileName());
    const QByteArray jarBefore = jarText();
    const QByteArray cacheJarBefore = jarText("/hts-cache/cookies.txt");
    expect(!bundleBefore.isEmpty() && jarBefore.contains("\ttok\t"), "the project has a bundle and a cookies.txt");
    QPointer<BrowserLoginWindow> otherWindow = app->newLoginWindow(QUrl("about:blank"));
    otherWindow->show();
    expect(windowCookie(loginWindow, "tok") && windowCookie(otherWindow, "tok"), "both login windows hold the cookie");
    questions.clear();
    boxes.clear();
    loginWindow->show();
    expect(clickClear(loginWindow), "the login window has Clear login");
    // Runs the queued calls and deletes, so a close or drop they make shows in the reads below.
    QCoreApplication::sendPostedEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    expect(loginWindow->isVisible(), "Clear login keeps its window open");
    expect(!windowCookie(loginWindow, "tok"), "Clear login empties the window's browser profile");
    expect(!profile.isNull() && findLoginProfile(app, project) != profile, "Clear login gives its window a new profile");
    expect(otherWindow && otherWindow->isVisible() && windowCookie(otherWindow, "tok"),
           "Clear login keeps the project's other login windows open and signed in");
    expect(questions.isEmpty() && boxes.isEmpty(), "Clear login asks nothing");
    expect(fileText(listFile) == listSuffixed, "Clear login keeps the suffixes of the list file");
    expect(urlBox->toPlainText() == suffixed && currentUrl() == suffixed && savedUrl() == suffixed,
           "Clear login keeps the suffixes of the box and the settings");
    expect(fileText(bundle.fileName()) == bundleBefore, "Clear login keeps the project's bundles");
    expect(jarText() == jarBefore && jarText("/hts-cache/cookies.txt") == cacheJarBefore, "Clear login keeps both cookies.txt");
    app->SetProfile("CurrentUrl", QString("https://held.net/#httrack-bundle=held.net"));
    app->writeLoginBundles();
    expect(QFile::remove(heldBundle), "Clear login keeps the held logins");
    app->SetProfile("CurrentUrl", suffixed);
    loginWindow->close();
    otherWindow->close();

    // Done after Clear login replaces the address it opened, with the cookies of that window only.
    QPointer<BrowserLoginWindow> holder = app->newLoginWindow(QUrl("about:blank"));
    holder->show();
    expect(profileCookie("old"), "a second window holds an old cookie");
    urlBox->setPlainText("http://127.0.0.1:1/#httrack-bundle=site\nhttps://other.org/");
    urlBox->moveCursor(QTextCursor::Start);
    tab->findChild<QPushButton *>("loginButton")->click();
    BrowserLoginWindow *boxLogin = nullptr;

    for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
        if (w->isVisible()) {
            boxLogin = w;
        }
    }

    expect(boxLogin != nullptr && clickClear(boxLogin), "Log in opens a window with Clear login");
    expect(profileCookie("fresh"), "the cleared window gets a new cookie");
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=site\nhttps://other.org/",
           "Clear login leaves the box alone");
    boxes.clear();

    if (boxLogin != nullptr) {
        QPointer<BrowserLoginWindow> doneWindow(boxLogin);

        for (QPushButton *b : boxLogin->findChildren<QPushButton *>()) {
            if (b->text() == app->translate(_LOGIN_DONE)) {
                b->click();
            }
        }

        waitFor([&doneWindow]() {
            return doneWindow.isNull();
        });
    }

    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=127.0.0.1\nhttps://other.org/",
           "Done after Clear login replaces the address it opened");
    QByteArray harvested;

    for (const LoginBundle &b : LoginProbe::heldLogins(app)) {
        if (b.name == "127.0.0.1") {
            harvested = b.paste.toUtf8();
        }
    }

    expect(harvested.contains("\tfresh\t") && !harvested.contains("\told\t"),
           "Done after Clear login takes the cookies of its window, never those of the other window");
    expect(holder && holder->isVisible() && windowCookie(holder, "old") && !windowCookie(holder, "fresh"),
           "Done after Clear login leaves the other window signed in");

    if (holder) {
        holder->close();
    }

    // After Clear login, a Done with no cookie keeps the login the project saved before.
    urlBox->setPlainText("http://127.0.0.1:1/#httrack-bundle=127.0.0.1");
    app->SetProfile("CurrentUrl", urlBox->toPlainText());
    app->writeLoginBundles();
    const QString ipBundle = project + "/127.0.0.1.hts";
    expect(fileText(ipBundle).contains("\tfresh\t"), "the login of the cleared window is saved");
    urlBox->moveCursor(QTextCursor::Start);
    tab->findChild<QPushButton *>("loginButton")->click();
    QPointer<BrowserLoginWindow> emptyLogin;

    for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
        if (w->isVisible()) {
            emptyLogin = w;
        }
    }

    expect(emptyLogin && clickClear(emptyLogin) && emptyLogin->cookies().isEmpty(), "Clear login empties the new window");
    boxes.clear();

    if (emptyLogin) {
        for (QPushButton *b : emptyLogin->findChildren<QPushButton *>()) {
            if (b->text() == app->translate(_LOGIN_DONE)) {
                b->click();
            }
        }

        waitFor([&emptyLogin]() {
            return emptyLogin.isNull() && !boxes.isEmpty();
        });
    }

    expect(boxes == QStringList(app->translate(_LOGIN_NO_COOKIES)), "Done with no cookie says nothing was saved");
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=127.0.0.1",
           "Done with no cookie keeps the address suffix");
    app->writeLoginBundles();
    expect(fileText(ipBundle).contains("\tfresh\t"), "the bundle keeps its login after Clear and a Done with no cookie");
    QFile::remove(ipBundle);
    boxes.clear();

    // The project's own Clear, which Delete project runs, still forgets everything of the project.
    expect(makeBundle() && makeJar() && writeFile(listFile, listSuffixed) && suffixAll(suffixed),
           "a bundle, a cookies.txt and suffixed addresses are made again");
    app->holdLogin(held);
    QPointer<BrowserLoginWindow> leftBehind = app->newLoginWindow(QUrl("about:blank"));
    profile = findLoginProfile(app, project);
    expect(profileCookie("tok"), "the project's profile holds a cookie again");
    BrowserLoginWindow *clearing = app->newLoginWindow(QUrl("about:blank"));
    expect(clickClear(clearing), "a window Clear leaves another window in the old profile");
    questions.clear();
    boxes.clear();
    app->forgetProjectLogin(project);
    expect(!QFile::exists(bundle.fileName()), "the project's Clear drops its bundles");
    expect(profile.isNull() && findLoginProfile(app, project) == nullptr, "the project's Clear deletes its profiles");
    expect(waitFor([&leftBehind]() {
        return leftBehind.isNull() || !leftBehind->isVisible();
    }), "the project's Clear closes its login windows");
    app->writeLoginBundles();
    expect(!QFile::exists(heldBundle), "the project's Clear drops the held logins");
    const QByteArray cleanJar = "# kept\nsecond.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n" + otherCookie + "\n";
    expect(jarText() == cleanJar, "the project's Clear drops the cookies of the bundle, the held login and the old profile");
    expect(jarText("/hts-cache/cookies.txt") == cleanJar, "the project's Clear cleans the cookies.txt of hts-cache too");
    expect(urlBox->toPlainText() == unsuffixed && currentUrl() == unsuffixed && savedUrl() == unsuffixed,
           "the project's Clear takes the suffix of its bundles out of the box and the settings");
    expect(HTTraQt::profileValue(project, "Category") == "saved", "the project's Clear saves only the addresses");
    expect(questions.isEmpty() && fileText(listFile) == listSuffixed,
           "the project's Clear leaves the list file alone, as another project may share it");

    // Clear for a project that is not open changes only that project's saved addresses.
    const QString other = work.path() + "/other";
    QDir().mkpath(other + "/hts-cache");
    QFile otherProfile(other + "/hts-cache/winprofile.ini");
    expect(otherProfile.open(QIODevice::WriteOnly) && otherProfile.write("CurrentUrl=https://other.org/#httrack-bundle=site\n"
            "CurrentURLList=" + otherList.toUtf8() + "\n") > 0
           && writeFile(other + "/site.hts", bundleHead), "a second project is made");
    // The open project's own bundle of that name must not hide the deleted one.
    expect(makeBundle(), "the open project keeps a bundle of the same name");
    otherProfile.close();
    const QString openSuffixed = "https://www.example.com/#httrack-bundle=site";
    expect(suffixAll(openSuffixed), "the open project's addresses are saved with their suffix");
    questions.clear();
    boxes.clear();
    LoginProbe::dropProjectLogins(app, other);
    expect(HTTraQt::profileValue(other, "CurrentUrl") == "https://other.org/", "Clear for another project changes its saved addresses");
    expect(questions.isEmpty() && boxes.isEmpty() && fileText(otherList) == listSuffixed,
           "Clear for another project leaves its list file alone");
    expect(urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed && savedUrl() == openSuffixed,
           "Clear for another project keeps the open project's addresses");
    const auto makeOtherSite = [&other, &writeFile, &bundleHead]() {
        return writeFile(other + "/site.hts", bundleHead);
    };
    // Qt keeps a value it failed to write, so each later Clear must report it again.
    expect(otherProfile.open(QIODevice::WriteOnly) && otherProfile.write("CurrentUrl=https://other.org/#httrack-bundle=site\n") > 0
           && otherProfile.setPermissions(QFileDevice::ReadOwner), "the second project's addresses are suffixed and read-only");
    otherProfile.close();

    if (!QFileInfo(otherProfile).isWritable()) { // root writes anyway
        const QString notSavedOther = app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(otherProfile.fileName()));
        boxes.clear();

        for (int i = 0; i < 2; i++) {
            expect(makeOtherSite(), "a bundle is made for the second project");
            LoginProbe::dropProjectLogins(app, other);
        }

        expect(boxes == QStringList({notSavedOther, notSavedOther}), "each Clear reports addresses it cannot save");
        boxes.clear();
    }

    expect(otherProfile.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner), "the second profile is made writable");
    expect(makeOtherSite(), "a bundle is made for the second project");
    LoginProbe::dropProjectLogins(app, other);
    const QDateTime otherTime = QFileInfo(otherProfile).lastModified();
    LoginProbe::dropProjectLogins(app, other);
    expect(HTTraQt::profileValue(other, "CurrentUrl") == "https://other.org/" && QFileInfo(otherProfile).lastModified() == otherTime,
           "a Clear with nothing to save leaves the profile alone");

#ifndef Q_OS_WIN
    // A bundle that cannot be deleted keeps its suffix.
    const QString bundles = project;
    expect(makeBundle() && suffixAll(openSuffixed)
           && QFile::setPermissions(bundles, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "the project folder is read-only");

    if (!QFileInfo(bundles).isWritable()) { // root deletes anyway
        LoginProbe::dropProjectLogins(app, project);
        expect(QFile::exists(bundle.fileName()) && urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed
               && savedUrl() == openSuffixed, "a bundle Clear cannot delete keeps its suffix in the box and the profile");
    }

    expect(QFile::setPermissions(bundles, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
           "the project folder is writable again");
#endif

    // During a mirror, Clear login in the re-login window keeps the login walls and every project file.
    expect(makeBundle() && makeJar() && writeFile(listFile, listSuffixed) && suffixAll(openSuffixed),
           "a bundle, a cookies.txt and a list file are made for a mirror");
    const QByteArray mirrorBundle = fileText(bundle.fileName());
    const QByteArray mirrorJar = jarText();
    app->global_opt = hts_create_opt();
    LoginProbe::openQueue(app);
    yeses = 0;
    questions.clear();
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
    QPointer<BrowserLoginWindow> firstWall = shownLogin();

    if (firstWall) {
        clickClear(firstWall);
    }

    waitFor([]() {
        return false;
    }, 1500);
    expect(yeses == 1 && firstWall && shownLogin() == firstWall, "Clear login keeps the re-login window open");
    expect(firstWall && !windowCookie(firstWall, "tok"), "Clear login empties the re-login window's profile");

    if (firstWall) {
        firstWall->close();
    }

    expect(waitFor([&shownLogin]() {
        return shownLogin() != nullptr;
    }) && yeses == 2, "Cancel after Clear login asks about the queued login wall");
    QPointer<BrowserLoginWindow> secondWall = shownLogin();

    if (secondWall) {
        secondWall->close();
    }

    deleting = false;
    expect(fileText(bundle.fileName()) == mirrorBundle && jarText() == mirrorJar,
           "the running mirror keeps its bundles and cookies after Clear login");
    endMirror();
    expect(fileText(bundle.fileName()) == mirrorBundle && jarText() == mirrorJar && fileText(listFile) == listSuffixed
           && savedUrl() == openSuffixed && questions.isEmpty(), "the end of the mirror changes nothing after Clear login");

    // Done after Clear login rewrites the bundle, as any login does.
    app->global_opt = hts_create_opt();
    app->bundleDir = project;
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login before a new login");
    LoginBundle relogin;
    relogin.name = "site";
    relogin.url = "https://example.com/";
    relogin.hosts = "example.com";
    relogin.paste = ".example.com\tTRUE\t/\tFALSE\t0\tnew\tfresh\n";
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    expect(jarText("/site.hts").contains("\tnew\tfresh"), "Done after Clear login rewrites the bundle");
    const QByteArray merged = jarText("/site.hts");
    relogin.paste.clear();
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    expect(jarText("/site.hts") == merged, "Done with no cookie keeps the saved login");
    endMirror();
    app->bundleDir.clear();
    expect(jarText("/site.hts").contains("\tnew\tfresh") && jarText() == mirrorJar,
           "the merged bundle and cookies.txt stay when the mirror ends");

#ifndef Q_OS_WIN
    // The engine refuses to start on a bundle it cannot read. Windows cannot take read access away.
    expect(makeBundle() && bundle.setPermissions(QFileDevice::Permissions()), "a bundle nobody can read is made");
    LoginProbe::dropProjectLogins(app, project);
    expect(!bundle.exists(), "the project's Clear deletes a bundle nobody can read");
#endif

    // A cookies.txt the project's Clear cannot rewrite is reported.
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
    LoginProbe::dropProjectLogins(app, project);
    expect(waitFor([]() {
        return boxes.size() >= 2;
    }) && boxes == notSaved, "the project's Clear reports each cookies.txt it cannot rewrite");
    QDir().rmdir(project + "/cookies.txt");
    QDir().rmdir(project + "/hts-cache/cookies.txt");
    boxes.clear();

    expect(QFile::exists(page), "the downloaded page.hts survives every Clear login");

    // Delete project forgets the login, so a new project at that path starts signed out.
    expect(makeBundle() && writeFile(listFile, listSuffixed) && suffixAll(openSuffixed)
           && HTTraQt::profileValue(project, "CurrentURLList") == listFile, "the project to delete has a bundle and a list file");
    app->newLoginWindow(QUrl("about:blank"));
    profile = findLoginProfile(app, project);
    expect(profile != nullptr, "a new login makes the profile again");
    QFile whtt(work.path() + "/site.whtt");
    expect(whtt.open(QIODevice::WriteOnly), "a project file is made");
    whtt.close();
    app->currentProject.clear();
    questions.clear();
    deleting = true;
    app->deleteProjectPath(whtt.fileName());
    deleting = false;
    expect(!QFileInfo::exists(project), "the project is deleted");
    // Another project may share the list file and keep its own bundle.
    expect(questions.isEmpty() && fileText(listFile) == listSuffixed, "Delete project leaves the list file alone");
    expect(profile.isNull(), "Delete project deletes the project's profile");
    // A folder that holds no mirror stays, but its login goes.
    expect(QDir().mkpath(project) && makeBundle() && makePage() && writeFile(project + "/notes.txt", "mine")
           && whtt.open(QIODevice::WriteOnly), "a project folder holds only a bundle and user files");
    whtt.close();
    deleting = true;
    app->deleteProjectPath(whtt.fileName());
    deleting = false;
    expect(QFile::exists(project + "/notes.txt") && QFile::exists(page) && !QFile::exists(bundle.fileName()),
           "Delete project removes the bundle of a folder it keeps");

    // main() never deletes the main window, and quitting with a login window open must still exit cleanly.
    QProcess child;
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start(QCoreApplication::applicationFilePath(), QStringList("quit-with-login"));
    const bool ended = child.waitForFinished(120000);
    const QByteArray output = child.readAll();
    expect(ended && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0
           && !output.contains("still not deleted"), "quitting with a login window open exits cleanly");
#endif

#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    // The engine's challenge hook, with the values back_wait_challenge() passes.
    hts_challenge wall;
    memset(&wall, 0, sizeof(wall));
    wall.url = "https://a.example/page";
    wall.status = 302;
    wall.reason = HTS_CHALLENGE_REDIRECT;
    wall.location = "/login";
    wall.bundle = "a.example";
    wall.login = "https://a.example/login";
    wall.hits_login = HTS_TRUE;
    wall.bundle_url = "https://a.example/";
    // No event loop may run before closeQueue(), or the queued re-login would open a dialog.
    LoginProbe::openQueue(app);
    wall.target = "ftp://a.example/login";
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "a login wall at an ftp address continues");
    wall.target = "https://a.example/login";
    wall.bundle_url = "";
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_CONTINUE,
           "a login wall of a bundle with no start address continues");
    wall.bundle_url = "https://a.example/";
    wall.target = "https://a.example/login?next=1";
    wall.hits_login = HTS_FALSE;
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "a redirect off the login page continues");
    wall.hits_login = HTS_TRUE;
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_PAUSE, "a login wall pauses the crawl");
    const std::optional<ReloginRequest> taken = LoginProbe::takeRelogin(app);
    expect(taken && taken->bundle == "a.example" && taken->login == "https://a.example/login"
           && taken->open == QUrl("https://a.example/login?next=1") && taken->start == "https://a.example/",
           "the re-login gets the bundle, its login page, the page to open and the start address");
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_PAUSE, "a second wall waits for the open re-login");
    LoginProbe::closeQueue(app);
    expect(wrapper_challenge(NULL, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "after a stop, a login wall continues");
#endif

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
