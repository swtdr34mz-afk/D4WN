/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* DAWN'S EARS: she hears what comes out of D4WN, whoever plays it - a clip, a plugin's own sequencer while the song stands (DICHT, a
 * drum machine on an input), your hands on the keys. Before this she only saw that PLAY was pressed.
 * In::feed runs in the last plugin of the master (Safety.h), on the audio thread: how loud it is, a hundred times a second. Ears reads
 * that where she is drawn and finds out: is there music, how fast, where is the beat. No JUCE (tests/ears_test.cpp). */
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace ears
{
static constexpr int perSecond = 100;

struct In
{
    static constexpr int size = 2048;
    std::array<std::atomic<float>, size> full {}, low {};
    std::atomic<uint32_t> count { 0 };

    void feed (const float* l, const float* r, int n, double rate) noexcept
    {
        if (l == nullptr || rate < 8000.0) return;
        if (rate != was) { was = rate; coeff = (float) (1.0 - std::exp (-6.2831853 * 140.0 / rate)); }
        const double hop = rate / perSecond;
        for (int i = 0; i < n; ++i)
        {
            const float x = r != nullptr ? (l[i] + r[i]) * 0.5f : l[i];
            lp += coeff * (x - lp); lp2 += coeff * (lp - lp2);
            sum += x * x; sumLow += lp2 * lp2; at += 1.0; ++num;
            if (at >= hop)
            {
                at -= hop; const auto c = count.load (std::memory_order_relaxed);
                full[c % size].store (std::sqrt (sum / (float) num), std::memory_order_relaxed); low[c % size].store (std::sqrt (sumLow / (float) num), std::memory_order_relaxed);
                count.store (c + 1, std::memory_order_release); sum = sumLow = 0; num = 0;
            }
        }
        if (! std::isfinite (lp) || ! std::isfinite (lp2)) lp = lp2 = 0;
    }
private:
    double was = 0, at = 0; float coeff = 0, lp = 0, lp2 = 0, sum = 0, sumLow = 0; int num = 0;
};

class Ears
{
public:
    bool music() const { return on; }
    double bpm() const { return tempo; }       /* of what she hears; the song's, as long as she is not sure */
    double beat() const { return beats; }      /* runs forward while there is music; whole numbers are on the beat */
    int energy() const { return on ? busy : 0; }      /* 0 no beat, 1 a little, 2 a beat, 3 a lot */
    bool sure() const { return known; }

    void forget (const In& in) { *this = Ears(); seen = in.count.load (std::memory_order_acquire); }      /* from now on */
    void update (const In& in, double songBpm)
    {
        const auto now = in.count.load (std::memory_order_acquire);
        if (now - seen > (uint32_t) In::size / 2) seen = now - std::min<uint32_t> (now, 100);      /* long not looked, or another sound card */
        while (seen != now) { hop (in.full[seen % In::size].load (std::memory_order_relaxed), in.low[seen % In::size].load (std::memory_order_relaxed), songBpm); ++seen; }
    }

private:
    static constexpr int N = 600;      /* six seconds */
    std::array<float, N> flux {}; int fill = 0, pos = 0;
    uint32_t seen = 0; float lastF = 0, lastL = 0, top = 0.1f;
    int loudFor = 0, quietFor = 1000, sinceHit = 1000, sinceLook = 0, hitAt = 0; std::array<int, 32> hits {}; int clock = 0;
    bool on = false, known = false; int busy = 0; double tempo = 120, beats = 0, off = 0;

    float ago (int n) const { return flux[(size_t) ((pos - 1 - n + 2 * N) % N)]; }
    static float level (float x) { return std::log10 (1.0f + 300.0f * x); }

    void hop (float f, float l, double songBpm)
    {
        ++clock;
        const float a = level (f), b = level (l * 1.6f);
        float d = std::max (0.0f, a - lastF) + 1.6f * std::max (0.0f, b - lastL);
        lastF = a > lastF ? a : lastF + (a - lastF) * 0.35f; lastL = b > lastL ? b : lastL + (b - lastL) * 0.35f;
        flux[(size_t) pos] = d; pos = (pos + 1) % N; fill = std::min (fill + 1, N);
        /* a hit: a sharp rise */
        top = std::max (top * 0.9975f, std::max (0.25f, d)); ++sinceHit;
        if (d > 0.4f * top && d > 0.15f && sinceHit > 9) { sinceHit = 0; hits[(size_t) hitAt] = clock; hitAt = (hitAt + 1) % (int) hits.size(); }
        int recent = 0; for (int h : hits) if (h > 0 && clock - h < 3 * perSecond) ++recent;
        /* is there music? Three hits, or a sound that stands for two seconds. A single key is not enough; a pause of a bar is no end */
        if (f > 0.006f) { ++loudFor; quietFor = 0; } else { ++quietFor; if (quietFor > 40) loudFor = 0; }
        const bool was = on;
        if (! on) on = quietFor == 0 && (recent >= 3 || (loudFor > 2 * perSecond && f > 0.012f));
        else if (quietFor > 2 * perSecond) on = false;
        if (on && ! was) { tempo = songBpm; known = false; off = 0; beats = std::ceil (beats / 4.0) * 4.0; sinceLook = 1000; }
        if (! on) { known = false; busy = 0; if (quietFor > 3 * perSecond) fill = 0; return; }
        busy = recent < 2 ? 0 : recent < 6 ? 1 : recent < 14 ? 2 : 3;
        if (! known) tempo = songBpm;
        /* her beat: runs on by the tempo and glides to where the hits are */
        const double slip = off * 0.03; off -= slip;
        beats += std::max (0.0, tempo / 60.0 / perSecond + slip);
        if (++sinceLook >= perSecond / 2 && fill >= 2 * perSecond && recent >= 3) { sinceLook = 0; look (songBpm); }
    }

    /* how well a tempo fits: the rises one, two and four beats apart meet */
    double fits (double lag) const
    {
        double s = 0, w = 0;
        for (int k : { 1, 2, 4 })
        {
            const double L = lag * k; const int whole = (int) L; const float fr = (float) (L - whole); if (whole + 2 >= fill - 50) break;
            double x = 0; const int m = fill - whole - 2;
            for (int i = 0; i < m; ++i) { const float o = ago (i + whole) * (1 - fr) + ago (i + whole + 1) * fr; x += (double) ago (i) * std::max (o, std::max (0.6f * ago (i + whole - 1), 0.6f * ago (i + whole + 2))); }
            s += x / m; w += 1;
        }
        return w > 0 ? s / w : 0;
    }
    void look (double songBpm)
    {
        double self = 1e-9, mean = 0; for (int i = 0; i < fill; ++i) { self += (double) ago (i) * ago (i); mean += ago (i); } self /= fill; mean /= fill;
        auto lagOf = [] (double b) { return 60.0 * perSecond / b; };
        double best = 0, bestB = songBpm;
        for (double b = 70.0; b < 180.0; b *= 1.006)
        {
            /* half and double are as true: the one near the song's tempo, else the one people nod to */
            const double d1 = std::log2 (b / std::clamp (songBpm, 70.0, 180.0)), d2 = std::log2 (b / 118.0);
            const double v = fits (lagOf (b)) * (0.75 + 0.25 * std::exp (-d1 * d1 * 8.0)) * (0.8 + 0.2 * std::exp (-d2 * d2 * 3.0));
            if (v > best) { best = v; bestB = b; }
        }
        const double noise = mean * mean;
        if (best - noise * 0.9 < 0.18 * self) { if (! known) return; }      /* no beat in it: a pad, a voice. She keeps the tempo she had */
        else
        {
            double top2 = 0, fine = bestB; for (double b = bestB * 0.99; b <= bestB * 1.01; b *= 1.0008) { const double v = fits (lagOf (b)); if (v > top2) { top2 = v; fine = b; } }
            /* a plugin that runs along with the song's tempo: exactly that one */
            if (songBpm > 20 && std::abs (fine / songBpm - 1.0) < 0.015) fine = songBpm;
            tempo = known && std::abs (fine / tempo - 1.0) < 0.03 && fine != songBpm ? tempo + (fine - tempo) * 0.4 : fine;
            known = true;
        }
        /* where the beat is: the phase that gathers the most of the last seconds, the newest the most */
        const double L = lagOf (tempo); double bestS = -1, phase = 0;
        for (double p = 0; p < L; p += 1.0)
        {
            double s = 0; for (double at = p, g = 1.0; at < fill - 2; at += L, g *= 0.93) { const int i = (int) at; s += g * (ago (i) + 0.7 * (ago (i + 1) + (i > 0 ? ago (i - 1) : 0.0f))); }
            if (s > bestS) { bestS = s; phase = p; }
        }
        double d = phase / L - beats; d -= std::floor (d + 0.5);      /* the beat was `phase` hops ago */
        off = d;
    }
};
} // namespace ears
