/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE FILM's eye and hand on the X server (Film.cpp). Its own file: X11's names and JUCE's do not go together */
#if D4WN_FILM
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <cstdint>
#include <cstring>
#include <vector>
namespace filmx
{
static Display* d = nullptr;
bool open() { d = XOpenDisplay (nullptr); return d != nullptr; }
void sync() { XSync (d, False); }
void hand (int x, int y) { XTestFakeMotionEvent (d, -1, x, y, 0); XFlush (d); }
void button (int b, bool down) { XTestFakeButtonEvent (d, (unsigned) b, down ? True : False, 0); XFlush (d); }
void wheel (int n) { for (int i = 0; i < (n < 0 ? -n : n); ++i) { const unsigned b = n > 0 ? 4 : 5; XTestFakeButtonEvent (d, b, True, 0); XTestFakeButtonEvent (d, b, False, 0); } XFlush (d); }
void key (const char* name, bool down) { const auto s = XStringToKeysym (name); if (s != NoSymbol) XTestFakeKeyEvent (d, XKeysymToKeycode (d, s), down ? True : False, 0); XFlush (d); }
bool grab (int w, int h, std::vector<uint8_t>& out)
{
    auto* im = XGetImage (d, DefaultRootWindow (d), 0, 0, (unsigned) w, (unsigned) h, AllPlanes, ZPixmap);
    if (im == nullptr) return false;
    out.resize ((size_t) w * (size_t) h * 4);
    for (int y = 0; y < h; ++y) std::memcpy (out.data() + (size_t) y * (size_t) w * 4, im->data + y * im->bytes_per_line, (size_t) w * 4);
    XDestroyImage (im); return true;
}
}
#endif
