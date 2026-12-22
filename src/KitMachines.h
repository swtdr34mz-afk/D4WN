/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* KitMachines - the synthesized voices of K1T: FM machines in the spirit of a six-machine FM groovebox,
 * tuned for EDM and house. Every lane can be a SAMPLE or one of the machines, each played by the same six knobs:
 *   PITCH    +-24 semitones around the machine's home note (four octaves, every machine)
 *   DECAY    how long it rings
 *   COLOR / SHAPE / SWEEP / CONTOUR   the machine's own four (as on the groovebox):
 *     KICK   soft square-like modulation | triangle-like modulation + feedback | pitch sweep depth and time | mod env depth
 *     SNARE  inharmonicity | modulation amount + feedback | pitch sweep | mod env depth
 *     CLAP   tightness (filter Q) | spread of the hand claps | filter sweep | FM ring in the clap
 *     METAL  tune offset A | modulation amount + feedback | tune offset B | mod env depth
 *     PERC   inharmonicity | modulation amount | pitch sweep | mod env depth
 *     TONE   modulator ratio | modulation amount | feedback | mod env depth
 *     CHORD  chord type | spread | wavetable sweep | filter env depth
 *     FM DRUM  (DRUMFRUIT's) carrier pitch 35 Hz..1.5 kHz | DECAY | mod pitch 25 Hz..5 kHz | FM amount | pitch drop | how long the FM lasts
 *     PHYS   a struck resonator: pitch | ring | brightness | material (string, wood, metal) | mallet soft..stick | second body (bar, bell)
 * The ratio knobs have sweet spots: near a musical ratio they slow down and settle on it, in between it gets wild.
 * No JUCE here: the tests run it alone. */
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>
#include "KitAnalog.h"

namespace kit
{
enum Machine { M_SAMPLE, M_KICK, M_SNARE, M_METAL, M_PERC, M_TONE, M_CHORD, M_CLAP,
               M_EDRUM, M_ESNARE, M_ECYMBAL, M_EHAT,     /* ERROR KIT: the LXR-02 engine (ErrorKit.h) */
               M_FMDRUM, M_PHYS,                         /* the FM drum of DRUMFRUIT, a physical model (pipe/bar/membrane) */
               M_AKICK, M_ASNARE, M_AHAT, M_ANOISE,      /* analog-style circuits (KitAnalog.h): PITCH, DECAY, TONE, DRIVE */
               NMACHINE };
inline bool isAnalog (int m) { return m >= M_AKICK && m <= M_ANOISE; }
inline bool isError (int m) { return m >= M_EDRUM && m <= M_EHAT; }
inline const char* machineName (int m)
{
    static const char* n[NMACHINE] = { "SAMPLE", "KICK", "SNARE", "METAL", "PERC", "TONE", "CHORD", "CLAP", "DRUM", "SN/CLP", "CYMBAL", "HIHAT", "FM DRUM", "PHYS", "AN KICK", "AN SNARE", "AN HAT", "NOISE" };
    return n[std::clamp (m, 0, NMACHINE - 1)];
}

/* the six knobs (0..1) of a machine voice */
struct MachineKnobs { float pitch = 0.5f, decay = 0.4f, color = 0.4f, shape = 0.5f, sweep = 0.3f, contour = 0.4f; };

/* home notes: PITCH 0.5 plays this, the knob goes two octaves either way */
inline float machineHome (int m)
{
    switch (m)
    {
        case M_KICK:  return 52.0f;
        case M_SNARE: return 185.0f;
        case M_CLAP:  return 1150.0f;
        case M_METAL: return 520.0f;
        case M_PERC:  return 160.0f;
        case M_TONE:  return 110.0f;
        case M_PHYS:  return 110.0f;
        default:      return 220.0f;
    }
}
inline float machineHz (int m, float pitch)
{
    if (m == M_FMDRUM) return 35.0f * std::pow (1500.0f / 35.0f, std::clamp (pitch, 0.0f, 1.0f));   /* as DRUMFRUIT's CARRIER PITCH */
    return machineHome (m) * std::pow (2.0f, (pitch - 0.5f) * 4.0f);
}
inline float machineDecayS (float d) { return 0.02f + d * d * 3.0f; }

/* a knob with sweet spots: n musical steps over 0..1, flat around each step, steep in between */
inline float sweet (float v, float steps)
{
    const float x = v * steps, q = std::round (x), d = x - q;           /* d in -0.5..0.5 */
    return (q + 4.0f * d * d * d) / steps;                              /* cubic: settles on q, passes through the half-steps */
}
/* FM ratios a hand would want: the sweet spots of the ratio knobs */
inline float ratioFrom (float v, float lo, float hi)
{
    static const float r[] = { 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 11.0f, 13.0f };
    const int n = (int) (sizeof (r) / sizeof (r[0]));
    const float x = sweet (v, (float) (n - 1)) * (float) (n - 1);
    const int i = std::clamp ((int) std::floor (x), 0, n - 2);
    const float f = x - (float) i;
    const float v2 = r[i] + (r[i + 1] - r[i]) * f;
    return std::clamp (v2, lo, hi);
}

struct MachineVoice
{
    int machine = M_KICK;
    AnalogVoice an;
    double sr = 48000.0;
    float ph[6] {}, fb[2] {}, env = 1, penv = 1, menv = 1, click = 1, hp = 0, hpx = 0, lp = 0;
    float s1[2] {}, s2[2] {};             /* two state-variable filters */
    float clapT = 0;                      /* seconds since the hit (CLAP) */
    uint32_t rnd = 22222;
    float dec = 0.999f, pdec = 0.99f, mdec = 0.99f, cdec = 0.9f, tuneMul = 1.0f;   /* tuneMul: the step's PITCH lock */
    /* PHYS: two delay lines (the resonator and its second body), the strike, the loop filters */
    static constexpr int PL = 8192;
    std::vector<float> lines = std::vector<float> (2 * PL, 0.0f);   /* on the heap: many voices, each 64 KB */
    float* line0() { return lines.data(); }
    int wp = 0, exT = 0, exLen = 1;
    float lpf[2] {}, apx[2] {}, apy[2] {}, dcx = 0, dcy = 0, decS = 1, pk = 1;

    void start (int m, const MachineKnobs& k, double sampleRate)
    {
        machine = m; sr = sampleRate;
        if (isAnalog (m)) { an.start (m - M_AKICK, sampleRate); env = 1; return; }
        for (auto& p : ph) p = 0;
        fb[0] = fb[1] = 0; env = 1; penv = 1; menv = 1; click = 1; hp = hpx = lp = 0; clapT = 0;
        s1[0] = s1[1] = s2[0] = s2[1] = 0;
        dec = std::exp (-6.9f / (machineDecayS (k.decay) * (float) sr));
        /* the pitch sweep: SWEEP sets depth AND time (deeper = a little longer), as on the groovebox */
        const float sweepTime = machine == M_KICK ? 0.008f + k.sweep * 0.09f : 0.004f + k.sweep * 0.05f;
        pdec = std::exp (-6.9f / (sweepTime * (float) sr));
        /* the modulation envelope: CONTOUR shortens how long the FM brightness lasts */
        mdec = std::exp (-6.9f / ((0.01f + (1.0f - k.contour) * 0.6f) * machineDecayS (k.decay) * 2.0f * (float) sr + 1.0f));
        cdec = std::exp (-6.9f / (0.0025f * (float) sr));
        if (machine == M_FMDRUM)
        {
            pdec = std::exp (-6.9f / (0.035f * (float) sr));   /* DRUMFRUIT's pitch drop: 35 ms */
            mdec = std::exp (-6.9f / ((0.15f + 0.85f * k.contour) * machineDecayS (k.decay) * (float) sr));
        }
        if (machine == M_PHYS)
        {
            std::fill (lines.begin(), lines.end(), 0.0f);
            wp = 0; exT = 0; pk = 1; lpf[0] = lpf[1] = apx[0] = apx[1] = apy[0] = apy[1] = dcx = dcy = 0;
            exLen = std::max (2, (int) ((0.0003f + (1.0f - k.sweep) * 0.008f) * (float) sr));   /* stick .. soft mallet */
            decS = machineDecayS (k.decay) * 1.5f;
        }
    }

    float noise() { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return (float) (int32_t) rnd * (1.0f / 2147483648.0f); }
    static float sine (float p) { return std::sin (p * 6.2831853f); }
    void adv (float& p, float hz) { p += hz / (float) sr; p -= std::floor (p); }
    /* state-variable band pass (i = which of the two) */
    float bandpass (int i, float x, float f, float q)
    {
        const float g = std::tan (3.14159265f * std::clamp (f, 20.0f, (float) sr * 0.45f) / (float) sr), r = 1.0f / q;
        const float h = (x - (r + g) * s1[i] - s2[i]) / (1 + g * (g + r));
        const float b = g * h + s1[i]; s1[i] = g * h + b;
        const float l = g * b + s2[i]; s2[i] = g * b + l;
        return b;
    }
    /* one-pole high pass, cutoff f */
    float highpass (float x, float f)
    {
        const float a = std::exp (-6.2831853f * std::min (f, (float) sr * 0.45f) / (float) sr);
        hp = a * (hp + x - hpx); hpx = x;
        return hp;
    }

    /* one sample; false when it has died away */
    bool next (const MachineKnobs& k, float& out)
    {
        if (isAnalog (machine))      /* the six knobs: PITCH, DECAY, TONE, DRIVE, SNAP, BODY */
        {
            an.tuneMul = tuneMul;
            return an.next ({ k.pitch, k.decay, k.color, k.shape, k.sweep, k.contour }, out);
        }
        const float base = machineHz (machine, k.pitch) * tuneMul;
        float y = 0;
        const float modDepth = (1.0f - k.contour) + k.contour * menv;   /* CONTOUR: how much of the FM rides the envelope */
        switch (machine)
        {
            case M_KICK:
            {
                /* the body falls from up to 5 octaves above: the house "boom", or a laser zap with SWEEP up */
                const float hz = base * (1.0f + k.sweep * k.sweep * 30.0f * penv);
                adv (ph[1], hz);                                                      /* modulator, ratio 1 */
                const float sq = std::tanh (sine (ph[1]) * 3.0f);                     /* soft square */
                const float tri = 1.0f - 4.0f * std::abs (ph[1] - 0.5f);              /* triangle */
                const float idx = (k.color * 2.2f * sq + k.shape * 1.6f * tri + k.shape * 1.2f * fb[0]) * modDepth;
                adv (ph[0], hz);
                const float c = sine (ph[0] + idx * 0.159f);
                fb[0] = c;
                /* body: round sub that holds, then the tail */
                y = c * std::pow (env, 0.6f);
                /* the click on top: a short bright burst, more with COLOR */
                adv (ph[2], 3200.0f);
                y += (sine (ph[2]) * 0.6f + noise() * 0.4f) * click * (0.25f + k.color * 0.6f);
                const float drv = 1.3f + k.color * 2.5f;                              /* chart kicks are driven */
                y = std::tanh (y * drv) / std::tanh (drv) * 1.15f;
                break;
            }
            case M_SNARE:
            {
                const float hz = base * (1.0f + k.sweep * 2.5f * penv);
                const float inh = 1.48f + k.color * 1.3f;                             /* COLOR: inharmonic second head */
                adv (ph[2], hz * inh); adv (ph[1], hz * 2.0f);
                const float idx = k.shape * 4.0f * modDepth;
                adv (ph[0], hz);
                const float c = sine (ph[0] + (idx * sine (ph[1]) + k.shape * 0.8f * fb[0]) * 0.159f);
                fb[0] = c;
                const float body = (c + 0.6f * sine (ph[2])) * env * env;
                /* the wires: noise, bright, a bit shorter than the body unless DECAY is long */
                const float wires = bandpass (0, noise(), 2200.0f + k.color * 5000.0f, 0.7f) * 1.6f * std::pow (env, 0.8f);
                y = body * 0.65f + wires * (0.45f + k.shape * 0.35f);
                y = std::tanh (y * 1.6f) / std::tanh (1.6f);
                break;
            }
            case M_CLAP:
            {
                /* four hands within a few ms, then the room: a band of noise at PITCH, FM-ringing with CONTOUR */
                const float spread = 0.006f + k.shape * 0.016f;
                float hands = 0;
                for (int h = 0; h < 4; ++h)
                {
                    const float t0 = spread * (float) h * (1.0f + 0.15f * (float) (h & 1));
                    const float dt = clapT - t0;
                    if (dt >= 0) hands += std::exp (-dt * 380.0f);
                }
                const float tail = env * (clapT > spread * 3.0f ? 1.0f : 0.0f);
                const float amp = std::min (1.0f, hands) * 0.9f + tail * 0.55f;
                const float f = base * (1.0f + k.sweep * 1.5f * penv);
                const float q = 0.6f + k.color * 4.0f;                                /* COLOR: loose .. tight */
                float nz = bandpass (0, noise(), f, q) * (1.0f + q * 0.4f);
                adv (ph[0], f * 0.5f); adv (ph[1], f * 0.5f * 1.414f);
                const float ring = sine (ph[0] + 2.0f * sine (ph[1]) * 0.159f) * k.contour * 0.6f;
                y = (nz + ring) * amp;
                y = std::tanh (y * 1.8f) / std::tanh (1.8f);
                clapT += 1.0f / (float) sr;
                break;
            }
            case M_METAL:
            {
                /* four operators: two carriers (A apart), each with a modulator (B apart), feedback on the first */
                const float tA = ratioFrom (k.color, 1.0f, 13.0f) * 1.0331f, tB = 1.41f + k.sweep * 5.7f;
                const float idx = (0.5f + k.shape * 6.0f) * modDepth;
                adv (ph[2], base * tB); adv (ph[3], base * tA * tB * 0.787f);
                adv (ph[0], base); adv (ph[1], base * tA);
                const float m1 = sine (ph[2] + k.shape * 0.9f * fb[0] * 0.159f);
                fb[0] = m1;
                const float c1 = sine (ph[0] + idx * m1 * 0.159f), c2 = sine (ph[1] + idx * sine (ph[3]) * 0.159f);
                const float s = (c1 + c2) * 0.5f;
                /* hats live up high: cut the lows below the note, the rest rings out */
                y = highpass (s, base * 0.9f) * env * 1.4f;
                break;
            }
            case M_PERC:
            {
                const float hz = base * (1.0f + k.sweep * 4.0f * penv);
                const float ratio = ratioFrom (k.color, 0.5f, 13.0f) * (1.0f + 0.0137f * k.color);   /* COLOR: off the sweet spot = ringing metal */
                adv (ph[1], hz * ratio);
                const float idx = k.shape * 6.0f * modDepth;
                adv (ph[0], hz);
                y = sine (ph[0] + idx * sine (ph[1]) * 0.159f) * env;
                y = std::tanh (y * 1.4f) / std::tanh (1.4f);
                break;
            }
            case M_TONE:
            {
                const float ratio = ratioFrom (k.color, 0.5f, 13.0f);
                adv (ph[1], base * ratio);
                const float m = sine (ph[1] + k.sweep * 1.4f * fb[0] * 0.159f);
                fb[0] = m;
                const float idx = k.shape * 8.0f * modDepth;
                adv (ph[0], base);
                y = sine (ph[0] + idx * m * 0.159f) * std::pow (env, 0.7f);
                break;
            }
            case M_CHORD:
            {
                /* COLOR picks the chord, SHAPE spreads the voicing, SWEEP morphs the wave, CONTOUR the filter env */
                static const int chords[8][4] = { { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 5, 7, 12 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 },
                                                  { 0, 7, 12, 19 }, { 0, 3, 7, 14 }, { 0, 4, 11, 14 } };
                const int c = std::clamp ((int) (k.color * 7.99f), 0, 7);
                float s = 0;
                for (int i = 0; i < 4; ++i)
                {
                    const float semi = (float) chords[c][i] + (i > 1 ? std::round (k.shape * 2.0f) * 12.0f : 0.0f);
                    adv (ph[i], base * std::pow (2.0f, semi / 12.0f) * (1.0f + (float) (i - 2) * 0.0015f));
                    const float p = ph[i];
                    const float saw = 2.0f * p - 1.0f, sq = p < 0.5f ? 1.0f : -1.0f;
                    s += saw * (1.0f - k.sweep) + sq * k.sweep * 0.7f;
                }
                const float cutoff = 300.0f + 7000.0f * ((1.0f - k.contour) * 0.6f + k.contour * menv);
                y = bandpass (0, s * 0.3f, cutoff, 0.6f) * 1.6f * env;
                break;
            }
            case M_FMDRUM:
            {
                /* DRUMFRUIT's FM drum: two sines, the modulator's depth fading with its own envelope */
                const float fc = base * (1.0f + k.sweep * 3.5f * penv);
                const float fm = 25.0f * std::pow (200.0f, std::clamp (k.color, 0.0f, 1.0f)) * tuneMul;
                const float idx = 9.0f * k.shape * k.shape * menv;
                adv (ph[1], fm);
                adv (ph[0], fc);
                y = std::sin (6.2831853f * ph[0] + std::sin (6.2831853f * ph[1]) * idx) * env * 1.4f;
                break;
            }
            case M_PHYS:
            {
                /* a struck resonator: the strike runs into a tuned delay whose loop is damped (COLOR), bent (SHAPE:
                   string, wood, metal) and coupled to a second body (CONTOUR: a bar's and a bell's partials) */
                float ex = 0;
                if (exT < exLen)
                {
                    const float u = (float) exT / (float) exLen;
                    ex = (0.5f - 0.5f * std::cos (6.2831853f * u)) * (1.0f - k.sweep * 0.6f) + noise() * k.sweep * (1.0f - u);
                    ++exT;
                }
                const float bright = 0.05f + 0.93f * k.color * k.color;
                const float disp = -0.65f * k.shape;              /* allpass: stretched partials (metal) */
                const float ratio = 2.756f - 1.0f * k.shape;     /* the second body: a bar's second mode .. an octave-ish */
                float outs = 0;
                for (int l = 0; l < 2; ++l)
                {
                    const float f = l == 0 ? base : base * ratio;
                    const float d = std::clamp ((float) sr / f, 2.0f, (float) PL - 2.0f);
                    float rp = (float) wp - d;
                    while (rp < 0) rp += (float) PL;
                    const int i0 = (int) rp;
                    const float fr = rp - (float) i0;
                    float* ln = lines.data() + l * PL;
                    const float s = ln[i0] + (ln[(i0 + 1) % PL] - ln[i0]) * fr;
                    const float g = std::exp (-6.9f * d / (decS * (l == 0 ? 1.0f : 0.6f) * (float) sr));
                    lpf[l] += (s * g - lpf[l]) * bright;                       /* damping */
                    const float a = apy[l] = disp * lpf[l] + apx[l] - disp * apy[l];   /* dispersion */
                    apx[l] = lpf[l];
                    const float in = l == 0 ? ex : ex * k.contour;
                    ln[wp] = std::tanh (a + in);
                    outs += l == 0 ? a : a * k.contour * 0.8f;
                }
                wp = (wp + 1) % PL;
                dcy = outs - dcx + 0.995f * dcy; dcx = outs;   /* DC away */
                y = dcy * 1.2f;
                env = std::max (env, 0.0003f);   /* it rings by its own loop: the envelope only keeps it alive while it sounds */
                pk = std::max (std::abs (y), pk * 0.9995f);
                if (exT >= exLen && pk < 0.0002f) env = 0;
                break;
            }
            default: break;
        }
        env *= dec; penv *= pdec; menv *= mdec; click *= cdec;
        out = y * 0.5f;   /* -6 dB: eight lanes together keep their headroom */
        return env > 0.0002f;
    }
};
} // namespace kit
