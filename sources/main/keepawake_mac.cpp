// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <IOKit/pwr_mgt/IOPMLib.h>
#include "keepawake.h"

static IOPMAssertionID assertion = kIOPMNullAssertionID;

bool keepAwakeStart()
{
    if (assertion != kIOPMNullAssertionID) {
        return true;
    }

    if (IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleSystemSleep, kIOPMAssertionLevelOn,
                                    CFSTR("HTTraQt: a mirror is running"), &assertion) != kIOReturnSuccess) {
        assertion = kIOPMNullAssertionID;
    }

    return assertion != kIOPMNullAssertionID;
}

void keepAwakeStop()
{
    if (assertion != kIOPMNullAssertionID) {
        IOPMAssertionRelease(assertion);
        assertion = kIOPMNullAssertionID;
    }
}
