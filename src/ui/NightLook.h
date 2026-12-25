/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The night look of 4AM, K1T, STIMMBRUCH and the note effects: the neon's bloom over the whole panel (live parts included).
 * Grain, VHS colour shift, torn lines and scratches are gone on purpose (25.12.2026): do not bring them back. */
#pragma once
#include "../Common.h"

using namespace juce;
/* bloom: a quarter-size blurred copy, added back. */
inline void nightBloom (Image& im)
{
    const int w = im.getWidth(), h = im.getHeight();
    Image::BitmapData bd (im, Image::BitmapData::readWrite);
    auto px = [&bd] (int x, int y) { return reinterpret_cast<PixelRGB*> (bd.getPixelPointer (x, y)); };
    const int qw = jmax (1, w / 4), qh = jmax (1, h / 4);
    Image small (Image::RGB, qw, qh, true);
    { Graphics sg (small); sg.setImageResamplingQuality (Graphics::mediumResamplingQuality); sg.drawImage (im, 0, 0, qw, qh, 0, 0, w, h); }
    Image blur (Image::RGB, qw, qh, true);
    ImageConvolutionKernel k (13);
    k.createGaussianBlur (4.0f);
    k.applyToImage (blur, small, small.getBounds());
    Image big (Image::RGB, w, h, true);
    { Graphics bg (big); bg.setImageResamplingQuality (Graphics::mediumResamplingQuality); bg.drawImage (blur, 0, 0, w, h, 0, 0, qw, qh); }
    Image::BitmapData bb2 (big, Image::BitmapData::readOnly);
    const float amt = 0.63f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            auto* q = px (x, y);
            const auto* b = reinterpret_cast<const PixelRGB*> (bb2.getPixelPointer (x, y));
            q->setARGB (255, (uint8) jmin (255, q->getRed() + roundToInt (b->getRed() * amt)), (uint8) jmin (255, q->getGreen() + roundToInt (b->getGreen() * amt)),
                        (uint8) jmin (255, q->getBlue() + roundToInt (b->getBlue() * amt)));
        }
}
