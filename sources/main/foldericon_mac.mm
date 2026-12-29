// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#import <AppKit/AppKit.h>
#include <QString>

// Uses the icon in the app bundle, so a binary outside HTTraQt.app does nothing.
void setMacFolderIcon(const QString &dir)
{
    @autoreleasepool {
        NSString *icns = [[NSBundle mainBundle] pathForResource:@"HTTraQt" ofType:@"icns"];
        NSImage *image = icns != nil ? [[NSImage alloc] initWithContentsOfFile:icns] : nil;
        if (image != nil) {
            [[NSWorkspace sharedWorkspace] setIcon:image forFile:dir.toNSString() options:0];
        }
    }
}
