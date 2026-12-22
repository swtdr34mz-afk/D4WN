/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The channel strip's EQ: low shelf, two bells, high shelf. Built on state-variable filters (trapezoidal, after
 * A. Simper) whose settings glide sample by sample, so dragging a node on the curve never clicks or crackles
 * (the engine's 4-band EQ swaps its filter coefficients once per block, which does).
 * With the console sound on (every new song) it curves like a classic British 80s console EQ: the bells get narrower
 * the more they boost or cut (gentle and wide for small moves, focused for big ones), the shelves dip a little
 * before they lift (and the other way round). */
#pragma once
#include "Common.h"
#include "StripEqMath.h"
#include "ChannelListen.h"

class StripEqPlugin : public te::Plugin
{
public:
    static constexpr float minFreq = 20.0f, maxFreq = 20000.0f, minGain = -20.0f, maxGain = 20.0f, minQ = 0.1f, maxQ = 4.0f;
    using Type = StripEqMath::Type;
    using Coef = StripEqMath::Coef;

    explicit StripEqPlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        auto* um = getUndoManager();
        static const char* ids[4][3] = { { "loFreq", "loGain", "loQ" }, { "midFreq1", "midGain1", "midQ1" },
                                         { "midFreq2", "midGain2", "midQ2" }, { "hiFreq", "hiGain", "hiQ" } };
        static const char* names[4] = { "Low", "Mid 1", "Mid 2", "High" };
        const float defF[4] = { 80.0f, 400.0f, 2500.0f, 9000.0f };
        for (int b = 0; b < 4; ++b)
        {
            values[b][0].referTo (state, ids[b][0], um, defF[b]);
            writeDefault (values[b][0]);
            values[b][1].referTo (state, ids[b][1], um, 0.0f);
            writeDefault (values[b][1]);
            values[b][2].referTo (state, ids[b][2], um, 0.7f);
            writeDefault (values[b][2]);
            auto f = addParam (ids[b][0], String (names[b]) + " freq", { minFreq, maxFreq },
                               [] (float v) { return String (roundToInt (v)) + " Hz"; }, [] (const String& s) { return s.getFloatValue(); });
            auto g = addParam (ids[b][1], String (names[b]) + " gain", { minGain, maxGain },
                               [] (float v) { return String (v, 1) + " dB"; }, [] (const String& s) { return s.getFloatValue(); });
            auto q = addParam (ids[b][2], String (names[b]) + " Q", { minQ, maxQ },
                               [] (float v) { return String (v, 2); }, [] (const String& s) { return s.getFloatValue(); });
            f->attachToCurrentValue (values[b][0]);
            g->attachToCurrentValue (values[b][1]);
            q->attachToCurrentValue (values[b][2]);
            band[b] = { f, g, q };
        }
        hpValue.referTo (state, "hpFreq", um, 20.0f);
        writeDefault (hpValue);
        hpFreq = addParam ("hpFreq", "High-pass", { 20.0f, 500.0f },
                           [] (float v) { return v < 20.5f ? String ("off") : String (roundToInt (v)) + " Hz"; }, [] (const String& s) { return s.getFloatValue(); });
        hpFreq->attachToCurrentValue (hpValue);
        loFreq = band[0].f; loGain = band[0].g; loQ = band[0].q;
        midFreq1 = band[1].f; midGain1 = band[1].g; midQ1 = band[1].q;
        midFreq2 = band[2].f; midGain2 = band[2].g; midQ2 = band[2].q;
        hiFreq = band[3].f; hiGain = band[3].g; hiQ = band[3].q;
    }
    ~StripEqPlugin() override
    {
        notifyListenersOfDeletion();
        for (auto& b : band) { b.f->detachFromCurrentValue(); b.g->detachFromCurrentValue(); b.q->detachFromCurrentValue(); }
        hpFreq->detachFromCurrentValue();
    }

    static const char* getPluginName() { return "D4WN EQ"; }
    static inline const char* xmlTypeName = "d4wnEq";
    String getName() const override { return "D4WN EQ"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "EQ"; }
    String getSelectableDescription() override { return "D4WN channel EQ"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    bool takesAudioInput() override { return true; }
    bool producesAudioWhenNoAudioInput() override { return false; }

    void initialise (const te::PluginInitialisationInfo& info) override { sr = info.sampleRate; reset(); first = true; }
    void deinitialise() override {}
    void reset() override { for (auto& b : st) for (auto& c : b) c = {}; for (auto& h : hp) h = {}; }

    void restorePluginStateFromValueTree (const ValueTree& v) override
    {
        te::copyValueTree (state, v, nullptr);
        for (auto* p : getAutomatableParameters()) p->updateFromAttachedValue();
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        const int nch = jmin (2, fc.destBuffer->getNumChannels()), n = fc.bufferNumSamples;
        if (listen.active.load (std::memory_order_acquire))       /* ASSIST hears the channel as it is before the EQ */
        {
            listen.push (fc.destBuffer->getReadPointer (0, fc.bufferStartSample),
                         fc.destBuffer->getReadPointer (jmax (0, nch - 1), fc.bufferStartSample), n, sr);
        }
        if (listen.passThrough.load (std::memory_order_relaxed)) return;   /* the EQ was off: it stays out while listening */
        float target[4][3];
        bool flat = true;
        for (int b = 0; b < 4; ++b)
        {
            target[b][0] = jlimit (minFreq, maxFreq, band[b].f->getCurrentValue());
            target[b][1] = jlimit (minGain, maxGain, band[b].g->getCurrentValue());
            target[b][2] = jlimit (minQ, maxQ, band[b].q->getCurrentValue());
            flat = flat && std::abs (target[b][1]) < 0.01f && std::abs (cur[b][1]) < 0.01f;
        }
        const float hpTarget = jlimit (20.0f, 500.0f, hpFreq->getCurrentValue());
        if (first) { std::memcpy (cur, target, sizeof cur); hpCur = hpTarget; first = false; }
        const bool hpOn = hpTarget > 20.5f || hpCur > 20.5f;
        if (flat && ! hpOn) { std::memcpy (cur, target, sizeof cur); hpCur = hpTarget; for (auto& h : hp) h = {}; return; }   /* nothing to do: bit-exact */

        /* the settings glide (about 20 ms); the filters are recomputed every 16 samples, which an SVF takes
           without a click */
        const float glide = 1.0f - std::exp (-16.0f / (0.02f * (float) sr));
        for (int start = 0; start < n; start += 16)
        {
            const int len = jmin (16, n - start);
            Coef c[4];
            for (int b = 0; b < 4; ++b)
            {
                cur[b][0] *= std::pow (target[b][0] / cur[b][0], glide);     /* frequency glides on a log scale */
                cur[b][1] += (target[b][1] - cur[b][1]) * glide;
                cur[b][2] += (target[b][2] - cur[b][2]) * glide;
                c[b] = coef (typeOf (b), cur[b][0], cur[b][1], cur[b][2], sr, isConsole());
            }
            hpCur *= std::pow (hpTarget / hpCur, glide);
            /* HIGH-PASS, 18 dB/oct like the console's: a 1st-order stage and a 2nd-order one (Q 1 = Butterworth 3rd order) */
            const float hw = (float) std::tan (MathConstants<double>::pi * hpCur / sr);
            const float g1 = hw / (1.0f + hw), a1 = 1.0f / (1.0f + hw * (hw + 1.0f)), a2 = hw * a1, a3 = hw * a2;
            for (int ch = 0; ch < nch; ++ch)
            {
                float* d = fc.destBuffer->getWritePointer (ch, fc.bufferStartSample + start);
                if (hpOn)
                {
                    auto& h = hp[ch];
                    for (int i = 0; i < len; ++i)
                    {
                        const float v = g1 * (d[i] - h.z);          /* one-pole high-pass (TPT) */
                        const float lp = v + h.z; h.z = lp + v;
                        const float x = d[i] - lp;
                        const float v3 = x - h.ic2, v1 = a1 * h.ic1 + a2 * v3, v2 = h.ic2 + a2 * h.ic1 + a3 * v3;
                        h.ic1 = 2.0f * v1 - h.ic1; h.ic2 = 2.0f * v2 - h.ic2;
                        d[i] = x - v1 - v2;                          /* SVF high-pass, k = 1 */
                    }
                    if (! std::isfinite (h.ic1) || ! std::isfinite (h.z)) h = {};
                }
                for (int b = 0; b < 4; ++b)
                {
                    if (std::abs (cur[b][1]) < 0.005f) continue;
                    auto& s = st[b][ch];
                    const auto& k = c[b];
                    for (int i = 0; i < len; ++i)
                    {
                        const float v0 = d[i];
                        const float v3 = v0 - s.ic2;
                        const float v1 = k.a1 * s.ic1 + k.a2 * v3;
                        const float v2 = s.ic2 + k.a2 * s.ic1 + k.a3 * v3;
                        s.ic1 = 2.0f * v1 - s.ic1;
                        s.ic2 = 2.0f * v2 - s.ic2;
                        d[i] = k.m0 * v0 + k.m1 * v1 + k.m2 * v2;
                    }
                    if (! std::isfinite (s.ic1) || ! std::isfinite (s.ic2)) s = {};
                }
            }
        }
    }

    /* the curve for the mixer: exactly the filters' response */
    float getDBGainAtFrequency (float f) const
    {
        double re = 1.0, im = 0.0;   /* product of the bands' complex gains */
        for (int b = 0; b < 4; ++b)
        {
            const float gain = jlimit (minGain, maxGain, band[b].g->getCurrentValue());
            if (std::abs (gain) < 0.005f) continue;
            const auto k = coef (typeOf (b), jlimit (minFreq, maxFreq, band[b].f->getCurrentValue()), gain,
                                 jlimit (minQ, maxQ, band[b].q->getCurrentValue()), 48000.0, isConsole());
            const double w = std::tan (MathConstants<double>::pi * jmin ((double) f, 23900.0) / 48000.0) / k.g;
            /* s = jw: LP = 1/(s^2+ks+1), BP = s/(...) */
            const double dr = 1.0 - w * w, di = k.k * w, den = dr * dr + di * di;
            const double lpr = dr / den, lpi = -di / den;
            const double bpr = (w * di) / den, bpi = (w * dr) / den;
            const double hr = k.m0 + k.m1 * bpr + k.m2 * lpr, hi = k.m1 * bpi + k.m2 * lpi;
            const double nr = re * hr - im * hi, ni = re * hi + im * hr;
            re = nr; im = ni;
        }
        double mag = re * re + im * im;
        const float hf = jlimit (20.0f, 500.0f, hpFreq->getCurrentValue());
        if (hf > 20.5f)
        {
            const double w = f / hf, w2 = w * w;
            mag *= (w2 / (1.0 + w2)) * (w2 * w2 / ((1.0 - w2) * (1.0 - w2) + w2));
        }
        return (float) (10.0 * std::log10 (jmax (1.0e-12, mag)));
    }

    static inline const Identifier consoleID { "console" };
    bool isConsole() const { return (bool) state.getProperty (consoleID, false); }

    ChannelListen listen;
    te::AutomatableParameter::Ptr hpFreq;
    te::AutomatableParameter::Ptr loFreq, loGain, loQ, midFreq1, midGain1, midQ1, midFreq2, midGain2, midQ2, hiFreq, hiGain, hiQ;

private:
    struct Band { te::AutomatableParameter::Ptr f, g, q; };
    struct State { float ic1 = 0, ic2 = 0; };
    Band band[4];
    CachedValue<float> values[4][3];
    CachedValue<float> hpValue;
    struct Hp { float z = 0, ic1 = 0, ic2 = 0; } hp[2];
    float hpCur = 20.0f;
    float cur[4][3] {};
    State st[4][2];
    double sr = 44100.0;
    bool first = true;

    static Type typeOf (int b) { return StripEqMath::typeOf (b); }
    static Coef coef (Type t, float freq, float db, float q, double sampleRate, bool console) { return StripEqMath::coef (t, freq, db, q, sampleRate, console); }
};
