/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* How much smaller a plugin's fixed panel may be drawn so that it fits. A plugin of somebody else gets only scales that
 * leave it whole pixels: one that rounds its size up in one place and down in another writes past its own picture
 * otherwise (Addictive Drums 2 at 0.8519: a picture of 1236 x 736 with room for one line less, and the graphics driver took D4WN down).
 * So: steps of an eighth, which a float holds exactly, and only those where width and height come out whole.
 * Pure arithmetic, no JUCE: tests/plugfit_test.cpp. */
#pragma once
#include <cmath>
#include <algorithm>

namespace plugfit
{
struct Fit { float user = 1.0f; float needH = 0; };      /* user: for setScaleFactor, 0: nothing sensible fits; needH: the height in pixels that would do then (0: none) */

/* the factor that gives exactly this scale once it is multiplied by the screen's own (as the host code does) */
inline float exact (float want, float native)
{
    float u = want / native;
    for (float t : { u, std::nextafter (u, 0.0f), std::nextafter (u, 9.0f) }) if (native * t == want) return t;
    return u;
}
inline bool whole (double x) { return std::abs (x - std::round (x)) < 1.0e-4; }

/* w, h: the panel at full size, in pixels of the screen, drawn at the screen's scale 'native'; roomW, roomH: pixels too */
inline Fit into (int w, int h, float native, float roomW, float roomH, bool must = false)      /* must: a window bigger than the screen helps nobody, then the nearest eighth */
{
    if (w <= 0 || h <= 0 || native <= 0.0f || (w <= roomW && h <= roomH)) return {};
    const double bw = (double) w / native, bh = (double) h / native;      /* at scale 1 */
    const double ideal = std::min (roomW / bw, roomH / bh);
    for (int k = (int) std::floor (native * 8.0f); k >= 1; --k)
    {
        const double e = k / 8.0;
        if (e >= native || e > ideal || ! whole (bw * e) || ! whole (bh * e)) continue;
        if (e < 0.7 * ideal || e < 0.4) break;       /* far smaller than there is room for: better more room */
        return { exact ((float) e, native), 0 };
    }
    if (must) return { exact ((float) std::max (0.5, std::floor (ideal * 8.0) / 8.0), native), 0 };
    for (int k = std::max (4, (int) std::floor (ideal * 8.0)); k <= (int) std::ceil (native * 8.0f); ++k)
    {
        const double e = std::min (k / 8.0, (double) native);
        if (e > ideal && whole (bw * e) && whole (bh * e) && bw * e <= roomW) return { 0.0f, (float) (bh * e) };
    }
    return { 0.0f, 0.0f };
}
}
