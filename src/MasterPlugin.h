/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN MASTER as a plugin on the master bus (see MasterDsp.h). Its settings live in the song. */
#pragma once
#include "DuelTap.h"
#include "Common.h"
#include "MasterDsp.h"
#include "MasterCheck.h"

class MasterPlugin : public te::Plugin
{
public:
    explicit MasterPlugin (te::PluginCreationInfo info) : te::Plugin (info) { load(); }
    ~MasterPlugin() override { notifyListenersOfDeletion(); }

    static const char* getPluginName() { return "D4WN Master"; }
    static inline const char* xmlTypeName = "d4wnMaster";
    String getName() const override { return "D4WN MASTER"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "MASTER"; }
    String getSelectableDescription() override { return "D4WN mastering chain"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    double getLatencySeconds() override { return 0.002; }

    void initialise (const te::PluginInitialisationInfo& info) override { dsp.prepare (info.sampleRate); before.prepare (info.sampleRate); after.prepare (info.sampleRate); sim.prepare (info.sampleRate); }
    void deinitialise() override {}
    void reset() override { dsp.reset(); }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); load(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2) return;
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample), fc.destBuffer->getWritePointer (1, fc.bufferStartSample) };
        /* an export may go up to -1 dBFS; listening stays under the ear protection at -3 dBFS */
        params.ceilingDb = fc.isRendering ? -1.0f : -3.2f;
        params.ditherBits = fc.isRendering ? 24 : 0;   /* the master export is a 24-bit file */
        const bool look = watched.load (std::memory_order_relaxed) && ! fc.isRendering;     /* BEFORE | AFTER is on the screen */
        if (look) before.push (ch[0], ch[1], fc.bufferNumSamples);
        dsp.process (ch, 2, fc.bufferNumSamples, params, meters, &listen);
        if (fc.isRendering) return;
        if (look) after.push (ch[0], ch[1], fc.bufferNumSamples);
        /* CHECK: hear it on a phone, in a car ... and the way a streaming service would play it - never in an export */
        const float want = std::pow (10.0f, mastercheck::serviceGainDb (service.load(), meters.integrated.load()) / 20.0f);
        if (std::abs (want - streamGain) > 1e-4f || std::abs (streamGain - 1.0f) > 1e-4f)
            for (int i = 0; i < fc.bufferNumSamples; ++i)
            {
                streamGain += (want - streamGain) * 0.0005f;
                ch[0][i] *= streamGain; ch[1][i] *= streamGain;
            }
        sim.process (ch[0], ch[1], fc.bufferNumSamples, place.load());
    }

    DuelTap before, after;
    std::atomic<bool> watched { false };
    std::atomic<int> place { 0 }, service { 0 };   /* CHECK: where you listen, which service's normalisation */

    /* the knobs: name -> value, kept in the song */
    enum Knob { lowEnd, air, dynamics, glue, exciter, width, drive, ceiling, numKnobs };
    static const char* knobName (int k) { static const char* n[] = { "lowEnd", "air", "dynamics", "glue", "exciter", "width", "drive", "ceiling" }; return n[k]; }
    std::atomic<float>& knob (int k)
    {
        std::atomic<float>* a[] = { &params.lowEnd, &params.air, &params.dynamics, &params.glue, &params.exciter, &params.width, &params.drive, &params.ceilingDb };
        return *a[k];
    }
    void set (int k, float v) { knob (k) = v; state.setProperty (knobName (k), v, getUndoManager()); }
    bool isOn (int module) const { return params.on[module]; }
    void setOn (int module, bool o) { params.on[module] = o; state.setProperty ("on" + String (module), o, getUndoManager()); }

    /* the whole chain. It only works when someone switched it on: a new song's mix is left alone. Songs saved before
       this switch existed had it running and were mixed that way: they keep it. */
    bool isActive() const { return params.active && isEnabled(); }
    void setActive (bool a) { params.active = a; state.setProperty ("active", a, getUndoManager()); if (a && ! isEnabled()) setEnabled (true); }

    /* one-click characters */
    void preset (int which)
    {
        struct P { float lo, air, dyn, glue, exc, width, drive; };
        static const P ps[] = { { 2.0f, 1.5f, 0.35f, 0.40f, 0.25f, 1.15f, 6.0f },     /* CLUB */
                                { 3.0f, 1.0f, 0.30f, 0.45f, 0.15f, 1.05f, 6.0f },     /* HIP HOP */
                                { 1.0f, 2.0f, 0.35f, 0.35f, 0.30f, 1.20f, 5.0f },     /* POP */
                                { 1.5f, -1.0f, 0.25f, 0.50f, 0.10f, 1.00f, 3.0f },    /* WARM */
                                { 0.5f, 0.5f, 0.20f, 0.25f, 0.10f, 1.10f, 2.0f } };   /* OPEN */
        const auto& p = ps[jlimit (0, 4, which)];
        set (lowEnd, p.lo); set (air, p.air); set (dynamics, p.dyn); set (glue, p.glue); set (exciter, p.exc); set (width, p.width); set (drive, p.drive);
        for (int m = 0; m < 6; ++m) setOn (m, true);
    }

    MasterParams params;
    MasterMeters meters;
    MasterListen listen;

    /* the assistant: listen to the mix for a while, then set everything */
    void startListening() { listen.active = false; listen.clear(); listen.active = true; }
    bool isListening() const { return listen.active; }
    MasterSuggestion finishListening (int genre, float targetLufs)
    {
        listen.active = false;
        auto sug = suggestMaster (listen, genre, targetLufs);
        set (lowEnd, sug.lowEnd); set (air, sug.air); set (dynamics, sug.dynamics); set (glue, sug.glue);
        set (exciter, sug.exciter); set (width, sug.width); set (drive, sug.drive);
        for (int m = 0; m < 6; ++m) setOn (m, true);
        setActive (true);
        return sug;
    }

private:
    MasterDsp dsp;
    mastercheck::ListenSim sim;
    float streamGain = 1.0f;
    void load()
    {
        for (int k = 0; k < numKnobs; ++k)
            if (state.hasProperty (knobName (k))) knob (k) = (float) state[knobName (k)];
        params.active = (bool) state.getProperty ("active", true);
        for (int m = 0; m < 6; ++m)
            if (state.hasProperty ("on" + String (m))) params.on[m] = (bool) state["on" + String (m)];
    }
};

/* the lists of inserts ask here: "on" for the D4WN MASTER is its own switch, so it keeps measuring while it is off */
inline bool insertIsOn (te::Plugin& p) { if (auto* m = dynamic_cast<MasterPlugin*> (&p)) return m->isActive(); return p.isEnabled(); }
inline void insertSetOn (te::Plugin& p, bool on) { if (auto* m = dynamic_cast<MasterPlugin*> (&p)) m->setActive (on); else p.setEnabled (on); }
