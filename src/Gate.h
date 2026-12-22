/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* GATE on a mic or line input: below the threshold the track goes quiet (breaths, room, amp hiss), opening fast and
 * closing smoothly so words are never cut. One knob: the threshold. Off by default. */
#pragma once
#include "Common.h"

struct GateDsp
{
    float sr = 44100, env = 0, gain = 0;
    int holdLeft = 0;
    void prepare (double rate) { sr = (float) rate; env = 0; gain = 0; holdLeft = 0; }
    void process (float* const* ch, int nch, int n, float thresholdDb)
    {
        const float thr = Decibels::decibelsToGain (thresholdDb);
        const float envRel = std::exp (-1.0f / (0.010f * sr));
        const float open = 1.0f - std::exp (-1.0f / (0.001f * sr)), close = 1.0f - std::exp (-1.0f / (0.120f * sr));
        const int hold = (int) (0.05f * sr);
        for (int i = 0; i < n; ++i)
        {
            float peak = 0;
            for (int c = 0; c < nch; ++c) peak = jmax (peak, std::abs (ch[c][i]));
            env = peak > env ? peak : env * envRel;
            float target = 0.0f;
            if (env > thr) { target = 1.0f; holdLeft = hold; }
            else if (holdLeft > 0) { target = 1.0f; --holdLeft; }
            gain += (target - gain) * (target > gain ? open : close);
            const float g = 0.003f + 0.997f * gain;   /* never fully shut: -50 dB, sounds natural */
            for (int c = 0; c < nch; ++c) ch[c][i] *= g;
        }
    }
};

class GatePlugin : public te::Plugin
{
public:
    explicit GatePlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        thresholdValue.referTo (state, "threshold", getUndoManager(), -45.0f);
        writeDefault (thresholdValue);
        threshold = addParam ("threshold", "Gate threshold", { -80.0f, -10.0f },
                              [] (float v) { return String (v, 0) + " dB"; }, [] (const String& s) { return s.getFloatValue(); });
        threshold->attachToCurrentValue (thresholdValue);
    }
    ~GatePlugin() override { notifyListenersOfDeletion(); threshold->detachFromCurrentValue(); }
    static const char* getPluginName() { return "D4WN Gate"; }
    static inline const char* xmlTypeName = "d4wnGate";
    String getName() const override { return "GATE"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "GATE"; }
    String getSelectableDescription() override { return "D4WN gate"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { dsp.prepare (info.sampleRate); }
    void deinitialise() override {}
    void reset() override { dsp.prepare (dsp.sr); }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); threshold->updateFromAttachedValue(); }
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                         fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample) };
        dsp.process (ch, jmin (2, fc.destBuffer->getNumChannels()), fc.bufferNumSamples, threshold->getCurrentValue());
    }
    te::AutomatableParameter::Ptr threshold;
private:
    CachedValue<float> thresholdValue;
    GateDsp dsp;
};
