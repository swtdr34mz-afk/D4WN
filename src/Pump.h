/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PUMP on a track: ducks in time with the song like a sidechained kick. Instant EDM, no routing. */
#pragma once
#include "Common.h"
#include "PumpDsp.h"

class PumpPlugin : public te::Plugin
{
public:
    explicit PumpPlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        depthValue.referTo (state, "depth", getUndoManager(), 0.7f);
        writeDefault (depthValue);
        rateValue.referTo (state, "rate", getUndoManager(), 2);
        shapeValue.referTo (state, "shape", getUndoManager(), 0);
        srcValue.referTo (state, "src", getUndoManager(), 0);
        depth = addParam ("depth", "Pump depth", { 0.0f, 1.0f },
                          [] (float v) { return String (roundToInt (v * 100)) + " %"; }, [] (const String& s) { return s.getFloatValue() / 100.0f; });
        depth->attachToCurrentValue (depthValue);
    }
    ~PumpPlugin() override { notifyListenersOfDeletion(); depth->detachFromCurrentValue(); }
    static const char* getPluginName() { return "D4WN Pump"; }
    static inline const char* xmlTypeName = "d4wnPump";
    String getName() const override { return "PUMP"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "PUMP"; }
    String getSelectableDescription() override { return "D4WN pump"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& info) override { dsp.prepare (info.sampleRate); freeBeat = 0; }
    void deinitialise() override {}
    void reset() override { dsp.prepare (dsp.sr); }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); depth->updateFromAttachedValue(); }

    int getRate() const  { return jlimit (0, PumpDsp::numRates - 1, rateValue.get()); }
    int getShape() const { return jlimit (0, PumpDsp::numShapes - 1, shapeValue.get()); }
    void setRate (int r)  { rateValue = jlimit (0, PumpDsp::numRates - 1, r); }
    void setShape (int s) { shapeValue = jlimit (0, PumpDsp::numShapes - 1, s); }
    /* what it ducks to: 0 TEMPO (every beat, no kick needed), 1 KICK, 2 BEAT (every hit of the rack) */
    enum { tempo, kick, beat };
    int getSource() const { return jlimit (0, 2, srcValue.get()); }
    void setSource (int v) { srcValue = jlimit (0, 2, v); }
    static const char* sourceName (int i) { static const char* n[3] = { "TEMPO", "KICK", "BEAT" }; return n[jlimit (0, 2, i)]; }
    /* the hits of the rack's pattern (beats from the pattern start), set by the session whenever the beat changes */
    void setHits (double start, double end, double period, const juce::Array<double>& offs)
    {
        const SpinLock::ScopedLockType l (hitLock);
        hitStart = start; hitEnd = end; hitPeriod = period;
        hitN = jmin (offs.size(), maxHits);
        for (int i = 0; i < hitN; ++i) hits[(size_t) i] = offs[i];
        std::sort (hits.begin(), hits.begin() + hitN);
    }
    int numHits() const { return hitN; }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) return;
        const double bpm = songBpm().load();
        const double bpb = bpm / 60.0 / dsp.sr;
        double beat;
        if (fc.isPlaying)
            beat = songBeatAt (fc.editTime.getStart().inSeconds());
        else
            beat = freeBeat;                       /* stopped: it keeps pumping for live playing */
        freeBeat = beat + bpb * fc.bufferNumSamples;
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                         fc.destBuffer->getWritePointer (jmin (1, fc.destBuffer->getNumChannels() - 1), fc.bufferStartSample) };
        const int nch = jmin (2, fc.destBuffer->getNumChannels());
        if (getSource() == tempo)
        {
            const auto& song = SongBars::get();
            if (! fc.isPlaying || song.plain()) dsp.process (ch, nch, fc.bufferNumSamples, beat, bpb, depth->getCurrentValue(), getRate(), getShape());
            else for (int at = 0; at < fc.bufferNumSamples;)      /* another time signature: it starts again with every bar */
            {
                const double b = beat + bpb * at; const auto [start, len] = song.at (b);
                const int n = jlimit (1, fc.bufferNumSamples - at, (int) std::ceil ((start + len - b) / bpb));
                float* c[2] = { ch[0] + at, ch[1] + at };
                dsp.process (c, nch, n, jmax (0.0, b - start), bpb, depth->getCurrentValue(), getRate(), getShape());
                at += n;
            }
        }
        else
        {
            const SpinLock::ScopedTryLockType l (hitLock);
            if (l.isLocked())
                dsp.processHits (ch, nch, fc.bufferNumSamples, beat, bpb, depth->getCurrentValue(), getRate(), getShape(),
                                 hits.data(), fc.isPlaying ? hitN : 0, hitStart, hitEnd, hitPeriod);
            else
                dsp.processHits (ch, nch, fc.bufferNumSamples, beat, bpb, depth->getCurrentValue(), getRate(), getShape(), nullptr, 0, 0, 0, 0);
        }
    }
    te::AutomatableParameter::Ptr depth;
private:
    CachedValue<float> depthValue;
    CachedValue<int> rateValue, shapeValue, srcValue;
    static constexpr int maxHits = 512;
    std::array<double, (size_t) maxHits> hits {};
    int hitN = 0;
    double hitStart = 0, hitEnd = 0, hitPeriod = 0;
    SpinLock hitLock;
    PumpDsp dsp;
    double freeBeat = 0;
};
