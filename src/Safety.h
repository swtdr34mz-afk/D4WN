/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Ear protection, always last on the master and not removable: broken numbers (NaN/Inf) become silence and the
 * state starts clean, DC is removed, and a brickwall keeps every sample at or below -3 dBFS (instant attack,
 * ~80 ms release, both channels linked). Lessons from the plugins: a feedback patch must never reach the ears. */
#pragma once
#include "Common.h"

#include "Ears.h"
#include "SafetyDsp.h"

class SafetyPlugin : public te::Plugin
{
public:
    explicit SafetyPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~SafetyPlugin() override { notifyListenersOfDeletion(); }

    static const char* getPluginName() { return "D4WN Safety"; }
    static inline const char* xmlTypeName = "d4wnSafety";
    String getName() const override { return "SAFETY"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "SAFE"; }
    String getSelectableDescription() override { return "D4WN ear protection"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }

    void initialise (const te::PluginInitialisationInfo& info) override { dsp.prepare (info.sampleRate); }
    void deinitialise() override {}
    void reset() override { dsp.reset(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        auto& b = *fc.destBuffer;
        float* ch[2] = { nullptr, nullptr };
        const int nCh = jmin (2, b.getNumChannels());
        for (int c = 0; c < nCh; ++c) ch[c] = b.getWritePointer (c, fc.bufferStartSample);
        dsp.ceiling = fc.isRendering ? 0.97f : 0.70794578f;   /* export: only against overs and broken numbers */
        dsp.process (ch, nCh, fc.bufferNumSamples);
        if (! fc.isRendering) heard.feed (ch[0], ch[1], fc.bufferNumSamples, sampleRate);      /* what goes to the speakers is what Dawn hears */
    }

    static inline ears::In heard;
private:
    SafetyDsp dsp;
};
