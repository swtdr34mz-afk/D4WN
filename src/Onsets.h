/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace kit
{
/* ---------------------------------------------------------------------------------- the slicer's ears --- */
/* where the hits are: a jump in the energy of the bright part (the transient), sensitivity 0..1; frame 0 always */
inline std::vector<int> onsets (const float* x, int n, double sr, float sensitivity)
{
    std::vector<int> out { 0 };
    const int hop = std::max (64, (int) (sr * 0.005));
    const int frames = n / hop;
    if (frames < 4) return out;
    std::vector<float> e ((size_t) frames, 0.0f);
    float prev = 0, emax = 1e-12f;
    for (int f = 0; f < frames; ++f)
    {
        float acc = 0;
        for (int i = f * hop; i < (f + 1) * hop; ++i) { const float d = x[i] - prev; prev = x[i]; acc += d * d + 0.25f * x[i] * x[i]; }
        e[(size_t) f] = acc;
        emax = std::max (emax, acc);
    }
    const float jump = 1.5f + (1.0f - sensitivity) * 5.0f;              /* how much louder than just before (log) */
    const float floor = emax * std::pow (10.0f, -(1.5f + 3.5f * sensitivity));
    const int gap = std::max (1, (int) (0.06 * sr / hop));
    int last = -gap;
    for (int f = 3; f < frames; ++f)
    {
        const float before = (e[(size_t) f - 1] + e[(size_t) f - 2] + e[(size_t) f - 3]) / 3.0f + 1e-12f;
        if (e[(size_t) f] > floor && std::log (e[(size_t) f] / before) > jump && f - last >= gap)
        {
            const int at = std::max (0, f * hop - hop / 2);
            if (at > out.back() + hop) out.push_back (at);
            last = f;
        }
    }
    return out;
}
}
