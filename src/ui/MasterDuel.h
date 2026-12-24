/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEFORE | AFTER: the song is born at the blade in the middle and runs out to both sides at once - your mix to the left in
 * sodium light, the same moment mastered to the right in cyan. The same distance from the blade is the same moment. */
#pragma once
#include "Theme.h"
#include "LightWave.h"
#include "../Session.h"
#include "../MasterPlugin.h"

class MasterDuel : public Component, public SettableTooltipClient
{
public:
    explicit MasterDuel (Session& se) : s (se), beat (*this, [this] (double dt) { frame (dt); })
    {
        setTooltip ("BEFORE | AFTER: left your mix, right the same moment with the mastering. Taller: louder. Bass is the wide dark body, voices and synths the light in it, hi-hats the white core");
        setOpaque (false);
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        const Colour amber (0xffff8a2b), cyan = GLOW;
        g.setColour (theme::dark (0xff030507)); g.fillRoundedRectangle (r, 8);
        {
            Graphics::ScopedSaveState st (g);
            Path clip; clip.addRoundedRectangle (r, 8); g.reduceClipRegion (clip);
            const float cx = r.getCentreX(), h = r.getHeight(), mid = h * 0.44f, amp = h * 0.32f, floorY = h * 0.80f;
            auto* mp = s.masterPlugin();
            const bool active = mp != nullptr && mp->isActive();
            const float loudL = mp != nullptr ? jmin (1.0f, mp->before.get (0).peak) : 0.0f, loudR = mp != nullptr ? jmin (1.0f, mp->after.get (0).peak) : 0.0f;
            glowNow[0] += (loudL - glowNow[0]) * 0.35f; glowNow[1] += (loudR - glowNow[1]) * 0.35f;
            if (mp != nullptr)
            {
                expose (*mp, active, mid, amp, floorY);
                g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
                g.drawImage (im, r);
            }
            /* the wet floor: lines that run to the blade */
            for (int i = -14; i <= 14; ++i)
            {
                const Colour c = i < 0 ? amber : active ? cyan : DIM;
                const float x = (float) i / 14.0f;
                g.setGradientFill (ColourGradient (c.withAlpha (0.0f), cx, floorY, c.withAlpha (0.13f), cx, h, false));
                g.drawLine (cx + x * r.getWidth() * 0.22f, floorY, cx + x * r.getWidth() * 0.95f, h, 1.0f);
            }
            for (int i = 1; i < 7; ++i) { const float y = floorY + (h - floorY) * std::pow ((float) i / 7.0f, 1.9f); g.setColour (Colours::white.withAlpha (0.022f + 0.006f * (float) i)); g.fillRect (0.0f, y, r.getWidth(), 1.0f); }
            /* the ceiling: nothing goes over it */
            for (float sgn : { -1.0f, 1.0f })
                for (float x = 8.0f; x < r.getWidth(); x += 14.0f) { g.setColour ((x < cx ? amber : active ? cyan : DIM).withAlpha (0.12f)); g.fillRect (x, mid + sgn * amp, 5.0f, 1.0f); }

            /* the blade */
            const float hot = jmax (glowNow[0], glowNow[1]);
            for (float w : { 46.0f, 16.0f, 5.0f })
            {
                ColourGradient gr (amber.withAlpha (0.0f), cx - w, 0, (active ? cyan : DIM).withAlpha (0.0f), cx + w, 0, false);
                gr.addColour (0.5, Colours::white.withAlpha ((0.05f + 0.20f * hot) * (w > 40 ? 0.7f : 1.0f)));
                g.setGradientFill (gr); g.fillRect (cx - w, 0.0f, w * 2.0f, floorY + 6.0f);
            }
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), cx, 0, Colours::white.withAlpha (0.95f), cx, mid, false)); g.fillRect (cx - 0.75f, 0.0f, 1.5f, mid);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.95f), cx, mid, Colours::white.withAlpha (0.12f), cx, floorY, false)); g.fillRect (cx - 0.75f, mid, 1.5f, floorY - mid);

            /* the words and the numbers */
            const auto L = sum (mp != nullptr ? &mp->before : nullptr), R = sum (mp != nullptr ? &mp->after : nullptr);
            const float big = jlimit (15.0f, 30.0f, h * 0.055f);
            auto head = r.reduced (18, 12).removeFromTop (big + 22.0f);
            auto lh = head.withRight (cx - 30.0f), rh = head.withLeft (cx + 30.0f);
            glowText (g, "BEFORE", lh.withHeight (big + 6), Justification::centredLeft, big, amber);
            glowText (g, "AFTER", rh.withHeight (big + 6), Justification::centredRight, big, active ? cyan : DIM);
            auto words = [] (const Sum& x) { return x.rms < -70 ? String ("press PLAY") : "level " + String (x.rms, 1) + " dB    peak " + String (x.peak, 1) + " dB    punch " + String (x.peak - x.rms, 1) + " dB"; };
            print (g, L.rms < -70 ? words (L) : "your mix    " + words (L), lh.withTrimmedTop (big + 8), Justification::centredLeft, 11.0f, amber.interpolatedWith (Colours::white, 0.35f).withAlpha (0.95f));
            print (g, active ? (R.rms < -70 ? words (R) : words (R) + "    mastered") : "MASTER IS OFF: both sides are the same", rh.withTrimmedTop (big + 8), Justification::centredRight, 11.0f, (active ? cyan : TEXT).interpolatedWith (Colours::white, 0.35f).withAlpha (0.95f));
            if (active && L.rms > -70 && R.rms > -70)
            {
                const float up = R.rms - L.rms;
                auto foot = r.reduced (18, 10).removeFromBottom (30);
                glowText (g, (up >= 0 ? "+" : "") + String (up, 1) + " dB", foot.withRight (cx - 14), Justification::centredRight, 20.0f, Colours::white);
                print (g, up >= 0.3f ? "LOUDER" : up <= -0.3f ? "QUIETER" : "AS LOUD", foot.withLeft (cx + 14), Justification::centredLeft, 14.0f, TEXT);
            }
        }
        g.setColour (LINE); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1.0f);
        theme::dust (g, r.reduced (6), 4711u, 1.2f);
    }

    /* for pictures: a beat with a bass under it, and the same mastered */
    void demo()
    {
        auto* mp = s.masterPlugin(); if (mp == nullptr) return;
        mp->watched = true;
        const double sr = 48000; mp->before.prepare (sr); mp->after.prepare (sr);
        Random rnd (5); std::vector<float> a (512), b (512); double pb = 0; float k = 0, sn = 0, hh = 0; double pk = 0, pm = 0;
        for (int c = 0; c < 1400; ++c)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int n = (c * 512 + i), beat = 22500, st = beat / 4;
                if (n % beat == 0) { k = 1; pk = 0; } if (n % (2 * beat) == beat) sn = 1; if (n % st == 0) hh = (n / st) % 4 == 2 ? 1.0f : 0.45f;
                k *= 0.99985f; sn *= 0.9996f; hh *= 0.9985f;
                pk += (48.0 + 120.0 * std::pow (k, 14.0f)) / sr; pb += (((n / (beat * 4)) % 2 != 0) ? 43.65 : 55.0) / sr; pm += 220.0 / sr;
                const float noise = rnd.nextFloat() * 2 - 1, duck = 1.0f - 0.75f * k;
                const float x = 0.42f * k * (float) std::sin (6.2832 * pk) + 0.16f * duck * (float) std::sin (6.2832 * pb) + 0.24f * sn * noise * 0.7f + 0.07f * hh * noise
                                + 0.10f * duck * (float) (std::sin (6.2832 * pm) + 0.6 * std::sin (6.2832 * pm * 1.5) + 0.4 * std::sin (6.2832 * pm * 2.01)) * (0.6f + 0.4f * (float) std::sin (n / 90000.0));
                a[(size_t) i] = x; b[(size_t) i] = 0.69f * std::tanh (x * 3.4f);
            }
            mp->before.push (a.data(), a.data(), 512); mp->after.push (b.data(), b.data(), 512);
        }
        flow = (double) mp->after.written.load() - 1.0;
        repaint();
    }

private:
    Session& s;
    float glowNow[2] {};
    uint32 seen = 0;
    struct Sum { float rms = -100, peak = -100; };
    static Sum sum (const DuelTap* t)       /* the last three seconds */
    {
        if (t == nullptr) return {};
        double sq = 0; float pk = 0; int n = 0;
        for (int i = 0; i < 280; ++i) { const auto x = t->get (i); sq += x.sq; pk = jmax (pk, x.peak); ++n; }
        return { (float) (10.0 * std::log10 (sq / n + 1.0e-10)), Decibels::gainToDecibels (pk, -100.0f) };
    }
    static float shape (float v) { return std::pow (jlimit (0.0f, 1.0f, v / 0.8f), 0.72f); }     /* quiet parts stay visible */

    /* both sides as light: sharp at the blade, further out of focus the longer ago, and once more in the wet floor */
    static constexpr float step = 1.5f;       /* points a moment travels */
    void expose (MasterPlugin& mp, bool active, float mid, float amp, float floorY)
    {
        using namespace lightwave;
        const float k = grain (getWidth() / 2, getHeight(), 80000.0f);
        const int W = jmax (8, (int) ((float) getWidth() * 0.5f * k) / 2 * 2), H = jmax (8, roundToInt ((float) getHeight() * k)), half = W / 2;
        const float across1 = (float) getWidth() / (float) W;      /* points from column to column */
        mid *= k; amp *= k; floorY *= k; const int F = jmin (H, (int) floorY);
        sheet.size (W, H);
        lamps[0].make (Colour (0xffff7a1f)); lamps[1].make (active ? Colour (0xff18a8ff) : Colour (0xff7a838c));
        const int n = jmin (DuelTap::size - 16, (int) ((float) getWidth() * 0.5f / step) + 12);
        col.resize ((size_t) F);
        for (int side = 0; side < 2; ++side)
        {
            const DuelTap& t = side == 0 ? mp.before : mp.after;
            const double newest = (double) t.written.load() - 1.0;
            for (auto& v : seen4) v.assign ((size_t) n + 4, 0.0f);
            static const float ker[7] = { 0.06f, 0.13f, 0.20f, 0.22f, 0.20f, 0.13f, 0.06f };
            for (int i = 0; i < n; ++i)
            {
                float a[4] {};
                for (int j = 0; j < 7; ++j) { const auto x = t.get (jmax (0, i + j - 3)); a[0] += ker[j] * x.peak; a[1] += ker[j] * x.low; a[2] += ker[j] * x.mid; a[3] += ker[j] * x.high; }
                for (int j = 0; j < 4; ++j) seen4[j][(size_t) i] = a[j];
            }
            const float lag = (float) jlimit (0.0, 12.0, newest - flow), strength = side == 1 && ! active ? 0.45f : 1.0f;
            float was = 0, lean = 0;
            for (int x = 0; x < half; ++x)
            {
                const float dist = (float) x * across1, idx = lag + dist / step, age = dist / ((float) getWidth() * 0.5f);
                float v[4]; for (int j = 0; j < 4; ++j) { const auto& a = seen4[j]; v[j] = curve ([&a, n] (int i) { return a[(size_t) jlimit (0, n - 1, i)]; }, idx); }
                Moment m; m.centre = mid; m.a = m.b = 0.4f + shape (v[0]) * amp; m.body = shape (v[1]) * amp * 0.9f; m.core = 1.2f + shape (v[3]) * amp * 0.30f;
                m.blur = (1.5f + age * age * 11.0f) * (0.35f + 0.65f * k); m.gain = strength * (1.12f - 0.72f * age); m.thread = 0.25f + 0.65f * jmin (1.0f, v[2] * 3.0f);
                m.twist = (float) std::fmod ((flow - (double) dist / step) * 0.062 + clock * 0.35, 6.283185307); m.turn = 0.062f * across1 / step;
                lean = 0.6f * lean + 0.4f * (x == 0 ? 0.0f : jmin (7.0f, std::abs (m.a - was))); m.lean = lean; was = m.a;
                across (col.data(), F, m);
                const int px = side == 0 ? half - 1 - x : half + x;
                for (int y = 0; y < F; ++y) sheet.row (y)[px] = col[(size_t) y];
            }
        }
        for (int y = F; y < H; ++y)      /* the floor: upside down, flat, and the water moves */
        {
            const float down = (float) (y - F) + 0.5f, src = (float) F - 1.0f - down * ((float) F - mid) / ((float) (H - F) * 0.62f), fade = 0.42f * std::exp (-down / (float) (H - F) * 1.6f);
            const int sy = jlimit (0, F - 1, (int) std::abs (src)); const float* from = sheet.row (sy); float* to = sheet.row (y);
            const float wob = (1.0f + down * 0.10f) * std::sin (down * 0.85f - (float) clock * 3.1f) + 0.6f * std::sin (down * 0.33f + (float) clock * 1.7f);
            for (int x = 0; x < W; ++x) { const int lo = x < half ? 0 : half, hi = x < half ? half - 1 : W - 1; to[x] = fade * from[jlimit (lo, hi, x + (int) std::lround (wob))]; }
        }
        if (! light::now()) sheet.bloom (0.42f);
        if (im.getWidth() != W || im.getHeight() != H) im = Image (Image::RGB, W, H, true, SoftwareImageType());
        Image::BitmapData d (im, Image::BitmapData::writeOnly);
        const float air[2] = { 0.05f + 0.16f * glowNow[0], 0.05f + 0.16f * glowNow[1] };
        for (int y = 0; y < H; ++y)
        {
            const float* e = sheet.row (y);
            for (int x = 0; x < W; ++x) { const int side = x < half ? 0 : 1; const float far = std::abs ((float) (x - half)) / (float) half; Sheet::put (d, x, y, lamps[side] (e[x] + air[side] * (1.0f - far))); }
        }
    }
    void frame (double dt)
    {
        auto* mp = s.masterPlugin();
        if (mp == nullptr || ! isShowing()) return;
        const auto w = mp->after.written.load();
        if (w != seen) still = 0; else still += dt;
        const bool on = mp->isActive();
        if (still > 1.0 && glowNow[0] < 0.004f && glowNow[1] < 0.004f && on == wasActive) return;
        /* the picture runs evenly, however the sound card delivers */
        const double target = (double) w - 3.0;
        if (std::abs (target - flow) > 40.0) flow = target; else flow += still > 0.15 ? 0.0 : dt * mp->after.rate.load() / (double) DuelTap::chunk + (target - flow) * jmin (1.0, dt * 2.0);
        seen = w; wasActive = on; clock += dt;
        repaint();
    }
    bool wasActive = false;
    double flow = 0, clock = 0, still = 0;
    lightwave::Lamp lamps[2]; lightwave::Sheet sheet; Image im; std::vector<float> col, seen4[4];
    lightwave::Beat beat;
};
