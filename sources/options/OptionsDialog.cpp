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
#include <QtGui>
#include <QApplication>
#include <QSettings>
#include <QScreen>
#include <QSignalBlocker>
#include <QTabBar>
#include <QRadioButton>
#include "includes/textlines.h"


#include "../main/includes/httraqt.h"
#include "../main/includes/resourcedirs.h"
#include "../main/includes/usersettings.h"
#include "includes/OptionsDialog.h"
#include "includes/limitfield.h"
#include "../main/includes/fitscreen.h"
#include "../main/includes/liveedit.h"


// Returns the text of @p box as the profile saves it.
static QString savedText(const QTextEdit *box)
{
    return box->toPlainText().replace("\n", " ").simplified();
}


// The first row holds the first six tabs and the second row the other five.
static const int firstRowTabs = 6;

int OptionsDialog::headers[OPTION_SITES] = {_LINKS, _BUILD, _SCANRULEZ, _LIMITS, _PROXY, _EXPERTS, _MIMETYPES, _FLOWCONTROL,
                                            _SPIDER, _BROWSERID, _LOGINDEX
                                           };

OptionsDialog::OptionsDialog(QWidget* parent, Qt::WindowFlags fl)
    : QDialog(parent, fl)
{
    setupUi(this);

    this->parent = static_cast<HTTraQt*>(parent);
    pagesScroll = wrapInScrollArea(widgetOptions);

    _tabTextInfos.clear();

    for (int i = 0; i < OPTION_SITES; i++) {
        tabBar->insertTab (i, translate(headers[i]));
    }

    connect(tabBar, SIGNAL(currentChanged(int)), this, SLOT(switchPages(int)));

    tabBar->hide();
    verticalLayout->setSpacing(0); // the two rows touch, as in WinHTTrack

    for (int r = 0; r < 2; r++) {
        QTabBar *row = new QTabBar(this);
        row->setObjectName(r == 0 ? "tabRowFirst" : "tabRowSecond");
        row->setExpanding(true);
        row->setElideMode(Qt::ElideRight); // past the screen width, tabs shorten their text rather than scroll

        for (int i = r * firstRowTabs; i < (r == 0 ? firstRowTabs : OPTION_SITES); i++) {
            row->addTab(tabBar->tabText(i));
        }

        // The row that does not hold the selected tab sits on this hidden tab, so it shows none selected.
        row->setTabVisible(row->addTab(QString()), false);
        connect(row, &QTabBar::currentChanged, this, [this, r, row](int i) {
            if (i < row->count() - 1) {
                tabBar->setCurrentIndex(r * firstRowTabs + i);
            }
        });
        tabRows[r] = row;
        verticalLayout->addWidget(row);
    }

    connect(tabBar, &QTabBar::currentChanged, this, &OptionsDialog::syncTabRows);
    syncTabRows(tabBar->currentIndex());

    pBuild = new optionsBuild(this);
    gridWidget->addWidget(pBuild);

    pBrowser = new optionsBrowser(this);
    gridWidget->addWidget(pBrowser);

    pFlow = new optionsFlow(this);
    gridWidget->addWidget(pFlow);

    pLimits = new optionsLimits(this);
    gridWidget->addWidget(pLimits);

    pLinks = new optionsLinks(this);
    gridWidget->addWidget(pLinks);

    pProxy = new optionsProxy(this);
    gridWidget->addWidget(pProxy);

    pRulez = new optionsRulez(this);
    gridWidget->addWidget(pRulez);

    pExperts = new optionsExperts(this);
    gridWidget->addWidget(pExperts);

    pLog = new optionsLog(this);
    gridWidget->addWidget(pLog);

    pSpider = new optionsSpider(this);
    gridWidget->addWidget(pSpider);

    pMime = new optionsMime(this);
    gridWidget->addWidget(pMime);

    initOptionsDialog();

    QSettings s = userSettings();
    QPoint pos = s.value("posSettings", QPoint(200, 200)).toPoint();
    QSize size = s.value("sizeSettings", QSize(700, 550)).toSize();
    // Open wide enough for the widest tab row, as far as the screen allows. The style sets the tab font on polish.
    ensurePolished();
    const QMargins m = gridLayout->contentsMargins();
    const int rows = qMax(tabRows[0]->sizeHint().width(), tabRows[1]->sizeHint().width()) + m.left() + m.right();
    const QScreen *where = QGuiApplication::screenAt(pos) != nullptr ? QGuiApplication::screenAt(pos) : screen();
    size.setWidth(qMax(size.width(), qMin(rows, where->availableGeometry().width())));
    resize(size);
    move(pos);

    connect(buttonOk, SIGNAL(clicked()), this, SLOT(onOk()));
    connect(buttonCancel, SIGNAL(clicked()), this, SLOT(reject()));
    connect(pushDefault, SIGNAL(clicked()), this, SLOT(onSaveDefOptions()));
    pushDefault->setToolTip(translate(_SAVE_DEFAULTS_TIP));
    buttonOk->setText(translate(_OK));
    buttonCancel->setText(translate(_CANCEL));
    buttonHelp->setText(translate(_HELP));
    pushDefault->setText(translate(_SAVEDEF));
    setWindowTitle(translate(_PROJECT_OPTIONS));
    connect(buttonHelp, SIGNAL(clicked()), this, SLOT(onHelp()));

    QWidget* p[] = {pLinks, pBuild, pRulez, pLimits, pProxy, pExperts, pMime, pFlow, pSpider, pBrowser, pLog};
    memcpy(pages, p, OPTION_SITES * sizeof(QWidget*));

    for (int i = 0; i < OPTION_SITES; i++) {
        // A fixed minimum would hide from the layout what the page's text needs.
        pages[i]->setMinimumSize(0, 0);
        pages[i]->adjustSize();
    }

    update();

    setToGUI();
    rulesAtOpen = savedText(pRulez->findChild<QTextEdit *>("scanList"));

    if (this->parent->global_opt != NULL) {
        pRulez->findChild<QLabel *>("labelExt")->setText(translate(_LIVE_RULES));
        greyNonLivePages();
    }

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


void OptionsDialog::greyNonLivePages()
{
    const QStringList liveKeys = this->parent->liveOptionKeys();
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
            }
        }
    }
}


void OptionsDialog::fitPages()
{
    fitScrollArea(pagesScroll);

    if (openHeightSet) {
        return;
    }

    // Open as tall as the tallest page, so the height stays the same from tab to tab.
    openHeightSet = true;
    QTimer::singleShot(0, this, [this]() {
        if (!isVisible()) {
            return;
        }

        const QMargins m = widgetOptions->layout()->contentsMargins();
        const int width = widgetOptions->width() - m.left() - m.right();
        int tallest = 0;

        for (QWidget *page : pages) {
            tallest = qMax(tallest, page->hasHeightForWidth() ? page->heightForWidth(width) : page->minimumSizeHint().height());
        }

        widgetOptions->setMinimumHeight(tallest + m.top() + m.bottom());
        fitScrollArea(pagesScroll);
        widgetOptions->setMinimumHeight(0);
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
    QVector<trWidgets>::iterator ivec;

    for (ivec = _tabTextInfos.begin(); ivec != _tabTextInfos.end(); ++ivec) {
        (*ivec).value = prOptions.value((*ivec).idString);
    }
}


void OptionsDialog::getFromGUI()
{
    for (QVector<trWidgets>::iterator ivec = _tabTextInfos.begin(); ivec != _tabTextInfos.end(); ++ivec) {
        QMetaType::Type optType = (QMetaType::Type)(*ivec).value.typeId();

        switch ((*ivec).wtype) {
            case CHECKBOX:
                (*ivec).value = static_cast<QCheckBox *>((*ivec).wg)->isChecked() ? 1 : 0;
                break;

            case EDITLINE: {
                QLineEdit *edit = static_cast<QLineEdit *>((*ivec).wg);
                if ( optType == QMetaType::Int) {
                    const QString text = edit->text();
                    (*ivec).value = text.isEmpty() ? -1 : text.toInt(); // an emptied field is unset again
                } else {
                    (*ivec).value = -1;
                }

                if (optType == QMetaType::Double) {
                    (*ivec).value = readLimit(edit->text());
                }

                if (optType == QMetaType::QString) {
                    (*ivec).value = edit->text();
                }

                break;
            }

            case LABEL: {
                if (optType == QMetaType::QString) {
                    (*ivec).value = static_cast<QLabel *>((*ivec).wg)->text();
                }

                break;
            }

            case TEXTEDIT: { // this one only for rulez->scanList
                (*ivec).value = savedText(static_cast<QTextEdit *>((*ivec).wg));
                break;
            }

            case TEXTLINES:
                (*ivec).value = textLines(*static_cast<QPlainTextEdit *>((*ivec).wg));
                break;

            case RADIO: // not exists
                break;

            case GROUPBOX: {
                if (optType == QMetaType::Int) {
                    (*ivec).value = static_cast<QGroupBox *>((*ivec).wg)->isChecked() ? 1 : 0;
                }

                break;
            }

            case COMBOBOX: {
                QComboBox *combo = static_cast<QComboBox *>((*ivec).wg);
                if (optType == QMetaType::QString) {
                    (*ivec).value = combo->currentText();
                }

                if (optType == QMetaType::Int || optType == QMetaType::Double) {
                    bool ok;
                    QString ct = combo->currentText();

                    if (ct == "" || ct == "-") {
                        if (optType == QMetaType::Int ) {
                            (*ivec).value = -1;
                        }

                        if (optType == QMetaType::Double ) {
                            (*ivec).value = -1.0;
                        }
                    } else {
                        if (optType == QMetaType::Int ) {
                            int  num = ct.toInt(&ok);

                            if (ok == true) {
                                (*ivec).value = num;
                            } else if (combo->isEditable()) {
                                (*ivec).value = -1; // a typed word is no number, so leave it unset as WinHTTrack does
                            } else {
                                (*ivec).value = combo->currentIndex();
                            }
                        } else {
                            (*ivec).value = readLimit(ct);
                        }
                    }
                }

                break;
            }
        }

        if (!(*ivec).idString.isEmpty()) { // rows with no option key
            prOptions[ (*ivec).idString ] = (*ivec).value;
        }
    }

    pBrowser->saveAccept();
    pProxy->saveProxy();
    pBuild->saveBuildString();
}


void OptionsDialog::setToGUI()
{
    for (QVector<trWidgets>::iterator ivec = _tabTextInfos.begin(); ivec != _tabTextInfos.end(); ++ivec) {
        QMetaType::Type optTypeLo = (QMetaType::Type)(*ivec).value.typeId();// & 0x0f;

        switch ((*ivec).wtype) {
            case LABEL: {
                QLabel *label = static_cast<QLabel *>((*ivec).wg);
                if((*ivec).idTr != -1) {
                    QString t = translate((*ivec).idTr);
                    label->setText(t.replace("\n", " "));
                } else {
                    QString t = translate((*ivec).value.toInt());
                    label->setText(t.replace("\n", " "));
                }

                break;
            }

            case TEXTEDIT: { // this one only for rulez->scanList, without translation
                static_cast<QTextEdit *>((*ivec).wg)->setPlainText((*ivec).value.toString()); // rules are not HTML
                break;
            }

            case TEXTLINES:
                static_cast<QPlainTextEdit *>((*ivec).wg)->setPlainText((*ivec).value.toString());
                break;

            case BUTTON: {
                if((*ivec).idTr != -1) {
                    static_cast<QPushButton *>((*ivec).wg)->setText(translate((*ivec).idTr));
                }

                break;
            }

            case CHECKBOX: {
                QCheckBox *box = static_cast<QCheckBox *>((*ivec).wg);
                if((*ivec).idTr != -1) {
                    QString t = translate((*ivec).idTr);
                    box->setText(t.replace("\n", " "));
                }

                // a box with no profile key, such as a rule preset, keeps the state its page gave it
                if (optTypeLo != QMetaType::QString && !(*ivec).idString.isEmpty()) {
                    if ((*ivec).value.toInt() == 1) {
                        box->setCheckState(Qt::Checked);
                    } else {
                        box->setCheckState(Qt::Checked); // for toggling
                        box->setCheckState(Qt::Unchecked);
                    }
                }

                break;
            }

            case GROUPBOX: {
                QGroupBox *group = static_cast<QGroupBox *>((*ivec).wg);
                if((*ivec).idTr != -1) {
                    group->setTitle(translate((*ivec).idTr));
                }

                if (optTypeLo == QMetaType::Int) {
                    if ((*ivec).value.toInt() == 1) {
                        group->setChecked(true);
                    } else {
                        group->setChecked(false);
                    }
                }

                break;
            }

            case COMBOBOX: {
                QComboBox *combo = static_cast<QComboBox *>((*ivec).wg);
                if (optTypeLo == QMetaType::QString) {
                    int index = combo->findText((*ivec).value.toString());

                    if (index >= 0) {
                        combo->setCurrentIndex(index);
                    } else {
                        QString t = (*ivec).value.toString();
                        combo->addItem(t);
                        int tInd = combo->findText(t);
                        combo->setCurrentIndex(tInd);
                    }

                    break;
                }

                int num;

                if (combo->findText("") == -1) {
                    num = (*ivec).value.toInt();

                    if (num < 0 || num >= combo->count()) {
                        num = defaultOption((*ivec).idString).toInt(); // as WinHTTrack does for a value with no row
                    }

                    combo->setCurrentIndex(num);
                    break;
                }

                if (optTypeLo == QMetaType::Int) {
                    int pos;

                    num = (*ivec).value.toInt();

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
                    setLimit(*combo, (*ivec).value.toDouble());
                    break;
                }
            }

            case RADIO: {
                if((*ivec).idTr != -1) {
                    QString t = translate((*ivec).idTr);
                    static_cast<QRadioButton *>((*ivec).wg)->setText(t.replace("\n", " "));
                }

                break;
            }

            case EDITLINE: {// no translate for edit widget
                QLineEdit *edit = static_cast<QLineEdit *>((*ivec).wg);
                if (optTypeLo == QMetaType::Int) {
                    if ((*ivec).value.toInt() == -1 ) {
                        edit->setText("");
                    } else {
                        edit->setText(QString::number((*ivec).value.toInt()));
                    }

                    break;
                }

                if (optTypeLo == QMetaType::Double) {
                    setLimit(*edit, (*ivec).value.toDouble());
                    break;
                }

                if (optTypeLo == QMetaType::QString) {
                    edit->setText((*ivec).value.toString());
                    break;
                }
            }
        }
    }

    pBrowser->loadAccept();
    pProxy->loadProxy();
    pBuild->loadBuildString();
}


void OptionsDialog::onHelp()
{
    const int n = qBound(0, tabBar->currentIndex(), OPTION_SITES - 1);
    parent->openHelp(guideUrl(parent->helpDirs, optionsHelpTopic(n)));
}


void OptionsDialog::syncTabRows(int n)
{
    if (n == -1) {
        return;
    }

    const int active = n < firstRowTabs ? 0 : 1;

    for (int r = 0; r < 2; r++) {
        const QSignalBlocker block(tabRows[r]);
        tabRows[r]->setCurrentIndex(r == active ? n - r * firstRowTabs : tabRows[r]->count() - 1);
    }

    // As in a Windows tab control, the row of the selected tab sits next to the page.
    verticalLayout->removeWidget(tabRows[active]);
    verticalLayout->addWidget(tabRows[active]);
}


void OptionsDialog::switchPages(int n)
{
    if (n == -1) {
        return;
    }

    for (int i = 0; i < OPTION_SITES; i++) {
        if (i == n) {
            pages[i]->show();
            continue;
        }

        pages[i]->hide();
    }

    // A page can need more room once shown, for example with a CJK font.
    fitPages();
}


void OptionsDialog::onSaveDefOptions()
{
    if (numberRefused()) {
        return;
    }

    getFromGUI();
    parent->writeSettings(true);
}


bool OptionsDialog::numberRefused()
{
    QLineEdit *bad = pLimits->unreadableField();

    if (bad == nullptr) {
        return false;
    }

    tabBar->setCurrentIndex(std::find(pages, pages + OPTION_SITES, pLimits) - pages);
    bad->setFocus();
    bad->selectAll();
    QApplication::beep();
    MessageBox::exec(this, translate(_ERR), translate(_NUMBER_REFUSED), QMessageBox::Warning);
    return true;
}


void OptionsDialog::onOk()
{
    QTextEdit *rules = pRulez->findChild<QTextEdit *>("scanList");

    // As in WinHTTrack, rules the running mirror would refuse keep the dialog open with the edit.
    if (parent->global_opt != NULL) {
        const QString edited = savedText(rules);
        const bool unreadable = liveRulesUnreadable(rulesAtOpen, edited);
        const QString bad = unreadable ? QString() : liveRefusedRule(rulesAtOpen, edited);

        if (unreadable || !bad.isEmpty()) {
            pRulez->findChild<QLabel *>("labelExt")->setText(translate(_LIVE_RULES_BAD) + (bad.isEmpty() ? QString() : "\n" + bad));
            tabBar->setCurrentIndex(std::find(pages, pages + OPTION_SITES, pRulez) - pages);
            rules->setFocus();
            QApplication::beep();
            return;
        }
    }

    if (numberRefused()) {
        return;
    }

    getFromGUI();

    if (parent->global_opt != NULL) { // as in WinHTTrack, the wizard keeps them in memory until Finish
        parent->writeSettings(false);
    }

    accept();
}





