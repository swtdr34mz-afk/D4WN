/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The analog-style voices of K1T: KICK, SNARE, HAT and NOISE as circuits would make them. Four main knobs, the same on
 * each: PITCH, DECAY, TONE, DRIVE - and two deeper ones (SNAP/SWEEP, BODY). DRIVE adds harmonics around the sound and
 * keeps the weight below 120 Hz, so it gets louder and dirtier but never thin. The tops stay soft on the ears: nothing
 * here is bright above about 11 kHz. No JUCE: the tests run it alone. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kit
{
enum Analog { A_KICK, A_SNARE, A_HAT, A_NOISE, NANALOG };
struct AnalogKnobs { float pitch = 0.5f, decay = 0.4f, tone = 0.4f, drive = 0.2f, snap = 0.4f, body = 0.5f; };

struct AnalogVoice
{
    int type = A_KICK;
    float sr = 48000, t = 0;
    float ph[6] {}, amp = 1;
    uint32_t rnd = 0x9e3779b9u;
    float tuneMul = 1.0f;
    float dcx = 0, dcy = 0, lowz = 0, lastOut = 0;
    int count = 0;
    bool slow16 = true;                      /* knobs and filters are worked out every 16 samples, that is often enough */
    float f0 = 50, len0 = 1, cA = 0, cB = 0, cC = 0, cD = 0, gA = 1, gB = 1, gC = 1, gD = 1, eA = 1, eB = 1, eC = 1, eD = 1, tail0 = 0, decE = 1, envE = 1;
    /* a fall with time constant tau, one multiplication per sample */
    float fall (float& state, float& coef, float tau) { if (slow16) coef = std::exp (-1.0f / (std::max (0.00005f, tau) * sr)); const float v = state; state = v < 1.0e-9f ? 0.0f : v * coef; return v; }
    struct Svf { float a = 0, b = 0, g = 0.1f, r = 1;
        void run (float x, float f, float q, float sr, bool fresh, float& lp, float& bp, float& hp)
        {
            if (fresh) { g = std::tan (3.14159265f * std::clamp (f, 15.0f, sr * 0.45f) / sr); r = 1.0f / q; if (std::abs (a) < 1.0e-12f) a = 0; if (std::abs (b) < 1.0e-12f) b = 0; }
            hp = (x - (r + g) * a - b) / (1 + g * (g + r));
            bp = g * hp + a; a = g * hp + bp; lp = g * bp + b; b = g * bp + lp;
        } } f1, f2, f3;

    static float exp2k (float lo, float hi, float v) { return lo * std::pow (hi / lo, std::clamp (v, 0.0f, 1.0f)); }
    static float hz (int type, float p)
    {
        switch (type) { case A_KICK: return exp2k (24, 160, p); case A_SNARE: return exp2k (90, 480, p); case A_HAT: return exp2k (150, 900, p); default: return exp2k (60, 9000, p); }
    }
    static float seconds (int type, float d)
    {
        switch (type) { case A_KICK: return exp2k (0.05f, 5.0f, d); case A_SNARE: return exp2k (0.04f, 2.0f, d); case A_HAT: return exp2k (0.02f, 2.5f, d); default: return exp2k (0.01f, 6.0f, d); }
    }

    void start (int ty, double rate) { const uint32_t keep = rnd; *this = AnalogVoice(); rnd = keep; type = ty; sr = (float) rate; }
    float noise() { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return (float) (int32_t) rnd * (1.0f / 2147483648.0f); }
    void adv (float& p, float f) { p += f / sr; p -= std::floor (p); }
    static float sine (float p) { return std::sin (p * 6.2831853f); }
    float square (float p, float f) const   /* without the aliasing of a naive one */
    {
        const float d = f / sr;
        auto blep = [d] (float x) { if (x < d) { x /= d; return x + x - x * x - 1; } if (x > 1 - d) { x = (x - 1) / d; return x * x + x + x + 1; } return 0.0f; };
        float q = p + 0.5f; q -= std::floor (q);
        return (p < 0.5f ? 1.0f : -1.0f) + blep (p) - blep (q);
    }
    /* the dirt: a little uneven like a transistor stage, the weight goes round it */
    float dirt (float x, float d)
    {
        if (slow16) gA = 1.0f - std::exp (-6.2831853f * 120.0f / sr);
        const float k = gA;
        lowz += (x - lowz) * k;
        const float g = 1.0f + d * d * 14.0f + d;
        auto sat = [] (float v) { return v >= 0 ? std::tanh (v) : std::tanh (v * 0.85f) / 0.92f; };
        if (slow16) tail0 = 1.0f / std::max (0.35f, std::tanh (g * 0.75f));
        const float hot = sat (x * g) * tail0;
        const float mix = std::min (1.0f, d * 1.6f);
        return x * (1 - mix) + mix * (hot * 0.8f + lowz * 0.55f);
    }

    /* one sample; false when it has died away. gate = seconds since the hit are counted here */
    bool next (const AnalogKnobs& k, float& out)
    {
        slow16 = (count++ & 15) == 0;
        if (slow16) { f0 = hz (type, k.pitch) * tuneMul; len0 = seconds (type, k.decay); }
        const float f = f0, len = len0;
        const float rise = std::min (1.0f, t / 0.0004f);           /* 0.4 ms: punch without a pop */
        float y = 0, lp, bp, hp;
        switch (type)
        {
            case A_KICK:
            {
                /* two falls: a very fast one is the beater, a slower one the drop into the note. SNAP: how far */
                const float s = k.snap, fast = fall (eA, cA, 0.0035f), slow = fall (eB, cB, 0.018f + s * 0.035f);
                const float ff = f * (1.0f + (2.0f + 26.0f * s * s) * fast + (0.6f + 2.6f * s) * slow);
                adv (ph[0], std::min (ff, 6000.0f));
                /* it holds a moment, then falls: that is where the weight is */
                const float hold = 0.012f + 0.06f * k.body, before = eC;
                fall (eC, cC, len * 0.2f);
                if (t < hold) eC = 1.0f;                /* it holds a moment first */
                const float e = t < hold ? 1.0f : before;
                const float p = ph[0], tri = 4.0f * std::abs (p - 0.5f) - 1.0f;
                /* TONE: from a pure sine to a hard, knocking one (a pushed sine and some triangle) */
                const float push = 1.0f + 0.5f * k.drive + 7.0f * k.tone * k.tone * (0.35f + 0.65f * fall (eD, cD, 1.0f / 9.0f));
                float osc = std::tanh (push * (sine (p) - 0.22f * k.tone * tri)) / ((slow16 ? (gB = std::tanh (push)) : gB));
                amp = e; y = osc * e;
                /* the beater: a short filtered knock, felt first, brighter with TONE, longer with SNAP */
                f1.run (noise() * fall (envE, decE, 0.0016f + 0.0022f * s), 1300.0f + 4300.0f * k.tone * k.tone + 1100.0f * s, 1.1f, sr, slow16, lp, bp, hp);
                const float knock = lp;
                f2.run (fall (gC, gD, 0.0009f), 380.0f + 900.0f * k.tone, 1.4f, sr, slow16, lp, bp, hp);   /* and a tuned tick under it */
                y += (knock * 2.4f + bp * 1.4f) * (0.35f + 0.75f * s + 0.7f * k.tone);
                y = std::tanh (y * 1.25f) * 1.02f;
                break;
            }
            case A_SNARE:
            {
                const float drop = 1.0f + (0.25f + k.snap * 1.2f) * fall (eA, cA, 0.009f);
                adv (ph[0], f * drop); adv (ph[1], f * 1.74f * drop);
                const float eb = fall (eB, cB, (0.06f + len * 0.35f) * 0.2f), eb2 = fall (eC, cC, (0.04f + len * 0.2f) * 0.2f);
                const float skin = sine (ph[0]) * eb + 0.55f * sine (ph[1]) * eb2;
                /* the wires: noise with a soft top, a short hard start and its own tail */
                const float ew = 0.45f * fall (eD, cD, 0.012f) + 0.75f * fall (envE, decE, len * 0.2f);
                f1.run (noise(), 1100.0f + 1500.0f * k.tone, 0.75f, sr, slow16, lp, bp, hp);
                float w = hp; f2.run (w, 3800.0f + 5200.0f * k.tone, 0.65f, sr, slow16, lp, bp, hp); w = lp;
                y = skin * (0.35f + 0.75f * k.body) + w * ew * (0.55f + 0.75f * (1.0f - k.body));
                y += lp * 0.5f * k.snap * fall (gC, gD, 0.003f);
                amp = std::max (eb, ew);
                y *= 0.85f;
                break;
            }
            case A_HAT:
            {
                /* six squares that never line up, two band passes, then the lid */
                static const float r[6] = { 1.0f, 1.483f, 1.800f, 2.546f, 2.630f, 3.900f };
                float s = 0;
                for (int i = 0; i < 6; ++i) { const float fi = std::min (f * r[i], sr * 0.2f); adv (ph[i], fi); s += square (ph[i], fi); }
                s = s / 6.0f * (1.0f - 0.35f * k.body) + noise() * 0.6f * k.body;
                const float centre = 3600.0f + 4200.0f * k.tone;
                f1.run (s, centre, 1.1f, sr, slow16, lp, bp, hp); const float b1 = bp;
                f2.run (b1 + s * 0.12f, centre * 0.62f, 0.8f, sr, slow16, lp, bp, hp); float h = hp;
                f3.run (h, 10500.0f, 0.6f, sr, slow16, lp, bp, hp); h = lp;
                const float e = fall (eA, cA, len * 0.2f);
                amp = e; y = h * (e + 0.7f * k.snap * fall (eB, cB, 0.004f)) * 1.75f;
                break;
            }
            default:
            {
                /* NOISE: a filter that falls (or stays) - from wind to a zap to a shaker */
                const float e = fall (eA, cA, len * 0.2f);
                const float sweep = 1.0f + (k.snap * k.snap * 11.0f) * fall (eB, cB, (0.02f + len * 0.6f) / 7.0f);
                const float fc = std::min (f * sweep, 11000.0f), q = 0.6f + k.tone * k.tone * 16.0f;
                f1.run (noise(), fc, q, sr, slow16, lp, bp, hp);
                const float n = lp * (1.0f - k.tone) + bp * (0.5f + 0.6f * k.tone);
                f2.run (n, 10500.0f, 0.6f, sr, slow16, lp, bp, hp);
                /* a narrow or low band is quieter by nature: lift it */
                if (slow16) gB = std::pow (9000.0f / std::max (120.0f, fc), 0.42f) * (1.0f + 0.35f * k.tone);
                const float lift = gB;
                amp = e; y = std::tanh (lp * lift * 0.9f) * (e + 0.9f * k.body * fall (eC, cC, 0.009f)) * 0.85f;
                break;
            }
        }
        y = dirt (y * rise, k.drive);
        dcy = y - dcx + 0.9993f * dcy; dcx = y; y = dcy;
        t += 1.0f / sr;
        const bool alive = amp > 0.0006f || t < 0.01f;
        out = std::clamp (y, -1.6f, 1.6f) * 0.5f;                 /* -6 dB like the other machines */
        return alive;
    }
};
} // namespace kit
