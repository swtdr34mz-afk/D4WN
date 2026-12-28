/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* AUTO GAIN's sums: known signals in, the right gain out. */
#include <cstdio>
#include <vector>
#include "../src/GainMeter.h"
static int bad = 0;
static void expect (bool ok, const char* what) { if (! ok) { ++bad; std::printf ("FAILED: %s\n", what); } }
static bool near (float a, float b, float tol) { return std::abs (a - b) <= tol; }

int main()
{
    const double sr = 48000;
    auto run = [&] (double secs, auto f, bool leftOnly = false, int block = 480) {
        static gain::Meter m; m.start();
        std::vector<float> l ((size_t) block), r ((size_t) block);
        for (int i = 0; i < (int) (secs * sr); i += block)
        {
            for (int k = 0; k < block; ++k) { l[(size_t) k] = (float) f ((i + k) / sr); r[(size_t) k] = leftOnly ? 0.0f : l[(size_t) k]; }
            m.push (l.data(), r.data(), block, sr);
        }
        return m.heard();
    };
    auto sine = [] (double t, double a) { return a * std::sin (6.283185307 * 440.0 * t); };

    auto h = run (5, [&] (double t) { return sine (t, 0.5); });
    std::printf ("sine 0.5: level %.2f peak %.2f, %d pieces\n", h.level, h.peak, h.pieces);
    expect (near (h.level, -9.03f, 0.2f) && near (h.peak, -6.02f, 0.05f) && h.ok(), "a sine is measured right");
    expect (near (gain::change (h, -18, 0), -9.0f, 0.2f), "a hot synth comes down");
    expect (near (gain::change (h, -18, 5), -9.0f, 0.2f), "what PRE does already is in what is measured");

    h = run (5, [&] (double t) { return sine (t, 0.5); }, true);
    expect (near (h.level, -9.03f, 0.2f), "a hard-panned sound is as hot as it is");

    h = run (12, [&] (double t) { return t < 4 ? 0.0 : t < 8 ? sine (t, 0.01) : sine (t, 0.25); });
    std::printf ("pause, quiet, loud: %.2f\n", h.level);
    expect (near (h.level, -15.05f, 0.3f), "pauses and quiet parts do not count");
    expect (near (gain::change (h, -18, 0), -3.0f, 0.4f), "the loud part leads");

    h = run (6, [&] (double t) { const double x = std::fmod (t, 0.5); return 0.9 * std::exp (-x * 60) * std::sin (6.283185307 * 60 * x + 1.5707963); });
    const float d = gain::change (h, -18, 0);
    std::printf ("kick: level %.2f peak %.2f, change %.2f\n", h.level, h.peak, d);
    expect (h.peak + d <= -5.9f, "drums: no peak over the ceiling");

    h = run (5, [&] (double t) { return sine (t, 0.0005); });
    expect (! h.ok() && gain::change (h, -18, 0) == 0.0f, "hiss is not a signal");
    h = run (5, [&] (double t) { return sine (t, 0.004); });
    expect (near (gain::change (h, -18, 0), 24.0f, 0.01f) && near (gain::change (h, -18, 20), 4.0f, 0.01f), "never more than PRE can do");
    h = run (5, [&] (double t) { return sine (t, 0.185); });
    expect (gain::change (h, -18, 0) == 0.0f, "what fits is left alone");
    h = run (0.7, [&] (double t) { return sine (t, 0.5); });
    expect (! h.ok(), "half a second is not enough");
    h = run (5, [&] (double t) { return t > 2 && t < 2.0001 ? NAN : sine (t, 0.5); });
    expect (near (h.level, -9.03f, 0.3f), "a broken sample does not spoil it");
    std::printf (bad == 0 ? "gain: ok\n" : "gain: %d failed\n", bad);
    return bad == 0 ? 0 : 1;
}
