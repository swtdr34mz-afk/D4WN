/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A photo of a plugin's view (PhotoJudge.h). The view draws itself into a picture: nobody looks at the screen, so macOS never asks
 * for the right to record it. A view that draws on the graphics card stays empty here, and an empty photo is thrown away. */
#import <Cocoa/Cocoa.h>
#include "PhotoJudge.h"

bool grabPanel (void* window, photo::Shot& s)
{
    @autoreleasepool
    {
        NSView* v = (NSView*) window;
        if (v == nil || [v window] == nil || ! [[v window] isVisible] || [v isHiddenOrHasHiddenAncestor]) return false;
        const NSRect r = [v bounds];
        if (r.size.width < 40 || r.size.height < 24 || r.size.width > 8000 || r.size.height > 8000) return false;
        NSBitmapImageRep* rep = [v bitmapImageRepForCachingDisplayInRect: r];
        if (rep == nil) return false;
        [v cacheDisplayInRect: r toBitmapImageRep: rep];
        CGImageRef img = [rep CGImage];
        if (img == nullptr) return false;
        s.w = (int) CGImageGetWidth (img); s.h = (int) CGImageGetHeight (img);
        if (s.w <= 0 || s.h <= 0) return false;
        s.px.assign ((size_t) s.w * (size_t) s.h, 0xff000000u);
        CGColorSpaceRef rgb = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
        CGContextRef c = CGBitmapContextCreate (s.px.data(), (size_t) s.w, (size_t) s.h, 8, (size_t) s.w * 4, rgb, (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGColorSpaceRelease (rgb);
        if (c == nullptr) return false;
        CGContextDrawImage (c, CGRectMake (0, 0, s.w, s.h), img);
        CGContextRelease (c);
        return s.ok();
    }
}
