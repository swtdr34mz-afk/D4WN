/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The night look's "camera" for 4AM and K1T, as in the sketch: VHS colour shift, four torn lines, grain and the
 * neon's bloom, over the whole panel (live parts included). */
#pragma once
#include "../Common.h"

/* grain: gaussian noise, only its bright half, mixed in at 35 % */
inline std::vector<juce::uint8> nightGrain (int w, int h, float amount = 1.0f)
{
    std::vector<juce::uint8> grain ((size_t) (w * h), 0);
    juce::Random nr (5);
    for (auto& v : grain)
    {
        const float n = 128.0f + 18.0f * (float) (nr.nextFloat() + nr.nextFloat() + nr.nextFloat() - 1.5f) * 2.0f;
        v = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (juce::jmax (0.0f, n - 120.0f) * 0.35f * amount));
    }
    return grain;
}

using namespace juce;
/* bloom: a quarter-size blurred copy, added back. 4AM uses only this: its picture is clean */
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

inline void nightPost (Image& im, float sc, const std::vector<uint8>& grain, std::array<float, 4> tearY = { 84, 344, 452, 628 })
{
    const int w = im.getWidth(), h = im.getHeight();
    Image::BitmapData bd (im, Image::BitmapData::readWrite);
    auto px = [&bd] (int x, int y) { return reinterpret_cast<PixelRGB*> (bd.getPixelPointer (x, y)); };
    /* VHS colour shift: red 2 px right, blue 2 px left */
    const int sh = jmax (1, roundToInt (2.0f * sc));
    std::vector<uint8> rr ((size_t) w), bb ((size_t) w);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x) { auto* q = px (x, y); rr[(size_t) x] = q->getRed(); bb[(size_t) x] = q->getBlue(); }
        for (int x = 0; x < w; ++x)
        {
            auto* q = px (x, y);
            q->setARGB (255, rr[(size_t) jmax (0, x - sh)], q->getGreen(), bb[(size_t) jmin (w - 1, x + sh)]);
        }
    }
    /* four torn lines, always the same */
    Random tr (9);
    std::vector<PixelRGB> row ((size_t) w);
    for (int i = 0; i < 4; ++i)
    {
        const int y0 = roundToInt (tearY[(size_t) i] * sc), hh = jmax (1, roundToInt ((3.0f + (float) tr.nextInt (4)) * sc));
        const int dx = roundToInt ((float) (tr.nextInt (51) - 25) * sc);
        for (int y = y0; y < jmin (h, y0 + hh); ++y)
        {
            for (int x = 0; x < w; ++x) row[(size_t) x] = *px (x, y);
            for (int x = 0; x < w; ++x) *px (x, y) = row[(size_t) (((x - dx) % w + w) % w)];
        }
    }
    /* grain */
    if (grain.size() == (size_t) (w * h))
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const int n = grain[(size_t) (y * w + x)];
                if (n == 0) continue;
                auto* q = px (x, y);
                q->setARGB (255, (uint8) jmin (255, q->getRed() + n), (uint8) jmin (255, q->getGreen() + n), (uint8) jmin (255, q->getBlue() + n));
            }
    nightBloom (im);
}
