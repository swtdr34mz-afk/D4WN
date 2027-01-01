/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The night look of 4AM, K1T, STIMMBRUCH and the note effects: the neon's bloom over the whole panel (live parts included).
 * Grain, VHS colour shift, torn lines and scratches are gone on purpose (25.12.2026): do not bring them back. */
#pragma once
#include "../Common.h"

using namespace juce;
/* how many pixels of the screen one point has here (Retina: 2): these panels are pictures, and a picture drawn for one pixel a point is
   blurry there (#545) */
inline float nightDensity (Graphics& g) { return jlimit (1.0f, 2.5f, g.getInternalContext().getPhysicalPixelScaleFactor()); }
/* such a picture at its place, one pixel of it on one of the screen */
inline void nightDraw (Graphics& g, const Image& im, Point<float> at, float density)
{
    if (density == 1.0f) { g.drawImageAt (im, (int) at.x, (int) at.y); return; }
    g.drawImageTransformed (im, AffineTransform::scale (1.0f / density).translated (at));
}

/* bloom: a small blurred copy (a quarter at one pixel a point, so the glow is as wide on every screen), added back. */
inline void nightBloom (Image& im, float density = 1.0f)
{
    const int w = im.getWidth(), h = im.getHeight();
    const int qw = jmax (1, roundToInt ((float) w / (4.0f * density))), qh = jmax (1, roundToInt ((float) h / (4.0f * density)));
    Image small (Image::RGB, qw, qh, true);
    { Graphics sg (small); sg.setImageResamplingQuality (Graphics::mediumResamplingQuality); sg.drawImage (im, 0, 0, qw, qh, 0, 0, w, h); }
    Image blur (Image::RGB, qw, qh, true);
    ImageConvolutionKernel k (13);
    k.createGaussianBlur (4.0f);
    k.applyToImage (blur, small, small.getBounds());
    Image big (Image::RGB, w, h, true);
    { Graphics bg (big); bg.setImageResamplingQuality (Graphics::mediumResamplingQuality); bg.drawImage (blur, 0, 0, w, h, 0, 0, qw, qh); }
    Image::BitmapData bd (im, Image::BitmapData::readWrite), add (big, Image::BitmapData::readOnly);
    for (int y = 0; y < h; ++y)
    {
        uint8* q = bd.getLinePointer (y); const uint8* b = add.getLinePointer (y);
        if (bd.pixelStride == add.pixelStride)   /* byte by byte, the compiler takes many at once (0.63 = 161 / 256) */
            for (int x = 0, n = w * bd.pixelStride; x < n; ++x) q[x] = (uint8) jmin (255, q[x] + ((b[x] * 161 + 128) >> 8));
        else
            for (int x = 0; x < w; ++x, q += bd.pixelStride, b += add.pixelStride)
                for (int c = 0; c < 3; ++c) q[c] = (uint8) jmin (255, q[c] + ((b[c] * 161 + 128) >> 8));
    }
}
