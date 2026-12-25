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
#include <QtGui>
#include <QFileDialog>

#include "includes/httraqt.h"
#include "includes/OptionsTab.h"
#include "../options/includes/OptionsDialog.h"
#include "includes/InsertUrlDialog.h"
#include "includes/loginbundle.h"
#include "includes/resourcedirs.h"
#include "includes/droppedurls.h"
#include "includes/urllogin.h"

#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include "includes/browserlogin.h"
#endif

class InsertUrlDialog;

int OptionsTab::hl01[] = { _MOD00, _MOD01, _MOD02, _MOD03, _MOD04, _MOD05, _MOD06};

OptionsTab::OptionsTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), loginButton(nullptr)
{
    setupUi(this);

    this->parent = static_cast<HTTraQt*>(parent);

    comb01 = LISTDEF_10;

    QString tlist = translate(comb01);
    QStringList lCombo = tlist.split("\n");
    comboAction->insertItems(0, lCombo);

    comboAction->setCurrentIndex(0);
    label03_2->setText(translate(hl01[0]));

    connect(label01, SIGNAL(clicked()), this, SLOT(onSetOptions()));
    connect(label04, SIGNAL(clicked()), this, SLOT(onAddURL()));
    connect(label05_2, SIGNAL(clicked()), this, SLOT(onCaptureUrl()));
    connect(label12, SIGNAL(clicked()), this, SLOT(onURLList()));
    connect(comboAction, SIGNAL(currentIndexChanged(int)), this, SLOT(showHelp()));
    connect(textEdit, SIGNAL(textChanged ()), this, SLOT(removeSpaceLines()));

    const std::function<void(const QStringList &)> addUrls = [this](const QStringList & urls) {
        QString st = textEdit->toPlainText();

        if (!st.isEmpty() && !st.endsWith('\n')) {
            st += '\n';
        }

        textEdit->setPlainText(st + urls.join('\n') + '\n');
    };
    // QTextEdit already takes dropped text.
    textEdit->viewport()->installEventFilter(new UrlDropFilter(textEdit, UrlDropFilter::FilesAndLinks, addUrls));
    // As in WinHTTrack, a drop anywhere else on the page adds the URLs too.
    installEventFilter(new UrlDropFilter(this, UrlDropFilter::FilesLinksAndText, addUrls));
    setAcceptDrops(true);

#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    loginButton = new QPushButton(this);
    loginButton->setMinimumSize(150, 25);
    gridLayout->addWidget(loginButton, 2, 2);
    connect(loginButton, &QPushButton::clicked, this, [this]() {
        browserLogin();
    });
#endif
}


void OptionsTab::resizeEvent(QResizeEvent *event)
{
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


void OptionsTab::removeSpaceLines()
{
    QStringList sl;
    bool found = false;
    QString t = textEdit->toPlainText();
    sl = t.split("\n");
    t = "";

    foreach(QString entry, sl) {
        if (entry.length() == 0) {
            found = true;
        }
    }

    if (found == false) {
        return;
    }

    disconnect(textEdit, SIGNAL(textChanged ()), this, SLOT(removeSpaceLines()));

    foreach(QString entry, sl) {
        if (entry.length() > 0) {
            t = t + entry + "\n";
        }
    }

    textEdit->setPlainText(t);

    connect(textEdit, SIGNAL(textChanged ()), this, SLOT(removeSpaceLines()));
}


void OptionsTab::onCaptureUrl()
{
    QClipboard *clipboard = QApplication::clipboard();
    QString originalText = clipboard->text();

    originalText = getAndTestUrlString(originalText);

    if (originalText.length() > 0) {
        originalText += "\n";

        QString st = textEdit->toPlainText();
        st = st + originalText;

        textEdit->setPlainText(st);
    } else {
        MessageBox::exec(this, translate(_ERR), translate(_WRONGURLS), QMessageBox::Warning);
    }
}


void OptionsTab::updateLastAction()
{
    const int pos = comboAction->currentIndex();

    // Only "Download" or a continue action becomes Update/Continue, as in WinHTTrack.
    if (pos != 0 && !isContinueAction(pos)) {
        return;
    }

    QString dirName = parent->currentWorkDir + "/" + parent->currentProject;

    if (QFile::exists(dirName + "/hts-cache/new.zip") ||
            (QFile::exists(dirName + "/hts-cache/new.dat") && QFile::exists(dirName + "/hts-cache/new.ndx"))) {
        if (!QFile::exists(dirName + "/hts-cache/interrupted.lock") && !QFile::exists(dirName + "/hts-in_progress.lock")) {
            comboAction->setCurrentIndex(LAST_ACTION);
        } else {
            comboAction->setCurrentIndex(LAST_ACTION - 1);
        }
    }
}


QString OptionsTab::getAndTestUrlString(const QString st)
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
    QString tlist = translate(comb01);
    QStringList lCombo = tlist.split("\n");
    comboAction->clear();
    comboAction->insertItems(0, lCombo);
    comboAction->setCurrentIndex(qMax(action, 0)); // a language change keeps the action

    label05_2->setText(translate(_GETCLIPBOARD));
    label->setText(translate(_CAPTURL));

    label01->setText(translate(_SET_OPT));
    label02->setText(translate(_ACTION));
    label03->setText(translate(_WEB_ADDR));
    label04->setText(translate(_ADD_URL));
    label05->setText(translate(_URLLIST));
    label06->setText(translate(_PREFS_OPT));
    label12->setToolTip(translate(_URL_FILE_TIP));
    label01->setToolTip(translate(_SET_OPT_TIP));
    comboAction->setToolTip(translate(_ACTION_TIP));
    label04->setToolTip(translate(_ADD_URL_TIP));
    textEdit->setToolTip(translate(_WEB_ADDR_TIP));

    if (loginButton) {
        loginButton->setText(translate(_LOGIN_BROWSER));
        loginButton->setToolTip(translate(_LOGIN_BROWSER_TIP));
    }

    showHelp();
}


void OptionsTab::onAddURL()
{
    InsertUrlDialog* dUrl = new InsertUrlDialog(parent);

    //     dUrl->setFont(parent->systemFont);
    if (dUrl->exec() == QDialog::Rejected || dUrl->m_urladr.trimmed().isEmpty()) {
        return;
    }

    QString urlString = getAndTestUrlString(urlWithLogin(dUrl->m_urllogin, dUrl->m_urlpass, dUrl->m_urladr));

    if (urlString.length() > 0) {
        urlString += "\n";

        QString st = textEdit->toPlainText()/*->text()*/;
        st = st + urlString;

        textEdit->setPlainText(st);
    } else {
        MessageBox::exec(this, translate(_ERR), translate(_WRONGURLS), QMessageBox::Warning);
    }

    delete dUrl;
}


#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
void OptionsTab::browserLogin()
{
    int begin = 0;
    int end = 0;
    QUrl start(loginPickAddress(textEdit->toPlainText(), textEdit->textCursor().selectionStart(), &begin, &end));

    if (!isWebUrl(start)) {
        MessageBox::exec(this, translate(_ERR), translate(_LOGIN_NO_ADDRESS), QMessageBox::Warning);
        return;
    }

    // An address kept by an earlier login carries the bundle suffix as its fragment.
    start.setFragment(QString());

    BrowserLoginWindow *win = new BrowserLoginWindow(start, translate(_LOGIN_BROWSER), translate(_LOGIN_DONE),
            translate(_LOGIN_TLS_ERROR), translate(_LOGIN_BROWSER_DIED), translate(_HELP),
            helpUrl(parent->helpDirs, helpLoginPage), parent);
    win->setAttribute(Qt::WA_DeleteOnClose);
    loginButton->setEnabled(false);

    connect(win, &QDialog::finished, this, [this, win, start, begin, end](int result) {
        loginButton->setEnabled(true);

        // Closing the window cancels, and only the Done button accepts.
        if (result != QDialog::Accepted) {
            return;
        }

        LoginBundle b = win->login(loginSafeUrl(pickLanded(win->landedUrl(), start)));

        hts_init();
        const LoginBundleResult r = loginBundleCheck(b);

        if (!r.ok) {
            MessageBox::exec(this, translate(_ERR), translate(_LOGIN_REFUSED) + " " + r.error, QMessageBox::Warning);
            return;
        }

        b.name = r.name;
        parent->holdLogin(b);

        QTextCursor c(textEdit->document());
        c.setPosition(begin);
        c.setPosition(end, QTextCursor::KeepAnchor);
        c.insertText(r.url);

        for (const LoginNotice &n : loginNotices(start, b.url, win->cookies(), r, &cTranslator::translate)) {
            MessageBox::exec(this, translate(n.warning ? _WARNING : _INFO), n.text,
                             n.warning ? QMessageBox::Warning : QMessageBox::Information);
        }
    });

    win->open();
}
#endif


void OptionsTab::showHelp()
{
    int pos = comboAction->currentIndex();

    if (pos < 0 || pos >= (int)std::size(hl01)) { // the combo is being refilled
        return;
    }

    int origHelpID = hl01[pos];
    QString translated = (translate(origHelpID));
    label03_2->setText(translated);
}


void OptionsTab::onURLList()
{
    QString str = translate(_URLLIST);
    //     QFileDialog fd;
    //     fd = new QFileDialog(this, translate(_OPENFILE), parent->currentWorkDir, str);
    //     fd->setFont(parent->systemFont);
    //     fd->exec();
    QString name = QFileDialog::getOpenFileName(this, translate(_OPENFILE), parent->currentWorkDir, str);

    // The engine reads the file itself (-%L), so its addresses stay out of the box.
    if (!name.isEmpty()) {
        label1286->setText(name);
    }
}


void OptionsTab::onSetOptions()
{
    OptionsDialog *oDia = new OptionsDialog(parent);
    //     oDia->setFont(parent->systemFont);
    oDia->exec();

    delete oDia;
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

    // An empty box only takes the focus, as in WinHTTrack.
    if (!found && listOfUrls.trimmed().isEmpty()) {
        textEdit->setFocus();
        return false;
    }

    urls = listOfUrls.split("\n");

    for (QStringList::Iterator i = urls.begin(); i != urls.end(); i++) {
        QString result;
        result = getAndTestUrlString(*i);

        if (result.length() > 0) {
            found = true;
            break;
        }
    }

    if (found == true) {
        parent->SetProfile("CurrentUrl", listOfUrls);
    } else {
        MessageBox::exec(this, translate(_ERR), translate(_WRONGURLS), QMessageBox::Warning);
    }

    const QString urlFile = urlListFile();

    if (urlFile.length() > 0) {
        parent->SetProfile("CurrentURLList", urlFile);
    }

    int action;
    action = comboAction->currentIndex();

    parent->SetProfile("CurrentAction", action);
    return (found);
}



