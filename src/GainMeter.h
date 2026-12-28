/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* AUTO GAIN, the ear and the sums. Each channel is measured in front of its EQ, compressor and effects while the song plays: how
 * loud its loud parts are (pieces of 0.3 s, so a pause or a quiet verse does not count) and its highest peak. No JUCE in
 * here, no memory asked for on the audio thread: tests/gain_test.cpp. */
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace gain
{
static constexpr float silence = -60.0f;       /* below this nobody is playing */
static constexpr int enough = 4;               /* pieces with sound (1.2 s) before anything is said about a channel */
static constexpr float maxGain = 24.0f;        /* what PRE's GAIN can do */
static constexpr float topFader = 6.0f;
static constexpr int numTargets = 3;
static constexpr float targets[numTargets] = { -14.0f, -18.0f, -23.0f };
inline float ceilingOf (float target) { return std::min (-3.0f, target + 12.0f); }   /* no peak above this: drums are led by it */
inline float toDb (double power) { return (float) (10.0 * std::log10 (std::max (1.0e-12, power))); }

struct Heard { int pieces = 0; float level = -120.0f, peak = -120.0f; bool ok() const { return pieces >= enough; } };

struct Meter
{
    std::atomic<bool> active { false };

    void start() { active.store (false); again.store (true); active.store (true, std::memory_order_release); }
    void stop() { active.store (false); }

    /* audio thread */
    void push (const float* L, const float* R, int n, double sr)
    {
        if (again.exchange (false))
        {
            for (auto& b : bins) b.store (0, std::memory_order_relaxed);
            top.store (0.0f, std::memory_order_relaxed);
            sumL = sumR = 0; len = 0; pk = 0;
        }
        const int piece = std::max (1, (int) (0.3 * sr));
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = R[i];
            if (! std::isfinite (l) || ! std::isfinite (r)) continue;
            sumL += (double) l * l; sumR += (double) r * r;
            pk = std::max (pk, std::max (std::abs (l), std::abs (r)));
            if (++len < piece) continue;
            const float db = toDb (std::max (sumL, sumR) / len);          /* the louder side: a hard-panned sound is as hot as it is */
            if (db > silence) bins[binOf (db)].fetch_add (1, std::memory_order_relaxed);
            if (pk > top.load (std::memory_order_relaxed)) top.store (pk, std::memory_order_relaxed);
            sumL = sumR = 0; len = 0; pk = 0;
        }
    }

    /* message thread, any time */
    Heard heard() const
    {
        Heard h;
        if (again.load()) return h;
        int loudest = -1;
        for (int i = 0; i < numBins; ++i) if (const int c = (int) bins[i].load (std::memory_order_relaxed); c > 0) { h.pieces += c; loudest = i; }
        if (loudest < 0) return h;
        /* the loud parts: everything within 10 dB of the loudest piece */
        double p = 0; int n = 0;
        for (int i = std::max (0, loudest - (int) (10.0f / step)); i <= loudest; ++i) { const int c = (int) bins[i].load (std::memory_order_relaxed); p += c * std::pow (10.0, (lowest + (i + 0.5) * step) / 10.0); n += c; }
        h.level = toDb (p / std::max (1, n));
        const float t = top.load (std::memory_order_relaxed);
        h.peak = toDb ((double) t * t);
        return h;
    }
private:
    static constexpr float lowest = -60.0f, step = 0.25f;
    static constexpr int numBins = 360;                                   /* up to +30 dB */
    static int binOf (float db) { return std::clamp ((int) ((db - lowest) / step), 0, numBins - 1); }
    std::atomic<uint32_t> bins[numBins] {};
    std::atomic<float> top { 0.0f };
    std::atomic<bool> again { false };
    double sumL = 0, sumR = 0; float pk = 0; int len = 0;                 /* audio thread only */
};

/* how far a channel has to go: its loud parts to the target, but no peak over the ceiling. Less than 1 dB is left alone.
   `now`: the gain it has already (the measuring sits behind it) */
inline float change (const Heard& h, float target, float now)
{
    if (! h.ok()) return 0.0f;
    float d = std::min (target - h.level, ceilingOf (target) - h.peak);
    d = std::clamp (now + d, -maxGain, maxGain) - now;
    d = std::round (d * 10.0f) / 10.0f;
    return std::abs (d) < 1.0f ? 0.0f : d;
}
}
