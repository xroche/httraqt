// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Text contrast on Fusion, light and dark (WCAG 1.4.3 and 1.4.11), and controls the app shrinks below 24 px (2.5.8).

#include <cmath>
#include <cstdio>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSet>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include "check.h"
#include "a11ywindows.h"

// Colour pairs or controls that may fail for now, and why. A key is a failure line up to its first ": ".
static const QMap<QString, QString> lookGaps = {
    {"dark HighlightedText on Highlight", "Qt's selection colours, which count as the user agent's as in decision D4"},
    {"light HighlightedText on Highlight", "Qt's selection colours, which count as the user agent's as in decision D4"},
    {"dark PlaceholderText on Base", "Qt's half-transparent placeholder, which P6 of the WCAG audit recolours"},
    {"light PlaceholderText on Base", "Qt's half-transparent placeholder, which P6 of the WCAG audit recolours"},
};

// Returns Qt's Fusion palette, copied from qt_fusionPalette() in Qt 6.8, because offscreen Qt never turns dark.
static QPalette fusionPalette(bool dark)
{
    const QColor windowText = dark ? QColor(240, 240, 240) : QColor(Qt::black);
    const QColor background = dark ? QColor(50, 50, 50) : QColor(239, 239, 239);
    const QColor text = dark ? windowText : QColor(Qt::black);
    const QColor highlight(48, 140, 198);
    QColor placeholder = text;
    placeholder.setAlpha(128);
    QPalette p(windowText, background, background.lighter(150), background.darker(150), background.darker(130), text,
               dark ? background.darker(140) : QColor(Qt::white));
    p.setBrush(QPalette::Button, background);
    p.setBrush(QPalette::HighlightedText, dark ? windowText : QColor(Qt::white));
    p.setBrush(QPalette::Highlight, highlight);
    p.setBrush(QPalette::PlaceholderText, placeholder);

    if (dark) {
        p.setBrush(QPalette::Link, highlight);
    }

    return p;
}

// Returns the WCAG relative luminance of @p c.
static double luminance(const QColor &c)
{
    auto channel = [](double v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

// Returns the contrast of @p fg, blended by its alpha, over the opaque @p bg.
static double contrast(QColor fg, const QColor &bg)
{
    const double a = fg.alphaF();
    fg = QColor::fromRgbF(fg.redF() * a + bg.redF() * (1 - a), fg.greenF() * a + bg.greenF() * (1 - a),
                          fg.blueF() * a + bg.blueF() * (1 - a));
    const double l1 = luminance(fg), l2 = luminance(bg);
    return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

// Returns the role behind @p w: the nearest filled background, else the window.
static QPalette::ColorRole backgroundOf(const QWidget *w)
{
    for (const QWidget *p = w; p != nullptr && !p->isWindow(); p = p->parentWidget()) {
        if (p->autoFillBackground()) {
            return p->backgroundRole();
        }
    }

    return QPalette::Window;
}

static const char *roleName(QPalette::ColorRole r)
{
    switch (r) {
        case QPalette::WindowText: return "WindowText";
        case QPalette::Window: return "Window";
        case QPalette::Text: return "Text";
        case QPalette::Base: return "Base";
        case QPalette::ButtonText: return "ButtonText";
        case QPalette::Button: return "Button";
        case QPalette::Highlight: return "Highlight";
        case QPalette::HighlightedText: return "HighlightedText";
        case QPalette::PlaceholderText: return "PlaceholderText";
        case QPalette::Link: return "Link";
        case QPalette::AlternateBase: return "AlternateBase";
        default: return "Other";
    }
}

// Checks the text of window @p top in @p scheme. Returns one line per failure.
static QStringList checkContrast(QWidget *top, const QString &scheme)
{
    QStringList found;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        if (w->window() != top || !w->isEnabled() || w->objectName().startsWith("qt_")) {
            continue;
        }

        const QPalette pal = w->palette();
        const QFont f = w->font();
        const bool large = f.pointSizeF() >= 18 || (f.bold() && f.pointSizeF() >= 14);
        const double need = large ? 3.0 : 4.5;
        const QPalette::ColorRole around = backgroundOf(w);
        QList<QPair<QPalette::ColorRole, QPalette::ColorRole>> pairs;
        QList<QPair<QColor, QString>> inks; // colours set in rich text

        if (const QLabel *l = qobject_cast<QLabel *>(w)) {
            if (l->text().trimmed().isEmpty()) {
                continue;
            }

            pairs << qMakePair(l->foregroundRole(), around);

            if (Qt::mightBeRichText(l->text())) {
                QTextDocument doc;
                doc.setHtml(l->text());

                for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
                    for (auto it = b.begin(); !it.atEnd(); ++it) {
                        const QTextCharFormat cf = it.fragment().charFormat();

                        if (cf.isAnchor()) {
                            pairs << qMakePair(QPalette::Link, around);
                        } else if (cf.foreground().style() != Qt::NoBrush) {
                            inks << qMakePair(cf.foreground().color(), it.fragment().text());
                        }
                    }
                }
            }
        } else if (qobject_cast<QCheckBox *>(w) || qobject_cast<QRadioButton *>(w) || qobject_cast<QGroupBox *>(w)
                   || qobject_cast<QTabBar *>(w)) {
            pairs << qMakePair(QPalette::WindowText, around);
        } else if (const QAbstractButton *b = qobject_cast<QAbstractButton *>(w)) {
            const QPushButton *push = qobject_cast<const QPushButton *>(b);
            const QToolButton *tool = qobject_cast<const QToolButton *>(b);
            const bool flat = (push != nullptr && push->isFlat()) || (tool != nullptr && tool->autoRaise());

            if (!b->text().isEmpty()) {
                pairs << qMakePair(QPalette::ButtonText, flat ? around : QPalette::Button);
            }
        } else if (qobject_cast<QHeaderView *>(w)
                   || (qobject_cast<QComboBox *>(w) && !static_cast<QComboBox *>(w)->isEditable())) {
            pairs << qMakePair(QPalette::ButtonText, QPalette::Button);
        } else if (qobject_cast<QLineEdit *>(w) || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QComboBox *>(w)
                   || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QAbstractItemView *>(w)) {
            pairs << qMakePair(QPalette::Text, QPalette::Base) << qMakePair(QPalette::HighlightedText, QPalette::Highlight);
            const QLineEdit *e = qobject_cast<QLineEdit *>(w);
            const QTextEdit *t = qobject_cast<QTextEdit *>(w);
            const QPlainTextEdit *pt = qobject_cast<QPlainTextEdit *>(w);

            if ((e && !e->placeholderText().isEmpty()) || (t && !t->placeholderText().isEmpty())
                    || (pt && !pt->placeholderText().isEmpty())) {
                pairs << qMakePair(QPalette::PlaceholderText, QPalette::Base);
            }
        }

        for (const auto &p : pairs) {
            const double c = contrast(pal.color(QPalette::Active, p.first), pal.color(QPalette::Active, p.second));

            if (c < need) {
                found << QString("%1 %2 on %3: %4 has %5:1, needs %6:1").arg(scheme, roleName(p.first), roleName(p.second), a11yKey(w))
                      .arg(c, 0, 'f', 2).arg(need);
            }
        }

        for (const auto &ink : inks) {
            const double c = contrast(ink.first, pal.color(QPalette::Active, around));

            if (c < need) {
                found << QString("%1 %2: \"%3\" in %4 has %5:1, needs %6:1").arg(scheme, a11yKey(w), ink.second, ink.first.name())
                      .arg(c, 0, 'f', 2).arg(need);
            }
        }
    }

    return found;
}

// Checks the focus frame, which Fusion draws in Highlight, against what it surrounds. 3:1 as non-text (1.4.11).
static QStringList checkFocusFrame(const QPalette &pal, const QString &scheme)
{
    QStringList found;

    for (QPalette::ColorRole r : {QPalette::Window, QPalette::Base, QPalette::Button}) {
        const double c = contrast(pal.color(QPalette::Highlight), pal.color(r));

        if (c < 3.0) {
            found << QString("%1 focus frame on %2: has %3:1, needs 3:1").arg(scheme, roleName(r)).arg(c, 0, 'f', 2);
        }
    }

    return found;
}

// Checks the shown window @p top for controls laid out smaller than 24 px and than Qt's own size for them.
// Qt's default sizes count as the user agent's (decision D4 of the WCAG audit), so only a size the app forces fails.
static QStringList checkSizes(QWidget *top)
{
    QStringList found;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        if (w->window() != top || !w->isVisible() || !(w->focusPolicy() & Qt::TabFocus) || w->objectName().startsWith("qt_")
                || !(qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w)
                     || qobject_cast<QAbstractSpinBox *>(w))) {
            continue;
        }

        const QSize hint = w->sizeHint();
        const bool shortened = w->height() < 24 && w->height() < hint.height();
        const bool narrowed = w->width() < 24 && w->width() < hint.width();

        if (shortened || narrowed) {
            found << QString("%1: is %2x%3 px, below 24 px and Qt's %4x%5").arg(a11yKey(w)).arg(w->width()).arg(w->height())
                  .arg(hint.width()).arg(hint.height());
        }
    }

    return found;
}

// Returns the keys of @p lines, sorted.
static QStringList keysOf(const QStringList &lines)
{
    QStringList keys;

    for (const QString &f : lines) {
        keys << f.section(": ", 0, 0);
    }

    keys.sort();
    return keys;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QApplication::setStyle(QStyleFactory::create("Fusion"));

    // The copy must match the palette Qt gives, or the dark run tests something else.
    const QPalette qt = QApplication::style()->standardPalette(), copy = fusionPalette(false);

    for (int r = 0; r < QPalette::NColorRoles; r++) {
        const QPalette::ColorRole role = QPalette::ColorRole(r);

        if (QString(roleName(role)) != "Other") {
            expect(qt.color(QPalette::Active, role) == copy.color(QPalette::Active, role),
                   qPrintable(QString("the copied light palette has Qt's %1").arg(roleName(role))));
        }
    }

    // The probes must flag exactly their bad controls.
    QApplication::setPalette(fusionPalette(false));
    QDialog probe;
    QHBoxLayout *row = new QHBoxLayout(&probe);
    QPalette grey = probe.palette();
    grey.setColor(QPalette::WindowText, QColor(0x88, 0x88, 0x88)); // 3.1:1 on Fusion's light window
    QLabel *faint = new QLabel("Faint");
    faint->setObjectName("faint");
    faint->setPalette(grey);
    QLabel *big = new QLabel("Big"); // passes: large text needs 3:1
    big->setObjectName("big");
    big->setPalette(grey);
    QFont bigFont = big->font();
    bigFont.setPointSize(18);
    big->setFont(bigFont);
    QLabel *inked = new QLabel("<span style=\"color:#aaaaaa\">Pale</span>");
    inked->setObjectName("inked");
    QPushButton *tiny = new QPushButton("Tiny");
    tiny->setObjectName("tiny");
    tiny->setFixedSize(40, 16);
    row->addWidget(faint);
    row->addWidget(big);
    row->addWidget(inked);
    row->addWidget(tiny);
    probe.show();
    const QStringList probeKeys = keysOf(checkContrast(&probe, "light") + checkSizes(&probe));
    const QStringList wantKeys = {"QDialog::tiny", "light QDialog::inked", "light WindowText on Window"};
    expect(probeKeys == wantKeys, qPrintable("the probe flags its bad controls: " + probeKeys.join(", ")));
    QPalette dim = fusionPalette(false);
    dim.setColor(QPalette::Highlight, QColor(0xc0, 0xd8, 0xe8));
    expect(checkFocusFrame(dim, "light").size() == 3, "a pale focus frame is flagged");
    probe.hide();

    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();
    const QList<QWidget *> windows = a11yWindows(app, dir.path());
    QStringList found;

    for (bool dark : {false, true}) {
        const QString scheme = dark ? "dark" : "light";
        QApplication::setPalette(fusionPalette(dark));
        found << checkFocusFrame(fusionPalette(dark), scheme);

        for (QWidget *w : windows) {
            found << checkContrast(w, scheme);
        }
    }

    for (QWidget *w : windows) {
        w->show();
        found << checkSizes(w);

        if (w != app) {
            w->hide();
        }
    }

    QSet<QString> used;

    for (const QString &f : found) {
        const QString key = f.section(": ", 0, 0);

        if (lookGaps.contains(key)) {
            used << key;
        } else {
            expect(false, qPrintable(f));
        }
    }

    for (auto it = lookGaps.cbegin(); it != lookGaps.cend(); ++it) {
        expect(used.contains(it.key()), qPrintable(it.key() + ": is listed in lookGaps, but passes now"));
    }

    if (exitCode() == 0) {
        std::printf("a11ycontrast: all checks passed (%d gaps left)\n", int(lookGaps.size()));
    }

    return exitCode();
}
