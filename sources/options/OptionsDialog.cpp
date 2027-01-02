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

#include <algorithm>
#include <initializer_list>
#include <QAbstractButton>
#include <QApplication>
#include <QSettings>
#include <QRadioButton>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QLocale>
#include <climits>
#include <QDialogButtonBox>
#include <QDialog>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListWidget>
#include <QMap>
#include <QMargins>
#include <QMessageBox>
#include <QMetaType>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSize>
#include <QStringList>
#include <QTextEdit>
#include <QToolButton>
#include <QTimer>
#include "includes/textlines.h"


#include "../main/includes/httraqt.h"
#include "../main/includes/resourcedirs.h"
#include "../main/includes/usersettings.h"
#include "includes/OptionsDialog.h"
#include "includes/limitfield.h"
#include "../main/includes/fitscreen.h"
#include "../main/includes/liveedit.h"
#include "../main/includes/mnemonic.h"
#include "../main/includes/announce.h"


// Returns the text of @p box as the profile saves it, keeping its lines with CRLF as WinHTTrack does.
static QString savedText(const QTextEdit *box)
{
    QStringList lines;

    for (const QString &line : box->toPlainText().split('\n')) {
        if (!line.simplified().isEmpty()) {
            lines << line.simplified();
        }
    }

    const QString kept = lines.join("\r\n");
    // A line break takes more room in the profile than a space, so a list too long with breaks goes on one line.
    return scanRulesOf(kept) ? kept : lines.join(' ');
}


// Returns @p text ending with a colon, as a label before a field shows it. A text with a colon already is kept.
static QString fieldLabel(QString text)
{
    text = text.trimmed();

    if (text.contains(':') || text.contains(QChar(0xFF1A))) {
        return text;
    }

    static const QString endPunct = QStringLiteral(".!\u2026\u3002\uFF01");

    while (!text.isEmpty() && (endPunct.contains(text.back()) || text.back().isSpace())) {
        text.chop(1);
    }

    return text + ':';
}


// The page list. It raises @p keyed while its own key handling runs, so a page switch can tell arrow keys from clicks.
class PageList : public QListWidget
{
    public:
        PageList(bool &keyedFlag, QWidget *parent) : QListWidget(parent), keyed(keyedFlag) {}

        // Fits the longest name and every row.
        QSize sizeHint() const override
        {
            int height = 2 * frameWidth();

            for (int i = 0; i < count(); i++) {
                height += sizeHintForRow(i);
            }

            return QSize(sizeHintForColumn(0) + 2 * frameWidth(), height);
        }

        // On a narrow screen, shorten the names rather than scroll.
        QSize minimumSizeHint() const override
        {
            return QSize(4 * fontMetrics().averageCharWidth() + 2 * frameWidth(), sizeHint().height());
        }

    protected:
        void keyPressEvent(QKeyEvent *e) override
        {
            const QScopedValueRollback<bool> rollback(keyed, true);
            QListWidget::keyPressEvent(e);
        }

    private:
        bool &keyed;
};

int OptionsDialog::headers[OPTION_SITES] = {_PROXY, _SCANRULEZ, _LIMITS, _FLOWCONTROL, _LINKS, _BUILD, _SPIDER,
                                            _MIMETYPES, _BROWSERID, _LOGINDEX, _EXPERTS
                                           };

OptionsDialog::OptionsDialog(QWidget* parent, Qt::WindowFlags fl)
    : QDialog(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);
    pagesScroll = wrapInScrollArea(widgetOptions);
    pagesScroll->setFocusPolicy(Qt::NoFocus); // Tab skips the scroll area

    _tabTextInfos.clear();

    pageList = new PageList(pageListKey, this);
    pageList->setObjectName("pageList");
    pageList->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Expanding);
    pageList->setAccessibleName(translate(_PROJECT_OPTIONS));

    for (int i = 0; i < OPTION_SITES; i++) {
        pageList->addItem(translate(headers[i]));
    }

    pageList->setCurrentRow(0);
    gridLayout->addWidget(pageList, 0, 0, 2, 1);
    connect(pageList, &QListWidget::currentRowChanged, this, &OptionsDialog::switchPages);

    labelLocked->setText(translate(_OPTIONS_LOCKED));

    buttonOk = buttonBox->button(QDialogButtonBox::Ok);
    buttonCancel = buttonBox->button(QDialogButtonBox::Cancel);
    // A button box would put Help first on Linux and macOS.
    buttonHelp = new QPushButton(this);
    gridLayout->removeWidget(buttonBox);
    QHBoxLayout *buttonRow = new QHBoxLayout;
    buttonRow->addWidget(buttonBox, 1);
    buttonRow->addWidget(buttonHelp);
    gridLayout->addLayout(buttonRow, 2, 0, 1, 2);
    pushDefault = buttonBox->addButton(translate(_SAVEDEF), QDialogButtonBox::ResetRole);

    for (QPushButton *b : {buttonOk, buttonCancel, buttonHelp, pushDefault}) {
        b->setAutoDefault(false);
    }

    buttonOk->setObjectName("buttonOk");
    buttonCancel->setObjectName("buttonCancel");
    buttonHelp->setObjectName("buttonHelp");
    pushDefault->setObjectName("pushDefault");

    pBuild = new optionsBuild(this);
    pBrowser = new optionsBrowser(this);
    pFlow = new optionsFlow(this);
    pLimits = new optionsLimits(this);
    pLinks = new optionsLinks(this);
    pProxy = new optionsProxy(this);
    pRulez = new optionsRulez(this);
    pExperts = new optionsExperts(this);
    pLog = new optionsLog(this);
    pSpider = new optionsSpider(this);
    pMime = new optionsMime(this);

    initOptionsDialog();

    QSettings s = userSettings();
    resize(s.value("sizeSettings", QSize(700, 550)).toSize());

    // With no saved place, Qt centres the dialog on the main window.
    if (s.contains("posSettings")) {
        move(s.value("posSettings").toPoint());
    }

    connect(buttonOk, &QPushButton::clicked, this, &OptionsDialog::onOk);
    connect(buttonCancel, &QPushButton::clicked, this, &OptionsDialog::reject);
    connect(pushDefault, &QPushButton::clicked, this, &OptionsDialog::onSaveDefOptions);
    pushDefault->setToolTip(translate(_SAVE_DEFAULTS_TIP));
    buttonOk->setText(translate(_OK));
    buttonCancel->setText(translate(_CANCEL));
    buttonHelp->setText(translate(_HELP));
    setWindowTitle(translate(_PROJECT_OPTIONS));
    connect(buttonHelp, &QPushButton::clicked, this, &OptionsDialog::onHelp);
    QAction *help = new QAction(this);
    help->setShortcut(QKeySequence(Qt::Key_F1));
    connect(help, &QAction::triggered, this, &OptionsDialog::onHelp);
    addAction(help);

    // As in a Windows property sheet, Ctrl+Tab and Ctrl+PgDn go to the next or previous page, wrapping at the ends.
    for (const int step : {1, -1}) {
        QAction *page = new QAction(this);
        page->setShortcuts(step > 0 ? QList<QKeySequence> {Qt::CTRL | Qt::Key_Tab, Qt::CTRL | Qt::Key_PageDown}
                           : QList<QKeySequence> {Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab, Qt::CTRL | Qt::Key_PageUp});
        connect(page, &QAction::triggered, this, [this, step] {
            pageList->setCurrentRow((pageList->currentRow() + step + OPTION_SITES) % OPTION_SITES);
        });
        addAction(page);
    }

    pages = {pProxy, pRulez, pLimits, pFlow, pLinks, pBuild, pSpider, pMime, pBrowser, pLog, pExperts};

    for (QWidget *page : pages) {
        pageStack->addWidget(page);
        // A fixed minimum would hide from the layout what the page's text needs.
        page->setMinimumSize(0, 0);
        page->adjustSize();
    }

    // Tab goes from a page to the buttons as shown, then the page list. On Qt 6.4 the button box sends Tab to its first button only.
    QList<QAbstractButton *> buttons = buttonBox->buttons();
    std::sort(buttons.begin(), buttons.end(), [this](QAbstractButton * a, QAbstractButton * b) {
        return buttonBox->layout()->indexOf(a) < buttonBox->layout()->indexOf(b);
    });
    QList<QWidget *> order(buttons.cbegin(), buttons.cend());
    order << buttonHelp << pageList;

    for (int i = 1; i < order.size(); i++) {
        setTabOrder(order[i - 1], order[i]);
    }

    update();

    pBuild->watchCleanUrlsConflicts();
    setToGUI();

    for (OptionsPage *page : std::initializer_list<OptionsPage *> {pFlow, pSpider, pLog}) {
        page->alignGroupColumns();
    }

    rulesAtOpen = savedText(pRulez->findChild<QTextEdit *>("scanList"));

    if (this->mainWindow->engine.opt() != nullptr) {
        pRulez->findChild<QLabel *>("labelExt")->setText(translate(_LIVE_RULES));
        greyNonLivePages();
        // The line keeps its room on the pages without it, so the pages do not move.
        QSizePolicy keep = labelLocked->sizePolicy();
        keep.setRetainSizeWhenHidden(true);
        labelLocked->setSizePolicy(keep);
    }

    // The buttons show with every page, so their letters are set once and the pages keep off them.
    giveMnemonics({buttonOk, buttonCancel, buttonHelp, pushDefault});
    const QStringList taken = {buttonOk->text(), buttonCancel->text(), buttonHelp->text(), pushDefault->text()};

    for (QWidget *page : pages) {
        giveMnemonics({page}, taken);
    }

    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        showHelp(now);
    });

    emit switchPages(0);
}


// Is @p w inside @p top? Unlike isAncestorOf(), this follows a combo box into its popup.
static bool inside(const QWidget *w, const QWidget *top)
{
    for (; w != nullptr; w = w->parentWidget()) {
        if (w == top) {
            return true;
        }
    }

    return false;
}


void OptionsDialog::showHelp(QWidget *focused)
{
    // A combo box list is a popup window of the dialog, but a file dialog or message box is not.
    if (!inside(focused, this) || (focused->window() != this && focused->window()->windowType() != Qt::Popup)) {
        return;
    }

    QString tip;

    // An open combo box list shows the combo box's help.
    for (QWidget *w = focused; w != this && tip.isEmpty(); w = w->parentWidget()) {
        tip = w->toolTip();
    }

    helpLine->setText(tip);
}


void OptionsDialog::greyNonLivePages()
{
    const QStringList liveKeys = this->mainWindow->liveOptionKeys();
    // The live rules path sends the Scan Rules box, which every input of its page edits.
    QList<QWidget *> live = {pRulez};

    for (const trWidgets &t : std::as_const(_tabTextInfos)) {
        if (liveKeys.contains(t.idString)) {
            live << t.wg;
        }
    }

    for (QWidget *page : pages) {
        for (QWidget *w : page->findChildren<QWidget *>()) {
            const bool keep = std::any_of(live.cbegin(), live.cend(), [w](QWidget * l) {
                return inside(w, l) || inside(l, w);
            });

            if (!keep) {
                w->setEnabled(false);
                lockedPages.insert(page);
            }
        }
    }
}


void OptionsDialog::fitPages()
{
    fitScrollArea(pagesScroll);

    if (openSizeSet) {
        return;
    }

    // Open as wide as the widest page and as tall as the tallest, so the size stays the same from page to page.
    openSizeSet = true;
    QTimer::singleShot(0, this, [this]() {
        if (!isVisible()) {
            return;
        }

        const QMargins m = widgetOptions->layout()->contentsMargins();
        int widest = 0;

        for (QWidget *page : pages) {
            // A hidden page's layouts, nested ones too, keep their sizes from before a font or text change.
            for (QLayout *layout : page->findChildren<QLayout *>()) {
                layout->activate();
            }

            widest = qMax(widest, page->minimumSizeHint().width());
        }

        const int width = qMax(widest, widgetOptions->width() - m.left() - m.right());
        int tallest = 0;
        // The help line keeps room for the longest help, so the page never moves.
        int helpHeight = 2 * helpLine->fontMetrics().lineSpacing();

        for (QWidget *page : pages) {
            const QRect room(0, 0, width + m.right() - page->layout()->contentsMargins().left(), QWIDGETSIZE_MAX);

            for (QWidget *w : page->findChildren<QWidget *>()) {
                helpHeight = qMax(helpHeight, helpLine->fontMetrics().boundingRect(room, Qt::TextWordWrap, w->toolTip()).height());
            }
        }

        helpLine->setMinimumHeight(helpHeight);

        for (QWidget *page : pages) {
            tallest = qMax(tallest, page->hasHeightForWidth() ? page->heightForWidth(width) : page->minimumSizeHint().height());
        }

        widgetOptions->setMinimumSize(widest + m.left() + m.right(), tallest + m.top() + m.bottom());
        fitScrollArea(pagesScroll);
        widgetOptions->setMinimumSize(0, 0);
    });
}


OptionsDialog::~OptionsDialog()
{
    QSettings s = userSettings();
    s.setValue("posSettings", pos());
    s.setValue("sizeSettings", size());
    s.sync();

    delete pBuild;
    delete pBrowser;
    delete pFlow;
    delete pLimits;
    delete pLinks;
    delete pProxy;
    delete pRulez;
    delete pExperts;
    delete pLog;
    delete pSpider;
    delete pMime;
}


void OptionsDialog::initOptionsDialog()
{
    for (trWidgets &info : _tabTextInfos) {
        info.value = prOptions.value(info.idString);
    }
}


void OptionsDialog::getFromGUI()
{
    for (trWidgets &info : _tabTextInfos) {
        QMetaType::Type optType = static_cast<QMetaType::Type>(info.value.typeId());

        switch (info.wtype) {
            case CHECKBOX:
            case CHECKBOX_OFF: {
                const bool inverted = info.wtype == CHECKBOX_OFF;
                info.value = static_cast<QCheckBox *>(info.wg)->isChecked() != inverted ? 1 : 0;
                break;
            }

            case EDITLINE: {
                QLineEdit *edit = static_cast<QLineEdit *>(info.wg);
                if ( optType == QMetaType::Int) {
                    const QString text = edit->text();
                    info.value = text.isEmpty() ? -1 : text.toInt(); // an emptied field is unset again
                } else if (optType == QMetaType::LongLong) {
                    const QString text = edit->text();
                    info.value = text.isEmpty() ? qlonglong(-1) : text.toLongLong();
                } else {
                    info.value = -1;
                }

                if (optType == QMetaType::Double) {
                    info.value = readLimit(edit->text());
                }

                if (optType == QMetaType::QString) {
                    info.value = edit->text();
                }

                break;
            }

            case LABEL: {
                if (optType == QMetaType::QString) {
                    info.value = static_cast<QLabel *>(info.wg)->text();
                }

                break;
            }

            case TEXTEDIT: { // this one only for rulez->scanList
                info.value = savedText(static_cast<QTextEdit *>(info.wg));
                break;
            }

            case TEXTLINES:
                info.value = textLines(*static_cast<QPlainTextEdit *>(info.wg));
                break;

            case RADIO: // not exists
                break;

            case GROUPBOX: {
                if (optType == QMetaType::Int) {
                    info.value = static_cast<QGroupBox *>(info.wg)->isChecked() ? 1 : 0;
                }

                break;
            }

            case COMBOBOX: {
                QComboBox *combo = static_cast<QComboBox *>(info.wg);
                if (optType == QMetaType::QString) {
                    const QVariant stored = combo->currentData();
                    info.value = stored.isValid() ? stored.toString() : combo->currentText();
                }

                if (optType == QMetaType::Int || optType == QMetaType::Double) {
                    bool ok;
                    QString ct = combo->currentText();

                    if (ct == "" || ct == "-") {
                        if (optType == QMetaType::Int ) {
                            info.value = -1;
                        }

                        if (optType == QMetaType::Double ) {
                            info.value = -1.0;
                        }
                    } else {
                        if (optType == QMetaType::Int ) {
                            int  num = ct.toInt(&ok);

                            if (ok == true) {
                                info.value = num;
                            } else if (combo->isEditable()) {
                                info.value = -1; // a typed word is no number, so leave it unset as WinHTTrack does
                            } else {
                                info.value = combo->currentIndex();
                            }
                        } else {
                            info.value = readLimit(ct);
                        }
                    }
                }

                break;
            }

            default:
                break;
        }

        if (!info.idString.isEmpty()) { // rows with no option key
            prOptions[ info.idString ] = info.value;
        }
    }

    pBrowser->saveAccept();
    pProxy->saveProxy();
    pBuild->saveBuildString();
}


void OptionsDialog::setToGUI()
{
    for (trWidgets &info : _tabTextInfos) {
        QMetaType::Type optTypeLo = static_cast<QMetaType::Type>(info.value.typeId());// & 0x0f;

        switch (info.wtype) {
            case LABEL: {
                QLabel *label = static_cast<QLabel *>(info.wg);
                QString t = translate(info.idTr != -1 ? info.idTr : info.value.toInt());
                t.replace("\n", " ");
                label->setText(label->buddy() != nullptr ? fieldLabel(t) : t);

                break;
            }

            case TEXTEDIT: { // this one only for rulez->scanList, without translation
                static_cast<QTextEdit *>(info.wg)->setPlainText(info.value.toString()); // rules are not HTML
                break;
            }

            case TEXTLINES:
                static_cast<QPlainTextEdit *>(info.wg)->setPlainText(info.value.toString());
                break;

            case BUTTON: {
                if(info.idTr != -1) {
                    static_cast<QPushButton *>(info.wg)->setText(translate(info.idTr));
                }

                break;
            }

            case CHECKBOX:
            case CHECKBOX_OFF: {
                QCheckBox *box = static_cast<QCheckBox *>(info.wg);
                if(info.idTr != -1) {
                    QString t = translate(info.idTr);
                    box->setText(t.replace("\n", " "));
                }

                // a box with no profile key, such as a rule preset, keeps the state its page gave it
                if (optTypeLo != QMetaType::QString && !info.idString.isEmpty()) {
                    const bool inverted = info.wtype == CHECKBOX_OFF;

                    if ((info.value.toInt() == 1) != inverted) {
                        box->setCheckState(Qt::Checked);
                    } else {
                        box->setCheckState(Qt::Checked); // for toggling
                        box->setCheckState(Qt::Unchecked);
                    }
                }

                break;
            }

            case GROUPBOX: {
                QGroupBox *group = static_cast<QGroupBox *>(info.wg);
                if(info.idTr != -1) {
                    group->setTitle(translate(info.idTr));
                }

                if (optTypeLo == QMetaType::Int) {
                    if (info.value.toInt() == 1) {
                        group->setChecked(true);
                    } else {
                        group->setChecked(false);
                    }
                }

                break;
            }

            case COMBOBOX: {
                QComboBox *combo = static_cast<QComboBox *>(info.wg);
                if (optTypeLo == QMetaType::QString) {
                    int index = combo->findData(info.value.toString());

                    if (index < 0) {
                        index = combo->findText(info.value.toString());
                    }

                    if (index >= 0) {
                        combo->setCurrentIndex(index);
                    } else {
                        QString t = info.value.toString();
                        combo->addItem(t);
                        int tInd = combo->findText(t);
                        combo->setCurrentIndex(tInd);
                    }

                    break;
                }

                int num;

                if (combo->findText("") == -1) {
                    num = info.value.toInt();

                    if (num < 0 || num >= combo->count()) {
                        num = defaultOption(info.idString).toInt(); // as WinHTTrack does for a value with no row
                    }

                    combo->setCurrentIndex(num);
                    break;
                }

                if (optTypeLo == QMetaType::Int) {
                    int pos;

                    num = info.value.toInt();

                    if ( num == -1 ) {
                        pos = combo->findText("");
                        combo->setCurrentIndex(pos);
                    } else {
                        QString st = QString::number(num);
                        insertInCombo(*combo, st);
                    }

                    break;
                }

                if (optTypeLo == QMetaType::Double) {
                    setLimit(*combo, info.value.toDouble());
                }

                break;
            }

            case RADIO: {
                if(info.idTr != -1) {
                    QString t = translate(info.idTr);
                    static_cast<QRadioButton *>(info.wg)->setText(t.replace("\n", " "));
                }

                break;
            }

            case EDITLINE: {// no translate for edit widget
                QLineEdit *edit = static_cast<QLineEdit *>(info.wg);
                if (optTypeLo == QMetaType::Int || optTypeLo == QMetaType::LongLong) {
                    if (info.value.toLongLong() == -1 ) {
                        edit->setText("");
                    } else {
                        edit->setText(QString::number(info.value.toLongLong()));
                    }

                    break;
                }

                if (optTypeLo == QMetaType::Double) {
                    setLimit(*edit, info.value.toDouble());
                    break;
                }

                if (optTypeLo == QMetaType::QString) {
                    edit->setText(info.value.toString());
                    break;
                }
            }

            default:
                break;
        }
    }

    pBrowser->loadAccept();
    pProxy->loadProxy();
    pBuild->loadBuildString();
    pBuild->updateCleanUrls();
}


void OptionsDialog::onHelp()
{
    const int n = qBound(0, pageList->currentRow(), OPTION_SITES - 1);
    const QString option = focusWidget() != nullptr ? focusWidget()->property("helpTopic").toString() : QString();
    mainWindow->openHelp(guideUrl(mainWindow->helpDirs, option.isEmpty() ? optionsHelpTopic(n) : option));
}


void OptionsDialog::switchPages(int n)
{
    if (n == -1) {
        return;
    }

    // As in WinHTTrack, the Scan Rules page cannot be left while it holds rules the mirror would refuse.
    if (shownPage >= 0 && pages[shownPage] == pRulez && pages[n] != pRulez && liveRulesRefused()) {
        // A mouse click selects its row after this returns, so reselect later.
        QTimer::singleShot(0, pageList, [this] {
            pageList->setCurrentRow(shownPage);
        });
        return;
    }

    shownPage = n;
    pageStack->setCurrentIndex(n);
    helpLine->setContentsMargins(widgetOptions->layout()->contentsMargins().left() + pages[n]->layout()->contentsMargins().left(), 0, 0, 0);
    labelLocked->setVisible(lockedPages.contains(pages[n]));

    if (lockedPages.contains(pages[n])) {
        announce(labelLocked, labelLocked->text());
    }

    // A page can need more room once shown, for example with a CJK font.
    fitPages();

    // Arrow keys on the page list keep the focus there. Any other switch focuses the page's first field.
    if (!pageListKey) {
        focusFirstField(pages[n]);
    }
}


void OptionsDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        QWidget *focus = QApplication::focusWidget();

        // As in Windows, Enter presses the focused button rather than OK.
        // Tool buttons and push buttons that are not autoDefault ignore Enter by themselves.
        if (qobject_cast<QPushButton *>(focus) != nullptr || qobject_cast<QToolButton *>(focus) != nullptr) {
            static_cast<QAbstractButton *>(focus)->click();
            return;
        }

        const QComboBox *box = qobject_cast<QComboBox *>(focus);

        if (box != nullptr && box->isEditable()) {
            return; // the box took the typed value, and the dialog stays open
        }
    }

    QDialog::keyPressEvent(e);
}


void OptionsDialog::focusFirstField(QWidget *page)
{
    for (QWidget *w = page->nextInFocusChain(); w != page; w = w->nextInFocusChain()) {
        if (page->isAncestorOf(w) && w->isEnabled() && w->isVisibleTo(page) && (w->focusPolicy() & Qt::TabFocus) != 0) {
            w->setFocus(Qt::TabFocusReason);
            return;
        }
    }

    // A running mirror can grey the whole page.
    pageList->setFocus(Qt::TabFocusReason);
}


void OptionsDialog::onSaveDefOptions()
{
    if (numberRefused() || aliasesRefused()) {
        return;
    }

    if (MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_SAVEDEFAULT), QMessageBox::Question, QMessageBox::No,
                         translate(_SAVE_VERB)) != QMessageBox::Yes) {
        return;
    }

    // Only the defaults change here: the project takes the values on OK.
    const QMap<QString, QVariant> project = prOptions;
    getFromGUI();
    mainWindow->writeSettings(true);
    prOptions = project;
}


bool OptionsDialog::numberRefused()
{
    QWidget *page = pLimits;
    QLineEdit *bad = pLimits->unreadableField();

    if (bad == nullptr) {
        page = pFlow;
        bad = pFlow->unreadableField();
    }

    if (bad != nullptr) {
        showRefused(page, bad, translate(_NUMBER_REFUSED));
        return true;
    }

    for (QWidget *p : {static_cast<QWidget *>(pFlow), static_cast<QWidget *>(pLimits)}) {
        double min;
        double max;

        if (QComboBox *box = outOfRange(*p, min, max)) {
            QLocale shown;
            shown.setNumberOptions(QLocale::OmitGroupSeparator); // the field refuses group separators
            // A range up to FLT_MAX would read as 3.4e+38.
            showRefused(p, box, max > INT_MAX ? translate(_NUMBER_REFUSED)
                        : translate(_NUMBER_RANGE).arg(shown.toString(min, 'g', 10), shown.toString(max, 'g', 10)));
            return true;
        }
    }

    return false;
}


void OptionsDialog::showRefused(QWidget *page, QWidget *field, const QString &message)
{
    const int index = std::find(pages.begin(), pages.end(), page) - pages.begin();
    pageList->setCurrentRow(index);

    if (pageList->currentRow() != index) { // the Scan Rules page kept the focus, and its tip says why
        return;
    }

    const auto mark = [field] {
        field->setFocus();

        if (QLineEdit *edit = qobject_cast<QLineEdit *>(field)) {
            edit->selectAll();
        } else if (QComboBox *box = qobject_cast<QComboBox *>(field)) {
            box->lineEdit()->selectAll();
        }
    };

    mark();
    QApplication::beep();
    MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), message, QMessageBox::Warning);
    mark(); // some platforms drop the selection when the box takes the focus
}


bool OptionsDialog::aliasesRefused()
{
    QPlainTextEdit *box = pSpider->aliasesTooLong();

    if (box == nullptr) {
        return false;
    }

    showRefused(pSpider, box, translate(_HOST_ALIAS_LONG));
    return true;
}


bool OptionsDialog::liveRulesRefused()
{
    if (mainWindow->engine.opt() == nullptr) {
        return false;
    }

    QTextEdit *rules = pRulez->findChild<QTextEdit *>("scanList");
    const QString edited = savedText(rules);
    const bool unreadable = liveRulesUnreadable(rulesAtOpen, edited);
    const QString bad = unreadable ? QString() : liveRefusedRule(rulesAtOpen, edited);

    if (!unreadable && bad.isEmpty()) {
        pRulez->findChild<QLabel *>("labelExt")->setText(translate(_LIVE_RULES)); // drop a stale refusal
        return false;
    }

    QLabel *why = pRulez->findChild<QLabel *>("labelExt");
    why->setText(translate(_LIVE_RULES_BAD) + (bad.isEmpty() ? QString() : "\n" + bad));
    announce(why, why->text(), /*urgent=*/true);
    pageList->setCurrentRow(std::find(pages.begin(), pages.end(), pRulez) - pages.begin());
    rules->setFocus();
    QApplication::beep();
    return true;
}


void OptionsDialog::onOk()
{
    // As in WinHTTrack, rules the running mirror would refuse keep the dialog open with the edit.
    if (liveRulesRefused()) {
        return;
    }

    if (numberRefused() || aliasesRefused()) {
        return;
    }

    getFromGUI();

    if (mainWindow->engine.opt() != nullptr) { // as in WinHTTrack, the wizard keeps them in memory until Start or Finish
        mainWindow->writeSettings(false);
    }

    accept();
}





