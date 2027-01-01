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
    /* back to full size and added, in one go: each small row is stretched once, then two of them are mixed for every line (bytes, the compiler
       takes many at once: on a Retina screen that is four times the pixels) */
    Image::BitmapData bd (im, Image::BitmapData::readWrite), sb (blur, Image::BitmapData::readOnly);
    const int st = bd.pixelStride, n = w * st;
    std::vector<uint8> rows ((size_t) (n * qh));
    const float fx = (float) qw / (float) w, fy = (float) qh / (float) h;
    for (int x = 0; x < w; ++x)
    {
        const float sx = jlimit (0.0f, (float) (qw - 1), ((float) x + 0.5f) * fx - 0.5f);
        const int a = (int) sx, b = jmin (qw - 1, a + 1), t = (int) ((sx - (float) a) * 256.0f);
        for (int y = 0; y < qh; ++y)
        {
            const uint8 *pa = sb.getPixelPointer (a, y), *pb = sb.getPixelPointer (b, y); uint8* to = rows.data() + (size_t) (y * n + x * st);
            for (int c = 0; c < 3; ++c) to[c] = (uint8) ((pa[c] * (256 - t) + pb[c] * t) >> 8);
        }
    }
    for (int y = 0; y < h; ++y)
    {
        const float sy = jlimit (0.0f, (float) (qh - 1), ((float) y + 0.5f) * fy - 0.5f);
        const int a = (int) sy, t = (int) ((sy - (float) a) * 256.0f) * 161 / 256, u = 161 - t;      /* (0.63 = 161 / 256) */
        const uint8 *pa = rows.data() + (size_t) (a * n), *pb = rows.data() + (size_t) (jmin (qh - 1, a + 1) * n);
        uint8* q = bd.getLinePointer (y);
        for (int x = 0; x < n; ++x) q[x] = (uint8) jmin (255, q[x] + ((pa[x] * u + pb[x] * t + 128) >> 8));
    }
}
