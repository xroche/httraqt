// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "options.h"

static int failures = 0;

static void expectInt(cOptions &o, const char *name, int expected)
{
    int n = 12345;
    o.GetProfile(name, n);

    if (n != expected) {
        std::printf("FAIL: int %s = %d, expected %d\n", name, n, expected);
        failures++;
    }
}

static void expectFloat(cOptions &o, const char *name, float expected)
{
    float f = 12345;
    o.GetProfile(name, f);

    if (f != expected) {
        std::printf("FAIL: float %s = %g, expected %g\n", name, f, expected);
        failures++;
    }
}

int main()
{
    cOptions o;
    o.initOptions();

    expectInt(o, "Depth", -1);
    expectInt(o, "Test", 0);
    expectInt(o, "NoSuchOption", 0);
    expectFloat(o, "MaxRate", -1);
    expectFloat(o, "NoSuchOption", -1);

    cOptions::prOptions["Sockets"] = QString("6");
    expectInt(o, "Sockets", 6);
    cOptions::prOptions["Sockets"] = QString("garbage");
    expectInt(o, "Sockets", 0);
    cOptions::prOptions["MaxHtml"] = QString("garbage");
    expectFloat(o, "MaxHtml", -1);
    cOptions::prOptions["MaxHtml"] = 2.5f;
    expectFloat(o, "MaxHtml", 2.5f);

    return failures != 0;
}
