// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstring>
#include <functional>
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
    static void bundlesReloaded(HTTraQt *app) {
        app->bundlesReloaded();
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
static bool keepList = false;  // answers No to the list file question
static QString listAsk;        // the list file question, up to its file name
static std::function<void()> atListQuestion;  // runs while the list file question is open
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
    listAsk = app->translate(_LOGIN_LIST_ASK).section("%1", 0, 0);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w); m != nullptr && m->text().startsWith(listAsk)) {
            if (atListQuestion) {
                atListQuestion();
            }

            questions << m->text();
            m->button(keepList ? QMessageBox::No : QMessageBox::Yes)->click();
        } else if (QMessageBox *del = qobject_cast<QMessageBox *>(w); del != nullptr && deleting) {
            yeses++;
            del->button(QMessageBox::Yes)->click();
        } else if (QMessageBox *ask = qobject_cast<QMessageBox *>(w); ask != nullptr && ask->icon() == QMessageBox::Question) {
            questions << ask->text();
            ask->button(keepList ? QMessageBox::No : QMessageBox::Yes)->click();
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

    // A held login is written when the crawl starts, unless Clear dropped it.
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

    // Clear login also drops the project's bundles, and their suffix from the addresses.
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
    const QString listFile = work.path() + "/list.txt";
    const QByteArray listKept = "https://plain.org/\r\nhttps://caf\xc3\xa9.org/#httrack-bundle=other.org\r\n";
    const QByteArray listSuffixed = "https://www.example.com/#httrack-bundle=site\r\n" + listKept;
    const QByteArray listClean = "https://www.example.com/\r\n" + listKept;
    const QString otherList = work.path() + "/other-list.txt";
    expect(writeFile(listFile, listSuffixed) && writeFile(otherList, listSuffixed), "two address list files are made");
    tab->label1286->setText(listFile);
    expect(suffixAll(suffixed), "the project's addresses are saved with their suffix");
    const auto askList = [app](const QString & path) {
        return QStringList(app->translate(_LOGIN_LIST_ASK).arg(QDir::toNativeSeparators(path)));
    };
    questions.clear();
    QString savedAtQuestion;
    atListQuestion = [&savedUrl, &savedAtQuestion]() {
        savedAtQuestion = savedUrl();
    };
    loginWindow->show();
    expect(clickClear(loginWindow), "the login window has Clear login");
    expect(loginWindow->isVisible(), "Clear login keeps its window open");
    loginWindow->close();
    atListQuestion = nullptr;
    expect(questions == askList(listFile), "Clear login asks before it changes the list file, and names it");
    expect(savedAtQuestion == unsuffixed, "Clear login saves the addresses before it asks about the list file");
    expect(fileText(listFile) == listClean, "Clear login takes the suffix of the cleared bundles out of the list file");
    expect(urlBox->toPlainText() == unsuffixed, "Clear login takes the suffix of the cleared bundles out of the box");
    expect(currentUrl() == unsuffixed, "Clear login takes the suffix of the cleared bundles out of the settings in memory");
    expect(savedUrl() == unsuffixed, "Clear login takes the suffix of the cleared bundles out of the saved settings");
    expect(HTTraQt::profileValue(project, "Category") == "saved", "Clear login saves only the addresses");
    expect(!QFile::exists(bundle.fileName()), "Clear login drops the project's bundles");
    expect(profile.isNull(), "Clear login deletes the project's profile");
    app->writeLoginBundles();
    expect(!QFile::exists(heldBundle), "Clear login drops the held logins");
    const QByteArray cleanJar = "# kept\nsecond.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n" + otherCookie + "\n";
    expect(jarText() == cleanJar, "Clear login drops the cookies of the bundle, the held login and the profile");
    expect(jarText("/hts-cache/cookies.txt") == cleanJar, "Clear login cleans the cookies.txt of hts-cache too");

    // Clear login rewrites the box while the window stays open, so Done must find its address again.
    expect(makeBundle(), "a bundle is made for Log in");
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
    expect(urlBox->toPlainText() == "http://127.0.0.1:1/\nhttps://other.org/", "Clear login takes the suffix out of the box");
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
    expect(questions == askList(otherList) && boxes.isEmpty() && fileText(otherList) == listClean,
           "Clear for another project cleans its list file");
    expect(urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed && savedUrl() == openSuffixed,
           "Clear for another project keeps the open project's addresses");
    // The second project's profile names the open project's list file.
    const auto makeOtherSite = [&other, &writeFile, &bundleHead]() {
        return writeFile(other + "/site.hts", bundleHead);
    };
    expect(writeFile(listFile, listSuffixed) && writeFile(otherProfile.fileName(), "CurrentURLList=" + listFile.toUtf8() + "\n")
           && makeOtherSite(), "the second project shares the open project's list file");
    questions.clear();
    boxes.clear();
    keepList = true;
    LoginProbe::dropProjectLogins(app, other);
    keepList = false;
    expect(questions == askList(listFile), "Clear asks before it changes a shared list file, and names it");
    expect(fileText(listFile) == listSuffixed
           && boxes == QStringList(app->translate(_LOGIN_LIST_KEPT).arg(QDir::toNativeSeparators(listFile))),
           "No keeps the list file and warns that it still names the login");
    questions.clear();
    boxes.clear();
    expect(makeOtherSite(), "a bundle is made for the second project");
    LoginProbe::dropProjectLogins(app, other);
    expect(questions == askList(listFile) && boxes.isEmpty() && fileText(listFile) == listClean, "Yes cleans the shared list file");
    expect(writeFile(otherList, listKept) && writeFile(otherProfile.fileName(), "CurrentURLList=" + otherList.toUtf8() + "\n")
           && makeOtherSite(), "the second project's list file holds no cleared suffix");
    questions.clear();
    boxes.clear();
    LoginProbe::dropProjectLogins(app, other);
    expect(questions.isEmpty() && boxes.isEmpty() && fileText(otherList) == listKept,
           "Clear asks nothing when the list file holds no cleared suffix");
    // Qt keeps a value it failed to write, so each later Clear must report it again.
    const QString otherSite = other + "/site.hts";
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
    const QString linkList = work.path() + "/link-list.txt";
    expect(writeFile(otherList, listSuffixed) && QFile::link(otherList, linkList)
           && writeFile(otherProfile.fileName(), "CurrentURLList=" + linkList.toUtf8() + "\n")
           && makeOtherSite(), "the second project's list file is a link");
    boxes.clear();
    LoginProbe::dropProjectLogins(app, other);
    expect(boxes == QStringList(app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(linkList)))
           && fileText(otherList) == listSuffixed, "Clear reports a linked list file and leaves it");
    const QString lockedDir = work.path() + "/locked";
    const QString lockedList = lockedDir + "/list.txt";
    expect(QDir().mkpath(lockedDir) && writeFile(lockedList, listSuffixed)
           && writeFile(otherProfile.fileName(), "CurrentURLList=" + lockedList.toUtf8() + "\n") && makeOtherSite()
           && QFile::setPermissions(lockedDir, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "the list file's folder is read-only");

    if (!QFileInfo(lockedDir).isWritable()) { // root writes anyway
        boxes.clear();
        LoginProbe::dropProjectLogins(app, other);
        expect(boxes == QStringList(app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(lockedList)))
               && fileText(lockedList) == listSuffixed, "Clear reports a list file it cannot rewrite");
    }

    QFile::setPermissions(lockedDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    boxes.clear();
#endif

#ifndef Q_OS_WIN
    // A bundle that cannot be deleted keeps its suffix.
    const QString bundles = project;
    expect(makeBundle() && writeFile(listFile, listSuffixed) && suffixAll(openSuffixed)
           && QFile::setPermissions(bundles, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "the project folder is read-only");

    if (!QFileInfo(bundles).isWritable()) { // root deletes anyway
        questions.clear();
        LoginProbe::dropProjectLogins(app, project);
        expect(QFile::exists(bundle.fileName()) && questions.isEmpty() && fileText(listFile) == listSuffixed,
               "a bundle Clear cannot delete keeps its suffix in the list file");
        expect(urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed && savedUrl() == openSuffixed,
               "a bundle Clear cannot delete keeps its suffix in the box and the profile");
    }

    expect(QFile::setPermissions(bundles, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
           "the project folder is writable again");
#endif
    // The options page's list file field wins over the profile, which gets it only on Next.
    app->SetProfile("CurrentURLList", otherList);
    expect(makeBundle() && writeFile(listFile, listSuffixed) && writeFile(otherList, listSuffixed) && suffixAll(openSuffixed)
           && HTTraQt::profileValue(project, "CurrentURLList") == otherList, "the profile names another list file");
    tab->label1286->setText(" " + listFile + " ");
    questions.clear();
    LoginProbe::dropProjectLogins(app, project);
    expect(questions == askList(listFile) && fileText(listFile) == listClean && fileText(otherList) == listSuffixed,
           "Clear changes only the list file of the options page");
    tab->label1286->clear();
    expect(makeBundle() && writeFile(otherList, listSuffixed) && suffixAll(openSuffixed), "the bundle is made again");
    questions.clear();
    LoginProbe::dropProjectLogins(app, project);
    expect(questions.isEmpty() && fileText(otherList) == listSuffixed, "an empty list file field means no list file");
    tab->label1286->setText(listFile);
    app->SetProfile("CurrentURLList", listFile);
    expect(suffixAll(openSuffixed), "the open project's addresses are suffixed again");

    // Clear in a mirror's re-login window keeps its login walls, and the mirror's bundles and cookies go when it ends.
    expect(makeBundle() && makeJar() && writeFile(listFile, listSuffixed), "a bundle, a cookies.txt and a list file are made again");
    app->global_opt = hts_create_opt();
    LoginProbe::openQueue(app);
    yeses = 0;
    questions.clear();
    deleting = true;
    app->postRelogin(ReloginRequest{"a", "", QUrl("about:blank"), ""});
    app->postRelogin(ReloginRequest{"b", "", QUrl("about:blank"), ""});
    app->postRelogin(ReloginRequest{"c", "", QUrl("about:blank"), ""});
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

    if (firstWall) {
        firstWall->close();
    }

    expect(waitFor([&shownLogin]() {
        return shownLogin() != nullptr;
    }) && yeses == 2, "Cancel after Clear login asks about the queued login wall");

    // Clear from another window drops the open and the queued login walls.
    LoginProbe::dropProjectLogins(app, app->currentProjectDir());
    waitFor([]() {
        return false;
    }, 1500);
    deleting = false;
    expect(yeses == 2 && shownLogin() == nullptr, "Clear login from another window drops the login walls");
    expect(QFile::exists(bundle.fileName()) && jarText().contains("sid"), "the running mirror keeps its bundles and cookies");
    // A second Clear adds its own cookies to the first one's.
    LoginBundle second;
    second.name = "second.net";
    second.url = "https://second.net/";
    second.hosts = "second.net";
    second.paste = "second.net\tFALSE\t/\tFALSE\t0\ttwo\t2\n";
    app->holdLogin(second);
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a second Clear login during the mirror");
    expect(urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed && savedUrl() == openSuffixed,
           "the mirror's addresses keep their suffix until it ends");
    expect(fileText(listFile) == listSuffixed && questions.isEmpty(), "the mirror's list file keeps its suffix until it ends");
    // A mirror that never started ends without the lock, so a lock left at the question means the question came first.
    const QString lock = project + "/hts-cache/interrupted.lock";
    expect(writeFile(lock, ""), "the project holds an interrupted.lock");
    bool lockAtQuestion = true;
    atListQuestion = [&lock, &lockAtQuestion]() {
        lockAtQuestion = QFile::exists(lock);
    };
    endMirror();
    atListQuestion = nullptr;
    expect(questions == askList(listFile) && fileText(listFile) == listClean,
           "a Clear during the mirror asks and cleans the list file when the mirror ends");
    expect(!lockAtQuestion && !QFile::exists(lock), "the mirror saves its end state before Clear asks about the list file");
    expect(urlBox->toPlainText() == "https://www.example.com/" && currentUrl() == "https://www.example.com/"
           && savedUrl() == "https://www.example.com/", "a Clear during the mirror removes the suffix when the mirror ends");
    expect(!QFile::exists(bundle.fileName()), "the bundles go when the mirror ends");
    const QByteArray endJar = "# kept\nheld.net\tFALSE\t/\tFALSE\t0\theld\th\n" + otherCookie + "\n";
    expect(jarText() == endJar && jarText("/hts-cache/cookies.txt") == endJar,
           "the cookies of both Clears go when the mirror ends");

    // A new login accepted after Clear, during the same mirror, stays signed in.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a third mirror");
    expect(suffixAll(openSuffixed), "the third mirror's addresses are saved with their suffix");
    app->global_opt = hts_create_opt();
    app->bundleDir = project;
    BrowserLoginWindow *third = app->newLoginWindow(QUrl("about:blank"));
    expect(profileCookie("tok"), "the third mirror's profile holds a cookie");
    expect(clickClear(third), "Clear login during the third mirror");
    LoginBundle relogin;
    relogin.name = "site";
    relogin.url = "https://example.com/";
    relogin.hosts = "example.com";
    relogin.paste = ".example.com\tTRUE\t/\tFALSE\t0\tsid\tfresh\n";
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    const QByteArray freshBundle = jarText("/site.hts");
    endMirror();
    expect(urlBox->toPlainText() == openSuffixed && currentUrl() == openSuffixed && savedUrl() == openSuffixed,
           "the new login's bundle keeps its suffix");
    app->bundleDir.clear();
    expect(freshBundle.contains("fresh") && jarText("/site.hts") == freshBundle,
           "the new login's bundle stays when the mirror ends");
    expect(!jarText().contains("\tsid\t") && !jarText().contains("\ttok\t"),
           "the unloaded login's old cookie goes, and the cleared cookies go");

    // Once the crawl loaded the new login, its cookie stays whatever its value.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a loaded login");
    app->global_opt = hts_create_opt();
    app->bundleDir = project;
    BrowserLoginWindow *loaded = app->newLoginWindow(QUrl("about:blank"));
    expect(profileCookie("tok"), "the profile holds a cookie before a loaded login");
    expect(clickClear(loaded), "Clear login before a loaded login");
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    LoginProbe::bundlesReloaded(app);
    endMirror();
    app->bundleDir.clear();
    expect(jarText().contains(".example.com\tTRUE\t/\tFALSE\t0\tsid\ts\n") && !jarText().contains("\ttok\t"),
           "the new login's cookie stays, and the cleared ones go");

    // A reload applies every bundle, so a login whose own reload failed counts as loaded after the next one.
    expect(makeBundle() && makeJar() && writeFile(project + "/other.hts", bundleHead + "cookies\n"),
           "two bundles and a cookies.txt are made for a reload of both");
    app->global_opt = hts_create_opt();
    app->bundleDir = project;
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login before two new logins");
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    LoginBundle otherLogin = relogin;
    otherLogin.name = "other";
    otherLogin.url = "https://other.net/";
    otherLogin.hosts = "other.net";
    otherLogin.paste = ".other.net\tTRUE\t/\tFALSE\t0\tsid\tb\n";
    LoginProbe::rewriteRelogin(app, ReloginRequest{"other", "", QUrl("https://other.net/"), ""}, otherLogin);
    LoginProbe::bundlesReloaded(app);
    endMirror();
    app->bundleDir.clear();
    expect(jarText().contains(".example.com\tTRUE\t/\tFALSE\t0\tsid\ts\n"),
           "the login whose reload failed keeps its cookie after the other login loads");
    expect(QFile::remove(project + "/other.hts"), "the other login's bundle stays");

    // A new login that writes the bytes of the cleared bundle still keeps it.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a fourth mirror");
    app->global_opt = hts_create_opt();
    app->bundleDir = project;
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    const QByteArray sameBundle = jarText("/site.hts");
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login during the fourth mirror");
    LoginProbe::rewriteRelogin(app, ReloginRequest{"site", "", QUrl("https://example.com/"), ""}, relogin);
    expect(jarText("/site.hts") == sameBundle, "the new login writes the same bytes");
    endMirror();
    app->bundleDir.clear();
    expect(jarText("/site.hts") == sameBundle, "a new login with the same bytes keeps its bundle");

    // Each Clear adds the bundles it sees.
    expect(makeBundle() && makeJar(), "a bundle and a cookies.txt are made for a fifth mirror");
    app->global_opt = hts_create_opt();
    const QString aside = project + "/site.hts.aside";
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a first Clear login during the fifth mirror");
    expect(QFile::rename(bundle.fileName(), aside), "the bundle is moved aside");
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "a second Clear login during the fifth mirror");
    expect(QFile::rename(aside, bundle.fileName()), "the bundle is moved back");
    endMirror();
    expect(!QFile::exists(bundle.fileName()), "a bundle the first Clear saw goes, though the second did not see it");
    expect(!jarText().contains("\tsid\t"), "the cookies of that bundle go too");
#ifndef Q_OS_WIN
    // The engine refuses to start on a bundle it cannot read. Windows cannot take read access away.
    expect(makeBundle() && bundle.setPermissions(QFileDevice::Permissions()), "a bundle nobody can read is made");
    expect(clickClear(app->newLoginWindow(QUrl("about:blank"))), "Clear login with a bundle nobody can read");
    expect(!bundle.exists(), "Clear deletes a bundle nobody can read");
#endif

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
    endMirror();
    expect(waitFor([]() {
        return boxes.size() >= 2;
    }) && boxes == notSaved, "the end of the mirror reports each cookies.txt it cannot rewrite");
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
