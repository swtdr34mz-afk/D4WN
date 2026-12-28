/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* MATCH: an effect comes out as loud as the sound went in. Louder always seems better, so a drive wins by its level and not by its
 * sound. It listens to 3 seconds of sound in front of and behind the effect, weighed like the ear does, sets one gain and leaves
 * it there: a gain that kept following would take back what a compressor does. A knob is turned: it listens again.
 * No JUCE, no memory on the audio thread: tests/match_test.cpp. */
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>

class EffectMatch
{
public:
    static constexpr float most = 18.0f;                  /* dB, up or down */
    static constexpr double wanted = 3.0, first = 0.4;    /* seconds of sound: it is done, it begins to set the level */

    /* message thread */
    void setOn (bool b) { if (b && ! on.load()) listen(); on = b; }
    bool isOn() const { return on; }
    void listen() { again = true; settled = false; }
    void setDb (float d) { db = std::clamp (d, -most, most); settled = true; again = false; }   /* a song: what was found then */
    float getDb() const { return db; }
    bool isSettled() const { return settled; }
    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 48000.0;
        /* BS.1770's weighing: a shelf up from 1.5 kHz and a low cut at 38 Hz */
        { const double A = std::pow (10.0, 4.0 / 40.0), w = 6.283185307179586 * 1500.0 / sr, c = std::cos (w), al = std::sin (w) / (2.0 * 0.7071), q = 2.0 * std::sqrt (A) * al, a0 = (A + 1) - (A - 1) * c + q;
          shelf = { A * ((A + 1) + (A - 1) * c + q) / a0, -2 * A * ((A - 1) + (A + 1) * c) / a0, A * ((A + 1) + (A - 1) * c - q) / a0, 2 * ((A - 1) - (A + 1) * c) / a0, ((A + 1) - (A - 1) * c - q) / a0 }; }
        { const double w = 6.283185307179586 * 38.0 / sr, c = std::cos (w), al = std::sin (w), a0 = 1 + al;
          cut = { (1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0 }; }
        gain = -1.0f;
        started = false;
    }

    /* audio thread, around the effect. `steady`: an export or a bounce, the gain is what it is */
    void before (const float* const* ch, int numCh, int n, bool steady)
    {
        measuring = false;
        if (! on.load (std::memory_order_relaxed) || steady) return;
        if (again.exchange (false)) started = false;
        if (settled.load (std::memory_order_relaxed)) return;
        if (! started) { started = true; ein = eout = heard = 0; for (auto& a : z) for (auto& b : a) for (auto& c : b) c = {}; }
        measuring = true;
        pin = energy (0, ch, std::min (2, numCh), n);
    }
    void after (float* const* ch, int numCh, int n, bool steady)
    {
        if (measuring)
        {
            measuring = false;
            const double pout = energy (1, ch, std::min (2, numCh), n);
            /* a pause: the tail of a reverb alone would make it look loud, silence behind a closed gate too quiet */
            if (n > 0 && pin / n > 1.0e-6 && std::isfinite (pin) && std::isfinite (pout))
            {
                ein += pin; eout += pout; heard += n / sr;
                if (heard >= first && eout > ein * 1.0e-5) db.store (std::clamp ((float) (10.0 * std::log10 (ein / eout)), -most, most), std::memory_order_relaxed);
                if (heard >= wanted && ! again.load()) settled.store (true);
            }
        }
        const float to = on.load (std::memory_order_relaxed) ? std::pow (10.0f, db.load (std::memory_order_relaxed) / 20.0f) : 1.0f;
        if (gain < 0 || steady) gain = to;
        if (gain == 1.0f && to == 1.0f) return;           /* off: bit for bit the effect */
        const float glide = 1.0f - std::exp (-1.0f / (0.06f * (float) sr));
        for (int i = 0; i < n; ++i)
        {
            gain += (to - gain) * glide;
            for (int c = 0; c < numCh; ++c) ch[c][i] *= gain;
        }
        if (std::abs (gain - to) < 1.0e-5f) gain = to;
    }

private:
    struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Mem { double s1 = 0, s2 = 0; };
    Biquad shelf, cut;
    Mem z[2][2][2];                                       /* in / out, left / right, shelf / cut */
    std::atomic<bool> on { false }, again { false }, settled { false };
    std::atomic<float> db { 0.0f };
    double sr = 48000, ein = 0, eout = 0, heard = 0, pin = 0;
    float gain = -1.0f;
    bool started = false, measuring = false;

    static double run (const Biquad& q, Mem& m, double x) { const double y = q.b0 * x + m.s1; m.s1 = q.b1 * x - q.a1 * y + m.s2; m.s2 = q.b2 * x - q.a2 * y; return y; }
    double energy (int where, const float* const* ch, int numCh, int n)
    {
        double e = 0;
        for (int c = 0; c < numCh; ++c)
        {
            auto& m = z[where][c];
            for (int i = 0; i < n; ++i) { const double y = run (cut, m[1], run (shelf, m[0], ch[c][i])); e += y * y; }
            for (auto& k : m) if (! std::isfinite (k.s1) || ! std::isfinite (k.s2)) k = {};
        }
        return e;
    }
};
