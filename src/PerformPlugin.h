/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PERFORM on the master bus, before mastering (see PerformFx.h). */
#pragma once
#include "Common.h"
#include "PerformFx.h"
#include "ChordMode.h"

class PerformPlugin : public te::Plugin
{
public:
    explicit PerformPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~PerformPlugin() override { notifyListenersOfDeletion(); }
    static const char* getPluginName() { return "D4WN Perform"; }
    static inline const char* xmlTypeName = "d4wnPerform";
    String getName() const override { return "PERFORM"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "PERF"; }
    String getSelectableDescription() override { return "D4WN performance effects"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { fx.prepare (info.sampleRate); }
    void deinitialise() override {}
    void reset() override { fx.reset(); }
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr) return;
        fx.bpm = (float) songBpm().load();
        auto& sh = chordmode::Shared::get();
        for (int i = 0; i < PerformFx::numFx; ++i) fx.held[i] = uiHeld[i].load() || sh.padHeld[(size_t) i].load();   /* mouse or controller */
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                         fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample) };
        fx.process (ch, jmin (2, fc.destBuffer->getNumChannels()), fc.bufferNumSamples);
    }
    PerformFx fx;
    std::atomic<bool> uiHeld[PerformFx::numFx] {};
};
