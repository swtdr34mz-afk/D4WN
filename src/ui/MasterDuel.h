/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEFORE | AFTER: the song is born at the blade in the middle and runs out to both sides at once - your mix to the left in
 * sodium light, the same moment mastered to the right in cyan. The same distance from the blade is the same moment. */
#pragma once
#include "Theme.h"
#include "Light.h"
#include "../Session.h"
#include "../MasterPlugin.h"

class MasterDuel : public Component, public SettableTooltipClient, private Timer
{
public:
    explicit MasterDuel (Session& se) : s (se)
    {
        setTooltip ("BEFORE | AFTER: left your mix, right the same moment with the mastering. Taller: louder. Bass is the wide dark body, voices and synths the light in it, hi-hats the white core");
        startTimerHz (30);
    }
    ~MasterDuel() override { if (auto* mp = s.masterPlugin()) mp->watched = false; }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        const Colour amber (0xffff8a2b), rust (0xffb5371a), cyan = GLOW, deep (0xff1a5cff);
        g.setColour (theme::dark (0xff030507)); g.fillRoundedRectangle (r, 8);
        {
            Graphics::ScopedSaveState st (g);
            Path clip; clip.addRoundedRectangle (r, 8); g.reduceClipRegion (clip);
            const float cx = r.getCentreX(), h = r.getHeight(), mid = h * 0.44f, amp = h * 0.32f, floorY = h * 0.80f;
            auto* mp = s.masterPlugin();
            const bool active = mp != nullptr && mp->isActive();
            /* the air: sodium on the left, cyan on the right, more of it when it is loud */
            const float loudL = mp != nullptr ? jmin (1.0f, mp->before.get (0).peak) : 0.0f, loudR = mp != nullptr ? jmin (1.0f, mp->after.get (0).peak) : 0.0f;
            glowNow[0] += (loudL - glowNow[0]) * 0.35f; glowNow[1] += (loudR - glowNow[1]) * 0.35f;
            for (int side = 0; side < 2; ++side)
            {
                const Colour c = side == 0 ? amber : active ? cyan : DIM;
                const float far = side == 0 ? 0.0f : r.getRight();
                g.setGradientFill (ColourGradient (c.withAlpha (0.05f + 0.13f * glowNow[side]), cx, mid, c.withAlpha (0.0f), far, mid, false));
                g.fillRect (side == 0 ? r.withRight (cx) : r.withLeft (cx));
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

            if (mp != nullptr)
            {
                run (g, mp->before, cx, -1.0f, mid, amp, floorY, amber, rust, 1.0f);
                run (g, mp->after, cx, 1.0f, mid, amp, floorY, active ? cyan : DIM, active ? deep : theme::dark (0xff2a2f36), active ? 1.0f : 0.5f);
            }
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
            print (g, L.rms < -70 ? words (L) : "your mix    " + words (L), lh.withTrimmedTop (big + 8), Justification::centredLeft, 11.0f, amber.withAlpha (0.75f));
            print (g, active ? (R.rms < -70 ? words (R) : words (R) + "    mastered") : "MASTER IS OFF: both sides are the same", rh.withTrimmedTop (big + 8), Justification::centredRight, 11.0f, (active ? cyan : TEXT).withAlpha (0.75f));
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

    void run (Graphics& g, const DuelTap& t, float cx, float dir, float mid, float amp, float floorY, Colour hot, Colour body, float strength)
    {
        const float step = 2.0f;
        const int n = jmin (DuelTap::size - 8, (int) (getWidth() * 0.5f / step) + 2);
        struct Layer { float DuelTap::Step::* what; float gain; Colour c; float a; };
        const Layer ls[] = { { &DuelTap::Step::peak, 1.0f, body, 0.34f }, { &DuelTap::Step::low, 0.95f, body.interpolatedWith (hot, 0.35f), 0.42f },
                             { &DuelTap::Step::mid, 0.85f, hot, 0.55f }, { &DuelTap::Step::high, 0.6f, hot.interpolatedWith (Colours::white, 0.75f), 0.85f } };
        const bool simple = light::now();
        const float end = cx + dir * getWidth() * 0.5f;
        int li = 0;
        const float base = floorY + (floorY - mid) * 0.42f;      /* the same light upside down in the wet floor, flattened */
        for (auto& l : ls)
        {
            Path up, down, refl;
            up.startNewSubPath (cx, mid); down.startNewSubPath (cx, mid); refl.startNewSubPath (cx, base);
            for (int i = 0; i < n; ++i)
            {
                /* (a little smoothed: a line of light, not a comb) */
                const float v = 0.25f * t.get (jmax (0, i - 1)).*l.what + 0.5f * t.get (i).*l.what + 0.25f * t.get (i + 1).*l.what;
                const float y = shape (v * l.gain) * amp, x = cx + dir * (float) i * step;
                up.lineTo (x, mid - y); down.lineTo (x, mid + y); refl.lineTo (x, base - y * 0.42f);
            }
            for (auto* p : { &up, &down }) { p->lineTo (cx + dir * (float) n * step, mid); p->closeSubPath(); }
            refl.lineTo (cx + dir * (float) n * step, base); refl.closeSubPath();
            ColourGradient gr (l.c.withAlpha (l.a * strength), cx, 0, l.c.withAlpha (l.a * 0.10f * strength), end, 0, false);
            gr.addColour (0.6, l.c.withAlpha (l.a * 0.55f * strength));
            g.setGradientFill (gr);
            g.fillPath (up); g.fillPath (down);
            if (li < 3 && ! simple)
            {
                g.setGradientFill (ColourGradient (l.c.withAlpha (0.26f * strength), cx, floorY + 2.0f, l.c.withAlpha (0.0f), cx, base - 2.0f, false));
                g.fillPath (refl);
            }
            if (li == 0)
            {
                /* the edge glows */
                if (! simple) for (float w : { 9.0f, 4.0f }) { g.setGradientFill (ColourGradient (hot.withAlpha ((w > 5 ? 0.09f : 0.20f) * strength), cx, 0, hot.withAlpha (0.0f), end, 0, false)); g.strokePath (up, PathStrokeType (w, PathStrokeType::curved)); g.strokePath (down, PathStrokeType (w, PathStrokeType::curved)); }
                g.setGradientFill (ColourGradient (hot.interpolatedWith (Colours::white, 0.45f).withAlpha (0.95f * strength), cx, 0, hot.withAlpha (0.15f * strength), end, 0, false));
                g.strokePath (up, PathStrokeType (1.2f)); g.strokePath (down, PathStrokeType (1.2f));
            }
            ++li;
        }
    }
    void timerCallback() override
    {
        auto* mp = s.masterPlugin();
        if (mp == nullptr) return;
        const bool on = isShowing();
        mp->watched = on;
        if (! on) return;
        const auto w = mp->after.written.load();
        if (w == seen && glowNow[0] < 0.004f && glowNow[1] < 0.004f && mp->isActive() == wasActive) return;
        seen = w; wasActive = mp->isActive();
        repaint();
    }
    bool wasActive = false;
};
