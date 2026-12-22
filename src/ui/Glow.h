/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Soft light without rings. A faint gradient on a dark screen has only a handful of brightness levels, so it shows as
   bands (and three of them over each other as a pattern of rings). Here every pixel is rounded up or down by chance
   instead: a grain nobody sees, and the light runs out smoothly. */
#pragma once
#include "../Common.h"
#include <map>

namespace glow
{
struct Grain
{
    uint32 x = 0x9e3779b9u;
    float next() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float) (x >> 8) / 16777216.0f; }
};

inline void put (Image::BitmapData& d, int x, int y, Colour c, float a, Grain& r)
{
    auto level = [&] (float v) { return (uint8) jlimit (0, 255, (int) (v * a + r.next())); };
    const uint8 al = level (255.0f);
    PixelARGB p (al, jmin (al, level ((float) c.getRed())), jmin (al, level ((float) c.getGreen())), jmin (al, level ((float) c.getBlue())));
    *(PixelARGB*) d.getPixelPointer (x, y) = p;
}

/* the light a playhead drags behind it: brightest at x, gone at x - len */
inline void trail (Graphics& g, float x, Rectangle<int> area, float len, float peak, Colour c)
{
    const float scale = jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = jmax (4, roundToInt (len * scale)), h = 128;
    static std::map<String, Image> kept;   /* two or three of them, in software memory: safe to keep until the end */
    const String key = String (w) + "/" + String (roundToInt (peak * 1000.0f)) + "/" + c.toString();
    auto it = kept.find (key);
    if (it == kept.end())
    {
        if (kept.size() > 12) kept.clear();
        Image im (Image::ARGB, w + 2, h, true, SoftwareImageType());
        Image::BitmapData d (im, Image::BitmapData::writeOnly);
        Grain r;
        for (int y = 0; y < h; ++y)
            for (int i = 0; i < w; ++i)
            {
                const float t = (float) (i + 1) / (float) w;
                put (d, i + 1, y, c, peak * (0.35f * t * t + 0.65f * t * t * t * t), r);   /* a long thin tail, bright close to the head */
            }
        it = kept.emplace (key, im).first;
    }
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (area);
    const float left = std::round ((x - len) * scale) / scale;
    for (float y = (float) area.getY(); y < (float) area.getBottom(); y += (float) h / scale)
        g.drawImageTransformed (it->second, AffineTransform::scale (1.0f / scale).translated (left - 1.0f / scale, y));
}

/* a haze of round lights (centre and radius as parts of the width / height), drawn once per size */
struct Haze
{
    Image im;
    struct Lamp { float x, y, radius; };
    void draw (Graphics& g, Rectangle<int> area, float scale, Colour c, float peak, const std::vector<Lamp>& lamps)
    {
        const int w = jmax (1, roundToInt ((float) area.getWidth() * scale)), h = jmax (1, roundToInt ((float) area.getHeight() * scale));
        if (! im.isValid() || im.getWidth() != w || im.getHeight() != h)
        {
            im = Image (Image::ARGB, w, h, true, SoftwareImageType());
            Image::BitmapData d (im, Image::BitmapData::writeOnly);
            Grain r;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    float a = 0;
                    for (auto& l : lamps)
                    {
                        const float dx = ((float) x - l.x * (float) w) / (l.radius * (float) w), dy = ((float) y - l.y * (float) h) / (l.radius * (float) w);
                        const float q = 1.0f - dx * dx - dy * dy;
                        if (q > 0) a += peak * q * q;
                    }
                    if (a > 0) put (d, x, y, c, a, r);
                }
        }
        g.drawImage (im, area.toFloat(), RectanglePlacement::stretchToFit);
    }
};
}
