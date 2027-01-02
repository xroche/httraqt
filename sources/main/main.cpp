/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <cstdio>
#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QCoreApplication>
#include <QEvent>
#include <QFileOpenEvent>
#include <QMessageBox>
#include <QObject>
#include <QString>
#include "includes/httraqt.h"
#include "includes/crashreport.h"
#include "includes/crashdialog.h"
#include "includes/engineinfo.h"
#include "includes/projectfiles.h"
#include "includes/readablehelp.h"
#include "includes/smokehook.h"
#include "version.h"
#include "versionlabel.h"


// Opens the project file macOS hands over on a double-click in the Finder.
class FileOpenFilter : public QObject
{
    public:
        explicit FileOpenFilter(HTTraQt *w) : window(w) {}

    protected:
        bool eventFilter(QObject *obj, QEvent *event) override
        {
            if (event->type() == QEvent::FileOpen) {
                window->openProjectPath(static_cast<QFileOpenEvent *>(event)->file());
                return true;
            }

            return QObject::eventFilter(obj, event);
        }

    private:
        HTTraQt *window;
};


int main(int argc, char *argv[])
{
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    // QtWebEngine needs this before the application exists.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
#endif
    QApplication app(argc, argv);
    installReadableHelp();
    const QString smokeProject = qEnvironmentVariable("HTTRAQT_SMOKE_MIRROR");
    // Test hook: quit after this delay, again and again, because a modal dialog's loop eats the first exit().
    QTimer quitTimer;
    const int quitAfterMs = qEnvironmentVariableIntValue("HTTRAQT_QUIT_AFTER_MS");

    if (quitAfterMs > 0 && smokeProject.isEmpty()) {
        QObject::connect(&quitTimer, &QTimer::timeout, &quitTimer, [] {
            const QWidget *modal = QApplication::activeModalWidget();
            // Tests read this line, which qInfo() would send to the debugger on Windows.
            fprintf(stderr, "httraqt: quit hook%s%s\n", modal ? " in " : "", modal ? modal->metaObject()->className() : "");
            fflush(stderr);
            QCoreApplication::exit(0);
        });
        quitTimer.start(quitAfterMs);
    }

    app.setApplicationVersion(QString(HTTQTVERSION_LABEL) + ", HTTrack engine " + engineVersionText(hts_version(), hts_is_available()));
    if (!installCrashHandler()) {
        fputs(qPrintable("httraqt: no crash reports, cannot write to " + crashReportDir() + "\n"), stderr);
    }

    // Test hook: crash now, to check the report.
    crashForTest(qEnvironmentVariable("HTTRAQT_CRASH_TEST"));
    QCommandLineParser parser;
    setupCommandLine(parser);
    // process() would exit on an unknown option.
    parser.parse(app.arguments());

    if (parser.isSet("help") || parser.isSet("help-all") || parser.isSet("version")) {
        parser.process(app);
    }

    // A library built from other headers would corrupt the structs we read.
    if (const char *mismatch = HTS_ABI_CHECK()) {
        if (!smokeProject.isEmpty()) {
            failSmokeMirror(QString::fromUtf8(mismatch));
        }

        QMessageBox::critical(nullptr, PROGRAM_NAME,
                              QString("This build of %1 does not match the installed libhttrack:\n%2")
                              .arg(PROGRAM_NAME, QString::fromUtf8(mismatch)));
        return 1;
    }

    HTTraQt* mainWidget;
    mainWidget = new HTTraQt(nullptr, Qt::Window);
    mainWidget->pickDefaultLoginBackend();
    mainWidget->setLangGUI();
    mainWidget->showProjectTitle();

    mainWidget->show();

    FileOpenFilter fileOpen(mainWidget);
    app.installEventFilter(&fileOpen);
    // Test hook: mirror a project and exit, without the first-run language question.
    if (!smokeProject.isEmpty()) {
        startSmokeMirror(mainWidget, smokeProject);
        return app.exec();
    }

    // The quit hook's exit() would close this question and then the crash dialog at once.
    if (quitAfterMs <= 0) {
        mainWidget->offerLanguage();
    }

    const QString crashReport = takeNewCrashReport(crashReportDir());

    if (!crashReport.isEmpty()) {
        CrashDialog crashDialog(crashReport, [mainWidget](const QUrl &url) {
            mainWidget->openInBrowser(url, QApplication::activeModalWidget());
        }, mainWidget);
        crashDialog.exec();
    }

    // Open the project file or folder passed on the command line.
    // arguments() reads the wide command line on Windows, so non-ANSI paths survive.
    const QString project = projectArgument(app.arguments());

    if (!project.isEmpty()) {
        mainWidget->openProjectPath(project);
    }

    const int code = app.exec();
    // The spec wants every in-memory login profile dropped before the application ends.
    mainWidget->finishLogins();
    return code;
}

