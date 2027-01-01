/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* K1T's MASTER: all lanes together through a filter and a compressor. Part of the kit, not of the mix (#557).
 * FILTER: one knob, the middle is off, to the left a low-pass closes, to the right a high-pass opens (24 dB, RESO).
 * COMP: one knob, 0 is off, threshold, ratio and gain go along. PUNCH: how much of each hit gets through before it grabs.
 * MIX: the dry kit beside it. Everything neutral (or switched off): not one bit of the sound is touched. No JUCE in here. */
#pragma once
#include <algorithm>
#include <cmath>

namespace kit
{
enum MasterKnob { MA_FILTER, MA_RESO, MA_COMP, MA_PUNCH, MA_MIX, NMASTER };
inline const char* masterId (int i)   { static const char* n[] = { "maFilter", "maReso", "maComp", "maPunch", "maMix" }; return n[i]; }
inline const char* masterName (int i) { static const char* n[] = { "Master filter", "Master reso", "Master comp", "Master punch", "Master mix" }; return n[i]; }
inline float masterDefault (int i)    { static const float d[] = { 0.5f, 0.2f, 0.0f, 0.5f, 1.0f }; return d[i]; }

class Master
{
public:
    static constexpr float dead = 0.015f;                 /* the middle of FILTER, so "off" is easy to hit */
    static float side (float v)   { const float x = (v - 0.5f) * 2.0f; return std::abs (x) <= dead ? 0.0f : (x > 0 ? (x - dead) : (x + dead)) / (1.0f - dead); }   /* -1 low-pass .. 0 off .. 1 high-pass */
    static float hertz (float s)  { return s < 0 ? 20000.0f * std::pow (0.0025f, -s) : 20.0f * std::pow (400.0f, s); }
    static float attackMs (float p) { return 0.3f * std::pow (60.0f, p); }           /* 0.3 .. 2.3 .. 18 ms */
    static float threshold (float c) { return -8.0f - 22.0f * c; }
    static float slope (float c)  { return 1.0f - 1.0f / (1.5f + 6.5f * c * c); }    /* 1.5:1 .. 8:1 */
    static float makeup (float c) { return (13.0f + 4.0f * c) * c; }

    void prepare (double rate) { sr = (float) rate; reset(); first = true; }
    void reset() { for (auto& ch : z) for (auto& x : ch) x = 0; env = gr = hp1 = hp2 = 0; }
    /* how much it takes away right now, in dB (for the light beside COMP) */
    float reduction() const { return shown; }

    void process (float* L, float* R, int n, const float* k, bool on)
    {
        const float tS = on ? side (k[MA_FILTER]) : 0.0f, tC = on ? std::clamp (k[MA_COMP], 0.0f, 1.0f) : 0.0f, tM = std::clamp (k[MA_MIX], 0.0f, 1.0f), tR = std::clamp (k[MA_RESO], 0.0f, 1.0f);
        if (first) { s = tS; c = tC; m = tM; rs = tR; first = false; }
        /* asleep: the kit as it is */
        if (tS == 0 && tC == 0 && s == 0 && c == 0) { shown = 0; return; }
        const float glide = 1.0f - std::exp (-1.0f / (0.015f * sr));
        const float atk = std::exp (-1.0f / (attackMs (k[MA_PUNCH]) * 0.001f * sr)), fast = std::exp (-1.0f / (0.060f * sr)), slow = std::exp (-1.0f / (0.240f * sr));
        const float hpK = 1.0f - std::exp (-6.2831853f * 70.0f / sr), fall = std::exp (-1.0f / (0.008f * sr));
        float most = 0;
        for (int i = 0; i < n; ++i)
        {
            s += glide * (tS - s); c += glide * (tC - c); m += glide * (tM - m); rs += glide * (tR - rs);
            if (std::abs (s - tS) < 1e-5f) s = tS;
            if (std::abs (c - tC) < 1e-5f) c = tC;
            float l = L[i], r = R == L ? L[i] : R[i];
            if (s != 0)
            {
                if ((cnt++ & 7) == 0 || s * lastS <= 0) setFilter();
                const float w = std::min (1.0f, std::abs (s) * 25.0f);          /* comes in softly from the middle */
                l += w * (run (0, l) - l); r += w * (run (1, r) - r);
            }
            else if (lastS != 0) { for (auto& ch : z) for (auto& x : ch) x = 0; lastS = 0; }
            if (c > 0)
            {
                /* what it hears: both sides, a little less of the lowest lows, or every kick would push the rest away */
                hp1 += hpK * (l - hp1); hp2 += hpK * (r - hp2);
                const float a = std::max (std::abs (l - 0.5f * hp1), std::abs (r - 0.5f * hp2));
                env = std::min (100.0f, std::max (a, env * fall));
                const float lev = 8.685889638f * std::log (env + 1e-6f), over = lev - threshold (c);
                constexpr float knee = 8.0f;
                const float x = over <= -knee ? 0.0f : over >= knee ? over : (over + knee) * (over + knee) / (4.0f * knee);
                const float want = x * slope (c);
                /* it lets go quickly after one hit, slowly when it was pressed for long: dense, without pumping wildly */
                gr = want > gr ? want + atk * (gr - want) : want + (gr > 6.0f ? fast : slow + (fast - slow) * gr / 6.0f) * (gr - want);
                most = std::max (most, gr);
                const float g = std::exp (0.11512925f * (makeup (c) - gr)), in = std::min (1.0f, c * 6.0f);
                const float wl = soft (l * g, in), wr = soft (r * g, in);
                l += m * (wl - l); r += m * (wr - r);
            }
            L[i] = l; if (R != L) R[i] = r;
        }
        shown = most;
        /* something broken came in (a plugin's or a file's NaN): this block is silent, the next one is fine again */
        float sum = env + gr + hp1 + hp2; for (auto& ch : z) for (float x : ch) sum += x;
        if (! (std::abs (sum) < 1e6f)) { reset(); std::fill (L, L + n, 0.0f); if (R != L) std::fill (R, R + n, 0.0f); }
    }

private:
    /* the peaks the gain lifts over the edge are rounded, not cut. Below -3 dB nothing happens */
    static float soft (float x, float in)
    {
        const float a = std::abs (x); constexpr float t = 0.707f, room = 0.293f;
        if (a <= t) return x;
        const float y = t + room * std::tanh ((a - t) / room);
        return std::copysign (a + in * (y - a), x);
    }
    void setFilter()
    {
        lastS = s;
        const float g = std::tan (3.14159265f * std::min (0.47f, hertz (s) / sr));
        /* two stages: the first stays flat, the second has the resonance */
        const float ks[2] = { 1.85f - 0.55f * rs, 0.765f - 0.645f * rs };
        for (int j = 0; j < 2; ++j) { kk[j] = ks[j]; a1[j] = 1.0f / (1.0f + g * (g + ks[j])); a2[j] = g * a1[j]; a3[j] = g * a2[j]; }
        level = 1.0f - 0.25f * rs;
    }
    float run (int ch, float x)
    {
        x *= level;
        for (int j = 0; j < 2; ++j)
        {
            float &i1 = z[ch][j * 2], &i2 = z[ch][j * 2 + 1];
            const float v3 = x - i2, v1 = a1[j] * i1 + a2[j] * v3, v2 = i2 + a2[j] * i1 + a3[j] * v3;
            i1 = 2.0f * v1 - i1; i2 = 2.0f * v2 - i2;
            x = s < 0 ? v2 : x - kk[j] * v1 - v2;
        }
        return x;
    }
    float sr = 48000.0f, z[2][4] {}, a1[2] {}, a2[2] {}, a3[2] {}, kk[2] {}, level = 1;
    float s = 0, c = 0, m = 1, rs = 0.2f, lastS = 0, env = 0, gr = 0, hp1 = 0, hp2 = 0, shown = 0;
    unsigned cnt = 0;
    bool first = true;
};
} // namespace kit
