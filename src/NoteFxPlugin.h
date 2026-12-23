/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A NOTE FX on a track: in front of the instrument, it changes the notes (see NoteFx.h). One class for all five. */
#pragma once
#include "Common.h"
#include "ChordMode.h"
#include "NoteFx.h"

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
        copyDown();
    }
    ~NoteFxPlugin() override { notifyListenersOfDeletion(); for (auto& p : par) if (p != nullptr) p->detachFromCurrentValue(); }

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
    void initialise (const te::PluginInitialisationInfo& i) override { rate = i.sampleRate; }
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
                for (int ch = 1; ch <= 16; ++ch) t->injectLiveMidiMessage (MidiMessage::allNotesOff (ch), {});
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        if (fc.bufferForMidiMessages == nullptr || rate <= 0 || fc.bufferNumSamples <= 0) return;
        auto& midi = *fc.bufferForMidiMessages;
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
    void setSongKey (int k) { songKey = k; }
    int getSongKey() const { return songKey.load(); }
    /* everything as it stands now, for TO CLIP */
    notefx::Settings settings() const { auto s = read(); for (int i = 0; i < knobs; ++i) s.k[(size_t) i] = par[i]->getCurrentValue(); s.songKey = songKey.load(); return s; }

    static String textOf (int kind, int i, float v)
    {
        const String id (notefx::knobInfo (kind, i).id);
        const int n = roundToInt (v);
        if (id == "rate" || id == "time") return notefx::rateName (n);
        if (id == "steps" || id == "octave" || id == "pitch") return n == 0 ? String ("0") : String (std::abs (n)) + (n > 0 ? " UP" : " DOWN");
        if (id == "octaves" || id == "repeats" || (id == "length" && kind == notefx::TOXIC)) return String (n);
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
    void copyDown() { const auto s = read(); { const SpinLock::ScopedLockType l (lock); next = s; } fresh = true; }

    CachedValue<float> value[notefx::numKnobs];
    notefx::Engine engine;
    notefx::Settings next;
    SpinLock lock;
    std::atomic<bool> fresh { false }, wantStop { false };
    std::atomic<int> songKey { -1 };
    std::vector<notefx::Ev> in, out;
    tracktion::MidiMessageArray rest;
    double rate = 0, freeBeat = 0, expected = 0;
    bool wasPlaying = false;
};
