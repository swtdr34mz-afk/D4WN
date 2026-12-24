/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PRE: what happens to a channel before its inserts hear it - gain, a gate and three broad EQ bands. Made when it is
 * first used, so a song that never opens PRE stays bit for bit as it was. */
#pragma once
#include "Common.h"
#include "Gate.h"
#include "StripEqMath.h"

class PrePlugin : public te::Plugin
{
public:
    enum { GAIN, GATE, LOW, MID, HIGH, count };
    static constexpr float gateOff = -80.0f;
    explicit PrePlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        static const char* ids[] = { "gain", "gate", "low", "mid", "high" };
        static const char* names[] = { "Pre gain", "Pre gate", "Pre low", "Pre mid", "Pre high" };
        for (int i = 0; i < count; ++i)
        {
            const bool gate = i == GATE;
            value[i].referTo (state, ids[i], getUndoManager(), gate ? gateOff : 0.0f);
            writeDefault (value[i]);
            const float span = i == GAIN ? 24.0f : 12.0f;
            par[i] = addParam (ids[i], names[i], gate ? juce::NormalisableRange<float> (gateOff, -10.0f) : juce::NormalisableRange<float> (-span, span),
                               [gate] (float v) { return gate && v <= gateOff + 0.5f ? String ("off") : (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }, [] (const String& s) { return s.getFloatValue(); });
            par[i]->attachToCurrentValue (value[i]);
        }
    }
    ~PrePlugin() override { notifyListenersOfDeletion(); for (auto& p : par) p->detachFromCurrentValue(); }
    static const char* getPluginName() { return "D4WN Pre"; }
    static inline const char* xmlTypeName = "d4wnPre";
    String getName() const override { return "PRE"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "PRE"; }
    String getSelectableDescription() override { return "D4WN pre section"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { sr = info.sampleRate; reset(); fresh = true; }
    void deinitialise() override {}
    void reset() override { gate.prepare (sr); for (auto& b : st) for (auto& c : b) c[0] = c[1] = 0; }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); for (auto& p : par) p->updateFromAttachedValue(); }

    bool isSet (int i) const { return i == GATE ? par[i]->getCurrentValue() > gateOff + 0.5f : std::abs (par[i]->getCurrentValue()) > 0.05f; }
    /* a click on the lamp: off, and on again where it was (the first time: something you hear) */
    void toggle (int i)
    {
        const Identifier was ("was" + String (i));
        if (isSet (i)) { state.setProperty (was, par[i]->getCurrentValue(), nullptr); par[i]->setParameter (i == GATE ? gateOff : 0.0f, juce::sendNotification); }
        else par[i]->setParameter ((float) state.getProperty (was, i == GATE ? -45.0f : 3.0f), juce::sendNotification);
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 1) return;
        const int nch = jmin (2, fc.destBuffer->getNumChannels()), n = fc.bufferNumSamples;
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample), fc.destBuffer->getWritePointer (nch - 1, fc.bufferStartSample) };
        float want[4];
        static constexpr int src[4] = { GAIN, LOW, MID, HIGH };
        for (int i = 0; i < 4; ++i) { want[i] = par[src[i]]->getCurrentValue(); if (fresh) now[i] = want[i]; }
        fresh = false;
        if (isSet (GATE)) { if (! gating) gate.prepare (sr); gate.process (ch, nch, n, par[GATE]->getCurrentValue()); }
        gating = isSet (GATE);
        bool any = false; for (int i = 0; i < 4; ++i) any |= std::abs (want[i]) > 0.001f || std::abs (now[i]) > 0.001f;
        if (! any) return;
        const float glide = 1.0f - std::exp (-16.0f / (0.02f * (float) sr));
        static constexpr float freq[3] = { 120.0f, 1000.0f, 6500.0f };
        float g0 = Decibels::decibelsToGain (now[0]);
        for (int at = 0; at < n; at += 16)
        {
            const int len = jmin (16, n - at);
            for (int i = 0; i < 4; ++i) { now[i] += (want[i] - now[i]) * glide; if (std::abs (now[i] - want[i]) < 0.0005f) now[i] = want[i]; }
            const float g1 = Decibels::decibelsToGain (now[0]), step = (g1 - g0) / (float) len;
            StripEqMath::Coef k[3];
            for (int b = 0; b < 3; ++b) k[b] = StripEqMath::coef (b == 0 ? StripEqMath::lowShelf : b == 1 ? StripEqMath::bell : StripEqMath::highShelf, freq[b], now[b + 1], b == 1 ? 0.6f : 0.7f, sr);
            for (int c = 0; c < nch; ++c)
            {
                float* d = ch[c] + at;
                float g = g0;
                for (int i = 0; i < len; ++i) { g += step; d[i] *= g; }
                for (int b = 0; b < 3; ++b)
                {
                    auto& s = st[b][c];
                    if (std::abs (now[b + 1]) < 0.001f) { s[0] = s[1] = 0; continue; }
                    for (int i = 0; i < len; ++i)
                    {
                        const float v0 = d[i], v3 = v0 - s[1], v1 = k[b].a1 * s[0] + k[b].a2 * v3, v2 = s[1] + k[b].a2 * s[0] + k[b].a3 * v3;
                        s[0] = 2.0f * v1 - s[0]; s[1] = 2.0f * v2 - s[1];
                        d[i] = k[b].m0 * v0 + k[b].m1 * v1 + k[b].m2 * v2;
                    }
                    if (! std::isfinite (s[0]) || ! std::isfinite (s[1])) s[0] = s[1] = 0;
                }
            }
            g0 = g1;
        }
    }
    te::AutomatableParameter::Ptr par[count];
private:
    CachedValue<float> value[count];
    GateDsp gate;
    double sr = 44100.0;
    float now[4] {}, st[3][2][2] {};
    bool fresh = true, gating = false;
};
