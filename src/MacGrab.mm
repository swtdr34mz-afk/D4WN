/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A photo of a plugin's view (PhotoJudge.h). First the view draws itself into a picture: nobody looks at the screen. A view that draws on the
 * graphics card (Metal, OpenGL: most big makers) or lives in a process of its own (Audio Units v3) stays empty there. Then the window server is
 * asked for D4WN's OWN window and nothing else: "apps can freely record the contents of their own windows" (Apple, WWDC 2019, Advances in macOS
 * Security), so macOS does not ask for the right to record the screen. Never ScreenCaptureKit here: any call to it makes that question come up.
 * Not from macOS 27 on, where that old function behaves differently: there such a panel stays without a photo, as before. */
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include "PhotoJudge.h"

static bool intoShot (CGImageRef img, photo::Shot& s)
{
    s.px.clear(); s.w = s.h = 0;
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

static bool fromOwnWindow (NSView* v, photo::Shot& s)
{
    if ([[NSProcessInfo processInfo] operatingSystemVersion].majorVersion >= 27) return false;
    NSWindow* w = [v window];
    const NSRect r = [v bounds], seen = [v visibleRect];
    if (w == nil || [w windowNumber] <= 0 || seen.size.width < r.size.width - 2 || seen.size.height < r.size.height - 2) return false;      /* cut off: half a panel is no photo */
    /* (looked up by its name: newer SDKs do not let one call it any more) */
    typedef CGImageRef (*Create) (CGRect, uint32_t, uint32_t, uint32_t);
    static Create create = (Create) dlsym (RTLD_DEFAULT, "CGWindowListCreateImage");
    if (create == nullptr || [[NSScreen screens] count] == 0) return false;
    const NSRect at = [w convertRectToScreen: [v convertRect: r toView: nil]];
    const CGFloat top = NSMaxY ([[[NSScreen screens] objectAtIndex: 0] frame]);      /* (here y goes down from the top of the first screen) */
    CGImageRef img = create (CGRectMake (at.origin.x, top - NSMaxY (at), at.size.width, at.size.height), 1u << 3 /* only this window */, (uint32_t) [w windowNumber], 1u << 0 | 1u << 3 /* no frame, its true pixels */);
    const bool ok = intoShot (img, s);
    if (img != nullptr) CGImageRelease (img);
    return ok;
}

bool grabPanel (void* window, photo::Shot& s)
{
    @autoreleasepool
    {
        NSView* v = (NSView*) window;
        if (v == nil || [v window] == nil || ! [[v window] isVisible] || [v isHiddenOrHasHiddenAncestor]) return false;
        const NSRect r = [v bounds];
        if (r.size.width < 40 || r.size.height < 24 || r.size.width > 8000 || r.size.height > 8000) return false;
        NSBitmapImageRep* rep = [v bitmapImageRepForCachingDisplayInRect: r];
        bool drawn = false;
        if (rep != nil)
        {
            [v cacheDisplayInRect: r toBitmapImageRep: rep];
            drawn = intoShot ([rep CGImage], s);
        }
        if (drawn && ! photo::empty (s)) return true;
        photo::Shot own;
        if (fromOwnWindow (v, own) && ! photo::empty (own)) { s = std::move (own); return true; }
        return drawn;
    }
}
