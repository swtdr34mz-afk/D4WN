/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* D4WN MASTER as a plugin on the master bus (see MasterDsp.h). Its settings live in the song. */
#pragma once
#include "DuelTap.h"
#include "Common.h"
#include "MasterDsp.h"
#include "MasterClassic.h"
#include "MasterMind.h"
#include "MasterCheck.h"

class MasterPlugin : public te::Plugin
{
public:
    explicit MasterPlugin (te::PluginCreationInfo info) : te::Plugin (info) { if (info.isNewPlugin) state.setProperty ("engine", 2, nullptr); load(); }
    ~MasterPlugin() override { notifyListenersOfDeletion(); }

    static const char* getPluginName() { return "D4WN Master"; }
    static inline const char* xmlTypeName = "d4wnMaster";
    String getName() const override { return "D4WN MASTER"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "MASTER"; }
    String getSelectableDescription() override { return "D4WN mastering chain"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    /* its limiter looks 5 ms ahead, and off it holds nothing back. (It said 2 ms, always: exports began 2 ms late in the song, and what was recorded lay 2 ms early) */
    double getLatencySeconds() override { return params.active && params.on[5] ? 0.005 : 0.0; }

    void initialise (const te::PluginInitialisationInfo& info) override { rate = info.sampleRate; dsp.prepare (info.sampleRate); classic.prepare (info.sampleRate); before.prepare (info.sampleRate); after.prepare (info.sampleRate); sim.prepare (info.sampleRate); }
    void deinitialise() override {}
    /* the engine calls this while the sound may still be running through: emptied right then, the limiter's queue ran in circles for ever or
       wrote beside its memory (found by the robot: PLAY and STOP with the mastering on). So the audio side does it, before its next block */
    void reset() override { wipe = true; }
    std::atomic<bool> wipe { false };
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); load(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2) return;
        float* ch[2] = { fc.destBuffer->getWritePointer (0, fc.bufferStartSample), fc.destBuffer->getWritePointer (1, fc.bufferStartSample) };
        if (wipe.exchange (false)) { dsp.reset(); classic.reset(); }
        /* an export may go up to -1 dBFS; listening stays under the ear protection at -3 dBFS */
        params.ceilingDb = fc.isRendering ? -1.0f : -3.2f;
        params.ditherBits = fc.isRendering ? 24 : 0;   /* the master export is a 24-bit file */
        const bool look = watched.load (std::memory_order_relaxed) && ! fc.isRendering;     /* BEFORE | AFTER is on the screen */
        if (look) before.push (ch[0], ch[1], fc.bufferNumSamples);
        if (take.on.load (std::memory_order_acquire) && ! fc.isRendering) record (ch[0], ch[1], fc.bufferNumSamples);
        if (params.engine.load() == 1) classic.process (ch, 2, fc.bufferNumSamples, params, meters); else dsp.process (ch, 2, fc.bufferNumSamples, params, meters);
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

    /* one-click characters, for whoever doesn't want to wait: a careful start for a mix at a usual level. After LISTEN AND MASTER
       the page asks the assistant again instead, with the same 15 seconds */
    void preset (int which)
    {
        struct P { float lo, air, dyn, glue, exc, width, drive; };
        static const P ps[] = { { 1.0f, 0.5f, 0.20f, 0.30f, 0.12f, 1.10f, 6.0f },      /* CLUB */
                                { 1.5f, 0.2f, 0.20f, 0.30f, 0.08f, 1.05f, 6.0f },      /* HIP HOP */
                                { 0.5f, 1.2f, 0.25f, 0.30f, 0.15f, 1.15f, 5.0f },      /* POP */
                                { 0.8f, -1.0f, 0.15f, 0.40f, 0.03f, 1.00f, 4.0f },     /* WARM */
                                { 0.0f, 0.3f, 0.12f, 0.20f, 0.05f, 1.05f, 4.0f } };    /* OPEN */
        const auto& p = ps[jlimit (0, 4, which)]; mind::Plan n;
        n.lowEnd = p.lo; n.air = p.air; n.dynamics = p.dyn; n.glue = p.glue; n.exciter = p.exc; n.width = p.width; n.drive = p.drive; n.clip = 1.0; n.glueMake = 0.8 * p.glue; for (auto& m : n.bandMake) m = 2.0 * p.dyn;
        use (n);
        for (int m = 0; m < 6; ++m) setOn (m, true);
    }
    /* everything the assistant found out, into the song (all of it one undo step) */
    void use (const mind::Plan& p)
    {
        const float c = params.ceilingDb.load(); mind::into (p, params); params.ceilingDb = c;
        const ScopedValueSetter<bool> mine (writing, true); auto* um = getUndoManager();
        for (int k = 0; k < ceiling; ++k) state.setProperty (knobName (k), knob (k).load(), um);
        for (auto& f : found (params)) state.setProperty (f.first, f.second->load(), um);
        state.setProperty ("engine", 2, um);
    }

    MasterParams params;
    MasterMeters meters;

    /* LISTEN AND MASTER: 15 seconds of the mix as it comes in (silence is not counted) */
    struct Take
    {
        std::vector<float> l, r; std::atomic<int> at { 0 }; std::atomic<bool> on { false }; double rate = 48000;
        double seconds() const { return at.load() / rate; }
        bool full() const { return at.load() >= (int) l.size() && ! l.empty(); }
    } take;
    static constexpr double listenSeconds = 15.0, enough = 4.0;
    void startListening()
    {
        take.on = false; take.rate = rate; const auto n = (size_t) (rate * listenSeconds);
        take.l.assign (n, 0.0f); take.r.assign (n, 0.0f); take.at = 0; take.on.store (true, std::memory_order_release);
    }
    void hear (const float* l, const float* r, int n) { if (take.on) record (l, r, n); }      /* (the self-test plays a beat to it) */
    void stopListening() { take.on = false; }
    bool isListening() const { return take.on; }
    bool heardSomething() const { return ! take.on && take.seconds() >= enough; }
    /* what was recorded, at 44 or 48 kHz (twice as fine only takes twice as long) */
    void copyTake (std::vector<float>& l, std::vector<float>& r, double& fs) const
    {
        const auto n = (size_t) take.at.load(); fs = take.rate; const int by = fs > 130000 ? 4 : fs > 64000 ? 2 : 1;
        if (by == 1) { l.assign (take.l.begin(), take.l.begin() + (long) n); r.assign (take.r.begin(), take.r.begin() + (long) n); return; }
        ear::Biq a[2] = { ear::pass (true, 20000, fs, 0.54), ear::pass (true, 20000, fs, 1.31) }, b[2] = { a[0], a[1] }; l.clear(); r.clear();
        for (size_t i = 0; i < n; ++i) { const double x = a[1].run (a[0].run (take.l[i])), y = b[1].run (b[0].run (take.r[i])); if (i % (size_t) by == 0) { l.push_back ((float) x); r.push_back ((float) y); } }
        fs /= by;
    }

private:
    MasterDsp dsp;
    MasterClassic classic;
    double rate = 48000;
    void record (const float* l, const float* r, int n)
    {
        float pk = 0; for (int i = 0; i < n; ++i) pk = jmax (pk, std::abs (l[i]), std::abs (r[i]));
        const int at = take.at.load(), m = jmin (n, (int) take.l.size() - at);
        if (pk < 1.0e-4f || m <= 0) return;
        std::copy (l, l + m, take.l.begin() + at); std::copy (r, r + m, take.r.begin() + at); take.at.store (at + m, std::memory_order_release);
    }
    std::vector<std::pair<Identifier, std::atomic<float>*>> found (MasterParams& p)
    {
        return { { "mIn", &p.inGain }, { "mCut", &p.lowCut }, { "mBell0", &p.bellDb[0] }, { "mBell1", &p.bellDb[1] }, { "mBell2", &p.bellDb[2] }, { "mRef0", &p.bandRef[0] }, { "mRef1", &p.bandRef[1] }, { "mRef2", &p.bandRef[2] },
                 { "mMake0", &p.bandMake[0] }, { "mMake1", &p.bandMake[1] }, { "mMake2", &p.bandMake[2] }, { "mGlueRef", &p.glueRef }, { "mGlueMake", &p.glueMake }, { "mClip", &p.clip } };
    }
    mastercheck::ListenSim sim;
    float streamGain = 1.0f;
    /* undo and redo change the song's notes about it: then the sound follows */
    bool writing = false;
    void valueTreePropertyChanged (ValueTree& v, const Identifier& i) override { te::Plugin::valueTreePropertyChanged (v, i); if (v == state && ! writing) load(); }
    void load()
    {
        for (int k = 0; k < numKnobs; ++k)
            if (state.hasProperty (knobName (k))) knob (k) = (float) state[knobName (k)];
        params.active = (bool) state.getProperty ("active", true);
        { MasterParams fresh; auto here = found (params), plain = found (fresh); for (size_t k = 0; k < here.size(); ++k) *here[k].second = (float) state.getProperty (here[k].first, plain[k].second->load()); }
        /* a song from before the second chain that was mastered with the first one keeps its sound */
        params.engine = (int) state.getProperty ("engine", params.active ? 1 : 2);
        for (int m = 0; m < 6; ++m)
            if (state.hasProperty ("on" + String (m))) params.on[m] = (bool) state["on" + String (m)];
    }
};

/* the lists of inserts ask here: "on" for the D4WN MASTER is its own switch, so it keeps measuring while it is off */
inline bool insertIsOn (te::Plugin& p) { if (auto* m = dynamic_cast<MasterPlugin*> (&p)) return m->isActive(); return p.isEnabled(); }
inline void insertSetOn (te::Plugin& p, bool on) { if (auto* m = dynamic_cast<MasterPlugin*> (&p)) m->setActive (on); else p.setEnabled (on); }
