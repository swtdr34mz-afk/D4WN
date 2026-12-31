/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - STIMMBRUCH */
/* BEND: a voice box with a wire where none belongs. On the grid of the song (sixteenths) the voice leaps to other notes of
 * its key, stutters, hangs with a sagging clock, and sounds more and more like an old speech chip.
 * What happens at a place in the song is drawn from that place alone: it is the same each time it plays, and in the file.
 * Only looks back, so it adds no delay. The leaps are made by the tuner itself (Tuner.h). */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace voice
{
struct Bend
{
    enum Kind { Clean, Leap, Stutter, Hang };
    struct Event { Kind kind = Clean; int steps = 0; int cut = 2; float sag = 0; double from = 0, to = 0; };      /* from, to: beats */

    static constexpr double hair = 1.0e-6;      /* beats are counted up in small steps: a sixteenth must not begin a millisecond late for that */
    static float draw (int64_t place, int what)      /* 0..1, always the same one for a place */
    {
        uint64_t h = (uint64_t) place * 0x9E3779B97F4A7C15ull + (uint64_t) (what + 1) * 0xD1B54A32D192ED03ull;
        h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 27; h *= 0x94D049BB133111EBull; h ^= h >> 31;
        return (float) (h >> 40) / 16777216.0f;
    }
    static Event at (double beat, float amt)
    {
        Event e; if (! (amt > 0.001f) || ! std::isfinite (beat) || std::abs (beat) > 1.0e9) return e;
        amt = std::min (amt, 1.0f); beat += hair;
        const int64_t eighth = (int64_t) std::floor (beat * 2.0); int64_t place = eighth * 2;
        double len = 0.25;
        if (draw (eighth, 9) < 0.45f) len = 0.5; else if (beat * 4.0 - (double) place >= 1.0) ++place;
        e.from = (double) place * 0.25; e.to = e.from + len;
        const float in = std::min (1.0f, amt / 0.1f), pj = in * (0.10f + 0.28f * amt), ps = in * (0.05f + 0.27f * amt), ph = in * (0.03f + 0.20f * amt), u = draw (place, 0), w = draw (place, 1);
        static const int leaps[5] = { 2, 4, -3, 7, -7 };
        if (u < pj) { e.kind = Leap; e.steps = leaps[w < 0.3f ? 0 : w < 0.6f ? 1 : w < 0.8f ? 2 : w < 0.9f ? 3 : 4]; }
        else if (u < pj + ps)
        {
            e.kind = Stutter; const int most = amt > 0.6f ? 4 : 3; e.cut = 2 + std::min (most - 2, (int) (w * (float) (most - 1)));
            if (draw (place, 2) < 0.35f * amt) e.steps = draw (place, 3) < 0.5f ? 2 : 4;
        }
        else if (u < pj + ps + ph) { e.kind = Hang; e.sag = 0.10f + 0.35f * amt * w; }
        return e;
    }

    void prepare (double rate)
    {
        sr = rate; size_t n = 1 << 14; while ((double) n < 1.2 * sr) n <<= 1;
        mask = (int64_t) n - 1; for (auto& h : past) h.assign (n, 0.0f);
        reset();
    }
    void reset()
    {
        for (auto& h : past) std::fill (h.begin(), h.end(), 0.0f);
        t = 0; ev = {}; id = -1; active = false; env = 0; peak = 0; wet = 0; turns = 0; held = 0;
        for (int c = 0; c < 2; ++c) { fix[c] = last[c] = 0; for (auto& z : lp[c]) z = 0; for (auto& z : hp[c]) z = 0; step[c] = 0; }
    }
    /* one sample. beat: where it is in the song; perBeat: samples; period: of the note it sings now, in samples (0: none) */
    void run (float& l, float& r, double beat, double perBeat, float amt, double period)
    {
        const bool on = amt > 0.001f;
        if (! on && wet <= 0 && ! active && fix[0] == 0 && fix[1] == 0) { ran = false; return; }
        if (! ran) { reset(); ran = true; }
        const float in[2] = { l, r }; float out[2] = { l, r };
        for (int c = 0; c < 2; ++c) past[c][ix (t)] = in[c];
        const float level = std::max (std::abs (l), std::abs (r));
        env += (level - env) * (float) (1.0 / (0.010 * sr)); peak = std::max (env, peak * (float) (1.0 - 1.0 / (4.0 * sr)));

        /* what happens here */
        const Event now = beat + hair >= ev.to || beat + hair < ev.from || ! on ? at (beat, amt) : ev;
        const int64_t place = now.kind == Clean ? -1 : (int64_t) std::llround (now.from * 4.0);
        if (place != id || (now.kind != ev.kind))
        {
            ev = now; id = place; start = t; active = ev.kind == Stutter || ev.kind == Hang; loud = false;
            const double left = std::max (0.0, ev.to - beat) * perBeat; length = (int64_t) left;
            piece = std::max<int64_t> ((int64_t) (0.012 * sr), (int64_t) (0.25 * perBeat / ev.cut));
            piece = std::min (piece, mask / 3);
            loop = 0; turns = 0;
            if (length < (int64_t) (0.03 * sr) || length <= piece) active = false;
        }
        else if (ev.kind == Clean) { ev = now; active = false; }

        bool mine = false;
        if (active)
        {
            const int64_t d = t - start;
            const float lastBit = std::clamp ((float) (length - d) / (float) (0.0075 * sr), 0.0f, 1.0f), home = 0.5f - 0.5f * std::cos (3.14159265f * lastBit);    /* back to the voice at the end */
            if (ev.kind == Stutter)
            {
                const int64_t j = d / piece, q = d % piece, rim = std::min<int64_t> ((int64_t) (0.0033 * sr), piece / 3);
                if (d == piece - rim) loud = env > 0.06f * peak && peak > 1.0e-3f;
                if (d >= piece - rim && loud)
                {
                    float w = 1; if (q < rim && j > 0) w = 0.5f - 0.5f * std::cos (3.14159265f * (float) q / (float) rim); else if (q >= piece - rim) w = 0.5f - 0.5f * std::cos (3.14159265f * (float) (piece - q) / (float) rim);
                    const float g = w * std::pow (0.93f, (float) j);
                    for (int c = 0; c < 2; ++c) out[c] = home * g * past[c][ix (start + q)] + (1 - home) * in[c];
                    mine = true;
                }
            }
            else
            {
                if (loop == 0) { const double P = period > 20 ? std::min (period, 0.02 * sr) : sr / 200.0; loop = (int64_t) std::llround (P * std::max (3.0, std::round (0.03 * sr / P))); melt = (int64_t) P; turns = 0; }
                if (d == loop) loud = env > 0.06f * peak && peak > 1.0e-3f;
                if (d >= loop && loud)
                {
                    const double u = std::clamp (((double) d / (double) std::max<int64_t> (1, length) - 0.55) / 0.45, 0.0, 1.0), p = turns; const int64_t i0 = (int64_t) p; const float f = (float) (p - (double) i0);
                    for (int c = 0; c < 2; ++c) out[c] = home * (ring (c, i0) + f * (ring (c, i0 + 1) - ring (c, i0))) + (1 - home) * in[c];
                    turns += 1.0 - (double) ev.sag * u * u; while (turns >= (double) loop) turns -= (double) loop;
                    mine = true;
                }
            }
            if (d >= length) active = false;
        }
        /* a jump in the song, or the knob while it is at it: whatever breaks off, melts */
        if (was && ! mine && broke) for (int c = 0; c < 2; ++c) fix[c] = last[c] - in[c];
        broke = mine && t - start < length - 8; was = mine;
        const float fall = (float) (1.0 - 1.0 / (0.002 * sr));
        for (int c = 0; c < 2; ++c) { last[c] = out[c]; if (fix[c] != 0) { out[c] += fix[c]; fix[c] *= fall; if (std::abs (fix[c]) < 1.0e-6f) fix[c] = 0; } }

        chip (out, on ? amt : 0.0f);
        l = out[0]; r = out[1]; ++t;
    }

private:
    size_t ix (int64_t i) const { return (size_t) (i & mask); }
    float ring (int c, int64_t i) const        /* a few periods in a circle, the seam hidden */
    {
        if (i >= loop) i -= loop;
        const float a = past[c][ix (start + i)]; if (i >= melt || melt < 1) return a;
        const float w = (float) i / (float) melt; return a * w + past[c][ix (start + i + loop)] * (1 - w);
    }
    /* few steps in time and in height, and a small speaker; mixed in more and more */
    void chip (float* x, float amt)
    {
        const float want = amt <= 0 ? 0.0f : std::min (1.0f, amt / 0.1f) * (0.25f + 0.6f * amt);
        wet += (want - wet) * (float) (1.0 / (0.02 * sr)); if (want == 0 && wet < 1.0e-4f) wet = 0;
        const double rate = 16000.0 - 8500.0 * amt;
        const float a = pole (rate * 0.42), hi = pole (std::min (5200.0, rate * 0.6)), lo = pole (150.0), up = 0.7f / std::max (0.02f, peak * 2.2f), q = std::exp2 (9.0f - 3.5f * amt);
        held += rate / sr; const bool tick = held >= 1.0; if (tick) held -= std::floor (held);
        for (int c = 0; c < 2; ++c)
        {
            auto& z = lp[c]; z[0] += a * (x[c] - z[0]); z[1] += a * (z[0] - z[1]);
            if (tick) step[c] = std::round (std::tanh (1.6f * up * z[1]) * q) / q / (1.4f * up);
            auto& y = hp[c]; y[0] += hi * (step[c] - y[0]); y[1] += lo * (y[0] - y[1]);
            if (wet > 0) x[c] = x[c] * (1 - wet) + gain * (y[0] - y[1]) * wet;
        }
    }
    float pole (double hz) const { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * std::min (hz, sr * 0.3) / sr)); }

    static constexpr float gain = 1.25f;       /* as loud as the voice was */
    double sr = 48000, turns = 0, held = 0; int64_t mask = 0, t = 0, start = 0, length = 0, piece = 1, loop = 0, melt = 1, id = -1;
    std::vector<float> past[2]; Event ev;
    bool active = false, loud = false, was = false, broke = false, ran = false;
    float env = 0, peak = 0, wet = 0, fix[2] {}, last[2] {}, lp[2][2] {}, hp[2][2] {}, step[2] {};
};
} // namespace voice
