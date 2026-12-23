// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <iterator>
#include <QScreen>
#include <QStyle>
#include <QVBoxLayout>
#include <httrack-library.h>
#include <htsdefines.h>

#include "includes/LinkDialog.h"
#include "includes/fitscreen.h"
#include "includes/translator.h"

QStringList LinkDialog::hostScopes(const char *question)
{
    QStringList scopes;
    char dst[HTS_URLMAXSIZE];

    for (int k = 0; hts_wizard_host_scope(question, k, dst, sizeof(dst)); k++) {
        scopes << QString::fromUtf8(dst);
    }

    return scopes;
}

#ifndef HTS_WIZARD_MIRROR_LINK // engines before httrack #2848
#define HTS_WIZARD_IGNORE_LINK 0
#define HTS_WIZARD_IGNORE_DIR 1
#define HTS_WIZARD_IGNORE_HOST 2
#define HTS_WIZARD_GET_PAGE 4
#define HTS_WIZARD_MIRROR_LINK 5
#define HTS_WIZARD_MIRROR_HOST 6
#endif

QByteArray LinkDialog::ruleAnswer(int rule, int scope)
{
    static const int fixed[] = { HTS_WIZARD_IGNORE_LINK, HTS_WIZARD_IGNORE_DIR, HTS_WIZARD_IGNORE_HOST,
                                 HTS_WIZARD_GET_PAGE, HTS_WIZARD_MIRROR_LINK, HTS_WIZARD_MIRROR_HOST
                               };
    static_assert(std::size(fixed) == MirrorDomain + 1, "one answer per fixed Rule");

    if (rule >= IgnoreLink && rule <= MirrorDomain) {
        return QByteArray::number(fixed[rule]);
    }

    if ((rule == IgnoreBelow || rule == MirrorBelow) && scope >= 0) {
        return QByteArray::number((rule == IgnoreBelow ? HTS_WIZARD_SCOPE_EXCLUDE : HTS_WIZARD_SCOPE_INCLUDE) + scope);
    }

    return "";
}

LinkDialog::LinkDialog(const QString &question, const QStringList &scopes, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(cTranslator::translate(_LINK_DETECTED));

    // The link comes off the wire, so it must not be read as rich text.
    QLabel *link = new QLabel(question, this);
    link->setTextFormat(Qt::PlainText);
    link->setWordWrap(true);
    link->setTextInteractionFlags(Qt::TextSelectableByMouse);

    QGroupBox *box = new QGroupBox(cTranslator::translate(_LINK_RULE), this);
    QGridLayout *grid = new QGridLayout(box);
    group = new QButtonGroup(this);
    static const int texts[] = { _LINK_IGNORE, _LINK_IGNORE_DIR, _LINK_IGNORE_DOMAIN,
                                 _LINK_PAGE_ONLY, _LINK_MIRROR_SITE, _LINK_MIRROR_DOMAIN,
                                 _LINK_IGNORE_BELOW, _LINK_MIRROR_BELOW
                               };
    // {row, column} per Rule: ignore rules on the left, take rules on the right, as in WinHTTrack.
    static const int cell[][2] = { {0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 0}, {3, 1} };
    static_assert(std::size(texts) == MirrorBelow + 1 && std::size(cell) == MirrorBelow + 1, "one entry per Rule");

    for (int r = IgnoreLink; r <= MirrorBelow; r++) {
        QRadioButton *b = new QRadioButton(cTranslator::translate(texts[r]), box);
        group->addButton(b, r);
        grid->addWidget(b, cell[r][0], cell[r][1]);
    }

    QAbstractButton *ignoreBelow = group->button(IgnoreBelow);
    QAbstractButton *mirrorBelow = group->button(MirrorBelow);
    const QString ignoreText = ignoreBelow->text(); // "%s" stands for the chosen host
    const QString mirrorText = mirrorBelow->text();
    scopeMenu = new QComboBox(box);
    scopeMenu->addItems(scopes);
    grid->addWidget(scopeMenu, 4, 0, 1, 2);
    group->button(IgnoreLink)->setChecked(true);

    if (scopes.isEmpty()) {
        ignoreBelow->hide();
        mirrorBelow->hide();
        scopeMenu->hide();
    }

    auto nameHost = [this, ignoreBelow, mirrorBelow, ignoreText, mirrorText]() {
        const QString host = scopeMenu->currentText().replace("&", "&&"); // not a mnemonic
        ignoreBelow->setText(QString(ignoreText).replace("%s", host));
        mirrorBelow->setText(QString(mirrorText).replace("%s", host));
    };
    connect(scopeMenu, &QComboBox::currentIndexChanged, this, nameHost);
    nameHost();

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setText(cTranslator::translate(_OK));
    QPushButton *all = buttons->addButton(cTranslator::translate(_LINK_IGNORE_ALL), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(all, &QPushButton::clicked, this, [this]() {
        ignoreAll = true;
        reject();
    });

    // With a large font, two columns of rules can be wider than the screen.
    const int margins = style()->pixelMetric(QStyle::PM_LayoutLeftMargin) + style()->pixelMetric(QStyle::PM_LayoutRightMargin);

    if (box->sizeHint().width() + margins > screen()->availableGeometry().width()) {
        for (int r = IgnoreLink; r <= MirrorBelow; r++) {
            grid->removeWidget(group->button(r));
            grid->addWidget(group->button(r), cell[r][0] + 4 * cell[r][1], 0);
        }

        grid->removeWidget(scopeMenu);
        grid->addWidget(scopeMenu, 8, 0);
    }

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(link);
    layout->addWidget(box);
    layout->addWidget(buttons);
    fitWindow(this);
}

QByteArray LinkDialog::answer() const
{
    if (ignoreAll) {
        return "*";
    }

    if (result() != QDialog::Accepted) {
        return "";
    }

    return ruleAnswer(group->checkedId(), scopeMenu->currentIndex());
}
