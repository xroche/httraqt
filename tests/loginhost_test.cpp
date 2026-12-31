// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks that the main window's logins go through the browser login table, with a fake in-process backend.
#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include <functional>
#include "httraqt.h"
#include "loginbackend.h"
#include "OptionsTab.h"
#include "check.h"

struct LoginHostProbe {
    static void openRelogin(HTTraQt *app)
    {
        app->reloginWindow = app->openLoginWindow(QUrl("https://example.com/login"), [](const LoginSessionEnd &) {});
    }
    static hts_browser_login_id reloginWindow(HTTraQt *app)
    {
        return app->reloginWindow;
    }
    static void abortRelogin(HTTraQt *app)
    {
        app->abortRelogin();
    }
};

namespace
{
struct Fake {
    int32_t available = 1;
    QMap<hts_browser_login_id, hts_browser_login_request> open;
    QMap<hts_browser_login_id, QByteArray> profiles;
    hts_browser_login_id lastId = 0;
    int32_t failWith = HTS_BL_RESULT_OK;
    QStringList texts;
    QStringList log;
} fake;

int32_t HTS_BL_CALL fakeAvailable(char *version, size_t size)
{
    qstrncpy(version, "fake", size);
    return fake.available;
}

hts_browser_login_id HTS_BL_CALL fakeOpen(const hts_browser_login_request *r, int32_t *result)
{
    if (fake.failWith != HTS_BL_RESULT_OK) {
        *result = fake.failWith;
        return 0;
    }

    fake.texts.clear();

    for (size_t i = 0; i < r->text_count; i++) {
        fake.texts << QString::fromUtf8(r->texts[i] != nullptr ? r->texts[i] : "");
    }

    fake.open.insert(++fake.lastId, *r);
    fake.profiles.insert(fake.lastId, QByteArray(r->profile != nullptr ? r->profile : ""));
    fake.log << QString("open %1").arg(QString::fromUtf8(fake.profiles[fake.lastId]));
    *result = HTS_BL_RESULT_OK;
    return fake.lastId;
}

void endSession(hts_browser_login_id id, int32_t result)
{
    if (!fake.open.contains(id)) {
        return;
    }

    const hts_browser_login_request r = fake.open.take(id);
    hts_browser_login_cookie c = {};
    c.size = sizeof(c);
    c.expires = -1;
    c.name = "sid";
    c.value = "secret";
    c.domain = "www.example.com";
    c.path = "/";
    c.host_only = 1;
    r.on_page(r.ctx, "https://www.example.com");
    r.on_info(r.ctx, "final-url", "https://www.example.com/home");

    if (result != HTS_BL_RESULT_DISCARDED) {
        r.on_cookie(r.ctx, &c);
    }

    r.on_finished(r.ctx, id, result);
}

void HTS_BL_CALL fakeClose(hts_browser_login_id id, int32_t mode)
{
    fake.log << QString("close %1 %2").arg(id).arg(mode);
    QTimer::singleShot(0, qApp, [id]() {
        endSession(id, HTS_BL_RESULT_DISCARDED);
    });
}

int32_t HTS_BL_CALL fakeCookies(const char *, int32_t, hts_browser_login_cookie_fn, void *)
{
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL fakeForget(const char *profile, int32_t mode, uint32_t)
{
    fake.log << QString("forget %1 %2").arg(QString::fromUtf8(profile)).arg(mode);
    return HTS_BL_RESULT_OK;
}

hts_browser_login_api fakeTable = {sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, fakeAvailable, fakeOpen,
                                   nullptr, fakeClose, fakeCookies, fakeForget
                                  };

const hts_browser_login_api *HTS_BL_CALL fakeGet(uint32_t abi)
{
    return abi == HTS_BROWSER_LOGIN_ABI ? &fakeTable : nullptr;
}

template <typename F> bool waitFor(F done, int ms = 5000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }

    return done();
}
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);
    QTemporaryDir work;
    HTTraQt *app = new HTTraQt(nullptr, Qt::Window);
    app->currentWorkDir = work.path();
    app->currentProject = "site";
    const QString project = app->currentProjectDir();
    QDir().mkpath(project);

    // Every message box the login flow shows is answered at once.
    QStringList boxes;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [&boxes]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text();
            box->done(QMessageBox::Yes);
        }
    });
    answer.start(20);

    OptionsTab *tab = app->findChild<OptionsTab *>();
    QPushButton *button = app->findChild<QPushButton *>("loginButton");
    expect(tab != nullptr && button != nullptr, "the URL page has its login button");

    app->pickLoginBackend(QString(), nullptr);
    expect(!button->isVisibleTo(tab) && !app->loginUnavailable().isEmpty(), "without a backend, the button is hidden");

    fake.available = 0;
    app->pickLoginBackend(QString(), &fakeGet);
    expect(button->isVisibleTo(tab) && !button->isEnabled(), "without a browser runtime, the button is disabled");
#ifdef Q_OS_WIN
    const QString noRuntime = app->translate(_LOGIN_NO_WEBVIEW2);
#else
    const QString noRuntime = app->translate(_LOGIN_NO_ENGINE);
#endif
    expect(button->toolTip() == noRuntime, "the button says why it is disabled");
    expect(HTTraQt::loginOpenError(HTS_BL_RESULT_NO_WINDOW) == app->translate(_LOGIN_NO_WINDOW)
           && HTTraQt::loginOpenError(HTS_BL_RESULT_NO_BROWSER) == app->translate(_LOGIN_NOT_STARTED)
           && HTTraQt::loginOpenError(HTS_BL_RESULT_BUSY).contains("(code 16)"), "each failed open has its own sentence");

    fake.available = 1;
    tab->updateLoginButton();
    expect(button->isEnabled() && button->toolTip().startsWith("Open a browser window"),
           "with a runtime, the button is enabled with its own tip");

    tab->textEdit->setPlainText("https://www.example.com/login");
    button->click();
    expect(fake.open.size() == 1, "the URL box login opens a window through the table");
    const hts_browser_login_id first = fake.lastId;
    const hts_browser_login_request r = fake.open.value(first);
    expect(r.parent == reinterpret_cast<void *>(app->winId()) && r.profile_mode == HTS_BL_PROFILE_MEMORY && fake.profiles.value(first) == project.toUtf8(),
           "the window is parented to the main native window, on the project's memory profile");
    expect(fake.texts.size() == 10 && fake.texts.at(HTS_BL_TEXT_TITLE) == "Log in with a browser..."
           && fake.texts.at(HTS_BL_TEXT_HELP) == "Help" && fake.texts.at(HTS_BL_TEXT_DONE) == "Done"
           && fake.texts.at(HTS_BL_TEXT_MESSAGE).isEmpty() && fake.texts.at(HTS_BL_TEXT_OK) == "OK"
           && fake.texts.at(HTS_BL_TEXT_CANCEL) == "Cancel"
           && r.on_help != nullptr, "the window gets the translated texts and Help");
    expect(!button->isEnabled(), "the button waits for the window to end");

    endSession(first, HTS_BL_RESULT_DONE_WINDOW);
    expect(waitFor([&]() {
        return button->isEnabled();
    }), "the button comes back when the window ends");
    expect(!tab->textEdit->toPlainText().contains("#httrack-bundle="), "only Done keeps a login");

    button->click();
    endSession(fake.lastId, HTS_BL_RESULT_DONE_BUTTON);
    expect(waitFor([&]() {
        return tab->textEdit->toPlainText().contains("#httrack-bundle=");
    }), "Done keeps the login and marks its address");

    // Clear wipes only the browser profile, which the backend owns.
    QFile bundle(project + "/old.hts");
    expect(bundle.open(QIODevice::WriteOnly) && bundle.write("# HTTrack bundle 1\n") > 0, "a bundle is made");
    bundle.close();
    expect(loginBundleFiles(project).contains("old.hts"), "the engine would read it as a bundle");
    const int opened = fake.open.size();
    button->click();
    expect(fake.open.size() == opened + 1, "the button opens another window");
    const hts_browser_login_request c = fake.open.value(fake.lastId);
    const hts_browser_login_cookie *none[] = {nullptr};

    expect(c.on_clear != nullptr, "the window can report a Clear");
    c.on_clear(c.ctx, fake.lastId, none, 0);
    QCoreApplication::processEvents();
    expect(QFile::exists(project + "/old.hts"), "Clear keeps the project's bundles");
    endSession(fake.lastId, HTS_BL_RESULT_DONE_WINDOW);

    fake.failWith = HTS_BL_RESULT_NO_WINDOW;
    boxes.clear();
    LoginHostProbe::openRelogin(app);
    fake.failWith = HTS_BL_RESULT_OK;
    expect(LoginHostProbe::reloginWindow(app) == 0 && boxes == QStringList(app->translate(_LOGIN_NO_WINDOW)),
           "a window that cannot open says why");

    fake.log.clear();
    LoginHostProbe::openRelogin(app);
    const hts_browser_login_id relogin = LoginHostProbe::reloginWindow(app);
    LoginHostProbe::abortRelogin(app);
    expect(relogin != 0 && fake.log.contains(QString("close %1 %2").arg(relogin).arg(HTS_BL_CLOSE_DISCARD)),
           "stopping the mirror closes the re-login window through the table");

    waitFor([]() {
        return fake.open.isEmpty();
    });
    fake.log.clear();
    app->forgetProjectLogin(project);
    expect(waitFor([&]() {
        return fake.log.contains(QString("forget %1 %2").arg(project).arg(HTS_BL_PROFILE_MEMORY));
    }), "forgetting a project drops its memory profile");

    button->click();
    fake.log.clear();
    app->finishLogins();
    expect(fake.log.contains(QString("forget %1 %2").arg(project).arg(HTS_BL_PROFILE_MEMORY)) && fake.open.isEmpty(),
           "the exit closes the windows and drops every profile used");

    delete app;
    return exitCode();
}
