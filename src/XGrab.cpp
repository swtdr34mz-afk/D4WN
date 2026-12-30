/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Linux: a photo of a plugin's own window (PhotoJudge.h). libX11 is looked for at run time, as JUCE does */
#ifdef __linux__
#include "PhotoJudge.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>

static int noError (Display*, XErrorEvent*) { return 0; }

bool grabPanel (void* window, photo::Shot& s)
{
    static void* lib = dlopen ("libX11.so.6", RTLD_LAZY);
    if (lib == nullptr || window == nullptr) return false;
    auto open = (decltype (&XOpenDisplay)) dlsym (lib, "XOpenDisplay"); auto close = (decltype (&XCloseDisplay)) dlsym (lib, "XCloseDisplay");
    auto attrs = (decltype (&XGetWindowAttributes)) dlsym (lib, "XGetWindowAttributes"); auto image = (decltype (&XGetImage)) dlsym (lib, "XGetImage");
    auto onError = (decltype (&XSetErrorHandler)) dlsym (lib, "XSetErrorHandler");
    if (open == nullptr || close == nullptr || attrs == nullptr || image == nullptr || onError == nullptr) return false;
    auto* d = open (nullptr);
    if (d == nullptr) return false;
    const auto was = onError (noError);     /* (a window that has just gone must not end D4WN) */
    XWindowAttributes a {}; bool good = false;
    if (attrs (d, (Window) window, &a) != 0 && a.map_state == IsViewable && a.width >= 40 && a.height >= 24)
        if (auto* i = image (d, (Window) window, 0, 0, (unsigned) a.width, (unsigned) a.height, AllPlanes, ZPixmap))
        {
            if (i->bits_per_pixel == 32 && i->red_mask == 0xff0000 && i->byte_order == LSBFirst)
            {
                s.w = i->width; s.h = i->height; s.px.resize ((size_t) s.w * (size_t) s.h);
                for (int y = 0; y < s.h; ++y)
                    for (int x = 0; x < s.w; ++x) s.px[(size_t) y * (size_t) s.w + (size_t) x] = 0xff000000u | *(const uint32_t*) (i->data + y * i->bytes_per_line + x * 4);
                good = s.ok();
            }
            i->f.destroy_image (i);
        }
    close (d);
    onError (was);
    return good;
}
#endif
