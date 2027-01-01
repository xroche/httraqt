// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QAccessibleWidget>
#include <QLabel>
#include "heading.h"

namespace
{
const char headingProperty[] = "httraqtHeading";

class HeadingLabel : public QAccessibleWidget
{
public:
    explicit HeadingLabel(QLabel *label) : QAccessibleWidget(label, QAccessible::Heading) {}

    QString text(QAccessible::Text t) const override
    {
        QString name = QAccessibleWidget::text(t);

        if (t == QAccessible::Name && name.isEmpty()) {
            name = static_cast<QLabel *>(widget())->text();
        }

        return name;
    }
};

QAccessibleInterface *headingFactory(const QString &, QObject *object)
{
    QLabel *label = qobject_cast<QLabel *>(object);
    return label != nullptr && label->property(headingProperty).toBool() ? new HeadingLabel(label) : nullptr;
}
}

void markHeading(QLabel *label)
{
    static bool installed = false;

    if (!installed) {
        installed = true;
        QAccessible::installFactory(headingFactory);
    }

    label->setProperty(headingProperty, true);
}
