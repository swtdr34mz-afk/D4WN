/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE FIRST 4AM (up to 16.7), kept to the last bit: songs and presets made with it sound as they did. Never change
 * anything in here; the synth of today is FourAmDsp.h.
 *
 * 4AM: D4WN's own synth, a Frankenstein of the SWTD synths with a modern, fast front.
 *  OSC A / OSC B, each one of three engines: ANALOG (PROBLEM 6's VCO: triangle > saw > square, with drift),
 *    SUPERSAW (YR-1998's seven saws, its detune curve and mix), WAVE (a DURST-style wavetable, morphed by SHAPE,
 *    bent by WARP).
 *  POLY MOD as on PROBLEM 6: the filter envelope and OSC B bend OSC A.
 *  FILTER, four to switch: CRUISE (the transistor ladder), KONSEQUENT 73 (ladder with MULTIDRIVE),
 *    PROBLEM 6 (4-pole low-pass plus its high-pass), OBERBUERGERMEISTER (the SEM's 2-pole, LP > notch > HP).
 *  FX after the voices: DRIVE (DRECKSCHLEUDER-style tape drive), CHORUS (YR-1998-style ensemble), DELAY (CRUISE-style
 *    ping-pong in time), HALL (TIMEZONE-style modulated hall), PUMP (ducks on every beat).
 * Every knob glides sample by sample (~10 ms): turning anything while it plays never crackles. Pure C++. */
#pragma once
#include <atomic>
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdint>
#include <utility>

namespace fouramfirst
{
/* in the order of the knob pages: the four macros and the main choices up front (as on Hype), then the tone,
   the envelopes, the FX, the rest */
enum Par
{
    TONE, MOTION, SPACE, DIRT, OSCA, OSCB, FILTER, CUTOFF,
    BTUNE, MIX, RESO, ENVAMT, SHAPE, DETUNE, PMENV, PMOSC,
    FATT, FDEC, FSUS, FREL, AATT, ADEC, ASUS, AREL,
    DRIVE, CHORUS, DELAY, DTIME, HALL, HSIZE, PUMP, SPREAD,
    FDRIVE, FMODE, VELO, VOLUME,
    VMODE, GLIDE, CLIP, WOBBLE, CRUSH, SHIMMER, HAZE, CHOP, CRATE, GLITCH, PSTEP, FORMANT,
    NPAR
};
struct ParInfo { const char* id; const char* name; float lo, hi, def; int choices; };
inline const ParInfo& info (int p)
{
    static const ParInfo t[NPAR] = {
        { "mTone", "TONE", 0, 1, 0.5f, 0 }, { "mMotion", "MOTION", 0, 1, 0.5f, 0 }, { "mSpace", "SPACE", 0, 1, 0.5f, 0 }, { "mDirt", "DIRT", 0, 1, 0.5f, 0 },
        { "oscA", "OSC A", 0, 4, 1, 5 }, { "oscB", "OSC B", 0, 4, 0, 5 }, { "filter", "FILTER", 0, 3, 0, 4 }, { "cutoff", "CUTOFF", 0, 1, 0.62f, 0 },
        { "bTune", "B TUNE", -24, 24, -12, 0 }, { "mix", "A / B", 0, 1, 0.35f, 0 }, { "reso", "RESO", 0, 1, 0.2f, 0 }, { "envAmt", "ENV AMT", -1, 1, 0.35f, 0 },
        { "shape", "SHAPE", 0, 1, 0.5f, 0 }, { "detune", "DETUNE", 0, 1, 0.45f, 0 }, { "pmEnv", "PM F.ENV", -1, 1, 0, 0 }, { "pmOsc", "PM OSC B", -1, 1, 0, 0 },
        { "fAtt", "F.ATTACK", 0, 1, 0.0f, 0 }, { "fDec", "F.DECAY", 0, 1, 0.45f, 0 }, { "fSus", "F.SUSTAIN", 0, 1, 0.3f, 0 }, { "fRel", "F.RELEASE", 0, 1, 0.4f, 0 },
        { "aAtt", "ATTACK", 0, 1, 0.02f, 0 }, { "aDec", "DECAY", 0, 1, 0.5f, 0 }, { "aSus", "SUSTAIN", 0, 1, 0.8f, 0 }, { "aRel", "RELEASE", 0, 1, 0.42f, 0 },
        { "drive", "DRIVE", 0, 1, 0.1f, 0 }, { "chorus", "CHORUS", 0, 1, 0.3f, 0 }, { "delay", "DELAY", 0, 1, 0.15f, 0 }, { "dTime", "D.TIME", 0, 4, 2, 5 },
        { "hall", "HALL", 0, 1, 0.22f, 0 }, { "hSize", "H.SIZE", 0, 1, 0.55f, 0 }, { "pump", "PUMP", 0, 1, 0, 0 }, { "spread", "SPREAD", 0, 1, 0.5f, 0 },
        { "fDrive", "F.DRIVE", 0, 1, 0.15f, 0 }, { "fMode", "F.MODE", 0, 1, 0, 0 }, { "velo", "VELOCITY", 0, 1, 0.5f, 0 }, { "volume", "VOLUME", 0, 1, 0.7f, 0 },
        { "vMode", "VOICES", 0, 2, 0, 3 }, { "glide", "GLIDE", 0, 1, 0, 0 }, { "clip", "CLIPPER", 0, 1, 0, 0 }, { "wobble", "WOBBLE", 0, 1, 0, 0 },
        { "crush", "CRUSH", 0, 1, 0, 0 }, { "shimmer", "SHIMMER", 0, 1, 0, 0 }, { "haze", "HAZE", 0, 1, 0, 0 }, { "chop", "CHOP", 0, 1, 0, 0 },
        { "cRate", "CHOP RATE", 0, 3, 1, 4 }, { "glitch", "GLITCH", 0, 1, 0, 0 }, { "pStep", "PITCH STEP", 0, 1, 0, 0 }, { "formant", "FORMANT", 0, 1, 0, 0 } };
    return t[p];
}
inline const char* choiceName (int p, int v)
{
    /* short, the knob's value line has room for seven letters: SUPERSAW = YR-1998's, CRUISE, K-73 = KONSEQUENT 73,
       PROB-6 = PROBLEM 6, OB-SEM = OBERBUERGERMEISTER */
    static const char* eng[] = { "ANALOG", "S-SAW", "WAVE", "COWBELL", "LOGDRUM" };
    static const char* vm[] = { "POLY", "MONO", "LEGATO" };
    static const char* cr[] = { "1/8", "1/16", "1/32", "TRIP" };
    if (p == VMODE) return vm[std::clamp (v, 0, 2)];
    if (p == CRATE) return cr[std::clamp (v, 0, 3)];
    static const char* flt[] = { "CRUISE", "K-73", "PROB-6", "OB-SEM" };
    static const char* dt[] = { "1/16", "1/8", "1/8 dot", "1/4", "1/4 dot" };
    if (p == OSCA || p == OSCB) return eng[std::clamp (v, 0, 4)];
    if (p == FILTER) return flt[std::clamp (v, 0, 3)];
    if (p == DTIME) return dt[std::clamp (v, 0, 4)];
    return "";
}

/* Init and the three SIGNATURE sounds (a knob not named stays at its default) */
struct Preset { const char* name; std::vector<std::pair<int, float>> v; };
inline const std::vector<Preset>& factoryPresets()
{
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "SIGNATURE POLY - Neon Poly", { { OSCA, 1 }, { OSCB, 0 }, { SHAPE, 0.45f }, { DETUNE, 0.38f }, { BTUNE, 12 }, { MIX, 0.3f },
                { FILTER, 2 }, { CUTOFF, 0.55f }, { RESO, 0.25f }, { ENVAMT, 0.45f }, { FMODE, 0.15f }, { FDRIVE, 0.2f }, { PMENV, 0.1f },
                { FATT, 0 }, { FDEC, 0.42f }, { FSUS, 0.25f }, { FREL, 0.45f }, { AATT, 0.01f }, { ADEC, 0.5f }, { ASUS, 0.75f }, { AREL, 0.45f },
                { DRIVE, 0.18f }, { CHORUS, 0.35f }, { DELAY, 0.22f }, { DTIME, 2 }, { HALL, 0.25f }, { HSIZE, 0.5f }, { SPREAD, 0.7f }, { VELO, 0.5f } } },
            { "SIGNATURE PAD - Glass Cathedral", { { OSCA, 2 }, { OSCB, 1 }, { SHAPE, 0.78f }, { DETUNE, 0.3f }, { BTUNE, 0 }, { MIX, 0.45f },
                { FILTER, 3 }, { CUTOFF, 0.5f }, { RESO, 0.35f }, { ENVAMT, 0.25f }, { FMODE, 0.2f }, { FDRIVE, 0.05f }, { PMOSC, 0.08f },
                { FATT, 0.55f }, { FDEC, 0.7f }, { FSUS, 0.6f }, { FREL, 0.7f }, { AATT, 0.55f }, { ADEC, 0.7f }, { ASUS, 0.9f }, { AREL, 0.72f },
                { DRIVE, 0.08f }, { CHORUS, 0.5f }, { DELAY, 0.18f }, { DTIME, 4 }, { HALL, 0.55f }, { HSIZE, 0.85f }, { SPREAD, 1.0f }, { VELO, 0.35f } } },
            { "SIGNATURE BASS - Concrete", { { OSCA, 0 }, { OSCB, 0 }, { SHAPE, 0.35f }, { DETUNE, 0.15f }, { BTUNE, -12 }, { MIX, 0.5f },
                { FILTER, 1 }, { CUTOFF, 0.32f }, { RESO, 0.35f }, { ENVAMT, 0.55f }, { FMODE, 0.45f }, { FDRIVE, 0.3f },
                { FATT, 0 }, { FDEC, 0.3f }, { FSUS, 0.15f }, { FREL, 0.2f }, { AATT, 0 }, { ADEC, 0.45f }, { ASUS, 0.85f }, { AREL, 0.18f },
                { DRIVE, 0.25f }, { CHORUS, 0 }, { DELAY, 0 }, { HALL, 0.05f }, { HSIZE, 0.3f }, { SPREAD, 0.1f }, { VELO, 0.6f } } },
            { "SIGNATURE PHONK - Drift Cowbell", { { OSCA, 3 }, { OSCB, 3 }, { SHAPE, 0.7f }, { DETUNE, 0.1f }, { BTUNE, 12 }, { MIX, 0.18f },
                { FILTER, 0 }, { CUTOFF, 0.86f }, { RESO, 0.1f }, { ENVAMT, 0.1f }, { FDRIVE, 0.2f },
                { FATT, 0 }, { FDEC, 0.3f }, { FSUS, 0.2f }, { FREL, 0.3f }, { AATT, 0 }, { ADEC, 0.4f }, { ASUS, 0.0f }, { AREL, 0.32f },
                { CLIP, 0.35f }, { DRIVE, 0.3f }, { HAZE, 0.25f }, { CRUSH, 0.12f }, { CHORUS, 0.1f }, { DELAY, 0.22f }, { DTIME, 2 },
                { HALL, 0.22f }, { HSIZE, 0.45f }, { SPREAD, 0.4f }, { VELO, 0.4f }, { VOLUME, 0.85f } } },
            { "SIGNATURE SUPERSAW - Hyperlead", { { OSCA, 1 }, { OSCB, 1 }, { SHAPE, 0.72f }, { DETUNE, 0.6f }, { BTUNE, 12 }, { MIX, 0.25f },
                { FILTER, 2 }, { CUTOFF, 0.78f }, { RESO, 0.15f }, { ENVAMT, 0.25f }, { FMODE, 0.12f }, { FDRIVE, 0.1f },
                { FATT, 0 }, { FDEC, 0.5f }, { FSUS, 0.5f }, { FREL, 0.45f }, { AATT, 0.01f }, { ADEC, 0.6f }, { ASUS, 0.85f }, { AREL, 0.45f },
                { DRIVE, 0.12f }, { CHORUS, 0.4f }, { DELAY, 0.3f }, { DTIME, 2 }, { HALL, 0.35f }, { HSIZE, 0.6f }, { SPREAD, 1.0f }, { VELO, 0.35f }, { VOLUME, 0.62f } } },
            { "SIGNATURE GLITCHPOP - Bubblegum Error", { { OSCA, 2 }, { OSCB, 0 }, { SHAPE, 0.62f }, { DETUNE, 0.25f }, { BTUNE, 12 }, { MIX, 0.3f },
                { FILTER, 3 }, { CUTOFF, 0.7f }, { RESO, 0.4f }, { ENVAMT, 0.2f }, { FMODE, 0.1f },
                { FATT, 0 }, { FDEC, 0.4f }, { FSUS, 0.5f }, { FREL, 0.3f }, { AATT, 0 }, { ADEC, 0.5f }, { ASUS, 0.7f }, { AREL, 0.25f },
                { VMODE, 2 }, { GLIDE, 0.25f }, { CHOP, 0.8f }, { CRATE, 1 }, { GLITCH, 0.45f }, { PSTEP, 0.3f }, { FORMANT, 0.35f }, { CRUSH, 0.2f },
                { DELAY, 0.2f }, { DTIME, 1 }, { HALL, 0.25f }, { HSIZE, 0.5f }, { PUMP, 0.2f }, { SPREAD, 0.6f }, { VELO, 0.3f } } } };
    return p;
}

static constexpr float PI = 3.14159265358979f;
inline float wrap1 (float x) { return x - std::floor (x); }
inline float blep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
inline float blamp (float t, float dt)
{
    if (t < dt) { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
    return 0.0f;
}
inline float tanhF (float x) { if (x > 3.0f) return 1.0f; if (x < -3.0f) return -1.0f; const float x2 = x * x; return x * (27.0f + x2) / (27.0f + 9.0f * x2); }

/* YR-1998's supersaw: offsets of the seven saws and the detune curve (polynomial fit of the JP's knob) */
static constexpr float SS_OFF[7] = { -0.11002313f, -0.06288439f, -0.01952356f, 0.0f, 0.01991221f, 0.06216538f, 0.10745242f };
inline float ssDetune (float x)
{
    return ((((((((((10028.7312891634f * x - 50818.8652045924f) * x + 111363.4808729368f) * x - 138150.6761080548f) * x
             + 106649.6679158292f) * x - 53046.9642751875f) * x + 17019.9518580080f) * x - 3425.0836591318f) * x
             + 404.2703938388f) * x - 24.1878824391f) * x + 0.6717417634f) * x + 0.0030115596f;
}

/* the WAVE engine's tables: 8 frames (sine .. vox .. hard), band-limited per octave */
struct Tables
{
    static constexpr int N = 2048, FR = 8, OCT = 11;
    std::vector<float> t;   /* [oct][frame][N] */
    Tables()
    {
        t.assign ((size_t) OCT * FR * N, 0.0f);
        for (int o = 0; o < OCT; ++o)
        {
            const int maxH = std::max (1, std::min (256, (int) (20000.0 / (27.5 * std::pow (2.0, o + 1)))));
            for (int f = 0; f < FR; ++f)
            {
                float* d = &t[((size_t) o * FR + (size_t) f) * N];
                for (int h = 1; h <= maxH; ++h)
                {
                    double a = 0;
                    switch (f)
                    {
                        case 0: a = h == 1 ? 1 : 0; break;                                         /* sine */
                        case 1: a = h == 1 ? 1 : (h == 2 ? 0.5 : (h == 3 ? 0.25 : 0)); break;      /* organ */
                        case 2: a = (h & 1) ? ((h / 2) % 2 ? -1.0 : 1.0) / (h * h) : 0; break;    /* triangle */
                        case 3: a = 1.0 / h; break;                                                /* saw */
                        case 4: a = (h & 1) ? 1.0 / h : 0; break;                                  /* square */
                        case 5: { const double f1 = std::exp (-std::pow ((h - 5.0) / 2.2, 2)), f2 = 0.6 * std::exp (-std::pow ((h - 13.0) / 3.0, 2)); a = (f1 + f2) / std::sqrt ((double) h); break; }   /* vox */
                        case 6: a = 1.0 / h * (1.0 + 0.8 * std::sin (h * 0.9)); break;            /* glass */
                        default: a = std::sin (h * 1.7) / std::pow (h, 0.7); break;               /* hard */
                    }
                    if (a == 0) continue;
                    for (int i = 0; i < N; ++i) d[i] += (float) (a * std::sin (2.0 * 3.14159265358979 * h * i / N));
                }
                float pk = 1e-9f;
                for (int i = 0; i < N; ++i) pk = std::max (pk, std::abs (d[i]));
                for (int i = 0; i < N; ++i) d[i] /= pk;
            }
        }
    }
    static const Tables& get() { static const Tables tb; return tb; }
    float read (float hz, float frame, float ph) const
    {
        const int o = std::clamp ((int) std::floor (std::log2 (std::max (1.0f, hz) / 27.5f)), 0, OCT - 1);
        const float fp = std::clamp (frame, 0.0f, 0.9999f) * (FR - 1);
        const int f0 = (int) fp;
        const float fx = fp - (float) f0;
        const float pos = ph * N;
        const int i0 = (int) pos & (N - 1), i1 = (i0 + 1) & (N - 1);
        const float px = pos - std::floor (pos);
        auto at = [&] (int f) { const float* d = &t[((size_t) o * FR + (size_t) f) * N]; return d[i0] + px * (d[i1] - d[i0]); };
        return at (f0) + fx * (at (std::min (FR - 1, f0 + 1)) - at (f0));
    }
};

struct Env
{
    float v = 0; int stage = 0;   /* 0 off, 1 attack, 2 decay/sustain, 3 release */
    static float rate (float x, float sr) { return 1.0f - std::exp (-1.0f / (std::max (0.0005f, 0.0005f * std::pow (20000.0f, x)) * sr)); }
    float tick (float a, float d, float s, float r, float sr)
    {
        switch (stage)
        {
            case 1: v += (1.25f - v) * rate (a, sr); if (v >= 1.0f) { v = 1.0f; stage = 2; } break;
            case 2: v += (s - v) * rate (d, sr); break;
            case 3: v += (0.0f - v) * rate (r, sr); if (v < 1.0e-5f) { v = 0; stage = 0; } break;
            default: break;
        }
        return v;
    }
};

struct Voice
{
    bool on = false, held = false;
    int note = 60, ch = 1; float vel = 1, age = 0, pan = 0;
    float phA[7] {}, phB[7] {}, hpX[2] {}, hpY[2] {}, drift = 0, driftT = 0;
    float pitch = 60, cb[2][2] {};   /* the gliding pitch; COWBELL's band-pass */
    Env fe, ae;
    float y[4] {}, ty[4] {}, fb = 0, s1 = 0, s2 = 0, h1 = 0, h2 = 0, pre = 0;   /* filter states */
    uint32_t rnd = 1;
};

class Engine
{
public:
    static constexpr int NV = 8;
    std::atomic<float> par[NPAR];
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> chopPattern { 0xB6D6 };            /* 16 steps, bit 15 = step 1 */
    std::atomic<double> songBeat { -1.0 };               /* where the song is at the start of the block (-1: stopped) */
    Engine() { for (int p = 0; p < NPAR; ++p) par[p] = info (p).def; }

    void prepare (double rate)
    {
        sr = (float) rate;
        Tables::get();
        smK = 1.0f - std::exp (-1.0f / (0.01f * sr));
        for (auto* b : { &chL, &chR }) b->assign ((size_t) (sr * 0.05f), 0.0f);
        for (auto* b : { &dlL, &dlR }) b->assign ((size_t) (sr * 2.5f), 0.0f);
        for (auto& b : glBuf) b.assign ((size_t) (sr * 2.0f), 0.0f);
        shBuf.assign (8192, 0.0f);
        static const float lens[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0701f, 0.0789f };
        for (int i = 0; i < 8; ++i) { fdn[i].assign ((size_t) (sr * lens[i] * 2.2f) + 8, 0.0f); fdnLen[i] = sr * lens[i]; }
        reset();
    }
    void reset()
    {
        for (auto& v : voices) v = {};
        for (auto* b : { &chL, &chR, &dlL, &dlR }) std::fill (b->begin(), b->end(), 0.0f);
        for (auto& b : fdn) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& x : fdnLp) x = 0;
        smSet = false; beatPh = 0;
        /* back to the start of every delay line: at a lower sample rate the lines are shorter, and a place kept from before
           lay behind their end - 4AM wrote into other memory then, a crash when the sample rate was changed (the robot) */
        chW = dlW = glW = shW = 0; for (auto& w : fdWk) w = 0;
        glActive = glRead = glStart = 0; glLen = 1; glMix = 0;
        for (auto& b : glBuf) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (shBuf.begin(), shBuf.end(), 0.0f);
    }
    void allOff() { for (auto& v : voices) v = {}; }
    /* MIDI channel 1: the whole synth (bend +-2, CC74 shifts the cutoff around its knob). Channels 2-16: MPE, each
       note its own bend (+-48), pressure (opens the filter, a little louder) and slide (CC74, the cutoff) */
    void bend (float semis) { bendS = semis; }
    void channelBend (int ch, float semis) { if (ch >= 1 && ch <= 16) chBend[ch] = semis; }
    void channelPressure (int ch, float v) { if (ch >= 1 && ch <= 16) chPress[ch] = v; }
    void channelSlide (int ch, float v) { if (ch >= 1 && ch <= 16) chSlide[ch] = v; }
    void noteOn (int note, float vel, int ch = 1)
    {
        const int vm = (int) std::lround (par[VMODE].load());
        if (vm > 0)
        {   /* MONO / LEGATO: one voice, the last note wins; LEGATO glides without a new attack while a note is held */
            if (heldN < 16) { for (int i = 0; i < heldN; ++i) if (held[i] == note) { held[i] = held[--heldN]; break; } held[heldN++] = note; }
            Voice& m = voices[0];
            for (int i = 1; i < NV; ++i) voices[i].on = false;
            const bool legato = vm == 2 && m.on && m.held;
            if (! m.on) m.pitch = (float) (lastNote >= 0 ? lastNote : note);
            m.on = m.held = true; m.note = note; m.vel = legato ? m.vel : vel; m.ch = std::clamp (ch, 1, 16);
            if (! legato) { m.age = 0; m.fe.stage = m.ae.stage = 1; }
            lastNote = note;
            return;
        }
        Voice* v = nullptr;
        for (auto& x : voices) if (x.on && x.note == note) { v = &x; break; }   /* same note again: retrigger it */
        if (v == nullptr) for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr)
        {   /* steal: the oldest released one, else the oldest */
            for (auto& x : voices) if (! x.held && (v == nullptr || x.age > v->age)) v = &x;
            if (v == nullptr) for (auto& x : voices) if (v == nullptr || x.age > v->age) v = &x;
        }
        const bool fresh = ! v->on;
        v->on = v->held = true; v->note = note; v->vel = vel; v->age = 0; v->ch = std::clamp (ch, 1, 16);
        /* MPE: what its channel said just before the note counts from its first sample (a controller sets the pitch first, then the note) */
        if (const int c = v->ch; c > 1) { chBendS[c] = chBend[c]; chPressS[c] = chPress[c]; chSlideS[c] = chSlide[c]; }
        v->rnd = 0x9E3779B9u * (uint32_t) (note + 1) + (uint32_t) ++count;
        v->pan = ((float) ((v->rnd >> 9) & 1023) / 1023.0f) * 2.0f - 1.0f;
        if (fresh)
        {
            for (int j = 0; j < 7; ++j) { v->phA[j] = rndf (v->rnd); v->phB[j] = rndf (v->rnd); }   /* free-running, as analog */
            for (auto& s : v->y) s = 0; for (auto& s : v->ty) s = 0; v->fb = v->s1 = v->s2 = v->h1 = v->h2 = 0;
            v->fe.v = v->ae.v = 0;
        }
        v->fe.stage = v->ae.stage = 1;
        v->pitch = sm[GLIDE] > 0.001f && lastNote >= 0 ? (float) lastNote : (float) note;   /* GLIDE: from the last note played */
        lastNote = note;
    }
    void noteOff (int note, int ch = 0)
    {
        if ((int) std::lround (par[VMODE].load()) > 0)
        {
            for (int i = 0; i < heldN; ++i) if (held[i] == note) { held[i] = held[--heldN]; break; }
            Voice& m = voices[0];
            if (heldN > 0) { m.note = held[heldN - 1]; return; }   /* back to the note still held */
            if (m.on && m.held) { m.held = false; m.fe.stage = m.ae.stage = 3; }
            return;
        }
        for (auto& v : voices)
            if (v.on && v.held && v.note == note && (ch == 0 || v.ch == ch || v.ch == 1)) { v.held = false; v.fe.stage = v.ae.stage = 3; }
    }

    void process (float* L, float* R, int n)
    {
        float tgt[NPAR];
        for (int p = 0; p < NPAR; ++p) tgt[p] = par[p].load();
        macros (tgt);
        if (! smSet) { for (int p = 0; p < NPAR; ++p) sm[p] = tgt[p]; smSet = true; }
        const int engA = (int) std::lround (tgt[OSCA]), engB = (int) std::lround (tgt[OSCB]), flt = (int) std::lround (tgt[FILTER]);
        const auto& tb = Tables::get();
        const float beat = 60.0f / std::max (40.0f, bpm.load()) * sr;
        static const float dDiv[5] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f };
        const float dLen = std::min ((float) dlL.size() - 4.0f, beat * dDiv[std::clamp ((int) std::lround (tgt[DTIME]), 0, 4)]);

        for (int i = 0; i < n; ++i)
        {
            for (int p = 0; p < NPAR; ++p) sm[p] += (tgt[p] - sm[p]) * smK;
            for (int c = 1; c <= 16; ++c)
            {   /* MPE moves glide a hair (controllers send them in steps) */
                chBendS[c] += (chBend[c] - chBendS[c]) * smK * 2.0f;
                chPressS[c] += (chPress[c] - chPressS[c]) * smK;
                chSlideS[c] += (chSlide[c] - chSlideS[c]) * smK;
            }
            float outL = 0, outR = 0;
            const bool coefNow = (i & 7) == 0;
            glideK = sm[GLIDE] < 0.001f ? 1.0f : 1.0f - std::exp (-1.0f / (0.002f * std::pow (500.0f, sm[GLIDE]) * sr));
            grid (beat, (int) std::lround (tgt[CRATE]));
            /* WOBBLE (tape wow and flutter) and PITCH STEP (jumps on the chop grid) move every voice */
            wowPh = wrap1 (wowPh + 0.55f / sr); flPh = wrap1 (flPh + 6.3f / sr);
            gPitch = sm[WOBBLE] * (0.3f * std::sin (2.0f * PI * wowPh) + 0.06f * std::sin (2.0f * PI * flPh)) + stepPitchS;
            stepPitchS += (stepPitch - stepPitchS) * 0.02f;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                v.age += 1.0f;
                const float fenv = v.fe.tick (sm[FATT], sm[FDEC], sm[FSUS], sm[FREL], sr);
                const float aenv = v.ae.tick (sm[AATT], sm[ADEC], sm[ASUS], sm[AREL], sr);
                if (v.ae.stage == 0) { v.on = false; continue; }
                if ((i & 63) == 0) { v.driftT = rndf (v.rnd) * 2.0f - 1.0f; }
                v.drift += (v.driftT - v.drift) * 0.0002f;   /* PROBLEM 6's slow drift (a few cents) */

                /* pitches; POLY MOD: the filter envelope bends OSC A */
                const float mpeBend = v.ch > 1 ? chBendS[v.ch] : 0.0f, press = v.ch > 1 ? chPressS[v.ch] : chPressS[1];
                const float slide = (v.ch > 1 ? chSlideS[v.ch] : chSlideS[1]) - 0.5f;
                v.pitch += ((float) v.note - v.pitch) * glideK;
                const float nA = v.pitch + gPitch + bendS + mpeBend + v.drift * 0.06f + sm[PMENV] * std::abs (sm[PMENV]) * fenv * 24.0f;
                const float nB = v.pitch + gPitch + bendS + mpeBend + sm[BTUNE] - v.drift * 0.05f;
                const float hzA = 440.0f * std::exp2 ((nA - 69.0f) / 12.0f), hzB = 440.0f * std::exp2 ((nB - 69.0f) / 12.0f);
                const float oB = osc (engB, v.phB, hzB, v, 1, tb);
                const float fm = 1.0f + sm[PMOSC] * std::abs (sm[PMOSC]) * 3.0f * oB;   /* POLY MOD: OSC B bends OSC A */
                const float oA = osc (engA, v.phA, hzA * std::max (0.0f, fm), v, 0, tb);
                float x = oA * (1.0f - sm[MIX]) + oB * sm[MIX];

                /* FILTER */
                const float velF = 1.0f - sm[VELO] * (1.0f - v.vel);
                const float oct = sm[CUTOFF] * 10.0f + sm[ENVAMT] * fenv * 6.0f * velF + ((float) v.note - 60.0f) / 12.0f * 0.5f + slide * 4.0f + press * 1.5f;
                const float hz = std::clamp (20.0f * std::exp2 (oct), 15.0f, 0.45f * sr);
                if (coefNow || v.age < 2.0f) { v.pre = hz; }
                x = filter (flt, v, x, v.pre, sm[RESO], sm[FDRIVE], sm[FMODE]);

                const float amp = aenv * (1.0f - sm[VELO] * (1.0f - v.vel)) * (1.0f + 0.3f * press);
                const float p = v.pan * sm[SPREAD];
                outL += x * amp * (1.0f - std::max (0.0f, p));
                outR += x * amp * (1.0f + std::min (0.0f, p));
            }
            post (outL, outR);
            fx (outL, outR, beat, dLen);
            const float vol = sm[VOLUME] * sm[VOLUME] * 0.5f;
            L[i] = std::isfinite (outL) ? outL * vol : 0.0f;
            R[i] = std::isfinite (outR) ? outR * vol : 0.0f;
        }
    }

private:
    float sr = 48000, smK = 0.01f, sm[NPAR] {}, bendS = 0;
    int held[16] {}, heldN = 0, lastNote = -1;
    float glideK = 1, gPitch = 0, wowPh = 0, flPh = 0, stepPitch = 0, stepPitchS = 0;
    /* the 16-step grid CHOP, GLITCH and PITCH STEP share (follows the song when it plays) */
    double gridPos = 0; int step = -1; bool newStep = false;
    float chopG = 1, crushPh = 0, crushL = 0, crushR = 0, hazeLp[2] {}, fz[4][2] {}, glMix = 0, shimOut = 0;
    std::vector<float> glBuf[2], shBuf; int glW = 0, glLen = 1, glRead = 0, glActive = 0, shW = 0; float shPh = 0;
    float chBend[17] {}, chPress[17] {}, chSlide[17] {}, chBendS[17] {}, chPressS[17] {}, chSlideS[17] {};
    bool slideInit = [this] { for (int c = 0; c < 17; ++c) chSlide[c] = chSlideS[c] = 0.5f; return true; } ();

    /* the four macros (0.5 = as set): each moves a few knobs together, around where they stand */
    static void macros (float* t)
    {
        auto add = [&] (int p, float d) { t[p] = std::clamp (t[p] + d, info (p).lo, info (p).hi); };
        const float tone = t[TONE] - 0.5f, mot = t[MOTION] - 0.5f, spc = t[SPACE] - 0.5f, dirt = t[DIRT] - 0.5f;
        add (CUTOFF, tone * 0.7f); add (ENVAMT, tone * 0.4f); add (RESO, std::max (0.0f, tone) * 0.5f);
        add (DETUNE, mot * 0.8f); add (CHORUS, mot * 0.8f); add (SPREAD, mot * 0.8f); add (PMENV, std::max (0.0f, mot) * 0.2f);
        add (HALL, spc * 0.9f); add (HSIZE, spc * 0.6f); add (DELAY, spc * 0.6f);
        add (DRIVE, dirt * 0.8f); add (FDRIVE, dirt * 0.9f);
    }
    bool smSet = false;
    Voice voices[NV];
    uint32_t count = 0;
    std::vector<float> chL, chR, dlL, dlR, fdn[8];
    float fdnLen[8] {}, fdnLp[8] {}, chPh = 0, fdPh = 0, beatPh = 0, dlLp[2] {};
    int chW = 0, dlW = 0, fdWk[8] {};
    float drvLp[2] {}, pumpG = 1;

    static float rndf (uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) / 16777216.0f; }

    float osc (int eng, float* ph, float hz, Voice& v, int which, const Tables& tb)
    {
        const float dt = std::min (0.45f, hz / sr), shape = sm[SHAPE], det = sm[DETUNE];
        float o = 0;
        if (eng == 1)
        {   /* SUPERSAW (YR-1998) */
            const float d = ssDetune (det);
            const float c = -0.55366f * shape + 0.99785f, s = -0.73764f * shape * shape + 1.2841f * shape + 0.044372f;
            float acc = 0;
            for (int j = 0; j < 7; ++j)
            {
                const float inc = dt * (1.0f + SS_OFF[j] * d);
                const float y = 2.0f * ph[j] - 1.0f - blep (ph[j], inc);
                acc += j == 3 ? y * c : y * s;
                ph[j] = wrap1 (ph[j] + inc);
            }
            const float a = std::exp (-2.0f * PI * hz / sr);   /* the JP's high-pass at the played pitch */
            const float y = a * (v.hpY[which] + acc - v.hpX[which]);
            v.hpX[which] = acc; v.hpY[which] = y;
            o = y * 0.42f;
        }
        else if (eng == 3)
        {   /* COWBELL: two squares a fifth-and-a-bit apart (the 808's 540/800 Hz), through a band-pass: the Memphis bell */
            float sum = 0;
            for (int k = 0; k < 2; ++k)
            {
                const float d = std::min (0.45f, dt * (k ? 1.48f : 1.0f)), p = ph[k];
                sum += ((p < 0.5f ? 1.0f : -1.0f) + blep (p, d) - blep (wrap1 (p + 0.5f), d)) * 0.5f;
                ph[k] = wrap1 (ph[k] + d);
            }
            const float g = std::tan (PI * std::min (0.45f * sr, hz * 2.4f) / sr), k = 0.6f;
            auto& st = v.cb[which];
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1;
            const float v3 = sum - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + g * v1;
            st[0] = 2.0f * v1 - st[0]; st[1] = 2.0f * v2 - st[1];
            o = (v1 * 1.6f + sum * 0.25f) * (0.7f + 0.3f * shape);
        }
        else if (eng == 4)
        {   /* LOG DRUM (Amapiano): a sine that drops an octave into the note, a wooden knock on top, a little push */
            const float pe = std::exp (-v.age / (0.035f * sr)), kn = std::exp (-v.age / (0.012f * sr));
            const float d = std::min (0.45f, dt * (1.0f + (1.0f + det) * pe));
            const float body = std::sin (2.0f * PI * ph[0]);
            const float knock = std::sin (2.0f * PI * ph[1]) * kn * (0.3f + 0.4f * shape);
            o = tanhF ((body + knock) * (1.2f + 1.5f * shape)) * 0.8f;
            ph[0] = wrap1 (ph[0] + d); ph[1] = wrap1 (ph[1] + std::min (0.45f, d * 2.76f));
        }
        else if (eng == 2)
        {   /* WAVE (DURST-style): SHAPE morphs the frames, DETUNE bends the phase (WARP) */
            float p = ph[0];
            const float w = det * 0.9f;
            if (w > 0.001f) p = p < 0.5f ? 0.5f * std::pow (2.0f * p, 1.0f + 3.0f * w) : 1.0f - 0.5f * std::pow (2.0f - 2.0f * p, 1.0f + 3.0f * w);
            o = tb.read (hz * (1.0f + 2.0f * w), shape, p) * 0.8f;
            ph[0] = wrap1 (ph[0] + dt);
        }
        else
        {   /* ANALOG (PROBLEM 6's VCO): triangle > saw > square > narrow pulse */
            const float p1 = ph[0];
            const float pw = shape < 2.0f / 3.0f ? 0.5f : 0.5f - 0.44f * (shape - 2.0f / 3.0f) * 3.0f;
            float saw = 2.0f * p1 - 1.0f - blep (p1, dt);
            saw -= 0.07f * (saw * saw - 0.3333f);
            float q = p1 + 1.0f - pw; q -= std::floor (q);
            const float sq = (p1 < pw ? 1.0f : -1.0f) + blep (p1, dt) - blep (q, dt) - (2.0f * pw - 1.0f);
            float tri = 1.0f - 4.0f * std::abs (p1 - 0.5f);
            float h = p1 + 0.5f; h -= std::floor (h);
            tri += 4.0f * dt * (blamp (p1, dt) - blamp (h, dt));
            if (shape < 1.0f / 3.0f) { const float k = shape * 3.0f; o = tri * (1.0f - k) + saw * k; }
            else if (shape < 2.0f / 3.0f) { const float k = (shape - 1.0f / 3.0f) * 3.0f; o = saw * (1.0f - k) + sq * k * 0.85f; }
            else o = sq * 0.85f;
            /* DETUNE on ANALOG: a second, detuned copy (fat, as two VCOs) */
            if (det > 0.01f)
            {
                const float dt2 = dt * (1.0f + det * 0.012f);
                const float p2 = ph[1];
                const float s2 = 2.0f * p2 - 1.0f - blep (p2, dt2);
                o = o * (1.0f - 0.4f * det) + s2 * 0.4f * det;
                ph[1] = wrap1 (ph[1] + dt2);
            }
            ph[0] = wrap1 (ph[0] + dt);
            o *= 0.7f;
        }
        return o;
    }

    float filter (int type, Voice& v, float x, float hz, float res, float drive, float mode)
    {
        x *= 1.0f + drive * 3.0f;
        switch (type)
        {
            case 1:
            {   /* KONSEQUENT 73: MULTIDRIVE pushes the ladder and the stage after it; resonance shaped by the cutoff
                   (whistles in the mids, not down low) */
                const float md = std::max (drive, mode);
                x *= std::exp2 (md * 0.5f);
                const float lo = std::log2 (std::max (hz, 20.0f) / 20.0f);
                const float m = lo < 7.5f ? 0.8f + 0.4f * lo / 7.5f : 1.2f - 0.3f * std::min (1.0f, (lo - 7.5f) / 1.9f);
                const float k = std::min (1.05f, res * m);
                float y = ladder (v, x, hz, k);
                const float gd = 1.0f + md * md * 3.0f;
                y = tanhF (y * gd) / std::sqrt (gd) * 1.3f;
                return y;
            }
            case 2:
            {   /* PROBLEM 6: a cleaner 4-pole (less of the ladder's squash, keeps its bass with resonance) and the
                   2-pole high-pass, set by F.MODE */
                const float g = 1.0f - std::exp (-2.0f * PI * hz / sr);
                const float k = res * 3.9f;
                const float in = x - k * (v.y[3] - 0.5f * x);
                v.y[0] += g * (tanhF (in * 0.7f) / 0.7f - v.y[0]);
                v.y[1] += g * (v.y[0] - v.y[1]);
                v.y[2] += g * (v.y[1] - v.y[2]);
                v.y[3] += g * (v.y[2] - v.y[3]);
                float y = v.y[3] * (1.0f + 0.5f * res);
                if (mode > 0.001f)
                {
                    const float hh = 20.0f * std::exp2 (mode * 9.0f), gh = std::tan (PI * std::min (hh, 0.45f * sr) / sr);
                    const float a1 = 1.0f / (1.0f + gh * (gh + 1.414f)), a2 = gh * a1, a3 = gh * a2;
                    const float v3 = y - v.h2, v1 = a1 * v.h1 + a2 * v3, v2 = v.h2 + a2 * v.h1 + a3 * v3;
                    v.h1 = 2.0f * v1 - v.h1; v.h2 = 2.0f * v2 - v.h2;
                    y = y - 1.414f * v1 - v2;
                }
                return y;
            }
            case 3:
            {   /* OBERBUERGERMEISTER: the SEM's 2-pole state-variable (OTAs that bend, diodes that tame the peak);
                   F.MODE sweeps LP > notch > HP */
                const float g = std::tan (PI * std::min (hz, 0.45f * sr) / sr);
                const float k = 2.0f - 1.95f * res;
                float u = (x - k * v.s1 - v.s2) * 0.38f;
                const float sl = std::abs (u) < 1e-6f ? 1.0f : tanhF (u + 0.12f * u * u) / u;
                const float b = v.s1 * 0.3f;
                const float kk = k + 0.25f * b * b / (1.0f + b * b);
                const float gg = g * sl;
                const float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1;
                const float v3 = x - v.s2, v1 = a1 * v.s1 + a2 * v3, v2 = v.s2 + gg * v1;
                v.s1 = 2.0f * v1 - v.s1; v.s2 = 2.0f * v2 - v.s2;
                if (std::abs (v.s1) > 5.0f || std::abs (v.s2) > 5.0f) { v.s1 = std::clamp (v.s1, -5.0f, 5.0f); v.s2 = std::clamp (v.s2, -5.0f, 5.0f); }
                const float lp = v2, bp = v1, hp = x - kk * v1 - v2;
                const float m = mode * 2.0f;
                if (m < 1.0f) return lp * (1.0f - m) + (lp + hp) * m;          /* LP > notch */
                return (lp + hp) * (2.0f - m) + hp * (m - 1.0f) + 0.0f * bp;   /* notch > HP */
            }
            default:
                /* CRUISE: the transistor ladder (Moog); F.MODE blends it over to its high-pass */
                return ladder (v, x, hz, res, mode);
        }
    }
    float ladder (Voice& v, float x, float hz, float k, float hp = 0.0f)
    {   /* CRUISE's ladder: four tanh stages, the feedback averaged over a sample */
        const float g = 1.0f - std::exp (-2.0f * PI * hz / sr);
        const float fb = 0.5f * (v.y[3] + v.fb);
        v.fb = v.y[3];
        const float u = tanhF (x * (1.0f + 2.0f * k) - 4.0f * k * fb);
        v.y[0] += g * (u - v.ty[0]);       v.ty[0] = tanhF (v.y[0]);
        v.y[1] += g * (v.ty[0] - v.ty[1]); v.ty[1] = tanhF (v.y[1]);
        v.y[2] += g * (v.ty[1] - v.ty[2]); v.ty[2] = tanhF (v.y[2]);
        v.y[3] += g * (v.ty[2] - v.ty[3]); v.ty[3] = tanhF (v.y[3]);
        const float lp = v.y[3] * (1.0f + 0.6f * k);
        if (hp <= 0.0f) return lp;
        return lp + hp * (u - 4.0f * v.y[0] + 6.0f * v.y[1] - 4.0f * v.y[2] + v.y[3] - lp);
    }

    void grid (float beat, int rate)
    {
        static const float per[4] = { 2.0f, 4.0f, 8.0f, 6.0f };   /* steps per beat: 1/8, 1/16, 1/32, triplet 1/16 */
        const double sb = songBeat.load();
        gridPos += 1.0 / beat;
        if (sb >= 0.0 && std::abs (gridPos - sb) > 0.25) gridPos = sb;   /* the song jumped: follow it */
        const int st = (int) std::floor (gridPos * per[std::clamp (rate, 0, 3)]);
        newStep = st != step; step = st;
        stepLen = beat / per[std::clamp (rate, 0, 3)];
        stepFrac = (float) (gridPos * per[std::clamp (rate, 0, 3)] - std::floor (gridPos * per[std::clamp (rate, 0, 3)]));
        if (newStep)
        {
            uint32_t rs = (uint32_t) (step * 2654435761u) ^ 0x5bd1e995u;
            const float r1 = rndf (rs), r2 = rndf (rs), r3 = rndf (rs);
            static const float jumps[5] = { 12, -12, 7, 5, -5 };
            stepPitch = r1 < sm[PSTEP] ? jumps[(int) (r2 * 4.99f)] : 0.0f;
            /* GLITCH: this step repeats a short piece of the last one, stuttering */
            if (r3 < sm[GLITCH] * 0.7f) { glActive = 1; static const float lens[3] = { 0.5f, 0.25f, 0.125f }; glLen = std::max (64, (int) (stepLen * lens[(int) (r2 * 2.99f)])); glRead = 0; const int N = (int) glBuf[0].size(); glStart = ((glW - (int) stepLen) % N + N) % N; }
            else glActive = 0;
            vowel = (vowel + 1 + (int) (r1 * 3.0f)) % 5;
        }
    }
    float stepLen = 1000, stepFrac = 0; int glStart = 0, vowel = 0; float vowelS = 0;

    /* after the voices: the PHONK / LO-FI / CHOP pieces */
    void post (float& l, float& r)
    {
        /* CLIPPER: the hard 808 clip */
        if (sm[CLIP] > 1e-4f)
        {
            const float g = 1.0f + sm[CLIP] * 10.0f, c = 0.55f;
            const float cl = std::clamp (l * g, -c, c), crr = std::clamp (r * g, -c, c);
            const float m = std::min (1.0f, sm[CLIP] * 4.0f);
            l += (cl * 1.1f - l) * m; r += (crr * 1.1f - r) * m;
        }
        /* FORMANT: two vowel resonances; on the chop grid it talks (a, e, i, o, u) */
        if (sm[FORMANT] > 1e-4f)
        {
            static const float F1[5] = { 730, 530, 270, 570, 300 }, F2[5] = { 1090, 1840, 2290, 840, 870 };
            const float target = sm[CHOP] > 0.01f ? (float) vowel : sm[FORMANT] * 4.0f;
            vowelS += (target - vowelS) * 0.002f;
            const int a = std::clamp ((int) vowelS, 0, 3); const float f = std::clamp (vowelS - (float) a, 0.0f, 1.0f);
            const float f1 = F1[a] + f * (F1[a + 1] - F1[a]), f2 = F2[a] + f * (F2[a + 1] - F2[a]);
            float io[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                float y = 0;
                for (int k = 0; k < 2; ++k)
                {
                    const float g = std::tan (PI * std::min (0.45f * sr, k ? f2 : f1) / sr), kq = 0.18f;
                    const float a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1;
                    float& s1 = fz[k * 2][c]; float& s2 = fz[k * 2 + 1][c];
                    const float v3 = io[c] - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + g * v1;
                    s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
                    y += v1 * (k ? 0.6f : 1.0f) * kq * 4.0f;
                }
                io[c] += (y * 1.4f - io[c]) * std::min (1.0f, sm[FORMANT] * 2.5f);
            }
            l = io[0]; r = io[1];
        }
        /* CHOP: the 16-step gate, soft edges */
        {
            const int s16 = ((step % 16) + 16) % 16;
            const bool open = ((chopPattern.load() >> (15 - s16)) & 1) != 0 && stepFrac < 0.72f;
            chopG += ((open ? 1.0f : 0.0f) - chopG) * 0.012f;
            const float g = 1.0f + sm[CHOP] * (chopG - 1.0f);
            l *= g; r *= g;
        }
        /* GLITCH: stutters (from what just played) */
        {
            const int N = (int) glBuf[0].size();
            glBuf[0][(size_t) glW] = l; glBuf[1][(size_t) glW] = r;
            glMix += ((glActive ? 1.0f : 0.0f) - glMix) * 0.01f;
            if (glMix > 1e-4f)
            {
                const int p = (glStart + glRead) % N;
                const float w = std::min (1.0f, std::min ((float) glRead, (float) (glLen - glRead)) / 48.0f);
                l += (glBuf[0][(size_t) p] * w - l) * glMix; r += (glBuf[1][(size_t) p] * w - r) * glMix;
                if (++glRead >= glLen) glRead = 0;
            }
            glW = (glW + 1) % N;
        }
        /* CRUSH: fewer bits, lower rate */
        if (sm[CRUSH] > 1e-4f)
        {
            const float c = sm[CRUSH], q = std::exp2 (12.0f - c * 8.5f);
            if ((crushPh += 1.0f / (1.0f + c * 15.0f)) >= 1.0f) { crushPh -= 1.0f; crushL = std::round (l * q) / q; crushR = std::round (r * q) / q; }
            const float m = std::min (1.0f, c * 3.0f);
            l += (crushL - l) * m; r += (crushR - r) * m;
        }
        /* HAZE: VHS - the top goes soft, a little hiss while it plays */
        if (sm[HAZE] > 1e-4f)
        {
            const float a = 1.0f - std::exp (-2.0f * PI * (18000.0f - 14500.0f * sm[HAZE]) / sr);
            hazeLp[0] += (l - hazeLp[0]) * a; hazeLp[1] += (r - hazeLp[1]) * a;
            const float act = std::min (1.0f, (std::abs (l) + std::abs (r)) * 20.0f);
            uint32_t& s = hiss; s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            const float n = ((float) (s >> 8) / 16777216.0f - 0.5f) * 0.006f * sm[HAZE] * act;
            l = hazeLp[0] + n; r = hazeLp[1] - n;
        }
    }
    uint32_t hiss = 22222;

    void fx (float& l, float& r, float beat, float dLen)
    {
        /* DRIVE (DRECKSCHLEUDER-style): tape-ish, a little lopsided, darker as it is pushed */
        if (sm[DRIVE] > 1e-4f)
        {
            const float d = sm[DRIVE], g = 1.0f + d * 9.0f, lpA = 1.0f - std::exp (-2.0f * PI * (16000.0f - 10000.0f * d) / sr);
            float io[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                float y = tanhF (io[c] * g + 0.1f * d) - tanhF (0.1f * d);
                drvLp[c] += (y - drvLp[c]) * lpA;
                io[c] += (drvLp[c] / std::sqrt (g) * 1.4f - io[c]) * std::min (1.0f, d * 3.0f);
            }
            l = io[0]; r = io[1];
        }
        /* CHORUS (YR-1998-style ensemble): two modulated delays, opposite phase left and right */
        {
            const int N = (int) chL.size();
            chL[(size_t) chW] = l; chR[(size_t) chW] = r;
            chPh = wrap1 (chPh + 0.55f / sr);
            const float m = std::sin (2.0f * PI * chPh);
            auto tap = [&] (const std::vector<float>& b, float ms) {
                float p = (float) chW - ms * 0.001f * sr; while (p < 0) p += (float) N;
                const int a = (int) p % N, c = (a + 1) % N; const float f = p - std::floor (p);
                return b[(size_t) a] * (1 - f) + b[(size_t) c] * f; };
            const float wl = tap (chL, 7.0f + 2.5f * m), wr = tap (chR, 7.0f - 2.5f * m);
            chW = (chW + 1) % N;
            const float c = sm[CHORUS];
            l = l * (1.0f - 0.3f * c) + wl * 0.7f * c; r = r * (1.0f - 0.3f * c) + wr * 0.7f * c;
        }
        /* DELAY (CRUISE-style): ping-pong in time, darker with each repeat */
        {
            const int N = (int) dlL.size();
            const int rp = ((dlW - (int) dLen) % N + N) % N;
            const float el = dlL[(size_t) rp], er = dlR[(size_t) rp];
            const float a = 1.0f - std::exp (-2.0f * PI * 4500.0f / sr), d = sm[DELAY];
            dlLp[0] += (er - dlLp[0]) * a; dlLp[1] += (el - dlLp[1]) * a;
            dlL[(size_t) dlW] = (l + r) * 0.5f * d + dlLp[0] * (0.25f + 0.4f * d);
            dlR[(size_t) dlW] = dlLp[1] * (0.25f + 0.4f * d);
            dlW = (dlW + 1) % N;
            l += el * d; r += er * d;
        }
        /* HALL (TIMEZONE-style): eight modulated delay lines in a Householder mix, damped */
        {
            const float h = sm[HALL];
            if (h > 1e-4f || std::abs (fdnLp[0]) > 1e-6f || sm[SHIMMER] > 1e-4f)
            {
                fdPh = wrap1 (fdPh + 0.3f / sr);
                const float fbk = 0.72f + 0.26f * sm[HSIZE], damp = 1.0f - std::exp (-2.0f * PI * (2500.0f + 6000.0f * (1.0f - sm[HSIZE])) / sr);
                float o[8], sum = 0;
                for (int k = 0; k < 8; ++k)
                {
                    const int N = (int) fdn[k].size();
                    const float len = fdnLen[k] * (0.6f + 0.8f * sm[HSIZE]) + 12.0f * std::sin (2.0f * PI * (fdPh + k * 0.125f));
                    float p = (float) fdWk[k] - len; while (p < 0) p += (float) N;
                    const int a = (int) p % N, b = (a + 1) % N; const float f = p - std::floor (p);
                    o[k] = fdn[k][(size_t) a] * (1 - f) + fdn[k][(size_t) b] * f;
                    fdnLp[k] += (o[k] - fdnLp[k]) * damp;
                    sum += fdnLp[k];
                }
                /* SHIMMER: the hall's own sound, an octave up, back into it */
                float sh = 0;
                if (sm[SHIMMER] > 1e-4f)
                {
                    const int N = (int) shBuf.size(), Wn = 2048;
                    shBuf[(size_t) shW] = shimOut; shW = (shW + 1) % N;
                    shPh += 1.0f; if (shPh >= (float) Wn) shPh -= (float) Wn;
                    for (int k = 0; k < 2; ++k)
                    {
                        const float ph = std::fmod (shPh + k * Wn * 0.5f, (float) Wn);
                        const float back = (float) Wn - ph;                    /* reads twice as fast: an octave up */
                        float p = (float) shW - back - 2.0f; while (p < 0) p += (float) N;
                        const int a = (int) p % N; const float fr = p - std::floor (p);
                        const float w = std::sin (PI * ph / (float) Wn);
                        sh += (shBuf[(size_t) a] * (1 - fr) + shBuf[(size_t) ((a + 1) % N)] * fr) * w * w;
                    }
                    sh *= sm[SHIMMER] * 0.55f;
                }
                const float in = (l + r) * 0.5f * h + sh;
                for (int k = 0; k < 8; ++k)
                {
                    const int N = (int) fdn[k].size();
                    fdn[k][(size_t) fdWk[k]] = (fdnLp[k] - 0.25f * sum) * fbk + in * ((k & 1) ? 0.5f : -0.5f);
                    fdWk[k] = (fdWk[k] + 1) % N;
                }
                const float wl = (o[0] + o[2] + o[4] + o[6]) * 0.35f, wr = (o[1] + o[3] + o[5] + o[7]) * 0.35f;
                shimOut = (wl + wr) * 0.5f;
                l += wl * std::min (1.0f, h * 1.5f); r += wr * std::min (1.0f, h * 1.5f);
            }
        }
        /* PUMP: ducks on every beat and breathes back */
        {
            beatPh = (float) (gridPos - std::floor (gridPos));
            const float shapeP = std::min (1.0f, beatPh * 2.2f);
            const float tgt = 1.0f - sm[PUMP] * 0.9f * (1.0f - shapeP * shapeP * (3.0f - 2.0f * shapeP));
            pumpG += (tgt - pumpG) * 0.02f;
            l *= pumpG; r *= pumpG;
        }
    }
};
} // namespace fouramfirst
