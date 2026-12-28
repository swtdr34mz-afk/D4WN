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
#include "GainMeter.h"
#include "NoteFollow.h"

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
        /* FOLLOW: the two middle bands can go along with the note that is played (0: off, 1: the note, 2..6: its harmonics) */
        static const char* fids[2] = { "follow1", "follow2" };
        for (int i = 0; i < 2; ++i)
        {
            followValue[i].referTo (state, fids[i], um, 0.0f);
            writeDefault (followValue[i]);
            follow[i] = addParam (fids[i], String (names[i + 1]) + " follow", { 0.0f, 6.0f },
                                  [] (float v) { return followName (roundToInt (v)); }, [] (const String& t) { return t.getFloatValue(); });
            follow[i]->attachToCurrentValue (followValue[i]);
        }
        /* a copy, or a song saved while AUTO GAIN was listening: this EQ is off in truth */
        if (state.hasProperty (lentID)) { state.removeProperty (lentID, nullptr); state.setProperty (te::IDs::enabled, false, nullptr); }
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
        for (auto& f : follow) f->detachFromCurrentValue();
    }
    static String followName (int h) { static const char* n[] = { "off", "the note", "2nd harmonic", "3rd harmonic", "4th harmonic", "5th harmonic", "6th harmonic" }; return n[jlimit (0, 6, h)]; }
    /* band 1 or 2 (the middle ones): 0 off, 1 the note, 2..6 its harmonics */
    int followOf (int b) const { return b == 1 || b == 2 ? jlimit (0, 6, roundToInt (follow[b - 1]->getCurrentValue())) : 0; }
    bool follows() const { return followOf (1) > 0 || followOf (2) > 0; }
    void pretend (int b, float freq, float part) { liveFreq[b] = freq; livePart[b] = part; }   /* for pictures: as if this were playing */
    void setFollow (int b, int h)
    {
        if (b != 1 && b != 2) return;
        if (h > 0)
        {
            if (std::abs (band[b].g->getCurrentValue()) < 0.05f)     /* a flat band would follow unheard: a small lift, narrow enough to be one note */
            {
                band[b].g->setParameter (3.0f, juce::sendNotification); band[b].q->setParameter (2.4f, juce::sendNotification);
                state.setProperty (liftID (b), true, getUndoManager());
            }
            if (! isEnabled()) setEnabled (true);
        }
        else if ((bool) state.getProperty (liftID (b), false))       /* off again and never touched: flat, as it was found */
        {
            state.removeProperty (liftID (b), getUndoManager());
            if (std::abs (band[b].g->getCurrentValue() - 3.0f) < 0.05f) { band[b].g->setParameter (0.0f, juce::sendNotification); band[b].q->setParameter (0.7f, juce::sendNotification); }
        }
        follow[b - 1]->setParameter ((float) jlimit (0, 6, h), juce::sendNotification);
    }
    /* the switch: all off, or back to what followed last (the first time: Mid 1 on the note) */
    void toggleFollow()
    {
        static const Identifier was { "followWas" };
        if (follows()) { state.setProperty (was, followOf (1) * 10 + followOf (2), getUndoManager()); setFollow (1, 0); setFollow (2, 0); return; }
        const int w = jlimit (1, 66, (int) state.getProperty (was, 10));
        setFollow (1, w / 10); setFollow (2, w % 10);
    }
    static Identifier liftID (int b) { return b == 1 ? Identifier ("followLift1") : Identifier ("followLift2"); }
    /* what is heard right now, for the picture: where the band stands, and how much of it is in (0: waiting for a note) */
    float shownFreq (int b) const { const float f = liveFreq[b].load (std::memory_order_relaxed); return followOf (b) > 0 && f > 0 ? f : band[b].f->getCurrentValue(); }
    float shownPart (int b) const { return followOf (b) > 0 ? livePart[b].load (std::memory_order_relaxed) : 1.0f; }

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

    void initialise (const te::PluginInitialisationInfo& info) override { sr = info.sampleRate; ear.prepare (sr); reset(); first = true; }
    void deinitialise() override {}
    void reset() override { for (auto& b : st) for (auto& c : b) c = {}; for (auto& h : hp) h = {}; ear.reset(); }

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
        if (meter.active.load (std::memory_order_acquire))
            meter.push (fc.destBuffer->getReadPointer (0, fc.bufferStartSample), fc.destBuffer->getReadPointer (jmax (0, nch - 1), fc.bufferStartSample), n, sr);
        if (standAside.load (std::memory_order_relaxed)) return;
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
        if (first)
        {
            std::memcpy (cur, target, sizeof cur); hpCur = hpTarget; first = false;
            for (int b = 0; b < 4; ++b) { fol[b] = {}; fol[b].freq = target[b][0]; fol[b].part = followOf (b) > 0 ? 0.0f : 1.0f; }
        }
        const int harm[4] = { 0, followOf (1), followOf (2), 0 };
        const bool listening = harm[1] > 0 || harm[2] > 0;
        if (! listening && wasListening) ear.reset();
        wasListening = listening;
        const bool hpOn = hpTarget > 20.5f || hpCur > 20.5f;
        if (flat && ! hpOn) { std::memcpy (cur, target, sizeof cur); hpCur = hpTarget; for (auto& h : hp) h = {};
                               for (int b = 0; b < 4; ++b) { if (harm[b] == 0) { fol[b].freq = target[b][0]; fol[b].part = 1.0f; } else fol[b].part = 0.0f; livePart[b] = fol[b].part; }
                               return; }   /* nothing to do: bit-exact */

        /* the settings glide (about 20 ms); the filters are recomputed every 16 samples, which an SVF takes
           without a click */
        const bool console = isConsole();
        const float glide = 1.0f - std::exp (-16.0f / (0.02f * (float) sr));
        for (int start = 0; start < n; start += 16)
        {
            const int len = jmin (16, n - start);
            Coef c[4];
            float heard[4];                                                   /* the gain that is really in */
            if (listening)      /* the channel as it is before the EQ */
                ear.push (fc.destBuffer->getReadPointer (0, fc.bufferStartSample + start), fc.destBuffer->getReadPointer (jmax (0, nch - 1), fc.bufferStartSample + start), len);
            for (int b = 0; b < 4; ++b)
            {
                fol[b].step (harm[b], ear, target[b][0], glide, len, sr);     /* frequency glides on a log scale */
                cur[b][0] = fol[b].freq;
                cur[b][1] += (target[b][1] - cur[b][1]) * glide;
                cur[b][2] += (target[b][2] - cur[b][2]) * glide;
                heard[b] = cur[b][1] * fol[b].part;
                c[b] = coef (typeOf (b), cur[b][0], heard[b], cur[b][2], sr, console);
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
                    if (std::abs (heard[b]) < 0.005f) { st[b][ch] = {}; continue; }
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
        for (int b = 1; b < 3; ++b) { liveFreq[b].store (fol[b].freq, std::memory_order_relaxed); livePart[b].store (fol[b].part, std::memory_order_relaxed); }
    }

    /* the curve for the mixer: exactly the filters' response */
    float getDBGainAtFrequency (float f) const
    {
        double re = 1.0, im = 0.0;   /* product of the bands' complex gains */
        for (int b = 0; b < 4; ++b)
        {
            const float gain = jlimit (minGain, maxGain, band[b].g->getCurrentValue()) * shownPart (b);
            if (std::abs (gain) < 0.005f) continue;
            const auto k = coef (typeOf (b), jlimit (minFreq, maxFreq, shownFreq (b)), gain,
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
    /* AUTO GAIN measures the channel here. The engine does not ask an EQ that is off: it is on for the time being and lets everything through untouched */
    gain::Meter meter;
    static inline const Identifier lentID { "d4wnLent" };
    bool isLent() const { return state.hasProperty (lentID); }
    void lendEar()
    {
        meter.start();
        if (isEnabled()) return;
        standAside = true;
        state.setProperty (lentID, true, nullptr);
        state.setProperty (te::IDs::enabled, true, nullptr);
    }
    void takeEarBack()
    {
        meter.stop();
        if (! isLent()) return;
        state.removeProperty (lentID, nullptr);
        state.setProperty (te::IDs::enabled, false, nullptr);
        standAside = false;
    }
    te::AutomatableParameter::Ptr hpFreq, follow[2];
    te::AutomatableParameter::Ptr loFreq, loGain, loQ, midFreq1, midGain1, midQ1, midFreq2, midGain2, midQ2, hiFreq, hiGain, hiQ;

private:
    struct Band { te::AutomatableParameter::Ptr f, g, q; };
    struct State { float ic1 = 0, ic2 = 0; };
    Band band[4];
    CachedValue<float> values[4][3];
    CachedValue<float> hpValue, followValue[2];
    NoteFollow ear;
    FollowBand fol[4];
    bool wasListening = false;
    std::atomic<bool> standAside { false };
    std::atomic<float> liveFreq[4] {}, livePart[4] {};
    struct Hp { float z = 0, ic1 = 0, ic2 = 0; } hp[2];
    float hpCur = 20.0f;
    float cur[4][3] {};
    State st[4][2];
    double sr = 44100.0;
    bool first = true;

    static Type typeOf (int b) { return StripEqMath::typeOf (b); }
    static Coef coef (Type t, float freq, float db, float q, double sampleRate, bool console) { return StripEqMath::coef (t, freq, db, q, sampleRate, console); }
};
