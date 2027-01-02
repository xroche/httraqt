// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QAccessibleWidget>
#include <QLabel>
#include <QRegularExpression>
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
        const QLabel *label = static_cast<QLabel *>(widget());
        return t == QAccessible::Name && label->accessibleName().isEmpty() ? label->text() : QAccessibleWidget::text(t);
    }
};

QAccessibleInterface *headingFactory(const QString &, QObject *object)
{
    QLabel *label = qobject_cast<QLabel *>(object);
    return label != nullptr && label->property(headingProperty).toBool() ? new HeadingLabel(label) : nullptr;
}
}

void setTitledText(QLabel *title, QLabel *body, const QString &text)
{
    QAccessible::installFactory(headingFactory); // a second install does nothing
    title->setProperty(headingProperty, true);

    const int split = text.indexOf("\n\n");
    const QString heading = split < 0 ? QString() : text.left(split);
    title->setText(heading);
    // Screen readers would say the dashes of "- Mirroring Mode -".
    title->setAccessibleName(QString(heading).remove(QRegularExpression("^[- ]+|[- ]+$")));
    title->setVisible(!heading.isEmpty());
    body->setText(split < 0 ? text : text.mid(split + 2));
}
