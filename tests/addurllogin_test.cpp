// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "testacl.h" // before httraqt.h, whose "using namespace std" makes the byte of windows.h ambiguous
#include <cstdio>
#include <cstring>
#include <optional>
#include <QApplication>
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
#include "altletter.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include <QPointer>
#include <QNetworkCookie>
#include <QProcess>
#include <QWebEngineCookieStore>
#include <QWebEngineLoadingInfo>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <memory>
#include "relogin.h"
#include "htinterface.h"
#include "logintest_helpers.h"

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
#endif

static int failures = 0;
static QStringList boxes;
static QWidget *boxParent = nullptr;  // the parent of the last box in boxes
static bool deleting = false;  // answers Yes, or the verb, to the Delete and Clear questions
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

#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
/// Closes the login window W, and waits until it has ended.
static bool closeLogin(QPointer<QWidget> w)
{
    if (w) {
        w->close();
    }

    return waitFor([&w]() {
        return w.isNull();
    });
}
#endif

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
        app->pickDefaultLoginBackend();
        openLogin(app, QUrl("data:text/html,<p>signed in</p>"));
        QTimer::singleShot(3000, app, [app]() {
            QMetaObject::invokeMethod(app, "quit");
        });
        // As main() does.
        const int code = qapp.exec();
        app->finishLogins();
        return code;
    }

    app->pickDefaultLoginBackend();
#endif
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
            d->onOk();
        } else if (QMessageBox *del = qobject_cast<QMessageBox *>(w); del != nullptr && deleting) {
            yeses++;
            for (QAbstractButton *b : del->buttons()) {
                if (del->buttonRole(b) == QMessageBox::YesRole || del->buttonRole(b) == QMessageBox::AcceptRole) {
                    b->click();
                    break;
                }
            }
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
    catalog.write("LANGUAGE_NAME\nTest\nAdd a URL...\nAjouter une &URL...\nURL:\nAdresse :\n");
    catalog.close();
    cTranslator tr;
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    fresh = new InsertUrlDialog(app);
    expect(fresh->windowTitle() == "Ajouter une URL" && noAlt(fresh->label1223->text()) == "Adresse :", "the title is the button text, and the label is translated");
    delete fresh;

#if defined(HTTRAQT_LOGIN_BROWSER_BUILT) && !defined(Q_OS_MACOS)
    // Both login buttons open their window through openLoginWindow(), on the open project's profile.
    // Delete moves the project to the trash of its disk, so it stays in the test's folder.
    QTemporaryDir work(qEnvironmentVariable("HTTRAQT_TEST_DIR") + "/work-XXXXXX");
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
    // Sets a cookie in the profile of login window W, as a sign-in does, and waits for the project's profile to hold it.
    const auto profileCookie = [app, &project](QWidget * w, const QByteArray & name) {
        QWebEngineProfile *p = loginWebProfile(w);

        if (p == nullptr) {
            return false;
        }

        p->cookieStore()->setCookie(QNetworkCookie(name, "p"), QUrl("https://www.example.com/"));
        return waitFor([app, &project, &name]() {
            return loginProfileHas(app, project, name);
        });
    };
    expect(makeJar(), "a cookies.txt is made");

    // A held login is written when the crawl starts.
    app->SetProfile("CurrentUrl", QString("https://held.net/#httrack-bundle=held.net"));
    LoginBundle held;
    held.name = "held.net";
    held.url = "https://held.net/";
    held.hosts = "held.net";
    LoginCookie heldCookie;
    heldCookie.name = "held";
    heldCookie.value = "h";
    heldCookie.domain = "held.net";
    held.cookies = {heldCookie};
    const QString heldBundle = project + "/held.net.hts";
    app->holdLogin(held);
    app->writeLoginBundles();
    expect(QFile::remove(heldBundle), "a held login is written at the start");
    app->holdLogin(held);

    QPointer<QWidget> loginWindow = openLogin(app, QUrl("about:blank"));
    static QList<QUrl> helpOpened;
    app->urlOpener = [](const QUrl & url) {
        helpOpened << url;
        return true;
    };
    boxes.clear();
    // The host runs Help from a posted event.
    clickButton(app, loginWindow, _HELP);
    waitFor([]() {
        return !helpOpened.isEmpty();
    }, 5000);
    expect(boxes.isEmpty() && helpOpened.size() == 1, "Help that opens a browser shows no box");
    app->urlOpener = [](const QUrl &) {
        return false;
    };
    clickButton(app, loginWindow, _HELP);
    waitFor([]() {
        return !boxes.isEmpty();
    }, 5000);
    app->urlOpener = QDesktopServices::openUrl;
    expect(boxes == QStringList(app->translate(_NOHELP)), "Help that opens no browser says so");
    expect(boxParent == loginWindow, "the help error shows over the login window");
    QPointer<QWebEngineProfile> profile = loginWebProfile(loginWindow);
    expect(profile != nullptr, "the login window has a browser profile");
    expect(profileCookie(loginWindow, "tok"), "the login window uses the open project's profile");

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
    // The backend gives the project's windows one profile, so a window holds the project's cookies.
    const auto windowCookie = [app, &project](QWidget * w, const QByteArray & name) {
        return w != nullptr && loginWebProfile(w) != nullptr && loginProfileHas(app, project, name);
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
    QPointer<QWidget> otherWindow = openLogin(app, QUrl("about:blank"));
    expect(loginWebProfile(otherWindow) == profile && windowCookie(loginWindow, "tok") && windowCookie(otherWindow, "tok"),
           "both login windows hold the cookie");
    QWebEngineView *otherView = otherWindow ? otherWindow->findChild<QWebEngineView *>() : nullptr;
    const QPointer<QWebEnginePage> otherPage = otherView != nullptr ? otherView->page() : nullptr;
    expect(!otherPage.isNull(), "the other window shows a page");
    questions.clear();
    boxes.clear();
    expect(clickButton(app, loginWindow, _LOGIN_CLEAR), "the login window has Clear login");
    // Runs the queued calls and deletes, so a close or drop they make shows in the reads below.
    QCoreApplication::sendPostedEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    expect(loginWindow && loginWindow->isVisible(), "Clear login keeps its window open");
    expect(!windowCookie(loginWindow, "tok"), "Clear login empties the window's browser profile");
    expect(profile.isNull() && loginWebProfile(loginWindow) != nullptr, "Clear login gives its window a new profile");
    expect(otherWindow && otherWindow->isVisible(), "Clear login keeps the project's other login windows open");
    // WinHTTrack wipes the whole profile and reloads every window on it (WhttBrowserLogin.cpp:1578).
    expect(!windowCookie(otherWindow, "tok") && otherPage.isNull() && otherWindow->findChild<QWebEngineView *>() != nullptr,
           "Clear login signs out and reloads the project's other login windows");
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
    // The backend ignores Clear while a window of the profile ends, so each close waits.
    expect(closeLogin(loginWindow) && closeLogin(otherWindow), "the login windows close");

    // Done after Clear login replaces the address it opened.
    QPointer<QWidget> holder = openLogin(app, QUrl("about:blank"));
    expect(profileCookie(holder, "old"), "a second window holds an old cookie");
    urlBox->setPlainText("http://127.0.0.1:1/#httrack-bundle=site\nhttps://other.org/");
    urlBox->moveCursor(QTextCursor::Start);
    tab->findChild<QPushButton *>("loginButton")->click();
    QWidget *boxLogin = shownLogin(app, true);
    QWebEngineView *holderView = holder ? holder->findChild<QWebEngineView *>() : nullptr;
    const QPointer<QWebEnginePage> holderPage = holderView != nullptr ? holderView->page() : nullptr;
    expect(!holderPage.isNull(), "the second window shows a page");

    expect(boxLogin != nullptr && boxLogin != holder && clickButton(app, boxLogin, _LOGIN_CLEAR),
           "Log in opens a window with Clear login");
    expect(profileCookie(boxLogin, "fresh"), "the cleared window gets a new cookie");
    expect(!windowCookie(holder, "old") && holderPage.isNull() && holder->findChild<QWebEngineView *>() != nullptr,
           "Clear login signs out and reloads the other window too");
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=site\nhttps://other.org/",
           "Clear login leaves the box alone");
    boxes.clear();

    if (boxLogin != nullptr) {
        QPointer<QWidget> doneWindow(boxLogin);

        clickButton(app, boxLogin, _LOGIN_DONE);

        waitFor([&doneWindow]() {
            return doneWindow.isNull();
        });
    }

    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=127.0.0.1\nhttps://other.org/",
           "Done after Clear login replaces the address it opened");
    QStringList harvested;

    for (const LoginBundle &b : LoginProbe::heldLogins(app)) {
        if (b.name != "127.0.0.1") {
            continue;
        }

        for (const LoginCookie &c : b.cookies) {
            harvested << QString::fromUtf8(c.name);
        }
    }

    expect(harvested.contains("fresh") && !harvested.contains("old"),
           "Done after Clear login keeps only the new login");
    expect(holder && holder->isVisible(), "Done after Clear login leaves the other window open");
    expect(closeLogin(holder), "the other window closes");

    // After Clear login, a Done with no cookie replaces the saved login, as WinHTTrack does.
    urlBox->setPlainText("http://127.0.0.1:1/#httrack-bundle=127.0.0.1");
    app->SetProfile("CurrentUrl", urlBox->toPlainText());
    app->writeLoginBundles();
    const QString ipBundle = project + "/127.0.0.1.hts";
    expect(fileText(ipBundle).contains("\tfresh\t"), "the login of the cleared window is saved");
    urlBox->moveCursor(QTextCursor::Start);
    tab->findChild<QPushButton *>("loginButton")->click();
    QPointer<QWidget> emptyLogin = shownLogin(app, true);

    expect(emptyLogin && clickButton(app, emptyLogin, _LOGIN_CLEAR) && LoginTestProbe::cookies(app, project).isEmpty(),
           "Clear login empties the new window");
    boxes.clear();

    if (emptyLogin) {
        clickButton(app, emptyLogin, _LOGIN_DONE);

        waitFor([&emptyLogin]() {
            return emptyLogin.isNull() && !boxes.isEmpty();
        });
    }

    expect(boxes == QStringList(app->translate(_LOGIN_NO_COOKIES)), "Done with no cookie says the address is saved");
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=127.0.0.1",
           "Done with no cookie keeps the address suffix");
    app->writeLoginBundles();
    expect(QFile::exists(ipBundle) && !fileText(ipBundle).contains("\tfresh\t"),
           "Done with no cookie saves a bundle without the old login");
    QFile::remove(ipBundle);

    // A Done with no cookie on a bare address still marks it, and saves the address and the browser identity.
    urlBox->setPlainText("http://127.0.0.1:1/");
    app->SetProfile("CurrentUrl", urlBox->toPlainText());
    urlBox->moveCursor(QTextCursor::Start);
    tab->findChild<QPushButton *>("loginButton")->click();
    QPointer<QWidget> bareLogin = shownLogin(app, true);
    boxes.clear();

    if (bareLogin) {
        clickButton(app, bareLogin, _LOGIN_DONE);

        waitFor([&bareLogin]() {
            return bareLogin.isNull() && !boxes.isEmpty();
        });
    }

    expect(boxes == QStringList(app->translate(_LOGIN_NO_COOKIES)), "Done with no cookie on a bare address says so");
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/#httrack-bundle=127.0.0.1",
           "Done with no cookie adds the bundle suffix to a bare address");
    QString heldUrl;

    for (const LoginBundle &b : LoginProbe::heldLogins(app)) {
        heldUrl = b.name == "127.0.0.1" ? b.url : heldUrl;
    }

    app->SetProfile("CurrentUrl", urlBox->toPlainText());
    app->writeLoginBundles();
    const QByteArray bareText = fileText(ipBundle);

    expect(heldUrl.startsWith("http://127.0.0.1:1/") && bareText.contains("\nua "),
           "Done with no cookie saves the address and the browser identity");
    QFile::remove(ipBundle);
    boxes.clear();

    // A refused landing must not save the start address, nor replace the earlier login.
    LoginBundle earlier;
    earlier.name = "127.0.0.1";
    earlier.agent = "earlier";
    earlier.url = "http://127.0.0.1:1/#httrack-bundle=127.0.0.1";
    app->holdLogin(earlier);

    {
        const char *landing = "http://u:p@127.0.0.1:1/";
        urlBox->setPlainText("http://127.0.0.1:1/");
        urlBox->moveCursor(QTextCursor::Start);
        tab->findChild<QPushButton *>("loginButton")->click();
        QPointer<QWidget> refusedLogin = shownLogin(app, true);
        QWebEngineView *refusedView = refusedLogin ? refusedLogin->findChild<QWebEngineView *>() : nullptr;
        boxes.clear();

        if (refusedView) {
            auto ended = std::make_shared<bool>(false);
            QObject::connect(refusedView->page(), &QWebEnginePage::loadingChanged, refusedView,
            [ended, landing](const QWebEngineLoadingInfo & li) {
                *ended = *ended || (li.url() == QUrl(landing) && li.status() != QWebEngineLoadingInfo::LoadStartedStatus);
            });
            refusedView->setUrl(QUrl(landing));
            expect(waitFor([ended]() {
                return *ended;
            }), qPrintable(QString("the load of %1 ends").arg(landing)));
            clickButton(app, refusedLogin, _LOGIN_DONE);
            waitFor([&refusedLogin]() {
                return refusedLogin.isNull() && !boxes.isEmpty();
            });
        }

        QString heldAgent;

        for (const LoginBundle &b : LoginProbe::heldLogins(app)) {
            heldAgent = b.name == "127.0.0.1" ? b.agent : heldAgent;
        }

        expect(refusedView != nullptr && boxes.size() == 1 && boxes.first().startsWith(app->translate(_LOGIN_REFUSED)),
               qPrintable(QString("a login that lands on %1 is refused").arg(landing)));
        expect(urlBox->toPlainText() == "http://127.0.0.1:1/" && heldAgent == "earlier",
               qPrintable(QString("a login that lands on %1 keeps the box and the earlier login").arg(landing)));
    }

    boxes.clear();

    // The project's own Clear, which Delete project runs, still forgets everything of the project.
    expect(makeBundle() && makeJar() && writeFile(listFile, listSuffixed) && suffixAll(suffixed),
           "a bundle, a cookies.txt and suffixed addresses are made again");
    app->holdLogin(held);
    QPointer<QWidget> leftBehind = openLogin(app, QUrl("about:blank"));
    QPointer<QWidget> clearing = openLogin(app, QUrl("about:blank"));
    expect(clickButton(app, clearing, _LOGIN_CLEAR), "a window Clear runs before the project's Clear");
    profile = loginWebProfile(leftBehind);
    expect(profileCookie(leftBehind, "tok"), "the project's profile holds a cookie again");
    questions.clear();
    boxes.clear();
    app->forgetProjectLogin(project);
    expect(!QFile::exists(bundle.fileName()), "the project's Clear drops its bundles");
    expect(waitFor([&leftBehind, &clearing]() {
        return (leftBehind.isNull() || !leftBehind->isVisible()) && (clearing.isNull() || !clearing->isVisible());
    }), "the project's Clear closes its login windows");
    expect(waitFor([&profile]() {
        return profile.isNull();
    }), "the project's Clear deletes its profile");
    app->writeLoginBundles();
    expect(!QFile::exists(heldBundle), "the project's Clear drops the held logins");
    const QByteArray cleanJar = "# kept\nsecond.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n" + otherCookie + "\n";
    expect(jarText() == cleanJar, "the project's Clear drops the cookies of the bundle, the held login and the profile");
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
#ifdef Q_OS_WIN
    // QSettings rewrites a profile beside the mirror, where the folder that everyone reads is never changed.
    const QString shared = work.path() + "/shared";
    const QString third = shared + "/third";
    expect(QDir().mkpath(third) && shareWithEveryone(shared)
           && writeFile(third + "/linprofile.ini", "CurrentUrl=https://other.org/#httrack-bundle=site\n")
           && writeFile(third + "/site.hts", bundleHead), "a project in a folder that everyone reads");
    LoginProbe::dropProjectLogins(app, third);
    expect(HTTraQt::profileValue(third, "CurrentUrl") == "https://other.org/" && onlyOwnerReads(third + "/linprofile.ini"),
           "Clear saves its addresses owner-only");
#endif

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
    app->engine.newOpt();
    LoginProbe::openQueue(app);
    yeses = 0;
    questions.clear();
    deleting = true;
    app->postRelogin(ReloginRequest{"a", "", QUrl("about:blank"), ""});
    app->postRelogin(ReloginRequest{"b", "", QUrl("about:blank"), ""});
    expect(waitFor([app]() {
        return shownLogin(app) != nullptr;
    }), "a login wall opens a login window");
    QPointer<QWidget> firstWall = shownLogin(app);
    expect(profileCookie(firstWall, "tok"), "the login wall's profile holds a cookie");

    if (firstWall) {
        clickButton(app, firstWall, _LOGIN_CLEAR);
    }

    waitFor([]() {
        return false;
    }, 1500);
    expect(yeses == 1 && firstWall && shownLogin(app) == firstWall, "Clear login keeps the re-login window open");
    expect(firstWall && !windowCookie(firstWall, "tok"), "Clear login empties the re-login window's profile");

    if (firstWall) {
        firstWall->close();
    }

    expect(waitFor([app, &firstWall]() {
        return shownLogin(app) != nullptr && shownLogin(app) != firstWall;
    }) && yeses == 2, "Cancel after Clear login asks about the queued login wall");
    expect(closeLogin(shownLogin(app)), "the second login wall's window closes");

    deleting = false;
    expect(fileText(bundle.fileName()) == mirrorBundle && jarText() == mirrorJar,
           "the running mirror keeps its bundles and cookies after Clear login");
    endMirror();
    expect(fileText(bundle.fileName()) == mirrorBundle && jarText() == mirrorJar && fileText(listFile) == listSuffixed
           && savedUrl() == openSuffixed && questions.isEmpty(), "the end of the mirror changes nothing after Clear login");

    // Done after Clear login rewrites the bundle, as any login does.
    app->engine.newOpt();
    app->bundleDir = project;
    expect(clickButton(app, openLogin(app, QUrl("about:blank")), _LOGIN_CLEAR), "Clear login before a new login");
    LoginBundle relogin;
    relogin.name = "site";
    relogin.url = "https://example.com/";
    relogin.hosts = "example.com";
    LoginCookie freshCookie;
    freshCookie.name = "new";
    freshCookie.value = "fresh";
    freshCookie.domain = "example.com";
    freshCookie.hostOnly = false;
    relogin.cookies = {freshCookie};
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    expect(jarText("/site.hts").contains("\tnew\tfresh"), "Done after Clear login rewrites the bundle");
    const QByteArray merged = jarText("/site.hts");
    relogin.cookies.clear();
    const QByteArray seeded = QByteArray(merged).insert(merged.indexOf('\n') + 1, "header X-Old: kept\nscope example.com\n");
    QFile siteBundle(project + "/site.hts");
    expect(siteBundle.open(QIODevice::WriteOnly) && siteBundle.write(seeded) == seeded.size(),
           "the bundle gets a header line");
    siteBundle.close();
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    const QByteArray emptied = jarText("/site.hts");
    expect(!emptied.isEmpty() && emptied != seeded && !emptied.contains("\tnew\tfresh")
           && emptied.contains("header X-Old: kept"),
           "Done with no cookie rewrites the bundle without its cookie");
    LoginBundle refused = relogin;
    refused.url.clear();
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, refused);
    expect(!loginBundleCheck(refused).ok && jarText("/site.hts") == emptied, "a refused login keeps the old bundle");
    endMirror();
    app->bundleDir.clear();
    expect(jarText("/site.hts") == emptied && jarText() == mirrorJar,
           "the rewritten bundle and cookies.txt stay when the mirror ends");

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
    profile = loginWebProfile(openLogin(app, QUrl("about:blank")));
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
    expect(waitFor([&profile]() {
        return profile.isNull();
    }), "Delete project deletes the project's profile");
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
    t_hts_callbackarg carg{};
    carg.userdef = &app->engine;
    wall.target = "ftp://a.example/login";
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "a login wall at an ftp address continues");
    wall.target = "https://a.example/login";
    wall.bundle_url = "";
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_CONTINUE,
           "a login wall of a bundle with no start address continues");
    wall.bundle_url = "https://a.example/";
    wall.target = "https://a.example/login?next=1";
    wall.hits_login = HTS_FALSE;
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "a redirect off the login page continues");
    wall.hits_login = HTS_TRUE;
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_PAUSE, "a login wall pauses the crawl");
    const std::optional<ReloginRequest> taken = LoginProbe::takeRelogin(app);
    expect(taken && taken->bundle == "a.example" && taken->login == "https://a.example/login"
           && taken->open == QUrl("https://a.example/login?next=1") && taken->start == "https://a.example/",
           "the re-login gets the bundle, its login page, the page to open and the start address");
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_PAUSE, "a second wall waits for the open re-login");
    LoginProbe::closeQueue(app);
    expect(wrapper_challenge(&carg, NULL, &wall) == HTS_CHALLENGE_CONTINUE, "after a stop, a login wall continues");
#endif

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
