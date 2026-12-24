/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* What goes into the mastering and what comes out, in small steps for the picture. Written by the audio thread, read by
 * the window; only while somebody looks. */
#pragma once
#include <atomic>
#include <cmath>
#include <array>
#include <algorithm>

struct DuelTap
{
    static constexpr int size = 2048, chunk = 512;       /* about 20 seconds, 10 ms a step */
    struct Step { float peak = 0, low = 0, mid = 0, high = 0, sq = 0; };
    std::array<Step, size> ring {};
    std::atomic<uint32_t> written { 0 };
    std::atomic<float> rate { 48000.0f };
    static constexpr int rawSize = 4096;
    std::array<std::atomic<float>, rawSize> raw {};      /* the last samples, for the spectrum */
    std::atomic<uint32_t> rawAt { 0 };
    void prepare (double sr) { rate = (float) sr; a1 = 1.0f - std::exp (-6.2832f * 160.0f / (float) sr); a2 = 1.0f - std::exp (-6.2832f * 2500.0f / (float) sr); l1 = l2 = 0; now = {}; at = 0; }
    void push (const float* l, const float* r, int n)
    {
        auto ra = rawAt.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            const float x = 0.5f * (l[i] + r[i]);
            raw[ra++ % rawSize].store (x, std::memory_order_relaxed);
            l1 += a1 * (x - l1); l2 += a2 * (x - l2);
            now.peak = std::max (now.peak, std::max (std::abs (l[i]), std::abs (r[i])));
            now.low = std::max (now.low, std::abs (l1)); now.mid = std::max (now.mid, std::abs (l2 - l1)); now.high = std::max (now.high, std::abs (x - l2));
            now.sq += 0.5f * (l[i] * l[i] + r[i] * r[i]);
            if (++at < chunk) continue;
            if (! std::isfinite (l1) || ! std::isfinite (l2) || ! std::isfinite (now.sq)) { l1 = l2 = 0; now = {}; }
            now.sq /= (float) chunk;
            const auto w = written.load (std::memory_order_relaxed);
            ring[w % size] = now;
            written.store (w + 1, std::memory_order_release);
            now = {}; at = 0;
        }
        rawAt.store (ra, std::memory_order_release);
    }
    /* back = 0: the newest */
    Step get (int back) const { const auto w = written.load (std::memory_order_acquire); return back < (int) std::min<uint32_t> (w, size - 4) ? ring[(w - 1 - (uint32_t) back) % size] : Step{}; }
private:
    float a1 = 0.02f, a2 = 0.3f, l1 = 0, l2 = 0;
    Step now;
    int at = 0;
};
