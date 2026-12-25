/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A NOTE FX on a track: in front of the instrument, it changes the notes (see NoteFx.h). One class for all six;
 * M1CR0 does its work in MicroTune.h and always sits last. */
#pragma once
#include "Common.h"
#include "ChordMode.h"
#include "NoteFx.h"
#include "MicroTune.h"
#include "BodyFx.h"

class NoteFxPlugin : public te::Plugin
{
public:
    explicit NoteFxPlugin (te::PluginCreationInfo info) : te::Plugin (info)
    {
        kind = jlimit (0, (int) notefx::numKinds - 1, (int) state.getProperty ("kind", 0));
        knobs = notefx::knobCount (kind);
        for (int i = 0; i < knobs; ++i)
        {
            const auto& k = notefx::knobInfo (kind, i);
            value[i].referTo (state, k.id, getUndoManager(), k.def);
            writeDefault (value[i]);
            NormalisableRange<float> range (k.lo, k.hi, k.step);
            par[i] = addParam (k.id, k.name, range, [kd = kind, i] (float v) { return textOf (kd, i, v); }, [] (const String& s) { return s.getFloatValue(); });
            par[i]->attachToCurrentValue (value[i]);
        }
        if (kind == notefx::TOXIC && ! state.hasProperty ("steps")) state.setProperty ("steps", toText (notefx::firstSteps()), nullptr);
        if (notefx::isBody (kind)) { hub = std::make_unique<SharedResourcePointer<body::Hub>>(); movers = std::make_unique<body::Movers> (*this, [this] { return kind == notefx::HAND ? body::movesOf ((*hub)->look()) : body::movesOf ((*hub)->live (kind)); }); if (kind != notefx::HAND) movers->slow = [this] { if (isEnabled()) (*hub)->setWords (kind, words()); }; }
        copyDown();
    }
    ~NoteFxPlugin() override { movers.reset(); notifyListenersOfDeletion(); for (auto& p : par) if (p != nullptr) p->detachFromCurrentValue(); }

    static ValueTree create (int kind)
    {
        ValueTree v (te::IDs::PLUGIN);
        v.setProperty (te::IDs::type, xmlTypeName, nullptr);
        v.setProperty ("kind", kind, nullptr);
        return v;
    }
    static const char* getPluginName() { return "D4WN Note FX"; }
    static inline const char* xmlTypeName = "d4wnNoteFx";
    String getName() const override { return notefx::kindName (kind); }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return notefx::kindName (kind); }
    String getSelectableDescription() override { return "D4WN note fx"; }
    bool takesMidiInput() override { return true; }
    bool takesAudioInput() override { return true; }
    bool producesAudioWhenNoAudioInput() override { return false; }
    int getNumOutputChannelsGivenInputs (int n) override { return n; }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo& i) override { rate = i.sampleRate; wantHello = true; }
    void deinitialise() override {}
    void reset() override { wantStop = true; }
    void restorePluginStateFromValueTree (const ValueTree& v) override { te::copyValueTree (state, v, nullptr); for (auto& p : par) if (p != nullptr) p->updateFromAttachedValue(); copyDown(); }
    /* switched off: what it plays now would hang on the instrument behind it */
    void setEnabled (bool on) override
    {
        const bool was = isEnabled();
        te::Plugin::setEnabled (on);
        wantStop = true;
        if (was && ! isEnabled())
            if (auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack()))
                for (int ch = 1; ch <= 16; ++ch)
                {
                    t->injectLiveMidiMessage (MidiMessage::allNotesOff (ch), {});
                    if (kind == notefx::TUNING) t->injectLiveMidiMessage (MidiMessage::pitchWheel (ch, 8192), {});   /* back in tune */
                }
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.bufferForMidiMessages == nullptr || rate <= 0 || fc.bufferNumSamples <= 0) return;
        auto& midi = *fc.bufferForMidiMessages;
        if (kind == notefx::TUNING) { retune (fc, midi); return; }
        if (notefx::isBody (kind))
        {
            if (fc.isRendering) return;
            if (wantStop.exchange (false)) player.stop();
            const double at = fc.editTime.getStart().inSeconds();
            player.render (**hub, midi, at, fc.isPlaying, nullptr, fc.bufferNumSamples / rate, songBeatAt (at), jmax (10.0, songBpm().load()) / 60.0);
            return;
        }
        if (fresh.exchange (false))
        {
            const SpinLock::ScopedTryLockType l (lock);
            if (l.isLocked()) engine.set = next; else fresh = true;
        }
        for (int i = 0; i < knobs; ++i) engine.set.k[(size_t) i] = par[i]->getCurrentValue();
        engine.set.songKey = songKey.load (std::memory_order_relaxed);
        const double bpm = jmax (10.0, songBpm().load()), perSec = bpm / 60.0, secs = fc.bufferNumSamples / rate, len = secs * perSec;
        engine.bpm = bpm;
        const bool playing = fc.isPlaying;
        const double from = playing ? songBeatAt (fc.editTime.getStart().inSeconds()) : freeBeat;
        out.clear(); in.clear(); rest.clear();
        const bool jumped = playing != wasPlaying || (playing && std::abs (from - expected) > 0.02);
        if (wantStop.exchange (false) || jumped) engine.stop (from, out);
        wasPlaying = playing;
        expected = from + len;
        if (! playing) freeBeat += len;
        auto& live = chordmode::Shared::get();
        bool all = midi.isAllNotesOff;
        for (auto& m : midi)
        {
            if (m.isNoteOn() || m.isNoteOff())
                in.push_back ({ from + jlimit (0.0, secs * 0.99999, m.getTimeStamp()) * perSec, m.isNoteOn(), m.getNoteNumber(), m.getVelocity(), m.getChannel(), live.isLive (m.mpeSourceID), 0 });
            else { if (m.isAllNotesOff() || m.isAllSoundOff()) all = true; rest.add (m); }
        }
        if (all) engine.stop (from, out, true);
        std::stable_sort (in.begin(), in.end(), [] (const notefx::Ev& a, const notefx::Ev& b) { return a.at < b.at; });
        engine.render (in, from, from + len, playing, out);
        const bool allFlag = midi.isAllNotesOff;
        midi.clear();
        midi.isAllNotesOff = allFlag;
        for (auto& m : rest) midi.add (m);
        for (auto& e : out)
        {
            const double t = jlimit (0.0, secs * 0.99999, (e.at - from) / perSec);
            midi.addMidiMessage (e.on ? MidiMessage::noteOn (e.ch, e.note, (uint8) jlimit (1, 127, e.vel)) : MidiMessage::noteOff (e.ch, e.note), t, {});
        }
        midi.sortByTimestamp();
        stepNow.store (engine.stepNow, std::memory_order_relaxed);
        heldNow.store (engine.heldNow(), std::memory_order_relaxed);
    }

    /* ------------------------------------------------------------------------------ settings --- */
    int kind = 0, knobs = 0;
    te::AutomatableParameter::Ptr par[notefx::numKnobs];
    std::atomic<int> stepNow { -1 }, heldNow { 0 };
    int get (const Identifier& id) const { return (int) state.getProperty (id, id == Identifier ("key") ? -1 : id == Identifier ("scale") ? 1 : 0); }
    void put (const Identifier& id, int v) { state.setProperty (id, v, getUndoManager()); }
    notefx::Steps steps() const { return fromText (state.getProperty ("steps").toString()); }
    void setSteps (const notefx::Steps& s) { state.setProperty ("steps", toText (s), getUndoManager()); }
    void setSongKey (int k) { if (songKey.exchange (k) != k && notefx::isBody (kind)) copyDown(); }
    int getSongKey() const { return songKey.load(); }
    /* everything as it stands now, for TO CLIP */
    notefx::Settings settings() const { auto s = read(); for (int i = 0; i < knobs; ++i) s.k[(size_t) i] = par[i]->getCurrentValue(); s.songKey = songKey.load(); return s; }

    /* ------------------------------------------------------------------------------ H4ND --- */
    body::Player player;
    std::unique_ptr<SharedResourcePointer<body::Hub>> hub;
    std::unique_ptr<body::Movers> movers;
    int moodNow() const { const int m = (int) state.getProperty ("mood", -1), song = songKey.load(); return m >= 0 ? jmin (3, m) : song >= 0 && song < 12 ? 1 : 0; }
    /* what stands on the page's buttons */
    var words() const
    {
        const auto b = handSetup(); auto* o = new DynamicObject(); juce::Array<var> c, n;
        const bool chords = kind == notefx::LOOK || b.pick.chords;
        for (int i = 0; i < 7; ++i) c.add (String (bodymusic::chordName (b.pick.key, b.pick.md, i)));
        for (int i = 0; i < (kind == notefx::LOOK ? 7 : 8); ++i) n.add (String (bodymusic::pitchName (kind == notefx::LOOK ? bodymusic::tune (b.pick.key, b.pick.md, i) : b.pick.pad[(size_t) i])));
        if (kind == notefx::TILT && chords) { n = c; n.add (String (bodymusic::pitchName (b.pick.pad[7]))); }
        juce::Array<var> mv; for (int m = 0; m < body::numMoves; ++m) { auto a = movers->target (m); mv.add (a != nullptr ? a->getParameterName().toUpperCase().substring (0, 18) : String()); }
        o->setProperty ("chords", c); o->setProperty ("notes", n); o->setProperty ("moves", mv); o->setProperty ("play", b.notes);
        return var (o);
    }
    /* AUTO: the song's key, in its five-note scale - no chord of the hand is a wrong one */
    body::Setup handSetup() const
    {
        body::Setup b; const int song = songKey.load(), k = get ("key");
        b.notes = (int) state.getProperty ("notes", 1) != 0; b.freeze = (int) state.getProperty ("freeze", 1);
        b.key = k >= 0 ? jmin (11, k) : song >= 0 ? song % 12 : 9; b.scale = k >= 0 ? jlimit (0, 8, get ("scale")) : song >= 0 && song < 12 ? 7 : 8;
        b.kind = kind; b.pick.look = kind == notefx::LOOK; b.pick.key = b.key; b.pick.md = moodNow(); b.pick.octaves = jlimit (-2, 2, (int) state.getProperty ("octaves", 0)); b.pick.chords = (int) state.getProperty ("padChords", 0) != 0;
        { const auto& sc = h4nd::scales()[(size_t) b.scale]; for (int i = 0; i < 8; ++i) b.pick.pad[(size_t) i] = 48 + b.key + 12 * (i / sc.len) + sc.steps[i % sc.len] + 12 * b.pick.octaves + (b.key < 6 ? 12 : 0); }
        b.octave = jlimit (1, 6, (int) state.getProperty ("oct", 3)); b.range = jlimit (1, 3, (int) state.getProperty ("range", 2));
        return b;
    }

    /* ------------------------------------------------------------------------------ M1CR0 --- */
    String scaleTitle() const { return state["scl"].toString().isNotEmpty() ? state["sclName"].toString() : state.getProperty ("lib", "Just Intonation").toString(); }
    void setLibrary (const String& name) { state.setProperty ("lib", name, getUndoManager()); state.removeProperty ("scl", getUndoManager()); }
    m1cr0::Scale scale() const
    {
        if (const auto t = state["scl"].toString(); t.isNotEmpty())
            if (auto r = m1cr0::parseScl (t.toStdString(), state["sclName"].toString().toStdString()); r.scale) return *r.scale;
        const auto want = scaleTitle().toStdString();
        for (auto& l : m1cr0::library()) if (l.scale.name == want) return l.scale;
        return m1cr0::equalDivision (12);
    }
    bool hasMap() const { return state["kbm"].toString().isNotEmpty(); }
    m1cr0::TuningTable table() const
    {
        const auto s = scale();
        if (hasMap()) if (auto r = m1cr0::parseKbm (state["kbm"].toString().toStdString()); r.keyMap) return m1cr0::buildTable (s, *r.keyMap);
        return m1cr0::buildTable (s, jlimit (0, 11, (int) state.getProperty ("root", 0)), 440.0);
    }
    double detune() const { return hasMap() ? 0.0 : 12.0 * std::log2 ((double) par[0]->getCurrentValue() / 440.0); }   /* a .kbm has its own pitch */
    /* a .scl or .kbm: into the song. Returns what is wrong with it, or nothing */
    String loadFile (const File& f)
    {
        if (f.getSize() > 1000000) return "That file is too big for a scale";
        const auto text = f.loadFileAsString();
        const auto name = f.getFileNameWithoutExtension();
        const bool map = f.hasFileExtension ("kbm");
        const auto r = map ? m1cr0::parseKbm (text.toStdString(), name.toStdString()) : m1cr0::parseScl (text.toStdString(), name.toStdString());
        if (! r.error.empty()) return String::fromUTF8 (r.error.c_str());
        state.setProperty (map ? "kbmName" : "sclName", name, getUndoManager());
        state.setProperty (map ? "kbm" : "scl", text, getUndoManager());
        return {};
    }
    /* the instrument behind it is new: talk to it the way it understands */
    void instrumentIs (const String& name)
    {
        const auto f = microtune::fits (name.toStdString());
        put ("mono", f == microtune::Fits::MONO || f == microtune::Fits::NOBEND ? 1 : 0);
        wantHello = true;
    }
    int bendRange() const { return jlimit (1, 48, (int) state.getProperty ("bendRange", 2)); }
    bool isDown (int key) const { return key >= 0 && key < 128 && (downNow[(size_t) (key / 32)].load (std::memory_order_relaxed) >> (key % 32) & 1u) != 0; }

    static String textOf (int kind, int i, float v)
    {
        const String id (notefx::knobInfo (kind, i).id);
        const int n = roundToInt (v);
        if (id == "rate" || id == "time") return notefx::rateName (n);
        if (id == "steps" || id == "octave" || id == "pitch") return n == 0 ? String ("0") : String (std::abs (n)) + (n > 0 ? " UP" : " DOWN");
        if (id == "octaves" || id == "repeats" || (id == "length" && kind == notefx::TOXIC)) return String (n);
        if (id == "a4") return String (n) + " Hz";
        if (id == "timing") return String (v, 1) + " ms";
        return String (n) + " %";
    }
    static String toText (const notefx::Steps& s)
    {
        String t;
        for (auto& x : s) t << (x.on ? 1 : 0) << "." << x.row << "." << x.vel << "." << x.gate << "." << x.chance << "." << x.ratchet << "." << x.accum << " ";
        return t.trimEnd();
    }
    static notefx::Steps fromText (const String& t)
    {
        notefx::Steps s;
        const auto all = StringArray::fromTokens (t, " ", {});
        for (int i = 0; i < jmin (all.size(), notefx::numSteps); ++i)
        {
            const auto p = StringArray::fromTokens (all[i], ".", {});
            if (p.size() < 7) continue;
            auto& x = s[(size_t) i];
            x.on = p[0].getIntValue() != 0; x.row = jlimit (0, notefx::numRows - 1, p[1].getIntValue()); x.vel = jlimit (1, 127, p[2].getIntValue()); x.gate = jlimit (5, 400, p[3].getIntValue());
            x.chance = jlimit (0, 100, p[4].getIntValue()); x.ratchet = jlimit (1, 8, p[5].getIntValue()); x.accum = jlimit (-7, 7, p[6].getIntValue());
        }
        return s;
    }

private:
    void valueTreePropertyChanged (ValueTree& v, const Identifier& id) override { te::Plugin::valueTreePropertyChanged (v, id); if (v == state) copyDown(); }
    notefx::Settings read() const
    {
        notefx::Settings s;
        s.kind = kind;
        for (int i = 0; i < knobs; ++i) s.k[(size_t) i] = notefx::knobInfo (kind, i).def;
        s.choice = get ("choice"); s.key = jlimit (-1, 11, get ("key")); s.scale = jlimit (0, notefx::numScales - 1, get ("scale"));
        s.hold = get ("hold") != 0; s.chord = get ("chord") != 0; s.free = get ("free") != 0;
        if (kind == notefx::TOXIC) s.steps = steps();
        return s;
    }
    /* M1CR0: every message goes through the retuner */
    void retune (const te::PluginRenderContext& fc, tracktion::MidiMessageArray& midi)
    {
        const double secs = fc.bufferNumSamples / rate;
        tuned.clear();
        if (fresh.exchange (false))
        {
            const SpinLock::ScopedTryLockType l (lock);
            if (l.isLocked()) { tuner.setMode (nextMono, nextRange, 0, tuned); tuner.setTable (nextTable, 0, tuned); } else fresh = true;
        }
        tuner.setDetune (detuneFixed.load (std::memory_order_relaxed) ? 0.0 : 12.0 * std::log2 ((double) par[0]->getCurrentValue() / 440.0), 0, tuned);
        const double at = fc.editTime.getStart().inSeconds();
        const bool jumped = fc.isPlaying != wasPlaying || (fc.isPlaying && std::abs (at - expected) > 0.02);
        if (wantStop.exchange (false)) tuner.stop (0, tuned, true); else if (jumped) tuner.stop (0, tuned);
        /* say hello when the song starts, and after a rest: the synth may be another one, or a new sound */
        if (wantHello.exchange (false) || (fc.isPlaying && ! wasPlaying) || (quiet > 2.0 && ! midi.isEmpty())) tuner.hello();
        wasPlaying = fc.isPlaying; expected = at + secs;
        tuner.begin (0, tuned);
        midi.sortByTimestamp();
        auto& live = chordmode::Shared::get();
        rest.clear();
        for (auto& m : midi)
        {
            const double t = jlimit (0.0, secs * 0.99999, m.getTimeStamp());
            const auto* d = m.getRawData();
            const int size = m.getRawDataSize();
            if (size < 2 || size > 3 || d[0] >= 0xf0) { rest.add (m); continue; }
            tuner.take (t, d[0], d[1], size > 2 ? d[2] : (uint8) 0, live.isLive (m.mpeSourceID), tuned);
        }
        const bool all = midi.isAllNotesOff;
        if (all) tuner.stop (secs * 0.99999, tuned, true);
        midi.clear();
        midi.isAllNotesOff = all;
        for (auto& m : rest) midi.add (m);
        for (auto& e : tuned) midi.addMidiMessage (e.size == 2 ? MidiMessage (e.a, e.b) : MidiMessage (e.a, e.b, e.c), e.at, {});
        midi.sortByTimestamp();   /* (stable: a bend stays before its note) */
        const int n = tuner.playing();
        quiet = n > 0 ? 0.0 : quiet + secs;
        heldNow.store (n, std::memory_order_relaxed);
        std::array<uint32_t, 4> down {};
        for (int k = 0; k < 128; ++k) if (tuner.isDown (k)) down[(size_t) (k / 32)] |= 1u << (k % 32);
        for (size_t i = 0; i < 4; ++i) downNow[i].store (down[i], std::memory_order_relaxed);
    }

    void copyDown()
    {
        if (notefx::isBody (kind)) { player.set (handSetup()); return; }
        if (kind == notefx::TUNING)
        {
            auto t = table(); t.name.clear();
            const bool m = get ("mono") != 0; const int r = bendRange();
            { const SpinLock::ScopedLockType l (lock); nextTable = t; nextMono = m; nextRange = r; }
            detuneFixed = hasMap();
            fresh = true;
            return;
        }
        const auto s = read(); { const SpinLock::ScopedLockType l (lock); next = s; } fresh = true; }

    CachedValue<float> value[notefx::numKnobs];
    notefx::Engine engine;
    notefx::Settings next;
    SpinLock lock;
    std::atomic<bool> fresh { false }, wantStop { false }, wantHello { true }, detuneFixed { false };
    microtune::Engine tuner;
    m1cr0::TuningTable nextTable; bool nextMono = false; int nextRange = 2;
    std::vector<microtune::Msg> tuned;
    std::array<std::atomic<uint32_t>, 4> downNow {};
    double quiet = 0;
    std::atomic<int> songKey { -1 };
    std::vector<notefx::Ev> in, out;
    tracktion::MidiMessageArray rest;
    double rate = 0, freeBeat = 0, expected = 0;
    bool wasPlaying = false;
};
