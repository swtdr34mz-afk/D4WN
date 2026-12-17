/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* KitDsp - the sound of D4WN's own drum sampler (the BEAT track's built-in kit).
 * Every pad plays a region of a sample (a one-shot or a slice of a loop): start/end, fades, reverse, tune, gain,
 * pan, an envelope (attack, decay, release), a filter (LP/HP/BP) with drive, choke groups and a per-pad swing.
 * No JUCE in here except AudioBuffer for the sample data, so the tests can run it alone. */
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include <algorithm>
#include "KitMachines.h"
#include "lxrVoice.h"

namespace kit
{
struct Sample
{
    juce::AudioBuffer<float> buf;   /* 1 or 2 channels */
    double rate = 44100.0;
    float peak = 0.0f;
};
using SampleRef = std::shared_ptr<const Sample>;

/* the knobs, all 0..1 (what they mean: see the mapping functions below) */
enum Knob { START, END, FADEIN, FADEOUT, TUNE, FINE, GAIN, PAN, ATTACK, DECAY, RELEASE, CUTOFF, RESO, DRIVE, SWING,
            MPITCH, MDECAY, MCOLOR, MSHAPE, MSWEEP, MCONTOUR,   /* M...: the machine's six knobs */
            /* E...: the ERROR KIT's deeper knobs (the six above are its main ones) */
            EWAVE, EPWM, EATTACK, ESLOPE, EREPEAT, EMODSLOPE, EFMWAVE, EFMMODE, EFM2WAVE,
            ECLICK, ECLICKVOL, ECLICKFREQ, EFILTF, EFILTR, EFILTTYPE, EFILTDRV, EDIST, ECRUSH, NKNOB };
inline const char* knobId (int k)
{
    static const char* ids[NKNOB] = { "start", "end", "fadeIn", "fadeOut", "tune", "fine", "gain", "pan", "attack", "decay", "release", "cutoff", "reso", "drive", "swing", "mPitch", "mDecay", "mColor", "mShape", "mSweep", "mContour",
                                      "eWave", "ePwm", "eAttack", "eSlope", "eRepeat", "eModSlope", "eFmWave", "eFmMode", "eFm2Wave",
                                      "eClick", "eClickVol", "eClickFreq", "eCutoff", "eReso", "eFilter", "eFilterDrive", "eDist", "eCrush" };
    return ids[k];
}
inline float knobDefault (int k)
{
    static const float d[NKNOB] = { 0, 1, 0, 0, 0.5f, 0.5f, 0.75f, 0.5f, 0, 1, 0.2f, 1, 0, 0, 0, 0.5f, 0.4f, 0.4f, 0.5f, 0.3f, 0.4f,
                                    0, 0.5f, 0, 0.2f, 0, 0.2f, 0, 0, 0.75f, 0, 0.5f, 0.5f, 1, 0, 0, 0, 0, 0 };
    return d[k];
}
enum FilterMode { F_OFF, F_LP, F_HP, F_BP };

struct Pad
{
    SampleRef smp;
    int note = -1;
    float k[NKNOB];
    bool reverse = false, gate = false;
    int filter = F_OFF, choke = 0;
    int machine = M_SAMPLE;        /* SAMPLE plays the file; the others are synthesized */
    MachineKnobs mk() const { return { k[MPITCH], k[MDECAY], k[MCOLOR], k[MSHAPE], k[MSWEEP], k[MCONTOUR] }; }
    double loopBpm = 0;            /* > 0: FIT - played faster or slower to the song's tempo */
    Pad() { for (int i = 0; i < NKNOB; ++i) k[i] = knobDefault (i); }
};

/* the mappings, shared with the panel's read-outs */
inline int   semis (float v)       { return (int) std::lround ((v - 0.5f) * 48.0f); }                /* -24..24 */
inline float cents (float v)       { return (v - 0.5f) * 200.0f; }                                    /* -100..100 */
inline float gainDb (float v)      { return -36.0f + v * 48.0f; }                                     /* 0.75 = 0 dB */
inline float attackMs (float v)    { return v * v * 1000.0f; }
inline bool  decayOff (float v)    { return v >= 0.995f; }
inline float decayS (float v)      { return 0.02f + v * v * 4.0f; }                                   /* to -60 dB */
inline float releaseMs (float v)   { return 5.0f + v * v * 2000.0f; }
inline float cutoffHz (float v)    { return 20.0f * std::pow (1000.0f, v); }
inline float fadeInMs (float v)    { return v * v * 500.0f; }
inline float fadeOutMs (float v)   { return v * v * 2000.0f; }

/* ERROR KIT: a lane's knobs as the LXR engine's 0..127 values (-1: not used by this machine). The six main knobs
 * (PITCH, DECAY, COLOR, SHAPE, SWEEP, CONTOUR) are the voice's most played parameters, so the rack's bars and the
 * step locks reach them; the E... knobs hold the rest. */
inline void errorParams (const Pad& p, int out[LP_NPARAM])
{
    auto q = [&p] (int k) { return (int) std::lround (juce::jlimit (0.0f, 1.0f, p.k[k]) * 127.0f); };
    for (int i = 0; i < LP_NPARAM; ++i) out[i] = -1;
    out[LP_COARSE] = q (MPITCH);
    out[LP_FINE] = juce::jlimit (0, 127, 64 + (int) std::lround (cents (p.k[FINE]) * 0.63f));
    out[LP_DECAY] = q (MDECAY);
    out[LP_WAVE] = q (EWAVE);      out[LP_PWM] = q (EPWM);
    out[LP_ATTACK] = q (EATTACK);  out[LP_SLOPE] = q (ESLOPE);
    out[LP_CLKWAVE] = q (ECLICK);  out[LP_CLKVOL] = q (ECLICKVOL);  out[LP_CLKFREQ] = q (ECLICKFREQ);
    out[LP_FILTF] = q (EFILTF);    out[LP_FILTR] = q (EFILTR);      out[LP_FILTTYPE] = q (EFILTTYPE);  out[LP_FILTDRV] = q (EFILTDRV);
    out[LP_DIST] = q (EDIST);      out[LP_DECIM] = q (ECRUSH);
    switch (p.machine)
    {
        case M_EDRUM:
            out[LP_FMAMT] = q (MCOLOR);  out[LP_FMFREQ] = q (MSHAPE);  out[LP_MODAMT] = q (MSWEEP);  out[LP_MODDECAY] = q (MCONTOUR);
            out[LP_MODSLOPE] = q (EMODSLOPE);  out[LP_FMWAVE] = q (EFMWAVE);  out[LP_FMMODE] = q (EFMMODE);
            break;
        case M_ESNARE:
            out[LP_NOISEF] = q (MCOLOR);  out[LP_MIX] = q (MSHAPE);  out[LP_MODAMT] = q (MSWEEP);  out[LP_MODDECAY] = q (MCONTOUR);
            out[LP_MODSLOPE] = q (EMODSLOPE);  out[LP_REPEAT] = q (EREPEAT);
            break;
        default:   /* CYMBAL, HIHAT */
            out[LP_FMFREQ] = q (MCOLOR);  out[LP_FMAMT] = q (MSHAPE);  out[LP_FM2FREQ] = q (MSWEEP);  out[LP_FM2AMT] = q (MCONTOUR);
            out[LP_FMWAVE] = q (EFMWAVE);  out[LP_FM2WAVE] = q (EFM2WAVE);
            if (p.machine == M_ECYMBAL) out[LP_REPEAT] = q (EREPEAT);
            break;
    }
}
inline int errorType (int machine) { return machine == M_EDRUM ? LXR_DRUM : machine == M_ESNARE ? LXR_SNARE : machine == M_ECYMBAL ? LXR_CYMBAL : LXR_HAT; }
inline constexpr float errorMakeup = 1.0f;   /* full scale of the LXR = 0 dBFS, as its line out */

class Engine
{
public:
    static constexpr int maxPads = 64, maxVoices = 48;
    std::array<Pad, maxPads> pads;
    int numPads = 0;

    void prepare (double sampleRate) { sr = sampleRate; for (auto& v : voices) v.active = false; }
    int padForNote (int note) const { for (int i = 0; i < numPads; ++i) if (pads[(size_t) i].note == note) return i; return -1; }

    void noteOn (int pad, float velocity, float tuneSemis = 0.0f, float panShift = 0.0f)
    {
        if (! juce::isPositiveAndBelow (pad, numPads)) return;
        const auto& p = pads[(size_t) pad];
        const bool synth = p.machine != M_SAMPLE;
        if (! synth && (p.smp == nullptr || p.smp->buf.getNumSamples() < 2)) return;
        if (isError (p.machine))
        {
            /* ERROR KIT voices are mono per lane, like the hardware: a new hit restarts the one that rings */
            if (p.choke > 0)
                for (auto& x : voices) if (x.active && x.choke == p.choke && x.pad != pad) x.choking = true;
            Voice* ev = nullptr;
            for (auto& x : voices) if (x.active && x.err && x.pad == pad && x.errType == errorType (p.machine) && ! x.choking) { ev = &x; break; }
            if (ev == nullptr)
            {
                for (auto& x : voices) if (! x.active) { ev = &x; break; }
                if (ev == nullptr) { ev = &voices[0]; for (auto& x : voices) if (x.age > ev->age) ev = &x; }
                ev->errType = errorType (p.machine);
                lxr_init (ev->lxr(), ev->errType);
                for (auto& h : ev->hist) h = 0;
                ev->frac = 1.0; ev->bi = LXR_BLOCK; ev->lxrDead = false;
            }
            int prm[LP_NPARAM];
            errorParams (p, prm);
            for (int i = 0; i < LP_NPARAM; ++i) if (prm[i] >= 0) lxr_set (ev->lxr(), i, prm[i]);
            const int noteNr = juce::jlimit (0, 127, 60 + semis (p.k[TUNE]) + (int) std::lround (tuneSemis));
            lxr_trigger (ev->lxr(), juce::jlimit (1, 127, (int) std::lround (velocity * 127.0f)), noteNr);
            ev->lxrDead = false;
            ev->synth = true; ev->err = true;
            ev->pad = pad; ev->choke = p.choke; ev->vel = juce::jlimit (0.0f, 1.0f, velocity);
            ev->tuneOff = tuneSemis; ev->panOff = panShift; ev->smp = nullptr;
            ev->env = 1; ev->stage = 1; ev->elapsed = 0; ev->age = 0; ev->choking = false; ev->released = false;
            ev->active = true;
            return;
        }
        if (p.choke > 0)    /* the same group: the others fade out fast (open hat cut by the closed one) */
            for (auto& v : voices) if (v.active && v.choke == p.choke) v.choking = true;
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; }   /* the oldest goes */
        v->synth = synth; v->err = false;
        if (synth)
        {
            v->mv.start (p.machine, p.mk(), sr);
            v->mv.tuneMul = std::pow (2.0f, (semis (p.k[TUNE]) + cents (p.k[FINE]) / 100.0f + tuneSemis) / 12.0f);
            v->pad = pad; v->choke = p.choke; v->vel = juce::jlimit (0.0f, 1.0f, velocity);
            v->tuneOff = tuneSemis; v->panOff = panShift; v->smp = nullptr;
            v->env = 1; v->stage = 1; v->elapsed = 0; v->age = 0; v->choking = false; v->released = false;
            v->ic1[0] = v->ic1[1] = v->ic2[0] = v->ic2[1] = 0;
            v->active = true;
            return;
        }
        const int len = p.smp->buf.getNumSamples();
        v->s0 = juce::jlimit (0.0, (double) len - 1, (double) std::min (p.k[START], p.k[END]) * len);
        v->s1 = juce::jlimit (v->s0 + 1, (double) len, (double) std::max (p.k[START], p.k[END]) * len);
        v->pos = p.reverse ? v->s1 - 1 : v->s0;
        v->dir = p.reverse ? -1 : 1;
        v->smp = p.smp;
        v->pad = pad;
        v->choke = p.choke;
        v->vel = juce::jlimit (0.0f, 1.0f, velocity);
        v->tuneOff = tuneSemis; v->panOff = panShift;   /* PAN / PITCH of the step that played it */
        v->env = 0; v->stage = 0; v->elapsed = 0; v->age = 0; v->choking = false; v->released = false;
        v->ic1[0] = v->ic1[1] = v->ic2[0] = v->ic2[1] = 0;
        v->active = true;
    }
    void noteOff (int pad) { for (auto& v : voices) if (v.active && v.pad == pad && pads[(size_t) pad].gate) v.released = true; }
    void allOff() { for (auto& v : voices) v.choking = v.active; }
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active; return n; }

    /* adds into L, R; songBpm for FIT */
    void render (float* L, float* R, int n, double songBpm)
    {
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const auto& p = pads[(size_t) v.pad];
            if (v.synth && v.err) { renderError (v, p, L, R, n); ++v.age; continue; }
            if (v.synth) { renderMachine (v, p, L, R, n); ++v.age; continue; }
            const auto& b = v.smp->buf;
            const float* c0 = b.getReadPointer (0);
            const float* c1 = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
            double speed = v.smp->rate / sr * std::pow (2.0, (semis (p.k[TUNE]) + cents (p.k[FINE]) / 100.0 + v.tuneOff) / 12.0);
            if (p.loopBpm > 1 && songBpm > 1) speed *= songBpm / p.loopBpm;
            const float g = juce::Decibels::decibelsToGain (gainDb (p.k[GAIN]), -80.0f) * v.vel * v.vel;
            const float pan = juce::jlimit (0.0f, 1.0f, p.k[PAN] + v.panOff) * juce::MathConstants<float>::halfPi;
            const float gl = g * std::cos (pan) * 1.41421356f, gr = g * std::sin (pan) * 1.41421356f;
            const float atk = std::max (1.0f, attackMs (p.k[ATTACK]) * 0.001f * (float) sr);
            const float dec = decayOff (p.k[DECAY]) ? 1.0f : std::exp (-6.9f / (decayS (p.k[DECAY]) * (float) sr));
            const float rel = std::exp (-6.9f / (releaseMs (p.k[RELEASE]) * 0.001f * (float) sr));
            const float chk = std::exp (-6.9f / (0.006f * (float) sr));
            const float fin = fadeInMs (p.k[FADEIN]) * 0.001f * (float) sr;
            const float fout = fadeOutMs (p.k[FADEOUT]) * 0.001f * (float) sr;
            /* the filter: a TPT state variable */
            const bool filt = p.filter != F_OFF;
            const float fc = std::min (cutoffHz (p.k[CUTOFF]), (float) sr * 0.45f);
            const float gg = std::tan (juce::MathConstants<float>::pi * fc / (float) sr), kk = 2.0f - 1.9f * p.k[RESO];
            const float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1, a3 = gg * a2;
            const float drive = 1.0f + 9.0f * p.k[DRIVE], dnorm = 1.0f / std::tanh (drive);
            for (int i = 0; i < n; ++i)
            {
                if (v.pos < v.s0 || v.pos >= v.s1 - 1) { v.active = false; break; }
                const int ip = (int) v.pos;
                const float fr = (float) (v.pos - ip);
                float x[2] = { c0[ip] + (c0[ip + 1] - c0[ip]) * fr, c1[ip] + (c1[ip + 1] - c1[ip]) * fr };
                /* the envelope */
                if (v.choking) { v.env *= chk; }
                else if (v.released) { v.env *= rel; }
                else if (v.stage == 0) { v.env += 1.0f / atk; if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; } }
                else v.env *= dec;
                if ((v.choking || v.released || v.stage == 1) && v.env < 0.0001f) { v.active = false; break; }
                float a = v.env;
                if (fin > 0 && (float) v.elapsed < fin) a *= (float) v.elapsed / fin;
                if (fout > 0)
                {
                    const float left = (float) ((v.dir > 0 ? v.s1 - v.pos : v.pos - v.s0) / speed);
                    if (left < fout) a *= left / fout;
                }
                for (int c = 0; c < 2; ++c)
                {
                    float y = x[c];
                    if (p.k[DRIVE] > 0.001f) y = std::tanh (y * drive) * dnorm;
                    if (filt)
                    {
                        const float v3 = y - v.ic2[c], v1 = a1 * v.ic1[c] + a2 * v3, v2 = v.ic2[c] + a2 * v.ic1[c] + a3 * v3;
                        v.ic1[c] = 2 * v1 - v.ic1[c]; v.ic2[c] = 2 * v2 - v.ic2[c];
                        y = p.filter == F_LP ? v2 : p.filter == F_BP ? v1 : y - kk * v1 - v2;
                    }
                    x[c] = y * a;
                }
                L[i] += x[0] * gl;
                R[i] += x[1] * gr;
                v.pos += speed * v.dir;
                ++v.elapsed;
            }
            ++v.age;
        }
    }

private:
    struct Voice
    {
        Voice() : lxrMem ((size_t) lxr_voiceSize() + 16) {}
        LxrVoice* lxr() { return reinterpret_cast<LxrVoice*> (lxrMem.data()); }
        std::vector<double> lxrMem;              /* an ERROR KIT voice (allocated up front, never on the audio thread) */
        int errType = 0, bi = LXR_BLOCK;
        bool err = false, lxrDead = false;
        float blk[LXR_BLOCK] {}, hist[4] {};
        double frac = 1.0;
        bool active = false, choking = false, released = false, synth = false;
        MachineVoice mv;
        float tuneOff = 0.0f, panOff = 0.0f;
        SampleRef smp;
        int pad = 0, choke = 0, dir = 1, stage = 0;
        double pos = 0, s0 = 0, s1 = 0;
        float vel = 1, env = 0, ic1[2] {}, ic2[2] {};
        long long elapsed = 0, age = 0;
    };
    std::array<Voice, maxVoices> voices;
    double sr = 48000.0;

    /* an ERROR KIT voice: the LXR engine at 44.1 kHz in blocks of 64, resampled (4-point Hermite) to the host rate,
     * then the lane's GAIN and PAN; it has its own filter and drive */
    void renderError (Voice& v, const Pad& p, float* L, float* R, int n)
    {
        if (! isError (p.machine) || errorType (p.machine) != v.errType) { v.active = false; return; }   /* the lane was switched */
        int prm[LP_NPARAM];
        errorParams (p, prm);
        for (int i = 0; i < LP_NPARAM; ++i) if (prm[i] >= 0) lxr_set (v.lxr(), i, prm[i]);
        const float g = juce::Decibels::decibelsToGain (gainDb (p.k[GAIN]), -80.0f) * errorMakeup;
        const float pan = juce::jlimit (0.0f, 1.0f, p.k[PAN] + v.panOff) * juce::MathConstants<float>::halfPi;
        const float gl = g * std::cos (pan) * 1.41421356f, gr = g * std::sin (pan) * 1.41421356f;
        const float chk = std::exp (-6.9f / (0.006f * (float) sr));
        const double step = (double) LXR_RATE / sr;
        for (int i = 0; i < n; ++i)
        {
            while (v.frac >= 1.0)
            {
                if (v.bi >= LXR_BLOCK)
                {
                    if (v.lxrDead) std::fill (std::begin (v.blk), std::end (v.blk), 0.0f);
                    else if (! lxr_render (v.lxr(), v.blk)) v.lxrDead = true;
                    v.bi = 0;
                }
                v.hist[0] = v.hist[1]; v.hist[1] = v.hist[2]; v.hist[2] = v.hist[3]; v.hist[3] = v.blk[v.bi++];
                v.frac -= 1.0;
            }
            const float f = (float) v.frac, h0 = v.hist[0], h1 = v.hist[1], h2 = v.hist[2], h3 = v.hist[3];
            const float c1 = 0.5f * (h2 - h0), c2 = h0 - 2.5f * h1 + 2.0f * h2 - 0.5f * h3, c3 = 0.5f * (h3 - h0) + 1.5f * (h1 - h2);
            float y = ((c3 * f + c2) * f + c1) * f + h1;
            v.frac += step;
            if (v.choking) v.env *= chk;
            if (v.env < 0.0001f || (v.lxrDead && h0 == 0 && h1 == 0 && h2 == 0 && h3 == 0)) { v.active = false; break; }
            y *= v.env;
            L[i] += y * gl;
            R[i] += y * gr;
            ++v.elapsed;
        }
    }

    /* a machine voice: its sound, then the lane's GAIN, PAN, DRIVE and FILTER like a sample */
    void renderMachine (Voice& v, const Pad& p, float* L, float* R, int n)
    {
        const auto kn = p.mk();
        const float g = juce::Decibels::decibelsToGain (gainDb (p.k[GAIN]), -80.0f) * v.vel * v.vel;
        const float pan = juce::jlimit (0.0f, 1.0f, p.k[PAN] + v.panOff) * juce::MathConstants<float>::halfPi;
        const float gl = g * std::cos (pan) * 1.41421356f, gr = g * std::sin (pan) * 1.41421356f;
        const float chk = std::exp (-6.9f / (0.006f * (float) sr));
        const float rel = std::exp (-6.9f / (releaseMs (p.k[RELEASE]) * 0.001f * (float) sr));
        const bool filt = p.filter != F_OFF;
        const float fc = std::min (cutoffHz (p.k[CUTOFF]), (float) sr * 0.45f);
        const float gg = std::tan (juce::MathConstants<float>::pi * fc / (float) sr), kk = 2.0f - 1.9f * p.k[RESO];
        const float a1 = 1.0f / (1.0f + gg * (gg + kk)), a2 = gg * a1, a3 = gg * a2;
        const float drive = 1.0f + 9.0f * p.k[DRIVE], dnorm = 1.0f / std::tanh (drive);
        for (int i = 0; i < n; ++i)
        {
            float y = 0;
            const bool alive = v.mv.next (kn, y);
            if (v.choking) v.env *= chk;
            else if (v.released) v.env *= rel;
            if (! alive || v.env < 0.0001f) { v.active = false; break; }
            if (p.k[DRIVE] > 0.001f) y = std::tanh (y * drive) * dnorm;
            if (filt)
            {
                const float v3 = y - v.ic2[0], v1 = a1 * v.ic1[0] + a2 * v3, v2 = v.ic2[0] + a2 * v.ic1[0] + a3 * v3;
                v.ic1[0] = 2 * v1 - v.ic1[0]; v.ic2[0] = 2 * v2 - v.ic2[0];
                y = p.filter == F_LP ? v2 : p.filter == F_BP ? v1 : y - kk * v1 - v2;
            }
            y *= v.env;
            L[i] += y * gl;
            R[i] += y * gr;
            ++v.elapsed;
        }
    }
};

/* ---------------------------------------------------------------------------------- the slicer's ears --- */
/* where the hits are: a jump in the energy of the bright part (the transient), sensitivity 0..1; frame 0 always */
inline std::vector<int> onsets (const float* x, int n, double sr, float sensitivity)
{
    std::vector<int> out { 0 };
    const int hop = std::max (64, (int) (sr * 0.005));
    const int frames = n / hop;
    if (frames < 4) return out;
    std::vector<float> e ((size_t) frames, 0.0f);
    float prev = 0, emax = 1e-12f;
    for (int f = 0; f < frames; ++f)
    {
        float acc = 0;
        for (int i = f * hop; i < (f + 1) * hop; ++i) { const float d = x[i] - prev; prev = x[i]; acc += d * d + 0.25f * x[i] * x[i]; }
        e[(size_t) f] = acc;
        emax = std::max (emax, acc);
    }
    const float jump = 1.5f + (1.0f - sensitivity) * 5.0f;              /* how much louder than just before (log) */
    const float floor = emax * std::pow (10.0f, -(1.5f + 3.5f * sensitivity));
    const int gap = std::max (1, (int) (0.06 * sr / hop));
    int last = -gap;
    for (int f = 3; f < frames; ++f)
    {
        const float before = (e[(size_t) f - 1] + e[(size_t) f - 2] + e[(size_t) f - 3]) / 3.0f + 1e-12f;
        if (e[(size_t) f] > floor && std::log (e[(size_t) f] / before) > jump && f - last >= gap)
        {
            const int at = std::max (0, f * hop - hop / 2);
            if (at > out.back() + hop) out.push_back (at);
            last = f;
        }
    }
    return out;
}

/* the loop's tempo from its length: a whole number of bars (1, 2, 4, 8, 16) at a likely tempo */
inline double guessBpm (double seconds, int* barsOut = nullptr)
{
    double best = 120, bestD = 1e9;
    int bestBars = 1;
    for (int bars : { 1, 2, 4, 8, 16 })
    {
        const double bpm = bars * 4 * 60.0 / std::max (0.1, seconds);
        const double d = bpm < 80 ? (80 - bpm) * 3 : bpm > 180 ? (bpm - 180) * 3 : std::abs (bpm - 125);
        if (d < bestD) { bestD = d; best = bpm; bestBars = bars; }
    }
    if (barsOut != nullptr) *barsOut = bestBars;
    return best;
}
} // namespace kit
