// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMetaObject>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>
#include <httrack-library.h>
#include <htsdefines.h>

#include "includes/LinkDialog.h"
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

QByteArray LinkDialog::ruleAnswer(int rule, int scope)
{
    // The engine has no answer 3.
    static const char *const fixed[] = { "0", "1", "2", "4", "5", "6" };

    if (rule >= IgnoreLink && rule <= MirrorDomain) {
        return fixed[rule];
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

    for (int r = IgnoreLink; r <= MirrorBelow; r++) {
        QRadioButton *b = new QRadioButton(cTranslator::translate(texts[r]), box);
        group->addButton(b, r);
        rows << b;
        // Ignore rules on the left, take rules on the right, as in WinHTTrack.
        grid->addWidget(b, r == IgnoreBelow || r == MirrorBelow ? 3 : r % 3,
                        r == MirrorBelow || (r >= PageOnly && r <= MirrorDomain) ? 1 : 0);
    }

    belowTexts << rows[IgnoreBelow]->text() << rows[MirrorBelow]->text();
    scope = new QComboBox(box);
    scope->addItems(scopes);
    grid->addWidget(scope, 4, 0, 1, 2);
    rows[IgnoreLink]->setChecked(true);

    if (scopes.isEmpty()) {
        rows[IgnoreBelow]->hide();
        rows[MirrorBelow]->hide();
        scope->hide();
    }

    connect(scope, &QComboBox::currentIndexChanged, this, &LinkDialog::scopeChanged);
    scopeChanged();

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setText(cTranslator::translate(_OK));
    QPushButton *all = buttons->addButton(cTranslator::translate(_LINK_IGNORE_ALL), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(all, &QPushButton::clicked, this, [this]() {
        ignoreAll = true;
        reject();
    });

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(link);
    layout->addWidget(box);
    layout->addWidget(buttons);
}

void LinkDialog::scopeChanged()
{
    const QString host = scope->currentText();
    rows[IgnoreBelow]->setText(QString(belowTexts[0]).replace("%s", host));
    rows[MirrorBelow]->setText(QString(belowTexts[1]).replace("%s", host));
}

QByteArray LinkDialog::answer() const
{
    if (ignoreAll) {
        return "*";
    }

    if (result() != QDialog::Accepted) {
        return "";
    }

    return ruleAnswer(group->checkedId(), scope->currentIndex());
}

QByteArray LinkDialog::ask(QObject *guiObject, const char *question)
{
    // The engine splits the host, so the menu and the filter it later adds agree.
    const QStringList scopes = hostScopes(question);
    const QString q = QString::fromUtf8(question);
    QByteArray ans;

    QMetaObject::invokeMethod(guiObject, [guiObject, &q, &scopes, &ans]() {
        LinkDialog d(q, scopes, qobject_cast<QWidget *>(guiObject));
        d.exec();
        ans = d.answer();
    }, Qt::BlockingQueuedConnection);

    return ans;
}
