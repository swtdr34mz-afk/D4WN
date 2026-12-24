/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The mastering's ear: 15 seconds of the mix, and what it finds in them - what kind of music it is (only drums, only a bass,
 * a voice, one wind instrument, chords, a whole song), its spectrum, its punch, its lowest note. Nothing is changed here.
 * Pure C++, runs on a thread of its own (about a second for 15 seconds of sound). */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace ear
{
constexpr double pi = 3.14159265358979323846;

struct Fft
{
    int n; std::vector<std::complex<float>> tw; std::vector<int> rev;
    explicit Fft (int size) : n (size), tw ((size_t) size / 2), rev ((size_t) size)
    {
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, (float) (-2 * pi * i / n));
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
    }
    void run (std::vector<std::complex<float>>& a) const
    {
        for (int i = 0; i < n; ++i) if (rev[(size_t) i] > i) std::swap (a[(size_t) i], a[(size_t) rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
            for (int i = 0, step = n / len; i < n; i += len)
                for (int j = 0; j < len / 2; ++j) { const auto u = a[(size_t) (i + j)], v = a[(size_t) (i + j + len / 2)] * tw[(size_t) (j * step)]; a[(size_t) (i + j)] = u + v; a[(size_t) (i + j + len / 2)] = u - v; }
    }
};

/* third octaves from 25 Hz to 16 kHz */
constexpr int numBands = 29;
inline double bandHz (int b) { return 25.0 * std::pow (2.0, b / 3.0); }
using Bands = std::array<double, numBands>;      /* dB */

inline double db (double power) { return 10.0 * std::log10 (std::max (1e-14, power)); }

struct Biq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
inline Biq pass (bool low, double f, double fs, double q = 0.7071) { const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al; Biq r; const double k = low ? (1 - c) : (1 + c); r.b0 = r.b2 = k / 2 / a0; r.b1 = (low ? k : -k) / a0; r.a1 = -2 * c / a0; r.a2 = (1 - al) / a0; return r; }
inline Biq highShelf (double f, double g, double fs) { const double A = std::pow (10.0, g / 40), w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / 2 * 1.41421356, s = 2 * std::sqrt (A) * al, a0 = (A + 1) - (A - 1) * c + s; Biq r; r.b0 = A * ((A + 1) + (A - 1) * c + s) / a0; r.b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0; r.b2 = A * ((A + 1) + (A - 1) * c - s) / a0; r.a1 = 2 * ((A - 1) - (A + 1) * c) / a0; r.a2 = ((A + 1) - (A - 1) * c - s) / a0; return r; }

/* loudness as EBU R128 has it: K-weighted blocks of 400 ms, the quiet ones left out */
struct Loud { double integrated = -70, loudest = -70; };      /* loudest: the loudest 3 seconds */
inline Loud loudness (const std::vector<float>& L, const std::vector<float>& R, double fs)
{
    Biq s1 = highShelf (1500, 4.0, fs), s2 = s1, h1 = pass (false, 38, fs, 0.5), h2 = h1;
    const int step = (int) (fs * 0.1); std::vector<double> ten; double acc = 0; int n = 0;
    for (size_t i = 0; i < L.size(); ++i) { const double a = h1.run (s1.run (L[i])), b = h2.run (s2.run (R[i])); acc += a * a + b * b; if (++n == step) { ten.push_back (acc / n); acc = 0; n = 0; } }
    std::vector<double> bl; for (size_t i = 3; i < ten.size(); ++i) bl.push_back (0.25 * (ten[i] + ten[i - 1] + ten[i - 2] + ten[i - 3]));
    Loud o; auto lu = [] (double m) { return -0.691 + 10 * std::log10 (std::max (1e-12, m)); };
    double sum = 0; int c = 0; for (double b : bl) if (lu (b) > -70) { sum += b; ++c; }
    if (c == 0) return o;
    const double gate = sum / c * 0.1; double s = 0; int k = 0; for (double b : bl) if (b > gate && lu (b) > -70) { s += b; ++k; }
    if (k > 0) o.integrated = lu (s / k);
    for (size_t i = 0; i + 30 <= ten.size(); ++i) { double m = 0; for (size_t j = 0; j < 30; ++j) m += ten[i + j]; o.loudest = std::max (o.loudest, lu (m / 30)); }
    if (ten.size() < 30) o.loudest = o.integrated;
    return o;
}

/* the long-term spectrum in third octaves, silent moments left out */
inline Bands spectrum (const std::vector<float>& L, const std::vector<float>& R, double fs, bool side = false)
{
    constexpr int N = 8192, H = 4096; static const Fft fft (N);
    std::vector<std::complex<float>> a (N); std::vector<double> pw (N / 2, 0.0), one (N / 2);
    std::vector<std::vector<float>> frames; std::vector<double> lev; double top = 0;
    for (size_t at = 0; at + N <= L.size(); at += H)
    {
        for (int i = 0; i < N; ++i) { const float x = side ? 0.5f * (L[at + (size_t) i] - R[at + (size_t) i]) : 0.5f * (L[at + (size_t) i] + R[at + (size_t) i]); a[(size_t) i] = x * (float) (0.5 - 0.5 * std::cos (2 * pi * i / N)); }
        fft.run (a); double e = 0; std::vector<float> f (N / 2); for (int i = 1; i < N / 2; ++i) { f[(size_t) i] = std::norm (a[(size_t) i]); e += f[(size_t) i]; }
        frames.push_back (std::move (f)); lev.push_back (e); top = std::max (top, e);
    }
    int used = 0; for (size_t k = 0; k < frames.size(); ++k) if (lev[k] > top * 1e-4) { ++used; for (int i = 1; i < N / 2; ++i) pw[(size_t) i] += frames[k][(size_t) i]; }
    Bands o {}; const double hz = fs / N, norm = 1.0 / (std::max (1, used) * (double) N * N * 0.1875);
    for (int b = 0; b < numBands; ++b)
    {
        const double lo = bandHz (b) / 1.122462, hi = bandHz (b) * 1.122462; double s = 0;
        for (int i = std::max (1, (int) std::floor (lo / hz)); i <= std::min (N / 2 - 1, (int) std::ceil (hi / hz)); ++i) { const double a0 = std::max (lo, (i - 0.5) * hz), a1 = std::min (hi, (i + 0.5) * hz); if (a1 > a0) s += pw[(size_t) i] * (a1 - a0) / hz; }
        o[(size_t) b] = db (s * norm);
    }
    return o;
}
inline double region (const Bands& b, double lo, double hi) { double s = 0; for (int i = 0; i < numBands; ++i) if (bandHz (i) >= lo * 0.99 && bandHz (i) <= hi * 1.01) s += std::pow (10.0, b[(size_t) i] / 10); return db (s); }

/* how far the hits stick out: the loudest 5 ms of every hit over the 300 ms around it, in dB */
inline double punch (const std::vector<float>& L, const std::vector<float>& R, double fs)
{
    const int h = std::max (1, (int) (fs * 0.005)); std::vector<double> e;
    for (size_t i = 0; i + (size_t) h <= L.size(); i += (size_t) h) { double s = 0; for (int k = 0; k < h; ++k) s += (double) L[i + (size_t) k] * L[i + (size_t) k] + (double) R[i + (size_t) k] * R[i + (size_t) k]; e.push_back (s / h); }
    std::vector<double> p; for (size_t i = 0; i + 60 <= e.size(); i += 60) { double m = 0, a = 0; for (size_t k = 0; k < 60; ++k) { m = std::max (m, e[i + k]); a += e[i + k]; } if (a > 1e-7) p.push_back (db (m) - db (a / 60)); }
    if (p.empty()) return 0; std::nth_element (p.begin(), p.begin() + (long) p.size() / 2, p.end()); return p[p.size() / 2];
}

struct Heard
{
    Bands mid {}, side {};
    Loud loud; double peakDb = -100, crest = 0, punch = 0;
    double percussive = 0;       /* 0 .. 1: how much of it is hits */
    double single = 0;           /* 0 .. 1: how often there is exactly one clear note */
    double noteLow = 0, noteMid = 0, noteHigh = 0;      /* Hz: where the single notes are */
    double wander = 0;           /* semitones: how much those notes move */
    double glide = 0;            /* cents from moment to moment inside a note: a voice, vibrato */
    double hits = 0;             /* per second */
    double silent = 0;           /* 0 .. 1 of the time */
    double lowShare = 0, topShare = 0;      /* energy below 120 Hz / above 5 kHz, dB against the rest */
    double lowTime = 0, midTime = 0;        /* how much of the time something plays below 120 Hz / from 250 Hz to 2 kHz, held (not a hit) */
    double sideLow = 0, sideAll = 0;        /* side against mid, power */
    double tones = 0;            /* 0 .. 1: how much of it is held tones */
    bool enough = false;
};

inline Heard listen (const std::vector<float>& L, const std::vector<float>& R, double fs)
{
    Heard h; if (L.size() < (size_t) (fs * 2)) return h;
    h.enough = true;
    double pk = 0, ms = 0; for (size_t i = 0; i < L.size(); ++i) { pk = std::max ({ pk, (double) std::abs (L[i]), (double) std::abs (R[i]) }); ms += 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]); }
    ms /= (double) L.size(); h.peakDb = 20 * std::log10 (std::max (1e-9, pk)); h.crest = h.peakDb - db (ms);
    if (h.peakDb < -60) { h.enough = false; return h; }
    h.loud = loudness (L, R, fs); h.mid = spectrum (L, R, fs); h.side = spectrum (L, R, fs, true); h.punch = punch (L, R, fs);
    { double m = 0, s = 0; for (int b = 0; b < numBands; ++b) { m += std::pow (10.0, h.mid[(size_t) b] / 10); s += std::pow (10.0, h.side[(size_t) b] / 10); } h.sideAll = s / std::max (1e-12, m); h.sideLow = std::pow (10.0, (region (h.side, 25, 120) - region (h.mid, 25, 120)) / 10); }
    h.lowShare = region (h.mid, 25, 120) - region (h.mid, 160, 16000); h.topShare = region (h.mid, 5000, 16000) - region (h.mid, 160, 4000);

    /* hits and held tones: a picture of 84 half-third octaves by 11 ms, smoothed along time (tones stay) and along pitch (hits stay) */
    constexpr int N = 2048, B = 84; static const Fft fft (N); const int hop = (int) (fs * 0.0107);
    std::vector<std::complex<float>> a (N); std::vector<std::array<float, B>> pic; std::vector<double> lev;
    std::array<int, B + 1> edge {}; for (int b = 0; b <= B; ++b) edge[(size_t) b] = std::max (1, (int) std::round (45.0 * std::pow (2.0, b * 8.4 / B) / (fs / N)));
    for (size_t at = 0; at + N <= L.size(); at += (size_t) hop)
    {
        for (int i = 0; i < N; ++i) a[(size_t) i] = 0.5f * (L[at + (size_t) i] + R[at + (size_t) i]) * (float) (0.5 - 0.5 * std::cos (2 * pi * i / N));
        fft.run (a); std::array<float, B> f {}; double e = 0;
        for (int b = 0; b < B; ++b) { double s = 0; int c = 0; for (int i = edge[(size_t) b]; i < std::max (edge[(size_t) b] + 1, edge[(size_t) b + 1]) && i < N / 2; ++i) { s += std::norm (a[(size_t) i]); ++c; } f[(size_t) b] = (float) std::sqrt (s / std::max (1, c)); e += s; }
        pic.push_back (f); lev.push_back (e);
    }
    const int T = (int) pic.size(); double top = 0; for (double v : lev) top = std::max (top, v);
    double ph = 0, pp = 0; std::vector<float> w; std::vector<double> flux ((size_t) T, 0.0); int quiet = 0, lowOn = 0, midOn = 0;
    double lowTop = 0, midTop = 0; std::vector<double> lowH ((size_t) T), midH ((size_t) T);
    for (int t = 0; t < T; ++t)
    {
        if (lev[(size_t) t] < top * 3e-4) ++quiet;
        for (int b = 0; b < B; ++b)
        {
            w.clear(); for (int k = -9; k <= 9; ++k) if (t + k >= 0 && t + k < T) w.push_back (pic[(size_t) (t + k)][(size_t) b]); std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end()); const double hm = w[w.size() / 2];
            w.clear(); for (int k = -8; k <= 8; ++k) if (b + k >= 0 && b + k < B) w.push_back (pic[(size_t) t][(size_t) (b + k)]); std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end()); const double pm = w[w.size() / 2];
            const double x = pic[(size_t) t][(size_t) b], e = x * x * (1.0 + b * 0.02), m = hm * hm / (hm * hm + pm * pm + 1e-20);
            ph += e * m; pp += e * (1 - m);
            if (b < 14) lowH[(size_t) t] += hm * hm; else if (b > 24 && b < 55) midH[(size_t) t] += hm * hm * m;
            if (t > 0) flux[(size_t) t] += std::max (0.0, std::log1p (200.0 * x) - std::log1p (200.0 * pic[(size_t) (t - 1)][(size_t) b]));
        }
        lowTop = std::max (lowTop, lowH[(size_t) t]); midTop = std::max (midTop, midH[(size_t) t]);
    }
    for (int t = 0; t < T; ++t) { lowOn += lowH[(size_t) t] > lowTop * 0.03; midOn += midH[(size_t) t] > midTop * 0.03; }
    h.percussive = pp / std::max (1e-20, ph + pp); h.tones = 1 - h.percussive; h.silent = (double) quiet / T; h.lowTime = (double) lowOn / T; h.midTime = (double) midOn / T;
    { double mean = 0; for (double v : flux) mean += v; mean /= T; int n = 0, last = -20; for (int t = 1; t + 1 < T; ++t) if (flux[(size_t) t] > mean * 2.2 && flux[(size_t) t] >= flux[(size_t) t - 1] && flux[(size_t) t] >= flux[(size_t) t + 1] && t - last > 6) { ++n; last = t; } h.hits = n / (T * hop / fs); }

    /* one note at a time? (YIN on a quarter of the samples) */
    {
        const int D = std::max (1, (int) std::round (fs / 11025)); const double f2 = fs / D; std::vector<float> x; Biq lp = pass (true, 3500, fs), lq = lp;
        for (size_t i = 0; i < L.size(); ++i) { const double y = lq.run (lp.run (0.5 * (L[i] + R[i]))); if (i % (size_t) D == 0) x.push_back ((float) y); }
        const int W = (int) (f2 * 0.046), tMax = (int) (f2 / 38), tMin = std::max (3, (int) (f2 / 1300)), st = (int) (f2 * 0.02);
        std::vector<double> notes; std::vector<double> d ((size_t) tMax + 1); int act = 0; double prev = -1, gl = 0; int gn = 0, clear = 0; double eTop = 0; std::vector<double> en;
        for (size_t at = 0; at + (size_t) (W + tMax) < x.size(); at += (size_t) st) { double e = 0; for (int i = 0; i < W; ++i) e += (double) x[at + (size_t) i] * x[at + (size_t) i]; en.push_back (e); eTop = std::max (eTop, e); }
        size_t fr = 0;
        for (size_t at = 0; at + (size_t) (W + tMax) < x.size(); at += (size_t) st, ++fr)
        {
            if (en[fr] < eTop * 1e-3) { prev = -1; continue; }
            ++act; double run = 0; int best = -1; double bv = 9;
            for (int t = 1; t <= tMax; ++t)
            {
                double s = 0; const float* p = x.data() + at; const float* q = p + t; for (int i = 0; i < W; ++i) { const float v = p[i] - q[i]; s += (double) (v * v); }
                run += s; d[(size_t) t] = s * t / std::max (1e-20, run);
                if (t > tMin + 1 && d[(size_t) t - 1] < 0.12 && d[(size_t) t - 1] <= d[(size_t) t] && best < 0) { best = t - 1; bv = d[(size_t) t - 1]; break; }
            }
            if (best < 0) { prev = -1; continue; }
            ++clear; double tt = best; { const double y0 = d[(size_t) best - 1], y1 = bv, y2 = d[(size_t) best + 1], den = y0 - 2 * y1 + y2; if (std::abs (den) > 1e-12) tt += 0.5 * (y0 - y2) / den; }
            const double semi = 12 * std::log2 (f2 / tt / 55.0); notes.push_back (semi);
            if (prev > -900 && prev != -1 && std::abs (semi - prev) < 0.8) { gl += std::abs (semi - prev) * 100; ++gn; } prev = semi;
        }
        h.single = act > 0 ? (double) clear / act : 0; h.glide = gn > 0 ? gl / gn : 0;
        if (notes.size() > 5) { std::sort (notes.begin(), notes.end()); auto at = [&] (double q) { return notes[(size_t) (q * (double) (notes.size() - 1))]; }; h.noteLow = 55 * std::pow (2, at (0.05) / 12); h.noteMid = 55 * std::pow (2, at (0.5) / 12); h.noteHigh = 55 * std::pow (2, at (0.95) / 12); h.wander = at (0.9) - at (0.1); }
    }
    return h;
}
}
