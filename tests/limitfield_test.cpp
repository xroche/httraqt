// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <utility>
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QLocale>
#include "limitfield.h"
#include "onewordfield.h"
#include "textlines.h"
#include "ui_OptionsFlow.h"
#include "ui_OptionsLimits.h"
#include <httrack-library.h>
#include <htsglobal.h>
#include <htsopt.h>

static int failures = 0;

static void expectSame(const char *what, double bytes, double mb, const QString &text)
{
    const double back = readLimit(text);

    if (back != mb) {
        std::printf("FAIL: %s %.17g bytes: shown as \"%s\", read back as %.17g MB, expected %.17g\n",
                    what, bytes, qPrintable(text), back, mb);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // Run with LC_ALL=fr_FR.UTF-8: the system's "," still works when the GUI language is English.
    if (argc > 1 && qstrcmp(argv[1], "--system-comma") == 0) {
        if (QLocale::system().decimalPoint() != ',') {
            std::printf("SKIP: the system locale %s has no decimal comma\n", qPrintable(QLocale::system().name()));
            return 0;
        }

        QLocale::setDefault(QLocale::English);
        QLineEdit field;
        setLimitValidator(field);
        QString typed("0,5");
        int pos = typed.size();

        if (readLimit(typed) != 0.5 || field.validator()->validate(typed, pos) != QValidator::Acceptable) {
            std::printf("FAIL: \"0,5\" in English on a %s system reads as %.17g\n", qPrintable(QLocale::system().name()), readLimit(typed));
            return 1;
        }

        std::printf("limitfield --system-comma: passed\n");
        return 0;
    }

    // Each limit, shown and then read back with no edit, must give the same MB value.
    for (double bytes : {100000.0, 50.0, 0.0, 3e8, 9007199254740991.0, -1.0}) {
        const double mb = bytes < 0 ? -1.0 : bytes / 1048576.0;

        QComboBox box;
        box.setEditable(true);
        // The MaxRate items, as in optionslimits.cpp.
        box.insertItems(0, {"", "0.0001", "0.001", "0.01", "0.1", "0.5", "1", "5", "20", "50", "75", "100", "250"});
        setLimit(box, mb);
        expectSame("combo", bytes, mb, box.currentText());

        QLineEdit edit;
        setLimit(edit, mb);
        expectSame("line edit", bytes, mb, edit.text());
    }

    // The decimal sign is "." or the locale's, and a group separator is never read, so "1,000" is 1 or unread.
    struct {
        QLocale::Language language;
        const char *text;
        double mb;
    } const commas[] = {
        {QLocale::French, "1,5", 1.5}, {QLocale::French, "1,000", 1}, {QLocale::French, "2.5", 2.5},
        {QLocale::French, "1.000,5", -1.0}, {QLocale::French, "1\u202f000", -1.0}, {QLocale::French, "1,,5", -1.0},
        {QLocale::English, "1,5", -1.0}, {QLocale::English, "1,000", -1.0}, {QLocale::English, "1.000", 1},
        {QLocale::English, "10MB", -1.0}, {QLocale::English, "1.2.3", -1.0}, {QLocale::English, "-1", -1.0},
        {QLocale::German, "1.000", 1}, {QLocale::German, "1,25", 1.25},
    };

    for (const auto &c : commas) {
        QLocale::setDefault(QLocale(c.language));
        const QString text = QString::fromUtf8(c.text);

        if (readLimit(text) != c.mb) {
            std::printf("FAIL: \"%s\" in %s reads as %.17g MB, expected %.17g\n", c.text, qPrintable(QLocale().name()), readLimit(text), c.mb);
            failures++;
        }

        // The field takes exactly what readLimit() reads.
        QLineEdit field;
        setLimitValidator(field);
        QString typed = text;
        int pos = typed.size();
        const bool taken = field.validator()->validate(typed, pos) != QValidator::Invalid;

        if (taken != (c.mb != -1.0)) {
            std::printf("FAIL: the field %s \"%s\" in %s\n", taken ? "takes" : "refuses", c.text, qPrintable(QLocale().name()));
            failures++;
        }
    }

    // A lone decimal sign is taken while typing, but reads as unset.
    for (const auto &[language, sign] : {std::pair{QLocale::English, "."}, std::pair{QLocale::French, ","}}) {
        QLocale::setDefault(QLocale(language));
        QLineEdit field;
        setLimitValidator(field);
        QString typed(sign);
        int pos = 1;
        const QValidator::State state = field.validator()->validate(typed, pos);

        if (state != QValidator::Acceptable || readLimit(typed) != -1.0) {
            std::printf("FAIL: a lone \"%s\" in %s gives state %d and reads as %.17g\n", sign, qPrintable(QLocale().name()), state, readLimit(typed));
            failures++;
        }
    }

    QLocale::setDefault(QLocale::c());

    // A From or bind field takes one word that cannot read as an option.
    QLineEdit word;
    setOneWordField(word);
    for (const char *text : {"me@example.com", "::1", "a-b", ""}) {
        QString s(text);
        int pos = s.size();
        if (word.validator()->validate(s, pos) == QValidator::Invalid) {
            std::printf("FAIL: one-word field refuses \"%s\"\n", text);
            failures++;
        }
    }
    for (const char *text : {"-x", "a b", "a\"b", "a\tb"}) {
        QString s(text);
        int pos = s.size();
        if (word.validator()->validate(s, pos) != QValidator::Invalid) {
            std::printf("FAIL: one-word field takes \"%s\"\n", text);
            failures++;
        }
    }
    if (word.maxLength() != HTS_FROMEMAIL_MAXSIZE - 1) {
        std::printf("FAIL: one-word field length %d\n", word.maxLength());
        failures++;
    }

    // A WinHTTrack value shows one header per line and saves back as it was.
    QPlainTextEdit headers;
    headers.setPlainText("X-A: 1\r\nX-B: 2");
    if (headers.toPlainText() != "X-A: 1\nX-B: 2" || textLines(headers) != "X-A: 1\r\nX-B: 2") {
        std::printf("FAIL: headers box shows \"%s\"\n", qPrintable(headers.toPlainText()));
        failures++;
    }

    // An engine default shows in grey while the field is empty, and writes nothing.
    const struct {
        double value;
        const char *text;
    } cues[] = {{9999, "9999"}, {12345678, "12345678"}, {1.0 / 3, "0.333"}, {100000 / 1048576.0, "0.0954"}, {2.5, "2.5"}, {1e10, "10000000000"}};

    for (const auto &c : cues) {
        if (defaultCueText(c.value) != c.text) {
            std::printf("FAIL: default %.17g shown as \"%s\", expected \"%s\"\n", c.value, qPrintable(defaultCueText(c.value)), c.text);
            failures++;
        }
    }

    httrackp *const defaults = hts_create_opt();
    QWidget enginePage;
    Ui::limitsForm engine;
    engine.setupUi(&enginePage);
    setLimitsCues(engine, *defaults);
    if (engine.comboMaxTransf->lineEdit()->placeholderText() != "0.0954") {
        std::printf("FAIL: the engine rate default shows \"%s\"\n", qPrintable(engine.comboMaxTransf->lineEdit()->placeholderText()));
        failures++;
    }

    // A typed rate keeps every digit, even where the grey default is rounded.
    setLimit(*engine.comboMaxTransf, readLimit("0.09536743"));
    if (engine.comboMaxTransf->currentText() != "0.09536743" || readLimit(engine.comboMaxTransf->currentText()) != 0.09536743) {
        std::printf("FAIL: a typed 0.09536743 MB/s shows \"%s\"\n", qPrintable(engine.comboMaxTransf->currentText()));
        failures++;
    }

    defaults->depth = 11;
    defaults->extdepth = 12;
    defaults->maxrate = 2.5 * 1048576;
    defaults->maxconn = 1.5f;
    defaults->maxlink = 13;
    defaults->timeout = 14;
    defaults->retry = 15;
    defaults->max_retry_after = 16;
    defaults->maxsoc = 17;

    QWidget limitsPage;
    Ui::limitsForm limits;
    limits.setupUi(&limitsPage);
    limits.comboMaxDep->setEditText("2");
    setLimitsCues(limits, *defaults);
    QWidget flowPage;
    Ui::flowForm flow;
    flow.setupUi(&flowPage);
    if (!flow.labelConn->isEditable()) {
        std::printf("FAIL: Connections cannot be typed in, so it cannot show a default\n");
        return 1;
    }
    setFlowCues(flow, *defaults);

    const struct {
        QLineEdit *field;
        const char *cue;
    } fields[] = {{limits.comboMaxDep->lineEdit(), "11"}, {limits.comboMaxExtDep->lineEdit(), "12"},
        {limits.comboMaxTransf->lineEdit(), "2.5"}, {limits.comboMaxConn->lineEdit(), "1.5"},
        {limits.comboMaxLinks->lineEdit(), "13"},
        {flow.labelTimeout->lineEdit(), "14"}, {flow.labelRetries->lineEdit(), "15"}, {flow.editMaxRetryAfter, "16"},
        {flow.labelConn->lineEdit(), "17"}
    };

    for (const auto &f : fields) {
        if (f.field->placeholderText() != f.cue) {
            std::printf("FAIL: %s shows \"%s\", expected \"%s\"\n", qPrintable(f.field->parent()->objectName()),
                        qPrintable(f.field->placeholderText()), f.cue);
            failures++;
        }
    }

    if (limits.comboMaxDep->currentText() != "2") {
        std::printf("FAIL: the cue replaced the depth \"%s\"\n", qPrintable(limits.comboMaxDep->currentText()));
        failures++;
    }

    hts_free_opt(defaults);

    return failures != 0;
}
