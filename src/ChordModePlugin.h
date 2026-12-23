/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* CHORD MODE on a track: sits before the instrument and turns the keys into chords (under the split) and into a
 * melody that follows the chord (above it). See ChordMode.h. */
#pragma once
#include "Common.h"
#include "ChordMode.h"
#include "Surface.h"
#include "MidiCapture.h"

class ChordModePlugin : public te::Plugin
{
public:
    explicit ChordModePlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~ChordModePlugin() override { notifyListenersOfDeletion(); }

    static const char* getPluginName() { return "D4WN Chord Mode"; }
    static inline const char* xmlTypeName = "d4wnChordMode";
    String getName() const override { return "CHORD MODE"; }
    String getPluginType() override { return xmlTypeName; }
    String getShortName (int) override { return "CHORD"; }
    String getSelectableDescription() override { return "D4WN chord mode"; }
    bool takesMidiInput() override { return true; }
    bool takesAudioInput() override { return true; }
    bool producesAudioWhenNoAudioInput() override { return false; }
    int getNumOutputChannelsGivenInputs (int n) override { return n; }
    te::Plugin::BusLayout getBusses() const override { return te::Plugin::BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo&) override { refs.fill (0); for (auto& o : outs) o.clear(); }
    void deinitialise() override {}
    void reset() override {}

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        auto& sh = chordmode::Shared::get();
        if (fc.bufferForMidiMessages == nullptr) return;
        auto& midi = *fc.bufferForMidiMessages;
        in.clear();
        in.copyFrom (midi);
        midi.clear();
        const bool chordsOn = sh.on.load();
        if (! chordsOn && anyHeld) releaseAll (midi, 0.0);
        /* a pad clicked in the UI: like a key under the split */
        if (const int pe = sh.padEvent.exchange (0); pe != 0)
        {
            const int slot = std::abs (pe) - 1, key = 1000 + slot;   /* a key number no keyboard has */
            if (pe > 0) chordOn (midi, key, slot, 100, 0.0); else keyOff (midi, key, 0.0);
        }
        /* MIDI CAPTURE: every live note is kept, REC or not (MidiCapture.h) */
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const double songSec = fc.isPlaying ? fc.editTime.getStart().inSeconds() : -1.0;
        keepMs = nowMs; keepSong = songSec;
        auto keep = [this] (double t, uint8_t st, uint8_t d1, uint8_t d2) { keepIt (t, st, d1, d2); };
        for (auto& m : in)
        {
            const double t = m.getTimeStamp();
            if (! sh.isLive (m.mpeSourceID)) { midi.add (m); continue; }   /* a clip's notes: as written */
            /* the plugged-in controller (Surface.h): knobs go to the selected track's knobs, pads to its drums */
            auto& surf = surface::Shared::get();
            if (m.getRawDataSize() >= 1 && m.getRawDataSize() <= 3)
                surf.monitor (m.mpeSourceID, m.getRawData()[0], m.getRawDataSize() > 1 ? m.getRawData()[1] : 0, m.getRawDataSize() > 2 ? m.getRawData()[2] : 0);
            if (m.isController() && surf.knob (m.mpeSourceID, m.getChannel(), m.getControllerNumber(), m.getControllerValue())) continue;
            if (m.isSysEx() && surf.mmc (m.mpeSourceID, m.getRawData(), m.getRawDataSize())) continue;
            if ((m.isNoteOn() || m.isNoteOff()) && surf.clipPad (m.mpeSourceID, m.getNoteNumber(), m.isNoteOn())) continue;
            if (m.isNoteOn() || m.isNoteOff())
                if (const int to = surf.pad (m.mpeSourceID, m.getChannel(), m.getNoteNumber()); to >= 0 && to < 128)
                {
                    keep (t, m.isNoteOn() ? 0x90 : 0x80, (uint8_t) to, m.isNoteOn() ? m.getVelocity() : 0);
                    midi.addMidiMessage (m.isNoteOn() ? juce::MidiMessage::noteOn (1, to, m.getVelocity()) : juce::MidiMessage::noteOff (1, to), t, {});
                    continue;
                }
            /* the controller's DAW port: its buttons are done above, its notes (pad lights, buttons) play nothing -
               but its knobs, passed on (KNOBS: to the plugin), reach the plugin as CCs on channel 1 (its MIDI learn) */
            if (m.isController()) sh.lastKnob = juce::Time::getMillisecondCounter();
            if (sh.isDaw (m.mpeSourceID) || surf.dawPort (m.mpeSourceID))
            {
                if (m.isController() && surf.passKnobs.load() && surf.isKnob (m.getControllerNumber()))
                    midi.addMidiMessage (juce::MidiMessage::controllerEvent (1, m.getControllerNumber(), m.getControllerValue()), t, {});
                continue;
            }
            /* CHORD MODE: STEP, CAPTURE and LIVE take down what is heard, not the key that made it (heard(), below) */
            const bool asChord = chordsOn && chordsHere && (m.isNoteOn() || m.isNoteOff());
            if (! asChord && (m.isNoteOn() || m.isNoteOff())) surf.note (m.isNoteOn() ? 0x90 : 0x80, m.getNoteNumber(), m.isNoteOn() ? m.getVelocity() : 0);
            /* a key or knob mapped to a PERFORM pad: it holds the pad, the instrument never hears it */
            int code = 0;
            if (m.isNoteOn() || m.isNoteOff()) code = 0x100 | m.getNoteNumber();
            else if (m.isController()) code = 0x200 | m.getControllerNumber();
            if (code != 0 && (m.isNoteOn() || (m.isController() && m.getControllerValue() > 63))) { sh.lastLive = code; sh.liveCount.fetch_add (1); }
            bool mapped = false;
            for (size_t k = 0; k < sh.padMap.size(); ++k)
                if (code != 0 && sh.padMap[k].load() == code)
                {
                    mapped = true;
                    sh.padHeld[k] = m.isNoteOn() || (m.isController() && m.getControllerValue() > 63);
                }
            if (mapped) continue;
            if (m.getRawDataSize() == 3 && ! asChord) keep (t, m.getRawData()[0], m.getRawData()[1], m.getRawData()[2]);
            if (! chordsOn || ! chordsHere) { midi.add (m); continue; }
            if (m.isNoteOn())
            {
                const int n = m.getNoteNumber();
                if (n < sh.split.load())
                {
                    const int slot = chordmode::slotOf (n, sh.split.load());
                    if (slot >= 0) chordOn (midi, n, slot, m.getVelocity(), t);
                }
                else
                {
                    const auto& set = sh.set();
                    const int p = chordmode::follow (n, set.chords[(size_t) sh.current.load()], set.key, set.minor, sh.followMode.load());
                    play (midi, n, { p }, m.getVelocity(), m.getChannel(), t);
                }
            }
            else if (m.isNoteOff()) keyOff (midi, m.getNoteNumber(), t);
            else if (m.isAllNotesOff() || m.isAllSoundOff()) { releaseAll (midi, t); midi.add (m); }
            else midi.add (m);
        }
    }

private:
public:
    bool chordsHere = true;   /* false on the BEAT track: there it only does pads and knobs */
private:
    tracktion::MidiMessageArray in;
    std::array<uint8_t, 128> refs {};
    std::array<std::vector<int>, 1008> outs;   /* what each key (0..127, pads 1000..1007) is playing */
    bool anyHeld = false;

    double keepMs = 0, keepSong = -1;          /* this block's time, for MIDI CAPTURE */
    void keepIt (double t, uint8_t st, uint8_t d1, uint8_t d2)
    {
        if (midicap::wanted (st, d1)) midicap::Shared::get().add (keepMs + t * 1000.0, keepSong < 0 ? -1.0 : keepSong + t, st, d1, d2);
    }
    /* a note CHORD MODE plays, for everyone who writes along */
    void heard (int status, int p, int vel, double t, bool step = true)
    {
        if (step) surface::Shared::get().note (status, p, vel);
        keepIt (t, (uint8_t) status, (uint8_t) p, (uint8_t) vel);
    }

    void chordOn (tracktion::MidiMessageArray& midi, int key, int slot, int vel, double t)
    {
        surface::Shared::get().note (surface::newChord, 0, 0);   /* STEP: a chord of its own, also while the one before is still held */
        auto& sh = chordmode::Shared::get();
        sh.current = slot;
        sh.lastPressed = slot;
        sh.pressCount.fetch_add (1);
        const auto notes = chordmode::voice (sh.set().chords[(size_t) slot], sh.centre.load(), sh.wide.load(), sh.bass.load());
        play (midi, key, notes, vel, 1, t);
    }

    void play (tracktion::MidiMessageArray& midi, int key, const std::vector<int>& notes, int vel, int ch, double t)
    {
        if (key < 0 || key >= (int) outs.size()) return;
        keyOff (midi, key, t);
        for (int p : notes)
        {
            if (p < 0 || p > 127) continue;
            ch = 1;
            if (refs[(size_t) p]++ > 0) { midi.addMidiMessage (juce::MidiMessage::noteOff (ch, p), t, {}); heard (0x80, p, 0, t, false); }   /* the same note again: restart it */
            heard (0x90, p, jlimit (1, 127, vel), t);
            midi.addMidiMessage (juce::MidiMessage::noteOn (ch, p, (juce::uint8) jlimit (1, 127, vel)), t, {});
            outs[(size_t) key].push_back (p);
        }
        anyHeld = true;
    }

    void keyOff (tracktion::MidiMessageArray& midi, int key, double t)
    {
        if (key < 0 || key >= (int) outs.size()) return;
        for (int p : outs[(size_t) key])
            if (refs[(size_t) p] > 0 && --refs[(size_t) p] == 0) { midi.addMidiMessage (juce::MidiMessage::noteOff (1, p), t, {}); heard (0x80, p, 0, t); }
        outs[(size_t) key].clear();
    }

    void releaseAll (tracktion::MidiMessageArray& midi, double t)
    {
        for (int k = 0; k < (int) outs.size(); ++k) keyOff (midi, k, t);
        anyHeld = false;
    }
};
