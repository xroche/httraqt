// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks text and focus ring contrast on Fusion, light and dark (WCAG 1.4.3, 1.4.11), and controls shrunk below 24 px (2.5.8).

#include <cmath>
#include <cstdio>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFocusFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>
#include "check.h"
#include "a11ywindows.h"

// Which colour pairs or controls may fail for now, and why? A colour-pair key covers the controls that keep Qt's colours.
static const QMap<QString, QString> lookGaps = {
    {"dark HighlightedText on Highlight", "Qt's own selection colours, which the app does not set"},
    {"light HighlightedText on Highlight", "Qt's own selection colours, which the app does not set"},
    {"dark AboutDialog::label link", "Qt's dark link colour, which the app does not set"},
    {"dark AboutDialog::label_3 link", "Qt's dark link colour, which the app does not set"},
    {"light PlaceholderText on Base", "Qt's half-transparent placeholder, which the app does not recolour yet"},
};

// Returns Qt's Fusion palette, copied from qt_fusionPalette() in Qt 6.8, because offscreen Qt never turns dark.
// Offscreen Qt has no dark Fusion palette, so only the light colours can be checked against Qt.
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
    return (qMax(l1, l2) + 0.05) / (qMin(l1, l2) + 0.05);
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
        struct Ink {
            QColor colour;
            QString text;
            bool link;
        };
        QList<Ink> inks; // colours set in rich text

        if (const QLabel *l = qobject_cast<QLabel *>(w)) {
            if (l->text().trimmed().isEmpty()) {
                continue;
            }

            pairs << qMakePair(l->foregroundRole(), around);

            if (l->textFormat() == Qt::RichText || (l->textFormat() == Qt::AutoText && Qt::mightBeRichText(l->text()))) {
                QTextDocument doc;
                doc.setHtml(l->text());

                for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
                    for (auto it = b.begin(); !it.atEnd(); ++it) {
                        const QTextCharFormat cf = it.fragment().charFormat();

                        // A link takes the Link colour of the palette in use when the text is set, and keeps it.
                        if (cf.foreground().style() != Qt::NoBrush) {
                            inks << Ink{cf.foreground().color(), it.fragment().text(), cf.isAnchor()};
                        } else if (cf.isAnchor()) {
                            pairs << qMakePair(QPalette::Link, around);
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

            const QPalette app = QApplication::palette();
            const bool own = pal.color(QPalette::Active, p.first) != app.color(QPalette::Active, p.first)
                             || pal.color(QPalette::Active, p.second) != app.color(QPalette::Active, p.second);
            const QString pair = QString(roleName(p.first)) + " on " + roleName(p.second);

            if (c < need) { // a control with its own colours gets its own key
                found << QString("%1 %2: %3 has %4:1, needs %5:1").arg(scheme, own ? a11yKey(w) + " " + pair : pair, a11yKey(w))
                      .arg(c, 0, 'f', 2).arg(need);
            }
        }

        for (const auto &ink : inks) {
            const double c = contrast(ink.colour, pal.color(QPalette::Active, around));

            if (c < need) {
                found << QString("%1 %2: \"%3\" in %4 has %5:1, needs %6:1").arg(scheme, a11yKey(w) + (ink.link ? " link" : ""), ink.text, ink.colour.name())
                      .arg(c, 0, 'f', 2).arg(need);
            }
        }
    }

    return found;
}

// Checks the focus ring, drawn in WindowText around a control, against the backgrounds it sits on. It needs 3:1.
static QStringList checkRingColour(const QPalette &pal, const QString &scheme)
{
    QStringList found;

    for (QPalette::ColorRole r : {QPalette::Window, QPalette::Base}) {
        const double c = contrast(pal.color(QPalette::WindowText), pal.color(r));

        if (c < 3.0) {
            found << QString("%1 focus ring on %2: has %3:1, needs 3:1").arg(scheme, roleName(r)).arg(c, 0, 'f', 2);
        }
    }

    return found;
}

// Is a focus ring shown anywhere in the window @p top?
static bool anyRing(const QWidget *top)
{
    for (const QFocusFrame *f : top->findChildren<QFocusFrame *>()) {
        if (f->isVisible()) {
            return true;
        }
    }

    return false;
}

// Tabs to @p target in its shown window, and returns a failure unless all four sides of its ring are WindowText.
static QStringList ringGap(QWidget *target, const QPalette &pal, const QString &scheme)
{
    target->clearFocus(); // focus must move, or no FocusIn arrives
    target->setFocus(Qt::TabFocusReason);
    QApplication::processEvents();
    QWidget *top = target->window();

    if (!top->isActiveWindow() || !target->hasFocus()) {
        return {scheme + " focus ring: " + a11yKey(target) + " cannot take focus in an inactive window"};
    }

    const QImage img = top->grab().toImage();
    const QRect r(target->mapTo(top, QPoint(0, 0)), target->size());
    const QList<QPoint> sides = {QPoint(r.left() - 1, r.center().y()), QPoint(r.right() + 1, r.center().y()),
                                 QPoint(r.center().x(), r.top() - 1), QPoint(r.center().x(), r.bottom() + 1)
                                };
    QStringList missing;

    for (int i = 0; i < sides.size(); ++i) {
        if (img.pixelColor(sides[i]) != pal.color(QPalette::WindowText)) {
            missing << QStringList({"left", "right", "top", "bottom"})[i];
        }
    }

    if (missing.isEmpty()) {
        return {};
    }

    return {scheme + " focus ring: Tab to " + a11yKey(target) + " shows no ring on its " + missing.join(", ") + " side"};
}

// Checks that keyboard focus rings a control of the shown window @p top in WindowText until focus is lost or clicked.
static QStringList checkRing(QWidget *top, const QPalette &pal, const QString &scheme)
{
    QStringList found;
    QList<QWidget *> stops;

    for (QWidget *w = top->nextInFocusChain(); w != top && stops.size() < 2; w = w->nextInFocusChain()) {
        if (w->isVisible() && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus) && !w->isWindow()
                && w != QApplication::focusWidget()) { // focus must move, or no FocusIn arrives
            stops << w;
        }
    }

    if (!top->isActiveWindow() || stops.size() < 2) {
        return {scheme + " focus ring: the window is not active or has no two Tab stops"};
    }

    const auto ring = [top]() -> QFocusFrame * {
        for (QFocusFrame *f : top->findChildren<QFocusFrame *>()) {
            if (f->isVisible() && f->widget() == QApplication::focusWidget()) {
                return f;
            }
        }
        return nullptr;
    };
    found << ringGap(stops[0], pal, scheme);
    stops[1]->setFocus(Qt::PopupFocusReason); // as when a popup closes
    QApplication::processEvents();

    if (ring() == nullptr) {
        found << scheme + " focus ring: lost when focus comes back from a popup";
    }

    stops[0]->setFocus(Qt::MouseFocusReason);
    QApplication::processEvents();

    if (anyRing(top)) {
        found << scheme + " focus ring: a mouse click on " + a11yKey(stops[0]) + " leaves a ring";
    }

    stops[1]->setFocus(Qt::PopupFocusReason);
    QApplication::processEvents();

    if (anyRing(top)) {
        found << scheme + " focus ring: a popup after a click shows a ring";
    }

    stops[0]->setFocus(Qt::TabFocusReason);
    stops[0]->clearFocus();
    QApplication::processEvents();

    if (anyRing(top)) {
        found << scheme + " focus ring: stays when no control has focus";
    }

    return found;
}

// Checks the shown window @p top for controls laid out below both 24 px and Qt's size hint.
// Qt's default sizes are exempt, as WCAG exempts the user agent's, so only a size the app forces fails.
static QStringList checkSizes(QWidget *top)
{
    QStringList found;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        if (w->window() != top || !w->isVisible() || !(w->focusPolicy() & Qt::TabFocus) || w->objectName().startsWith("qt_")
                || !(qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w)
                     || qobject_cast<QAbstractSpinBox *>(w))) {
            continue;
        }

        // An editable combo box is measured whole, because macOS draws its line edit shorter inside it.
        if (qobject_cast<QLineEdit *>(w) && qobject_cast<QComboBox *>(w->parentWidget())) {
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
    QVBoxLayout *rows = new QVBoxLayout(&probe);
    QHBoxLayout *row = new QHBoxLayout;
    QHBoxLayout *sizeRow = new QHBoxLayout; // apart, so a narrow screen does not squeeze the other probes
    rows->addLayout(row);
    rows->addLayout(sizeRow);
    QPalette grey = probe.palette();
    grey.setColor(QPalette::WindowText, QColor(0x88, 0x88, 0x88)); // 3.1:1 on Fusion's light window, so it fails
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
    QLabel *medium = new QLabel("Medium"); // 14 pt is large only in bold
    medium->setObjectName("medium");
    medium->setPalette(grey);
    QFont mediumFont = medium->font();
    mediumFont.setPointSize(14);
    medium->setFont(mediumFont);
    QLabel *bold = new QLabel("Bold"); // passes
    bold->setObjectName("bold");
    bold->setPalette(grey);
    mediumFont.setBold(true);
    bold->setFont(mediumFont);
    QWidget *panel = new QWidget; // a Base background: 4.6:1 there, 4.1:1 on the window
    panel->setAutoFillBackground(true);
    panel->setBackgroundRole(QPalette::Base);
    QLabel *onBase = new QLabel("On base", panel);
    onBase->setObjectName("onBase");
    QPalette mid = onBase->palette();
    mid.setColor(QPalette::WindowText, QColor(0x75, 0x75, 0x75));
    onBase->setPalette(mid);
    QPushButton *dim = new QPushButton("Dim");
    dim->setObjectName("dim");
    QPalette dimText = dim->palette();
    dimText.setColor(QPalette::ButtonText, QColor(0xaa, 0xaa, 0xaa));
    dim->setPalette(dimText);
    QLineEdit *field = new QLineEdit("Field");
    field->setObjectName("field");
    QPalette fieldText = field->palette();
    fieldText.setColor(QPalette::Text, QColor(0xaa, 0xaa, 0xaa));
    field->setPalette(fieldText);
    QPushButton *tiny = new QPushButton("Tiny");
    tiny->setObjectName("tiny");
    tiny->setFixedSize(40, 16);
    QPushButton *narrow = new QPushButton("Narrow");
    narrow->setObjectName("narrow");
    narrow->setFixedSize(16, 30);
    QComboBox *squashed = new QComboBox;
    squashed->setObjectName("squashed");
    squashed->setEditable(true);
    squashed->setFixedSize(120, 16);
    row->addWidget(faint);
    row->addWidget(big);
    row->addWidget(inked);
    row->addWidget(medium);
    row->addWidget(bold);
    row->addWidget(panel);
    row->addWidget(dim);
    row->addWidget(field);
    sizeRow->addWidget(tiny);
    sizeRow->addWidget(narrow);
    sizeRow->addWidget(squashed);
    probe.resize(probe.sizeHint()); // show() alone caps a window at 2/3 of the screen, which squeezes the probes
    probe.show();
    const QStringList probeLines = checkContrast(&probe, "light") + checkSizes(&probe);
    QStringList probeKeys = a11yKeysOf(probeLines);
    probeKeys.removeDuplicates();
    const QStringList wantKeys = {"QDialog::narrow", "QDialog::squashed", "QDialog::tiny", "light HighlightedText on Highlight",
                                  "light QDialog::dim ButtonText on Button", "light QDialog::faint WindowText on Window",
                                  "light QDialog::field Text on Base", "light QDialog::inked",
                                  "light QDialog::medium WindowText on Window"};
    expect(probeKeys == wantKeys, qPrintable("the probe flags its bad controls: " + probeLines.join("; ")));
    QPalette pale = fusionPalette(false);
    pale.setColor(QPalette::WindowText, QColor(150, 150, 150)); // 2.96:1 on white, just below 3:1
    expect(checkRingColour(pale, "light").size() == 2, "a pale focus ring is flagged");
    probe.hide();

    QTemporaryDir dir;
    QStringList found;

    for (bool dark : {false, true}) {
        const QString scheme = dark ? "dark" : "light";
        const QPalette pal = fusionPalette(dark);
        QApplication::setPalette(pal);
        // Each scheme builds its own windows, because rich text keeps the link colour it was set with.
        HTTraQt *app = new HTTraQt(0, Qt::Window);
        app->initOptions();
        const QList<QWidget *> windows = a11yWindows(app, dir.path());
        QApplication::processEvents(); // a palette reaches widgets through the event loop
        expect(app->palette().color(QPalette::Window) == pal.color(QPalette::Window)
               && windows.last()->palette().color(QPalette::Text) == pal.color(QPalette::Text),
               qPrintable("the windows use the " + scheme + " palette"));
        found << checkRingColour(pal, scheme);
        app->show();
        app->activateWindow();
        QApplication::processEvents();
        found << checkRing(app, pal, scheme);

        bool boxChecked = false;

        for (QWidget *w : windows) { // a button box has no margins, so its buttons show whether a parent clips the ring
            QDialogButtonBox *box = w->findChild<QDialogButtonBox *>();

            if (box != nullptr && box->window() == w) {
                w->show();
                w->activateWindow();
                expect(waitFor([w] { return QApplication::activeWindow() == w; }), "the dialog becomes active");
                found << ringGap(box->buttons().constFirst(), pal, scheme);
                w->hide();
                boxChecked = true;
                break;
            }
        }

        expect(boxChecked, "a dialog button gets its ring checked");

        app->hide();

        for (QWidget *w : windows) {
            found << checkContrast(w, scheme);

            if (!dark) {
                w->show();
                found << checkSizes(w);
                w->hide();
            }
        }

        delete app;
    }

    a11yExpectGaps(found, lookGaps);

    if (exitCode() == 0) {
        std::printf("a11ycontrast: all checks passed (%d gaps left)\n", int(lookGaps.size()));
    }

    return exitCode();
}
