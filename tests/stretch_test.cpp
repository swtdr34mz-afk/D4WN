/* SPDX-License-Identifier: GPL-3.0-or-later */
/* D4WN's time stretch: hits on the dot and none of them lost, a tone keeps its pitch and its level, and what is not stretched stays as it is */
#include "../src/StretchDsp.h"
#include <chrono>
#include <cstdio>
static int fails = 0;
static void ok (bool good, const char* what, double a = 0, double b = 0) { std::printf ("%s %s (%.4f, %.4f)\n", good ? "ok  " : "FAIL", what, a, b); if (! good) ++fails; }
static constexpr double sr = 48000.0;
using Sound = std::vector<float>;
static uint32_t rng = 7; static float noise() { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng / 2147483648.0f; }

static Sound render (const Sound& in, std::vector<stretch::Piece> p, double seconds, int channels = 1)
{
    std::vector<double> bangs; for (int h : stretch::hits (in.data(), (int) in.size(), sr)) bangs.push_back (h);
    stretch::Renderer r ([&] (int64_t at, int n, float* const* to) { for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) { const int64_t k = at + i; to[c][i] = k >= 0 && k < (int64_t) in.size() ? in[(size_t) k] * (c == 0 ? 1.0f : 0.5f) : 0.0f; } }, channels, sr);
    Sound out; for (auto& q : p) { q.o0 *= sr; q.o1 *= sr; q.s0 *= sr; q.s1 *= sr; }
    r.run (p, bangs, (int64_t) (seconds * sr), [&] (const float* const* x, int n) { out.insert (out.end(), x[channels - 1], x[channels - 1] + n); return true; });
    return out;
}
static std::vector<double> bangs (const Sound& x) { std::vector<double> o; for (int h : stretch::hits (x.data(), (int) x.size(), sr)) o.push_back (h / sr); return o; }
static double apart (const std::vector<double>& a, const std::vector<double>& b) { if (a.size() != b.size()) { for (double x : a) std::printf ("%.3f ", x); std::printf ("(%d, not %d) ", (int) a.size(), (int) b.size()); return 99; } double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max (m, std::abs (a[i] - b[i])); return m; }
static double level (const Sound& x, double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * sr); i < (int) (b * sr) && i < (int) x.size(); ++i, ++n) s += x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / std::max (1, n)); }
static double pitch (const Sound& x, double a, double b) { int n = 0, first = -1, last = 0; for (int i = (int) (a * sr) + 1; i < (int) (b * sr); ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) { if (first < 0) first = i; else ++n; last = i; } return n * sr / std::max (1, last - first); }

int main()
{
    /* drums: a hit every half second, the third and the sixth late; kick, snare and hat */
    const std::vector<double> at { 0.10, 0.60, 1.17, 1.60, 2.10, 2.68, 3.10, 3.35, 3.60 }; Sound drums ((size_t) (4.2 * sr), 0.0f);
    for (size_t h = 0; h < at.size(); ++h) for (int i = 0; i < 19200 && (size_t) (at[h] * sr) + (size_t) i < drums.size(); ++i)
    {
        const double t = i / sr; const float v = h % 3 == 0 ? 0.9f * (float) (std::exp (-t * 14) * std::sin (6.283 * (50 * t + 4.0 * (1 - std::exp (-t * 30))))) : h % 3 == 1 ? 0.6f * noise() * (float) std::exp (-t * 22) : 0.4f * noise() * (float) std::exp (-t * 70);
        drums[(size_t) (at[h] * sr) + (size_t) i] += v;
    }
    const auto heard = bangs (drums); ok (apart (heard, at) < 0.004, "the hits are found", apart (heard, at));
    {   const auto same = render (drums, { { 0, 4.2, 0, 4.2 } }, 4.2); double off = 0; for (size_t i = 0; i < same.size(); ++i) off = std::max (off, (double) std::abs (same[i] - drums[i])); ok (same.size() == (size_t) (4.2 * sr) && off < 1.0e-5, "nothing to stretch: the recording itself", off); }
    for (double f : { 0.5, 0.67, 0.8, 0.95, 1.05, 1.25, 1.5, 2.0, 3.0 })
    {
        const auto x = render (drums, { { 0, 4.2 * f, 0, 4.2 } }, 4.2 * f); auto want = heard; for (auto& w : want) w *= f; const auto got = bangs (x); char n[80]; std::snprintf (n, sizeof n, "drums x %.2f: every hit once, where it belongs", f); ok (apart (got, want) < 0.004, n, apart (got, want));
        double l = 0, k = 0; for (size_t i = 0; i < at.size(); ++i) { l += level (x, want[i], want[i] + 0.04); k += level (drums, heard[i], heard[i] + 0.04); } std::snprintf (n, sizeof n, "drums x %.2f: and as hard as recorded", f); ok (std::abs (l / k - 1.0) < 0.06, n, l / k);
    }
    {   /* pins: the late ones onto the beat, the others stay */
        const auto x = render (drums, { { 0, 0.60, 0, heard[1] }, { 0.60, 1.10, heard[1], heard[2] }, { 1.10, 1.60, heard[2], heard[3] }, { 1.60, 2.10, heard[3], heard[4] }, { 2.10, 2.60, heard[4], heard[5] }, { 2.60, 3.10, heard[5], heard[6] }, { 3.10, 4.2, heard[6], 4.2 } }, 4.2, 2);
        const auto got = bangs (x); const double d = apart (got, { 0.10, 0.60, 1.10, 1.60, 2.10, 2.60, 3.10, 3.35, 3.60 }); ok (d < 0.004, "pinned onto the beat, two channels", d);
    }
    /* a bass, a chord */
    for (double f : { 0.7, 1.3, 2.0 })
    {
        Sound bass ((size_t) (4 * sr)), chord ((size_t) (4 * sr)); for (size_t i = 0; i < bass.size(); ++i) { const double t = i / sr; bass[i] = 0.5f * (float) std::sin (6.28318530718 * 55 * t); chord[i] = 0.2f * (float) (std::sin (6.28318530718 * 220 * t) + std::sin (6.28318530718 * 277.18 * t) + std::sin (6.28318530718 * 329.63 * t)); }
        const auto b = render (bass, { { 0, 4 * f, 0, 4 } }, 4 * f), c = render (chord, { { 0, 4 * f, 0, 4 } }, 4 * f); char n[80];
        std::snprintf (n, sizeof n, "bass x %.1f: 55 Hz stay 55 Hz", f); ok (std::abs (pitch (b, 0.3, 4 * f - 0.3) - 55.0) < 0.4, n, pitch (b, 0.3, 4 * f - 0.3));
        double lo = 9, hi = 0; for (double t = 0.1; t < 4 * f - 0.3; t += 0.05) { const double l = level (b, t, t + 0.1); lo = std::min (lo, l); hi = std::max (hi, l); } std::snprintf (n, sizeof n, "bass x %.1f: as loud all along", f); ok (hi / lo < 1.15, n, lo, hi);
        const double l = level (c, 0.2, 4 * f - 0.2) / level (chord, 0.2, 3.8); std::snprintf (n, sizeof n, "chord x %.1f: as loud", f); ok (std::abs (l - 1.0) < 0.1, n, l);
        float jump = 0; for (size_t i = 1; i < b.size(); ++i) jump = std::max (jump, std::abs (b[i] - b[i - 1])); std::snprintf (n, sizeof n, "bass x %.1f: no clicks", f); ok (jump < 0.012f, n, jump);
    }
    {   /* backwards in the recording (a loop): no click, and the time is right */
        const auto x = render (drums, { { 0, 2, 0.10, 2.10 }, { 2, 4, 0.10, 2.10 } }, 4.0); std::vector<double> want { 0.0, 0.5, 1.07, 1.5, 2.0, 2.5, 3.07, 3.5 }; const auto got = bangs (x); ok (apart (got, want) < 0.006, "played twice: both times in time", apart (got, want)); }
    {   Sound big ((size_t) (60 * sr)); for (auto& v : big) v = 0.2f * noise(); const auto t0 = std::chrono::steady_clock::now(); const auto x = render (big, { { 0, 72, 0, 60 } }, 72); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); ok (x.size() == (size_t) (72 * sr) && s < 20.0, "a minute is done in no time", s); }
    std::printf (fails == 0 ? "ok\n" : "%d FAIL\n", fails); return fails;
}
