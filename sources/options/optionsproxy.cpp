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

#include "includes/OptionsDialog.h"
#include "includes/optionsproxy.h"
#include "../main/includes/httraqt.h"
#include "../main/includes/proxyfield.h"
#include "../main/includes/systemproxy.h"
#include <QAction>
#include <QRegularExpressionValidator>
#include <QStyle>

optionsProxy::optionsProxy(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), Ui::proxyForm()
{
    setupUi(this);

    this->parent = static_cast<OptionsDialog*>(parent);

    opts = &(static_cast<OptionsDialog*>(this->parent))->_tabTextInfos;

    connect(proxyForm::labelHide, SIGNAL(toggled(bool)), this, SLOT(hidePass(bool)));
    connect(proxyForm::editProxy, &QLineEdit::editingFinished, this, &optionsProxy::takePortFromAddress);
    // An empty port shows the one the engine will use, which also depends on the type's scheme.
    auto hintPort = [this]() {
        const QString proxy = proxyScheme(proxyForm::comboProxyType->currentIndex()) + proxyForm::editProxy->text().trimmed();
        proxyForm::editPort->setPlaceholderText(QString::number(defaultProxyPort(proxy)));
    };
    hintPort();
    connect(proxyForm::editProxy, &QLineEdit::textChanged, this, hintPort);
    connect(proxyForm::comboProxyType, &QComboBox::currentIndexChanged, this, hintPort);

    initTextPoints();

    // WinHTTrack takes digits only, and the engine takes a port in 1..65535.
    static const QRegularExpression port("[1-9][0-9]{0,3}|[1-5][0-9]{4}|6[0-4][0-9]{3}|65[0-4][0-9]{2}|655[0-2][0-9]|6553[0-5]");
    proxyForm::editPort->setValidator(new QRegularExpressionValidator(port, proxyForm::editPort));
    proxyForm::comboProxyType->setToolTip(this->parent->translate(_PROXY_TYPE_TIP));
    proxyForm::labelFtp->setToolTip(this->parent->translate(_PROXY_FTP_TIP));
    proxyForm::editProxy->setToolTip(this->parent->translate(_PROXY_ADDRESS_TIP));
    proxyForm::editPort->setToolTip(this->parent->translate(_PROXY_PORT_TIP));
    proxyForm::editLogin->setToolTip(this->parent->translate(_PROXY_LOGIN_TIP));
    proxyForm::editPass->setToolTip(this->parent->translate(_PROXY_PASS_TIP));
    offerSystemProxy(systemProxy());
}


void optionsProxy::offerSystemProxy(const SystemProxy &sys)
{
    if (sys.isEmpty()) {
        return;
    }

    // As in WinHTTrack, the system proxy is offered, never filled in by itself.
    QAction *act = proxyForm::editProxy->addAction(style()->standardIcon(QStyle::SP_ArrowDown), QLineEdit::TrailingPosition);
    act->setObjectName("systemProxyAct");
    const ProxyParts p = splitProxy(sys.proxy);
    act->setToolTip(parent->translate(_SYSTEM_PROXY).arg(sys.port.isEmpty() ? p.host : p.host + ":" + sys.port));
    connect(act, &QAction::triggered, this, [this, p, sys] {
        proxyForm::editLogin->setText(p.login);
        proxyForm::editPass->setText(p.pass);
        maskIfLogin(p);
        proxyForm::editProxy->setText(p.host);
        proxyForm::editPort->setText(sys.port);
        proxyForm::comboProxyType->setCurrentIndex(0);
    });
}


optionsProxy::~optionsProxy()
{
}


void optionsProxy::hidePass(bool f)
{
    if (f == true) {
        proxyForm::editPass->setEchoMode(QLineEdit::Password);
    } else {
        proxyForm::editPass->setEchoMode(QLineEdit::Normal);
    }
}


// As WinHTTrack does, a login or a password starts masked.
void optionsProxy::maskIfLogin(const ProxyParts &p)
{
    const bool hide = !p.login.isEmpty() || !p.pass.isEmpty();
    proxyForm::labelHide->setChecked(hide);
    hidePass(hide);
}


void optionsProxy::initTextPoints()
{
    *opts << trWidgets {
        proxyForm::labelProxy, _PROX_ADDR, "", LABEL, 0
    };
    *opts << trWidgets {
        proxyForm::groupLogin, _AUTH, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        proxyForm::labelLogin, _LOGIN, "", LABEL, 0
    };
    *opts << trWidgets {
        proxyForm::labelPort, _PROX_PORT, "", LABEL, 0
    };
    *opts << trWidgets {
        proxyForm::labelPass, _PASS, "", LABEL, 0
    };
    *opts << trWidgets {
        proxyForm::labelHide, _HIDE_PWD, "", CHECKBOX, 0
    };
    *opts << trWidgets {
        proxyForm::labelFtp, _USE_PROXY, "UseHTTPProxyForFTP", CHECKBOX, 0
    };
    *opts << trWidgets {
        proxyForm::editProxy, -1, "Proxy", EDITLINE,  ""
    };
    *opts << trWidgets {
        proxyForm::editPort, -1, "Port", EDITLINE,  ""
    };
    *opts << trWidgets {
        proxyForm::labelProxyType, _PROXY_TYPE, "", LABEL, 0
    };
    *opts << trWidgets {
        proxyForm::comboProxyType, -1, "ProxyType", COMBOBOX, 0
    };
}


void optionsProxy::loadProxy()
{
    loadedProxy = proxyForm::editProxy->text();
    const ProxyParts p = splitProxy(loadedProxy);
    proxyForm::editLogin->setText(p.login);
    proxyForm::editPass->setText(p.pass);
    proxyForm::editProxy->setText(p.host);
    maskIfLogin(p);
}


void optionsProxy::takePortFromAddress()
{
    const HostPort hp = splitHostPort(proxyForm::editProxy->text().trimmed());

    if (hp.port > 0) {
        proxyForm::editProxy->setText(hp.host);
        proxyForm::editPort->setText(QString::number(hp.port));
    }
}


void optionsProxy::saveProxy()
{
    takePortFromAddress();
    const ProxyParts p = {proxyForm::editLogin->text(), proxyForm::editPass->text(), proxyForm::editProxy->text().trimmed()};
    parent->SetProfile("Proxy", editedProxy(loadedProxy, p));
    // setText() skips the validator, so a loaded or offered port is checked here.
    parent->SetProfile("Port", proxyForm::editPort->hasAcceptableInput() ? proxyForm::editPort->text().toInt() : -1);
}
