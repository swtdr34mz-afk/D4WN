/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* FOLLOW: the note is found on every string, the band goes there and stays put when there is no note */
#include "../src/NoteFollow.h"
#include "../src/StripEqMath.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <random>

static int bad = 0;
static void expect (bool ok, const char* what, double v = 0) { if (! ok) { ++bad; std::printf ("FAIL %s (%.3f)\n", what, v); } }
static constexpr double pi = 3.14159265358979323846;

/* a plucked saw: many harmonics, like a bass or a lead */
static std::vector<float> saw (double f, double sr, double secs)
{
    std::vector<float> v ((size_t) (sr * secs));
    for (int h = 1; h <= 24 && h * f < sr * 0.45; ++h)
        for (size_t i = 0; i < v.size(); ++i) v[i] += (float) (0.2 / h * std::sin (2 * pi * f * h * (double) i / sr));
    return v;
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int note = 28; note <= 81; ++note)       /* low E of a bass to A5 */
        {
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            NoteFollow n; n.prepare (sr);
            const auto v = saw (f, sr, 0.35);
            n.push (v.data(), v.data(), (int) v.size());
            expect (n.sure(), "a clear note is found", f);
            expect (std::abs (1200 * std::log2 (n.hz() / f)) < 12, "to a tenth of a semitone", 1200 * std::log2 (std::max (1.0f, n.hz()) / f));
        }
    const double sr = 48000;
    {   /* noise and silence: no note */
        std::mt19937 g (1); std::uniform_real_distribution<float> d (-0.3f, 0.3f);
        std::vector<float> v (48000); for (auto& x : v) x = d (g);
        NoteFollow n; n.prepare (sr); int sure = 0, all = 0;
        for (size_t i = 0; i + 480 <= v.size(); i += 480) { n.push (&v[i], &v[i], 480); sure += n.sure(); ++all; }
        expect (sure * 20 < all, "noise is not a note", sure);
        std::vector<float> z (48000); n.push (z.data(), z.data(), 48000); expect (! n.sure(), "silence is not a note");
        z[5] = NAN; n.push (z.data(), z.data(), 48000);
        const auto s = saw (110, sr, 0.4); n.push (s.data(), s.data(), (int) s.size()); expect (n.sure() && std::abs (n.hz() - 110) < 1, "it recovers from a broken sample", n.hz());
    }
    {   /* a line of notes: the band is on each of them soon, and never far from any note in between */
        NoteFollow n; n.prepare (sr); FollowBand b; b.freq = 400; b.part = 0;
        double jumpWhileHeard = 0;
        for (double f : { 55.0, 82.41, 110.0, 65.41 })
        {
            const auto v = saw (f, sr, 0.4);
            int there = -1;
            for (size_t i = 0; i + 16 <= v.size(); i += 16)
            {
                n.push (&v[i], &v[i], 16);
                const float before = b.freq, part = b.part;
                b.step (2, n, 400, 0.02f, 16, sr);
                if (part > 0.05f) jumpWhileHeard = std::max (jumpWhileHeard, (double) std::abs (std::log2 (b.freq / before)));
                if (there < 0 && b.part > 0.5f && std::abs (std::log2 (b.freq / (2 * f))) < 0.05) there = (int) i;
            }
            expect (there >= 0 && there < sr * 0.15, "on the 2nd harmonic within 150 ms", there / sr * 1000);
        }
        expect (jumpWhileHeard < 0.05, "it glides, it never jumps", jumpWhileHeard);
        std::vector<float> z (48000); const float stood = b.freq;
        for (int i = 0; i + 16 <= 48000; i += 16) { n.push (&z[0], &z[0], 16); b.step (2, n, 400, 0.02f, 16, sr); }
        expect (b.part < 0.02f && std::abs (b.freq - stood) < 1, "no note: it fades out where it stands", b.part);
        for (int i = 0; i < 4000; ++i) b.step (0, n, 400, 0.02f, 16, sr);
        expect (b.part == 1.0f && std::abs (b.freq - 400) < 1, "FOLLOW off: the band is where you put it", b.freq);
    }
    {   /* what it costs */
        const auto v = saw (55, sr, 10); NoteFollow n; n.prepare (sr);
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i + 16 <= v.size(); i += 16) n.push (&v[i], &v[i], 16);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("follow: %.2f %% of one core\n", ms / 100.0);
    }
    std::printf (bad ? "%d failed\n" : "follow: all fine\n", bad);
    return bad ? 1 : 0;
}
