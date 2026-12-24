/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D1GG3R: which samples sound alike? Plain C++ (tests/samplematch_test.cpp).
 *
 * A sample becomes a print of 82 bytes: 16 bands (45 Hz .. 16 kHz) in four stretches of time - the hit (0-30 ms), the body
 * (30-120 ms), the tail (120-500 ms) and the rest (to 6 s) - plus how long it rings and how dense it is. Level, the silence
 * in front and the sample rate don't count. Two prints are compared band by band, the hit and the body weigh the most. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace samplematch
{
    constexpr int BANDS = 16, PARTS = 4, SIZE = BANDS * PARTS + 18;   /* + the pitch profile (16), length, density */
    using Print = std::array<uint8_t, (size_t) SIZE>;
    constexpr double SECONDS = 6.0;                                   /* so much of a file is listened to */

    inline void fft (std::vector<float>& re, std::vector<float>& im)
    {
        const size_t n = re.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double a = -2.0 * 3.14159265358979323846 / (double) len;
            const float wr = (float) std::cos (a), wi = (float) std::sin (a);
            for (size_t i = 0; i < n; i += len)
            {
                float cr = 1.0f, ci = 0.0f;
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const size_t p = i + k, q = p + len / 2;
                    const float xr = re[q] * cr - im[q] * ci, xi = re[q] * ci + im[q] * cr;
                    re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi;
                    const float t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
                }
            }
        }
    }

    inline double band (double f) { return std::clamp (std::log2 (std::max (f, 45.0) / 45.0) / std::log2 (16000.0 / 45.0) * BANDS, 0.0, BANDS - 1.0e-6); }

    /* false: nothing to hear in it */
    inline bool listen (const float* x, int n, double sr, Print& out)
    {
        out.fill (0);
        if (x == nullptr || n < 64 || ! (sr > 1000.0)) return false;
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) if (std::isfinite (x[i])) peak = std::max (peak, std::abs (x[i]));
        if (peak < 1.0e-4f) return false;
        int start = 0;
        while (start < n - 64 && ! (std::abs (x[start]) > peak * 0.03f)) ++start;

        size_t N = 256;                                               /* about 23 ms */
        while ((double) N < sr * 0.018) N <<= 1;
        const int hop = (int) N / 2;
        std::array<double, (size_t) (BANDS * PARTS)> e {};
        std::array<int, PARTS> count {};
        std::array<double, 16> low {};
        std::vector<float> re (N), im (N), env;
        const int last = std::min (n, start + (int) (sr * SECONDS));
        for (int at = start; at < last; at += hop)
        {
            const double t = (double) (at - start) / sr;
            double sum = 0.0;
            for (size_t i = 0; i < N; ++i)
            {
                const int k = at + (int) i;
                const float v = k < last && std::isfinite (x[k]) ? x[k] / peak : 0.0f;
                sum += (double) v * v;
                /* the first block keeps its hit: only its end fades */
                const float w = at == start && i < N / 2 ? 1.0f : 0.5f - 0.5f * (float) std::cos (2.0 * 3.14159265358979 * ((double) i + 0.5) / (double) N);
                re[i] = v * w; im[i] = 0.0f;
            }
            env.push_back ((float) std::sqrt (sum / (double) N));
            if (sum < 1.0e-9) { ++count[(size_t) (t < 0.03 ? 0 : t < 0.12 ? 1 : t < 0.5 ? 2 : 3)]; continue; }
            fft (re, im);
            const size_t part = t < 0.03 ? 0 : t < 0.12 ? 1 : t < 0.5 ? 2 : 3;
            ++count[part];
            for (size_t k = 1; k < N / 2; ++k)
            {
                const double f = (double) k * sr / (double) N, half = 0.5 * sr / (double) N;
                if (f > 16000.0) break;
                const double p = ((double) re[k] * re[k] + (double) im[k] * im[k]) / ((double) N * (double) N);
                /* a line of the FFT is wider than a band at the bottom: it is shared out by how far it reaches into each */
                const double lo = band (f - half), hi = std::max (lo + 1.0e-6, band (f + half));
                for (int b = (int) lo; b <= std::min (BANDS - 1, (int) hi); ++b)
                    e[part * BANDS + (size_t) b] += p * std::max (0.0, std::min (hi, b + 1.0) - std::max (lo, (double) b)) / (hi - lo);
            }
        }
        double top = 1.0e-12;
        for (size_t p = 0; p < PARTS; ++p)
            for (size_t b = 0; b < BANDS; ++b)
            {
                auto& v = e[p * BANDS + b];
                if (count[p] > 0) v /= count[p];
                top = std::max (top, v);
            }
        for (size_t i = 0; i < e.size(); ++i)
            out[i] = (uint8_t) std::clamp ((int) std::lround ((10.0 * std::log10 (e[i] / top + 1.0e-9) + 60.0) / 60.0 * 255.0), 0, 255);

        /* where the bottom sits (30 .. 480 Hz in quarter octaves): a high tom is not a low one, although both fall into the same bands */
        {
            const int from = start + (int) (sr * 0.03), len = std::min (last - from, (int) (sr * 0.35));
            double best = 1.0e-12;
            if (len > (int) (sr * 0.02))
                for (int q = 0; q < 16; ++q)
                {
                    const double w = 2.0 * 3.14159265358979 * 30.0 * std::pow (2.0, q / 4.0) / sr, c = 2.0 * std::cos (w);
                    double a = 0.0, b = 0.0;
                    for (int i = 0; i < len; ++i)
                    {
                        const float v = std::isfinite (x[from + i]) ? x[from + i] / peak : 0.0f;
                        const double y = v * (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * i / len)) + c * a - b; b = a; a = y;
                    }
                    low[(size_t) q] = std::max (0.0, a * a + b * b - c * a * b) / ((double) len * len);
                    best = std::max (best, low[(size_t) q]);
                }
            for (size_t q = 0; q < 16; ++q)
                out[(size_t) (BANDS * PARTS) + q] = best < 1.0e-7 ? 0 : (uint8_t) std::clamp ((int) std::lround ((10.0 * std::log10 (low[q] / best + 1.0e-9) + 24.0) / 24.0 * 255.0), 0, 255);
        }
        /* how long until it has fallen by 30 dB for good, and how much of that time it is loud */
        float mx = 1.0e-9f; for (auto v : env) mx = std::max (mx, v);
        int end = 0, loud = 0;
        for (int i = 0; i < (int) env.size(); ++i) if (env[(size_t) i] > mx * 0.0316f) end = i + 1;
        for (int i = 0; i < end; ++i) if (env[(size_t) i] > mx * 0.25f) ++loud;
        const double secs = std::max (0.01, (double) end * hop / sr);
        out[SIZE - 2] = (uint8_t) std::clamp ((int) std::lround (std::log2 (secs / 0.01) / std::log2 (SECONDS / 0.01) * 255.0), 0, 255);
        out[SIZE - 1] = (uint8_t) std::clamp (end > 0 ? loud * 255 / end : 0, 0, 255);
        return true;
    }

    /* 0 = the same, about 1 = nothing in common */
    inline float distance (const Print& a, const Print& b)
    {
        static const float w[PARTS] = { 1.0f, 1.0f, 0.7f, 0.4f };
        double sum = 0.0, all = 0.0;
        for (int p = 0; p < PARTS; ++p)
            for (int i = 0; i < BANDS; ++i)
            {
                const size_t k = (size_t) (p * BANDS + i);
                const double d = ((double) a[k] - b[k]) / 255.0, m = w[p] * (0.15 + std::max (a[k], b[k]) / 255.0);
                sum += d * d * m; all += m;
            }
        double tone = 0.0;
        for (int i = 0; i < 16; ++i) { const size_t k = (size_t) (BANDS * PARTS + i); const double d = ((double) a[k] - b[k]) / 255.0; tone += d * d / 16.0; }
        const double len = ((double) a[SIZE - 2] - b[SIZE - 2]) / 255.0, den = ((double) a[SIZE - 1] - b[SIZE - 1]) / 255.0;
        return (float) std::sqrt (sum / std::max (1.0e-6, all) + 0.12 * tone + 0.8 * len * len + 0.08 * den * den);
    }
    inline int percent (float d) { return std::clamp ((int) std::lround (100.0 * std::exp (-2.6 * (double) d)), 0, 100); }
}
