/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* STIMMBRUCH on a track or a clip: tunes a voice and sings along with it in the song's key (the engine: third_party/stimmbruch). */
#pragma once
#include "Common.h"
#include "../third_party/stimmbruch/Tuner.h"
#include "../third_party/stimmbruch/KeyEar.h"
#include "KitPlugin.h"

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
        /* songs from before it was a knob: HARD had none, softer ones kept it */
        const bool older = state.hasProperty ("range") && ! state.hasProperty ("vibrato");
        add (7, "vibrato", "VIBRATO", { 0.0f, 2.0f }, 1.0f, pc);
        add (8, "bend", "BEND", { 0.0f, 1.0f }, 0.0f, [] (float v) { return v < 0.002f ? String ("OFF") : String (roundToInt (v * 100)) + " %"; });
        if (older) { value[7] = value[0].get() > 0.9f ? 0.0f : 1.0f; par[7]->updateFromAttachedValue(); }
        keyValue.referTo (state, "key", getUndoManager(), -1);
        scaleValue.referTo (state, "scale", getUndoManager(), (int) voice::MAJOR);
        modeValue.referTo (state, "mode", getUndoManager(), 0);
        chordValue.referTo (state, "chords", getUndoManager(), true);
        for (int i = 0; i < voice::numHarm; ++i) stepValue[i].referTo (state, "voice" + String (i + 1), getUndoManager(), voice::OFF);
        writeDefault (keyValue); writeDefault (scaleValue); writeDefault (modeValue); writeDefault (chordValue);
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
        liveNow = wantsLive(); engine.prepare (info.sampleRate, liveNow);
    }
    /* the graph is made anew while the old one still plays: the engine only calls this then, and LIVE / STUDIO may have changed */
    void initialiseWithoutStopping (const te::PluginInitialisationInfo& info) override { if (wantsLive() != liveNow || info.sampleRate != engineRate) initialise (info); }
    void deinitialise() override {}
    void reset() override { wantReset = true; }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); for (auto& p : par) p->updateFromAttachedValue(); copyDown(); }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) return;
        const SpinLock::ScopedTryLockType l (lock);
        if (! l.isLocked()) return;
        if (wantReset.exchange (false)) engine.reset();
        auto& s = engine.set;
        s.retune = par[0]->getCurrentValue(); s.amount = par[1]->getCurrentValue(); s.throat = par[2]->getCurrentValue(); s.lead = par[3]->getCurrentValue();
        s.harmony = par[4]->getCurrentValue(); s.human = par[5]->getCurrentValue(); s.width = par[6]->getCurrentValue(); s.vibrato = par[7]->getCurrentValue(); s.live = liveNow;
        s.bend = par[8]->getCurrentValue();
        for (int i = 0; i < voice::numHarm; ++i) s.steps[i] = stepNow[i].load();
        const double beat = songBeatAt (fc.editTime.getStart().inSeconds());
        s.beat = fc.isPlaying && beat >= 0 ? beat : -1.0; s.bpm = jmax (10.0, (double) songBpm().load());      /* BEND goes by the song, and on by itself when it stands still */
        if (! keys.empty()) mapNow = keys[(size_t) jlimit (0.0, (double) keys.size() - 1, beat)];
        /* the key: yours, the song's at this beat, or what the voice itself sings; until something is known every note is allowed */
        int from = 0; const int k = usedKey (&from);
        s.autoKey = from == 2; s.key = k < 0 ? 0 : k % 12; s.scale = k < 0 ? (int) voice::CHROMATIC : k / 12;
        s.useChord = false;
        if (chordNow.load())
            for (auto& c : lane) if (beat >= c.start && beat < c.end) { s.useChord = true; s.chord = c.notes; break; }
        engine.process (fc.destBuffer->getWritePointer (0, fc.bufferStartSample),
                        fc.destBuffer->getNumChannels() > 1 ? fc.destBuffer->getWritePointer (1, fc.bufferStartSample) : nullptr, fc.bufferNumSamples);
    }

    /* ------------------------------------------------------------------------------ settings --- */
    static constexpr int numPar = 9;
    te::AutomatableParameter::Ptr par[numPar];
    static float defaultOf (int i) { static const float d[numPar] = { 0.45f, 1.0f, 0.0f, 1.0f, 0.5f, 0.5f, 0.7f, 1.0f, 0.0f }; return d[jlimit (0, numPar - 1, i)]; }
    /* -1 AUTO, 0..11 */
    int getKey() const { return jlimit (-1, 11, keyValue.get()); }
    void setKey (int k) { keyValue = jlimit (-1, 11, k); }
    int getScale() const { return jlimit (0, (int) voice::numScales - 1, scaleValue.get()); }
    void setScale (int v) { scaleValue = jlimit (0, (int) voice::numScales - 1, v); }
    int getStep (int i) const { return stepValue[jlimit (0, voice::numHarm - 1, i)].get(); }
    void setStep (int i, int v) { stepValue[jlimit (0, voice::numHarm - 1, i)] = v; }
    bool getChords() const { return chordValue.get(); }
    /* HEARS: whose key AUTO takes, the whole song's (nullptr) or one track's. A track that is gone: the whole song again */
    te::AudioTrack* hearsTrack() const
    {
        const auto id = te::EditItemID::fromVar (state.getProperty ("hears"));
        if (id.isValid()) for (auto* t : te::getAudioTracks (edit)) if (t->itemID == id) return t;
        return nullptr;
    }
    void setHears (te::AudioTrack* t) { if (t == nullptr) state.removeProperty ("hears", getUndoManager()); else state.setProperty ("hears", t->itemID.toVar(), getUndoManager()); if (askSong) askSong(); }
    std::function<void()> askSong;      /* Session::feedVoices */
    static bool playsDrums (te::AudioTrack& t)
    {
        for (auto* q : t.pluginList.getPlugins())
        {
            if (dynamic_cast<KitPlugin*> (q) != nullptr) return true;
            if (auto* x = dynamic_cast<te::ExternalPlugin*> (q); x != nullptr && x->isSynth() && x->desc.category.containsIgnoreCase ("drum")) return true;
        }
        return false;
    }
    juce::Array<te::AudioTrack*> canHear() const { juce::Array<te::AudioTrack*> a; for (auto* t : te::getAudioTracks (edit)) if (t != getOwnerTrack() && ! playsDrums (*t)) a.add (t); return a; }
    void setChords (bool on) { chordValue = on; }
    /* STUDIO looks ahead (the engine makes its delay good), LIVE is under a millisecond late. An armed track is always
       LIVE: whoever sings hears it at once, and played back it is STUDIO again */
    bool getLive() const { return modeValue.get() == 1; }
    void setLive (bool on) { if (on == getLive()) return; modeValue = on ? 1 : 0; edit.restartPlayback(); }
    bool isLiveNow() const { return liveNow; }
    bool wantsLive() const
    {
        if (getLive()) return true;
        if (edit.isRendering()) return false;      /* a file is never sung live: the best sound */
        if (auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack()))
        {
            if (const int speaker = t->state["d4wnMonitor"]; speaker != 0) return speaker == 1;      /* heard all the time, or never (Session::Monitor) */
            for (auto* in : edit.getAllInputDevices()) if (in->isRecordingEnabled (t->itemID)) return true;
        }
        return false;
    }
    static String keyName (int k)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return k < 0 ? String ("ANY NOTE") : k == 24 ? String ("CHROMATIC") : String (n[k % 12]) + " " + voice::kScales[jlimit (0, (int) voice::numScales - 1, k / 12)].name;
    }
    /* the scale in use: twelve keys for each of voice::kScales (0..11 major, 12..23 minor, 24 every note), -1 nothing known yet. from: 0 yours, 1 song, 2 voice */
    int usedKey (int* from = nullptr) const
    {
        if (from != nullptr) *from = 0;
        const int sc = scaleNow.load(), k = keyNow.load();
        if (sc == voice::CHROMATIC) return 24;
        if (k >= 0) return sc * 12 + k;
        const int here = mapNow.load(), song = here >= 0 ? here : songKey.load();
        if (song >= 0) { if (from != nullptr) *from = 1; return song; }
        if (from != nullptr) *from = 2;
        return engine.foundKey.load();
    }
    struct ChordAt { double start = 0, end = 0; std::array<bool, 12> notes {}; };
    /* the song's key as a whole, its chords, and its key at every beat (-1: not known there) */
    void setSong (int key, std::vector<ChordAt> chords, std::vector<int8_t> beats)
    {
        songKey = key;
        const double at = songBeatAt (edit.getTransport().getPosition().inSeconds());
        mapNow = beats.empty() ? -1 : (int) beats[(size_t) jlimit (0.0, (double) beats.size() - 1, at)];
        const SpinLock::ScopedLockType l (lock); lane.swap (chords); keys.swap (beats);    /* (the old ones go when the lock is open again) */
    }
    int songKeyAt (double beat) const { return keys.empty() ? -1 : (int) keys[(size_t) jlimit (0.0, (double) keys.size() - 1, beat)]; }
    int changes() const { int n = 0; for (size_t i = 1; i < keys.size(); ++i) n += keys[i] != keys[i - 1]; return n; }    /* how often the song changes its key */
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
        keyNow = jlimit (-1, 11, (int) state.getProperty ("key", -1)); scaleNow = jlimit (0, (int) voice::numScales - 1, (int) state.getProperty ("scale", 0)); chordNow = (bool) state.getProperty ("chords", true);
        for (int i = 0; i < voice::numHarm; ++i) stepNow[i] = (int) state.getProperty ("voice" + String (i + 1), (int) voice::OFF);
    }
    CachedValue<float> value[numPar];
    CachedValue<int> keyValue, scaleValue, modeValue, stepValue[voice::numHarm];
    CachedValue<bool> chordValue;
    std::atomic<int> keyNow { -1 }, scaleNow { 0 }, songKey { -1 }, mapNow { -1 }, stepNow[voice::numHarm] { voice::OFF, voice::OFF, voice::OFF, voice::OFF };
    std::atomic<bool> chordNow { true }, wantReset { false }, liveNow { false };
    std::vector<ChordAt> lane;
    std::vector<int8_t> keys;
    SpinLock lock;
    double engineRate = 0;
    struct Later { Later (VoiceTunePlugin& p) { p.copyDown(); } } later { *this };
};
