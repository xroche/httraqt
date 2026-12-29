// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#import <AppKit/AppKit.h>
#include "foldericon.h"

void setMacFolderIcon(const QString &dir, const QString &icns)
{
    @autoreleasepool {
        NSImage *image = [[NSImage alloc] initWithContentsOfFile:icns.toNSString()];
        if (image != nil) {
            [[NSWorkspace sharedWorkspace] setIcon:image forFile:dir.toNSString() options:0];
        }
    }
}
