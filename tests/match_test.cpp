/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include <cstdio>
#include <functional>
#include <vector>
#include "../src/EffectMatch.h"
static int bad = 0;
static void expect (bool ok, const char* what) { if (! ok) { ++bad; std::printf ("FAILED: %s\n", what); } }

int main()
{
    const double sr = 48000; const int B = 256;
    EffectMatch m;
    std::vector<float> l (B), r (B);
    double t = 0; float biggestStep = 0, last = 0;
    using F = std::function<float (float)>;
    /* returns how loud it comes out against what went in, over the last second */
    auto run = [&] (double secs, float amp, F fx, bool steady = false) {
        double in = 0, out = 0; const int blocks = (int) (secs * sr / B);
        for (int b = 0; b < blocks; ++b)
        {
            const bool count = b > blocks - (int) (sr / B);
            for (int i = 0; i < B; ++i, t += 1 / sr) l[(size_t) i] = r[(size_t) i] = amp * (float) std::sin (6.283185307 * 500 * t);
            if (count) for (float x : l) in += x * x;
            float* ch[2] = { l.data(), r.data() };
            m.before (ch, 2, B, steady);
            for (int i = 0; i < B; ++i) l[(size_t) i] = r[(size_t) i] = fx (l[(size_t) i]);
            m.after (ch, 2, B, steady);
            for (float x : l) { biggestStep = std::max (biggestStep, std::abs (x - last)); last = x; if (count) out += x * x; }
        }
        return (float) (10 * std::log10 (std::max (1e-12, out) / std::max (1e-12, in)));
    };
    const F louder = [] (float x) { return 2 * x; }, quieter = [] (float x) { return 0.25f * x; }, drive = [] (float x) { return std::tanh (8 * x); };
    m.prepare (sr);
    float d = run (1, 0.1f, louder);
    expect (std::abs (d - 6.02f) < 0.001f, "off: the effect as it is, bit for bit");
    m.setOn (true);
    d = run (5, 0.1f, louder); std::printf ("twice as loud: %.2f dB left, gain %.2f\n", d, m.getDb());
    expect (std::abs (d) < 0.05f && m.isSettled(), "a louder effect comes out as loud as it went in");
    /* settled: louder music later does not move the gain */
    const float was = m.getDb(); run (4, 0.5f, louder); expect (m.getDb() == was, "it stays where it is");
    m.listen(); d = run (5, 0.1f, quieter); expect (std::abs (d) < 0.05f && std::abs (m.getDb() - 12.04f) < 0.05f, "a knob was turned: found again");
    m.listen(); d = run (5, 0.2f, drive); std::printf ("drive: %.2f dB left, gain %.2f\n", d, m.getDb()); expect (std::abs (d) < 0.6f, "a drive");
    /* a gain that has to go down begins within half a second */
    m.listen(); d = run (1.6, 0.1f, louder); expect (std::abs (d) < 0.6f && ! m.isSettled(), "it is there soon");
    run (3, 0.1f, louder);
    m.listen(); run (5, 0.0f, louder); expect (! m.isSettled(), "silence tells nothing");
    d = run (5, 0.1f, [] (float) { return 0.0f; }); expect (std::abs (m.getDb() + 6.02f) < 0.1f, "an effect that lets nothing through is not turned up");
    m.listen(); run (5, 0.1f, [] (float x) { return 0.01f * x; }); expect (m.getDb() == EffectMatch::most, "never more than 18 dB");
    m.setDb (-6.0f); m.prepare (sr); d = run (1, 0.1f, louder, true); expect (std::abs (d - 0.02f) < 0.01f && m.getDb() == -6.0f, "an export plays what the song holds, from the first sample");
    m.setDb (-6.02f); run (0.5, 0.1f, louder); biggestStep = 0; m.setOn (false); run (1, 0.1f, louder); expect (biggestStep < 0.2f * 6.2832f * 500 / 48000 * 1.05f, "switched off without a click");
    d = run (1, 0.1f, louder); expect (std::abs (d - 6.02f) < 0.001f, "and off is off");
    m.setOn (true); run (2, 0.1f, [] (float x) { return x > 0.0999f ? NAN : x; }); expect (std::isfinite (m.getDb()), "a broken effect does not break it");
    std::printf (bad == 0 ? "match: ok\n" : "match: %d failed\n", bad);
    return bad != 0;
}
