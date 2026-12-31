/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A photo of a plugin's panel (ui/PluginPhotos.h): made smaller, and is it worth keeping? Some plugins draw on the graphics card and
 * leave the photo empty, others are still loading. Pure arithmetic, no JUCE: tests/photo_test.cpp. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace photo
{
struct Shot { int w = 0, h = 0; std::vector<uint32_t> px; bool ok() const { return w > 0 && h > 0 && px.size() == (size_t) w * (size_t) h; } };   /* 0xffRRGGBB, row by row */

inline int part (uint32_t p, int shift) { return (int) ((p >> shift) & 255u); }

/* not bigger than most: every new pixel is the mean of those it covers. A small panel stays as it is */
inline Shot shrink (const Shot& s, int mostW, int mostH)
{
    if (! s.ok()) return {};
    const double k = std::min ({ 1.0, (double) mostW / s.w, (double) mostH / s.h });
    if (k >= 1.0) return s;
    Shot o; o.w = std::max (1, (int) std::lround (s.w * k)); o.h = std::max (1, (int) std::lround (s.h * k));
    o.px.resize ((size_t) o.w * (size_t) o.h);
    for (int y = 0; y < o.h; ++y)
    {
        const int y0 = (int) ((int64_t) y * s.h / o.h), y1 = std::max (y0 + 1, (int) ((int64_t) (y + 1) * s.h / o.h));
        for (int x = 0; x < o.w; ++x)
        {
            const int x0 = (int) ((int64_t) x * s.w / o.w), x1 = std::max (x0 + 1, (int) ((int64_t) (x + 1) * s.w / o.w));
            uint64_t r = 0, g = 0, b = 0; const auto n = (uint64_t) (x1 - x0) * (uint64_t) (y1 - y0);
            for (int j = y0; j < y1; ++j)
                for (int i = x0; i < x1; ++i) { const auto p = s.px[(size_t) j * (size_t) s.w + (size_t) i]; r += (uint64_t) part (p, 16); g += (uint64_t) part (p, 8); b += (uint64_t) part (p, 0); }
            o.px[(size_t) y * (size_t) o.w + (size_t) x] = 0xff000000u | (uint32_t) ((r / n) << 16) | (uint32_t) ((g / n) << 8) | (uint32_t) (b / n);
        }
    }
    return o;
}

/* one colour and hardly anything else: black, white, or a window that has not drawn yet */
inline bool empty (const Shot& s)
{
    if (! s.ok() || s.w < 40 || s.h < 24) return true;
    std::vector<int> count (4096, 0);
    auto bin = [] (uint32_t p) { return (part (p, 16) >> 4) << 8 | (part (p, 8) >> 4) << 4 | (part (p, 0) >> 4); };
    for (auto p : s.px) ++count[(size_t) bin (p)];
    const int top = (int) (std::max_element (count.begin(), count.end()) - count.begin());
    /* the mean of the commonest shade, then: how many are clearly another colour? (a soft gradient alone is no panel either) */
    uint64_t r = 0, g = 0, b = 0, n = 0;
    for (auto p : s.px) if (bin (p) == top) { r += (uint64_t) part (p, 16); g += (uint64_t) part (p, 8); b += (uint64_t) part (p, 0); ++n; }
    const int mr = (int) (r / n), mg = (int) (g / n), mb = (int) (b / n);
    size_t other = 0;
    for (auto p : s.px) if (std::max ({ std::abs (part (p, 16) - mr), std::abs (part (p, 8) - mg), std::abs (part (p, 0) - mb) }) > 20) ++other;
    if (other * 200 < s.px.size()) return true;       /* less than half a percent */
    /* pure black or white, and all there is stands in a tenth of it: a strip, caught while it was drawing (seen with OpenGL on Linux) */
    int x0 = s.w, x1 = -1, y0 = s.h, y1 = -1;
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x)
            if (const auto p = s.px[(size_t) y * (size_t) s.w + (size_t) x] & 0xffffffu; p != 0 && p != 0xffffffu)
                { x0 = std::min (x0, x); x1 = std::max (x1, x); y0 = std::min (y0, y); y1 = std::max (y1, y); }
    return (size_t) std::max (0, x1 - x0 + 1) * (size_t) std::max (0, y1 - y0 + 1) * 10 < s.px.size();
}

/* the same picture, but for a meter or a lamp: the panel has finished loading */
inline bool alike (const Shot& a, const Shot& b)
{
    if (! a.ok() || a.w != b.w || a.h != b.h) return false;
    size_t moved = 0;
    for (size_t i = 0; i < a.px.size(); ++i)
        if (std::max ({ std::abs (part (a.px[i], 16) - part (b.px[i], 16)), std::abs (part (a.px[i], 8) - part (b.px[i], 8)), std::abs (part (a.px[i], 0) - part (b.px[i], 0)) }) > 24) ++moved;
    return moved * 50 < a.px.size();        /* less than two percent */
}
}

/* what is on the screen of the plugin's own window (a HWND, an NSView, an X11 window). False: hidden, or something lies over it.
   WinKeys.cpp, MacGrab.mm, XGrab.cpp */
bool grabPanel (void* window, photo::Shot&);
/* any piece of the screen, in its true pixels, whatever is on it: for the self-tests, from any thread. Not on a Mac */
bool grabScreen (int x, int y, int w, int h, photo::Shot&);
/* Windows: a real press of Space, as from the keyboard (self-tests). False: not here */
bool pressRealSpace();
