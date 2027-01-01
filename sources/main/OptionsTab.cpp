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

#include <iterator>
#include <QFileDialog>
#include <QVBoxLayout>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTextCursor>
#include <QUrl>

#include "includes/httraqt.h"
#include "includes/OptionsTab.h"
#include "../options/includes/OptionsDialog.h"
#include "includes/InsertUrlDialog.h"
#include "includes/loginbackend.h"
#include "includes/loginbundle.h"
#include "includes/projectfiles.h"
#include "includes/resourcedirs.h"
#include "includes/scanrules.h"
#include "includes/droppedurls.h"
#include "includes/heading.h"
#include "includes/urllogin.h"


class InsertUrlDialog;

// _MOD05 is "Update Mode" and _MOD06 "Resume Mode", so Continue (5) takes _MOD06.
int OptionsTab::hl01[] = { _MOD00, _MOD01, _MOD02, _MOD03, _MOD04, _MOD06, _MOD05};

OptionsTab::OptionsTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), loginButton(nullptr)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);

    comb01 = LISTDEF_10;

    comboAction->insertItems(0, translatedList(comb01));

    comboAction->setCurrentIndex(0);
    modeHelpLayout->setSpacing(fontMetrics().lineSpacing()); // the blank line between title and text
    showHelp();

    connect(label01, &QPushButton::clicked, this, &OptionsTab::onSetOptions);
    connect(label04, &QPushButton::clicked, this, &OptionsTab::onAddURL);
    connect(label05_2, &QPushButton::clicked, this, &OptionsTab::onGetClipboard);
    connect(label12, &QToolButton::clicked, this, &OptionsTab::onURLList);
    connect(comboAction, &QComboBox::currentIndexChanged, this, &OptionsTab::showHelp);

    const std::function<void(const QStringList &)> addUrls = [this](const QStringList & urls) {
        appendUrls(urls);
    };
    // A drop goes to the end of the box, so it cannot split a word.
    textEdit->viewport()->installEventFilter(new UrlDropFilter(textEdit, UrlDropFilter::BlockOtherDrags, addUrls));
    // As in WinHTTrack, a drop anywhere else on the page adds the URLs too.
    installEventFilter(new UrlDropFilter(this, UrlDropFilter::PassOtherDrags, addUrls));
    setAcceptDrops(true);

    loginButton = new QPushButton(this);
    loginButton->setObjectName("loginButton");
    loginButton->setMinimumSize(150, 25);
    // As in WinHTTrack, the button sits under the URL box, on its right.
    QVBoxLayout *urlColumn = new QVBoxLayout;
    gridLayout_2->removeWidget(textEdit);
    urlColumn->addWidget(textEdit);
    labelUrlError = new QLabel(this);
    labelUrlError->setObjectName("labelUrlError");
    labelUrlError->setWordWrap(true);
    labelUrlError->hide();
    urlColumn->addWidget(labelUrlError);
    urlColumn->addWidget(loginButton, 0, Qt::AlignRight);
    gridLayout_2->addLayout(urlColumn, 3, 0);
    connect(loginButton, &QPushButton::clicked, this, [this]() {
        browserLogin();
    });
    updateLoginButton();
    connect(textEdit, &QTextEdit::textChanged, this, &OptionsTab::hideUrlError);
    connect(label1286, &QLineEdit::textChanged, this, &OptionsTab::hideUrlError);
    label1286->installEventFilter(new NetworkDropBlocker(label1286));

    // WinHTTrack's Tab order. Tab must leave the URL box, not type in it.
    textEdit->setTabChangesFocus(true);
    const QList<QWidget *> order = {textEdit, comboAction, label04, label05_2, loginButton, label1286, label12, label01};

    for (int i = 1; i < order.size(); i++) {
        setTabOrder(order[i - 1], order[i]);
    }
}


void OptionsTab::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::FontChange) {
        fitUrlBoxMinimum();
    }

    QWidget::changeEvent(event);
}


void OptionsTab::fitUrlBoxMinimum()
{
    const int margins = 2 * (textEdit->frameWidth() + qCeil(textEdit->document()->documentMargin()));
    const int oneLine = textEdit->fontMetrics().lineSpacing() + margins;
    textEdit->setMinimumHeight(oneLine);
    // The box's own size hint is ignored, so the row carries its minimum into the page's hint.
    gridLayout_2->setRowMinimumHeight(3, oneLine);
}


void OptionsTab::appendUrls(const QStringList &urls)
{
    QString st = textEdit->toPlainText();

    if (!st.isEmpty() && !st.endsWith('\n')) {
        st += '\n';
    }

    textEdit->setPlainText(st + urls.join('\n') + '\n');
}


void OptionsTab::onGetClipboard()
{
    QClipboard *clipboard = QApplication::clipboard();
    QString originalText = clipboard->text();

    originalText = getAndTestUrlString(originalText);

    if (originalText.length() > 0) {
        appendUrls({originalText});
    } else {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_CLIPBOARD_NO_URL), QMessageBox::Warning);
    }
}


void OptionsTab::updateLastAction()
{
    const int pos = comboAction->currentIndex();

    // Only "Download" or a continue action becomes Update/Continue, as in WinHTTrack.
    if (pos != 0 && !isContinueAction(pos)) {
        return;
    }

    QString dirName = mainWindow->currentProjectDir();

    if (hasMirrorCache(dirName)) {
        if (!QFile::exists(dirName + "/hts-cache/interrupted.lock") && !QFile::exists(dirName + "/hts-in_progress.lock")) {
            comboAction->setCurrentIndex(LAST_ACTION);
        } else {
            comboAction->setCurrentIndex(LAST_ACTION - 1);
        }
    }
}


QString OptionsTab::getAndTestUrlString(const QString &st)
{
    // The engine reads a bare host:port as http, which QUrl alone refuses.
    if (!st.isEmpty() && (QUrl(st).isValid() || QUrl("http://" + st).isValid())) {
        return st;
    }

    return "";
}


void OptionsTab::translateTab()
{
    fitUrlBoxMinimum();

    const int action = comboAction->currentIndex();
    comboAction->clear();
    comboAction->insertItems(0, translatedList(comb01));
    comboAction->setCurrentIndex(qMax(action, 0)); // a language change keeps the action

    label05_2->setText(translate(_GETCLIPBOARD));

    label01->setText(translate(_SET_OPT));
    label02->setText(translate(_ACTION));
    label03->setText(translate(_WEB_ADDR));
    label04->setText(translate(_ADD_URL));
    label05->setText(translate(_URLLIST_LABEL) + ":");
    label06->setText(translate(_PREFS_OPT));
    label12->setToolTip(translate(_URL_FILE_TIP));
    label12->setAccessibleName(translate(_URL_FILE_TIP));
    label01->setToolTip(translate(_SET_OPT_TIP));
    comboAction->setToolTip(translate(_ACTION_TIP));
    label04->setToolTip(translate(_ADD_URL_TIP));
    textEdit->setToolTip(translate(_WEB_ADDR_TIP));

    if (loginButton) {
        loginButton->setText(translate(_LOGIN_BROWSER));
        updateLoginButton();
    }

    labelUrlError->setText(translate(_URL_EMPTY));

    if (!labelUrlError->isHidden()) {
        textEdit->setAccessibleDescription(labelUrlError->text());
    }

    showHelp();
}


void OptionsTab::onAddURL()
{
    InsertUrlDialog dUrl(mainWindow);
    mainWindow->addHelpKey(&dUrl, guideUrl(mainWindow->helpDirs, wizardHelpTopic(HTTraQt::OptionsPage)));

    if (dUrl.exec() == QDialog::Accepted && !dUrl.m_url.isEmpty()) {
        appendUrls({dUrl.m_url});
    }
}


void OptionsTab::updateLoginButton()
{
    const QString why = mainWindow->loginUnavailable();
    loginButton->setVisible(mainWindow->hasLoginBackend());
    loginButton->setEnabled(why.isEmpty() && !loginOpen);
    loginButton->setToolTip(why.isEmpty() ? translate(_LOGIN_BROWSER_TIP) : why);
}


void OptionsTab::browserLogin()
{
    int begin = 0;
    int end = 0;
    QUrl start(loginPickAddress(textEdit->toPlainText(), textEdit->textCursor().selectionStart(), &begin, &end));

    if (!isWebUrl(start)) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LOGIN_NO_ADDRESS), QMessageBox::Warning);
        return;
    }

    // An address kept by an earlier login carries the bundle suffix as its fragment.
    start.setFragment(QString());
    int unused = 0;
    const int rank = loginFindAddress(textEdit->toPlainText().left(begin), start, -1, &unused, &unused);

    const hts_browser_login_id id = mainWindow->openLoginWindow(start, [this, start, rank](const LoginSessionEnd & session) {
        loginOpen = false;
        updateLoginButton();

        // Closing the window cancels, and only the Done button accepts.
        if (!session.done()) {
            return;
        }

        LoginBundle b = session.bundle(loginLandedUrl(session.finalUrl));

        hts_init();
        const LoginBundleResult r = loginBundleCheck(b);

        if (!r.ok) {
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LOGIN_REFUSED) + " " + r.error, QMessageBox::Warning);
            return;
        }

        // A login with no cookie still carries the address and the browser identity.
        b.name = r.name;
        mainWindow->holdLogin(b);

        int from = 0;
        int to = 0;

        if (loginFindAddress(textEdit->toPlainText(), start, rank, &from, &to) > rank) {
            QTextCursor c(textEdit->document());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            c.insertText(r.url);
        } else {
            appendUrls({r.url});
        }

        for (const LoginNotice &n : loginNotices(start, b.url, r, &cTranslator::translate)) {
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), n.text,
                             n.warning ? QMessageBox::Warning : QMessageBox::Information);
        }
    });

    if (id != 0) {
        loginOpen = true;
        updateLoginButton();
    }
}


void OptionsTab::showHelp()
{
    int pos = comboAction->currentIndex();

    if (pos < 0 || pos >= static_cast<int>(std::size(hl01))) { // the combo is being refilled
        return;
    }

    setTitledText(modeTitle, label03_2, translate(hl01[pos]));
}


void OptionsTab::onURLList()
{
    QString str = translate(_URLLIST);
    QString name = QFileDialog::getOpenFileName(this, translate(_OPENFILE), mainWindow->currentWorkDir, str);

    // The engine reads the file itself (-%L), so its addresses stay out of the box.
    if (!name.isEmpty()) {
        label1286->setText(name);
    }
}


void OptionsTab::onSetOptions()
{
    OptionsDialog oDia(mainWindow);
    oDia.exec();
}


void OptionsTab::hideUrlError()
{
    labelUrlError->hide();
    textEdit->setAccessibleDescription(QString());
}


QString OptionsTab::urlListFile() const
{
    return label1286->text().trimmed();
}


bool OptionsTab::testIt()
{
    QString listOfUrls;
    QStringList urls;
    // A URL list file alone is enough to start.
    bool found = !urlListFile().isEmpty();

    listOfUrls = textEdit->toPlainText();

    if (!found && listOfUrls.trimmed().isEmpty()) {
        labelUrlError->show();
        textEdit->setAccessibleDescription(labelUrlError->text());
        textEdit->setFocus();
        return false;
    }

    urls = listOfUrls.split("\n");
    // Blank lines go when the page is left, never while the user types.
    QStringList kept = urls;
    kept.removeAll(QString());

    if (kept.size() != urls.size()) {
        listOfUrls = kept.join("\n") + "\n";
        textEdit->setPlainText(listOfUrls);
    }

    const QString refused = refusedAddress(listOfUrls);

    if (!refused.isNull()) {
        // The address is selected, so the user can fix it or delete it.
        QTextCursor c(textEdit->document());
        c.setPosition(listOfUrls.indexOf(refused));
        c.setPosition(c.position() + refused.size(), QTextCursor::KeepAnchor);
        textEdit->setTextCursor(c);
        textEdit->setFocus();
        MessageBox::execWords(this, QStringLiteral(PROGRAM_NAME), translate(_ADDRESS_REFUSED), refused);
        return false;
    }

    for (QStringList::Iterator i = urls.begin(); i != urls.end(); i++) {
        QString result;
        result = getAndTestUrlString(*i);

        if (result.length() > 0) {
            found = true;
            break;
        }
    }

    if (found == true) {
        mainWindow->SetProfile("CurrentUrl", listOfUrls);
    } else {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_NO_URLS), QMessageBox::Warning);
    }

    const QString urlFile = urlListFile();

    if (urlFile.length() > 0) {
        mainWindow->SetProfile("CurrentURLList", urlFile);
    }

    int action;
    action = comboAction->currentIndex();

    mainWindow->SetProfile("CurrentAction", action);
    return (found);
}



