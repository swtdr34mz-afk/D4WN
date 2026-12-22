/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* STIMMBRUCH on a track or a clip: tunes a voice and sings along with it in the song's key (see VoiceTune.h). */
#pragma once
#include "Common.h"
#include "VoiceTune.h"

class VoiceTunePlugin : public te::Plugin
{
public:
    explicit VoiceTunePlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        auto pc = [] (float v) { return String (roundToInt (v * 100)) + " %"; };
        auto semi = [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; };
        auto speed = [] (float v) { return v >= 0.97f ? String ("HARD") : v >= 0.7f ? "TIGHT " + String (roundToInt (v * 100)) : v >= 0.35f ? "POP " + String (roundToInt (v * 100)) : "SOFT " + String (roundToInt (v * 100)); };
        add (0, "retune", "RETUNE", { 0.0f, 1.0f }, 0.45f, speed);
        add (1, "amount", "AMOUNT", { 0.0f, 1.0f }, 1.0f, pc);
        add (2, "throat", "THROAT", { -6.0f, 6.0f }, 0.0f, semi);
        add (3, "lead", "LEAD", { 0.0f, 1.0f }, 1.0f, pc);
        add (4, "harmony", "HARMONY", { 0.0f, 1.0f }, 0.5f, pc);
        add (5, "human", "HUMAN", { 0.0f, 1.0f }, 0.5f, pc);
        add (6, "width", "WIDTH", { 0.0f, 1.0f }, 0.7f, pc);
        keyValue.referTo (state, "key", getUndoManager(), -1);
        scaleValue.referTo (state, "scale", getUndoManager(), (int) voice::MAJOR);
        rangeValue.referTo (state, "range", getUndoManager(), 1);
        chordValue.referTo (state, "chords", getUndoManager(), true);
        for (int i = 0; i < voice::numHarm; ++i) stepValue[i].referTo (state, "voice" + String (i + 1), getUndoManager(), voice::OFF);
        writeDefault (keyValue); writeDefault (scaleValue); writeDefault (rangeValue); writeDefault (chordValue);
        for (auto& v : stepValue) writeDefault (v);
    }
    ~VoiceTunePlugin() override { notifyListenersOfDeletion(); for (auto& p : par) p->detachFromCurrentValue(); }

    static const char* getPluginName() { return "D4WN Stimmbruch"; }
    static inline const char* xmlTypeName = "d4wnVoiceTune";
    String getName() const override { return "STIMMBRUCH"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "VOICE"; }
    String getSelectableDescription() override { return "D4WN voice tuner"; }
    int getNumOutputChannelsGivenInputs (int n) override { return jmin (n, 2); }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    double getLatencySeconds() override { return engineRate > 0 ? engine.latencySamples() / engineRate : 0.0; }
    void initialise (const te::PluginInitialisationInfo& info) override
    {
        const SpinLock::ScopedLockType l (lock);
        engineRate = info.sampleRate;
        engine.prepare (info.sampleRate, lowest (rangeValue.get()));
    }
    void deinitialise() override {}
    void reset() override { wantReset = true; }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); for (auto& p : par) p->updateFromAttachedValue(); copyDown(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) return;
        const SpinLock::ScopedTryLockType l (lock);
        if (! l.isLocked()) return;
        if (wantReset.exchange (false)) { const auto h = engine.heard; engine.reset(); engine.heard = h; }
        auto& s = engine.set;
        s.retune = par[0]->getCurrentValue(); s.amount = par[1]->getCurrentValue(); s.throat = par[2]->getCurrentValue(); s.lead = par[3]->getCurrentValue();
        s.harmony = par[4]->getCurrentValue(); s.human = par[5]->getCurrentValue(); s.width = par[6]->getCurrentValue();
        for (int i = 0; i < voice::numHarm; ++i) s.steps[i] = stepNow[i].load();
        /* the key: yours, the song's, or what the voice itself sings; until something is known every note is allowed */
        if (++sinceKey > 40) { sinceKey = 0; heardKey = voice::keyOf (engine.heard); }
        const int k = usedKey();
        s.key = k < 0 ? 0 : k % 12; s.scale = k < 0 ? (int) voice::CHROMATIC : k / 12;
        s.useChord = false;
        if (chordNow.load())
        {
            const double beat = songBeatAt (fc.editTime.getStart().inSeconds());
            for (auto& c : lane) if (beat >= c.start && beat < c.end) { s.useChord = true; s.chord = c.notes; break; }
        }
        engine.process (fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                        fc.destBuffer->getNumChannels() > 1 ? fc.destBuffer->getWritePointer (1, fc.bufferStartSample) : nullptr, fc.bufferNumSamples);
    }

    /* ------------------------------------------------------------------------------ settings --- */
    te::AutomatableParameter::Ptr par[7];
    static float defaultOf (int i) { static const float d[7] = { 0.45f, 1.0f, 0.0f, 1.0f, 0.5f, 0.5f, 0.7f }; return d[jlimit (0, 6, i)]; }
    /* -1 AUTO, 0..11 */
    int getKey() const { return jlimit (-1, 11, keyValue.get()); }
    void setKey (int k) { keyValue = jlimit (-1, 11, k); }
    int getScale() const { return jlimit (0, (int) voice::numScales - 1, scaleValue.get()); }
    void setScale (int v) { scaleValue = jlimit (0, (int) voice::numScales - 1, v); }
    int getStep (int i) const { return stepValue[jlimit (0, voice::numHarm - 1, i)].get(); }
    void setStep (int i, int v) { stepValue[jlimit (0, voice::numHarm - 1, i)] = v; }
    bool getChords() const { return chordValue.get(); }
    void setChords (bool on) { chordValue = on; }
    /* how low the voice goes: a high one needs less time to be heard, so it comes back sooner */
    static double lowest (int r) { return r == 0 ? 62.0 : r == 2 ? 150.0 : 82.0; }
    int getRange() const { return jlimit (0, 2, rangeValue.get()); }
    void setRange (int r) { if (r == getRange()) return; rangeValue = jlimit (0, 2, r); edit.restartPlayback(); }
    static String keyName (int k)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return k < 0 ? String ("ANY NOTE") : k >= 24 ? String ("CHROMATIC") : String (n[k % 12]) + (k < 12 ? " MAJOR" : " MINOR");
    }
    /* the scale in use: 0..11 major, 12..23 minor, 24 chromatic, -1 nothing known yet. from: 0 yours, 1 song, 2 voice */
    int usedKey (int* from = nullptr) const
    {
        if (from != nullptr) *from = 0;
        const int sc = scaleNow.load(), k = keyNow.load();
        if (sc == voice::CHROMATIC) return 24;
        if (k >= 0) return sc * 12 + k;
        if (songKey.load() >= 0) { if (from != nullptr) *from = 1; return songKey.load(); }
        if (from != nullptr) *from = 2;
        return heardKey.load();
    }
    struct ChordAt { double start = 0, end = 0; std::array<bool, 12> notes {}; };
    void setSong (int key, const std::vector<ChordAt>& chords) { songKey = key; const SpinLock::ScopedLockType l (lock); lane = chords; }
    bool hasLane() const { return ! lane.empty(); }

    voice::Engine engine;
private:
    void add (int i, const char* id, const char* name, NormalisableRange<float> range, float def, std::function<String (float)> text)
    {
        value[i].referTo (state, id, getUndoManager(), def);
        writeDefault (value[i]);
        par[i] = addParam (id, name, range, std::move (text), [] (const String& s) { return s.getFloatValue(); });
        par[i]->attachToCurrentValue (value[i]);
    }
    void valueTreePropertyChanged (ValueTree& v, const Identifier& id) override { te::Plugin::valueTreePropertyChanged (v, id); if (v == state) copyDown(); }
    void copyDown()
    {
        /* from the tree itself: the cached values may hear of a change later than this */
        keyNow = jlimit (-1, 11, (int) state.getProperty ("key", -1)); scaleNow = jlimit (0, 2, (int) state.getProperty ("scale", 0)); chordNow = (bool) state.getProperty ("chords", true);
        for (int i = 0; i < voice::numHarm; ++i) stepNow[i] = (int) state.getProperty ("voice" + String (i + 1), (int) voice::OFF);
    }
    CachedValue<float> value[7];
    CachedValue<int> keyValue, scaleValue, rangeValue, stepValue[voice::numHarm];
    CachedValue<bool> chordValue;
    std::atomic<int> keyNow { -1 }, scaleNow { 0 }, songKey { -1 }, heardKey { -1 }, stepNow[voice::numHarm] { voice::OFF, voice::OFF, voice::OFF, voice::OFF };
    std::atomic<bool> chordNow { true }, wantReset { false };
    std::vector<ChordAt> lane;
    SpinLock lock;
    double engineRate = 0;
    int sinceKey = 0;
    struct Later { Later (VoiceTunePlugin& p) { p.copyDown(); } } later { *this };
};
