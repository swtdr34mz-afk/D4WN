/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* FOLLOW: hears which note is being played, one note at a time, so an EQ band can go along with it. The same way of
 * listening as in SCHATTENMANN (the normalised square difference of McLeod and Wyvill). When it is not sure - a chord,
 * a drum, a breath - it says so, and the band fades out where it stands: it never jumps around.
 * Plain C++: tests/follow_test.cpp. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

class NoteFollow
{
public:
    static constexpr float lowest = 35.0f, highest = 1000.0f;

    void prepare (double sampleRate)
    {
        dec = std::max (1, (int) (sampleRate / 11000.0));
        dsr = sampleRate / dec;
        hopLen = std::max (1, (int) (dsr * 0.006));
        /* two 2nd-order low-passes at 2.2 kHz before every dec-th sample is kept */
        const double w = 2.0 * 3.14159265358979323846 * 2200.0 / sampleRate, cs = std::cos (w), al = std::sin (w) / (2.0 * 0.7071), a0 = 1.0 + al;
        b0 = (float) ((1.0 - cs) * 0.5 / a0); a1 = (float) (-2.0 * cs / a0); a2 = (float) ((1.0 - al) / a0);
        reset();
    }
    void reset() { ring.fill (0.0f); lp[0] = lp[1] = {}; f0 = conf = note = 0.0f; agree = cnt = hop = at = 0; }

    void push (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (l[i] + r[i]);
            for (auto& f : lp) x = f.run (x, b0, a1, a2);
            if (++cnt < dec) continue;
            cnt = 0;
            if (! std::isfinite (x)) { reset(); continue; }
            ring[(size_t) at] = x; at = (at + 1) & (W - 1);
            if (++hop < hopLen) continue;
            hop = 0;
            const float before = f0;
            detect();
            if (conf >= need)
            {
                agree = std::abs (std::log2 (f0 / std::max (1.0f, before))) < 0.08f ? std::min (6, agree + 1) : 1;
                if (agree >= 2) note = f0;
            }
            else { agree = 0; f0 = before; }
        }
    }

    bool sure() const { return agree >= 2; }
    float hz() const { return note; }          /* the last note it was sure of, 0: none yet */

private:
    static constexpr int W = 1024;
    static constexpr float need = 0.82f;
    struct Lp
    {
        float z1 = 0, z2 = 0;
        float run (float x, float b0, float a1, float a2)
        {
            const float y = b0 * x + z1;
            z1 = 2.0f * b0 * x - a1 * y + z2; z2 = b0 * x - a2 * y;
            return y;
        }
    } lp[2];
    float b0 = 0, a1 = 0, a2 = 0;
    double dsr = 12000.0;
    int dec = 4, hopLen = 72, cnt = 0, hop = 0, at = 0, agree = 0;
    float f0 = 0, conf = 0, note = 0;
    std::array<float, W> ring {}, x {};
    std::array<float, 420> ns {};

    void detect()
    {
        const int tMin = std::max (3, (int) (dsr / highest)), tMax = std::min (400, (int) (dsr / lowest) + 2), N = W - tMax;
        for (int i = 0; i < W; ++i) x[(size_t) i] = ring[(size_t) ((at + i) & (W - 1))];
        conf = 0;
        double e = 0, e2 = 0;
        for (int i = 0; i < N; ++i) e += x[(size_t) i] * x[(size_t) i];
        if (e / N < 1.0e-8) return;
        for (int i = tMin - 1; i < tMin - 1 + N; ++i) e2 += x[(size_t) i] * x[(size_t) i];
        float best = 0;
        for (int t = tMin - 1; t <= tMax; ++t)
        {
            const float *a = x.data(), *b = x.data() + t;
            float s8[8] {}, sum = 0;                    /* (eight at once: the compiler may not regroup a float sum by itself) */
            int i = 0;
            for (; i + 8 <= N; i += 8) for (int k = 0; k < 8; ++k) s8[k] += a[i + k] * b[i + k];
            for (; i < N; ++i) sum += a[i] * b[i];
            for (float k : s8) sum += k;
            ns[(size_t) t] = (float) (2.0 * sum / (e + e2 + 1.0e-12));
            if (t >= tMin && t < tMax) best = std::max (best, ns[(size_t) t]);
            const float in = x[(size_t) std::min (W - 1, t + N)], out = x[(size_t) t];
            e2 += in * in - out * out;
        }
        /* the first peak nearly as high as the highest: the note itself, not an octave below */
        for (int t = tMin; t < tMax; ++t)
        {
            const float a = ns[(size_t) t - 1], b = ns[(size_t) t], c = ns[(size_t) t + 1];
            if (b < 0.88f * best || b < a || b < c) continue;
            const float q = a - 2.0f * b + c, d = std::abs (q) > 1.0e-9f ? 0.5f * (a - c) / q : 0.0f;
            f0 = (float) (dsr / (t + std::clamp (d, -0.5f, 0.5f)));
            conf = b;
            return;
        }
    }
};

/* where one band stands: on its own frequency, or on the note times 1..6 - with how much of its gain is heard */
struct FollowBand
{
    float freq = 0, part = 1;      /* part 0..1 of the gain */
    void step (int harmonic, const NoteFollow& n, float own, float ownGlide, int samples, double sr)
    {
        const bool follow = harmonic > 0;
        const float want = follow && n.hz() > 0 ? std::clamp (n.hz() * (float) harmonic, 20.0f, (float) std::min (20000.0, sr * 0.45)) : own;
        const float goal = ! follow || n.sure() ? 1.0f : 0.0f;
        const float ms = ! follow ? 20.0f : goal > part ? 25.0f : 180.0f;
        /* as good as silent: the band moves over unheard, else it glides */
        if (freq <= 0 || (part < 0.02f && follow)) freq = want;
        else freq *= std::pow (want / freq, follow ? 1.0f - std::exp ((float) -samples / (0.012f * (float) sr)) : ownGlide);
        part += (goal - part) * (1.0f - std::exp ((float) -samples / (ms * 0.001f * (float) sr)));
        if (! follow && part > 0.9999f) part = 1.0f;
    }
};
