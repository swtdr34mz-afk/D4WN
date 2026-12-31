/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `mixfaders`: a controller nobody knows is taught (virtual inputs stand in for the hardware), moves the mixer, goes a bank further,
 * is still known after a restart; a nanoKONTROL2 works at once. And LIVE's clips and scenes into the arrangement */
#pragma once
#include "Session.h"
#include "ClockIn.h"
#include "MixMap.h"
#include "ui/Views.h"

struct FadersTest { static int run (MainView&); };
inline int FadersTest::run (MainView& v)
{
    int fails = 0;
    auto ok = [&] (bool good, const String& what) { std::printf ("faders: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; };
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto pic = [&] (const char* name) { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true);
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); };
    auto& se = v.session; auto& dm = se.engine.getDeviceManager();
    const auto keep1 = Session::controllerSettings().getValue ("mixer"), keep2 = Session::controllerSettings().getValue ("mixerPorts"); const bool keep3 = se.mixPickUp();
    Session::controllerSettings().removeValue ("mixer"); Session::controllerSettings().removeValue ("mixerPorts");

    se.newSong(); wait (300); se.setMode (Session::Mode::pro); v.applyMode();
    for (auto* t : se.tracks()) se.edit->deleteTrack (t);
    for (int i = 0; i < 11; ++i) se.addTrack (nullptr);
    wait (200);
    const String box ("Some Faderbox 8"), nano ("2- nanoKONTROL2");
    for (auto& n : { box, nano }) { [[maybe_unused]] auto r = dm.createVirtualMidiDevice (n); }
    auto there = [&] (const String& n) { for (auto& p : se.midiPorts()) if (p.name == n) return true; return false; };
    for (int i = 0; i < 24 && ! (there (box) && there (nano)); ++i) wait (500);
    if (! ok (there (box) && there (nano), "two controllers are plugged in")) return fails;
    se.mixForgetAllForTest(); se.mixScan();

    /* as the MIDI thread does it: true = not for the tracks */
    auto send = [&] (const String& port, MidiMessage m) { return midiuse::take (midiuse::usual | (midiuse::clockOf (port) + 1) << 8, m); };
    auto cc = [&] (const String& port, int n, int val, int ch = 1) { const bool r = send (port, MidiMessage::controllerEvent (ch, n, val)); se.mixTick(); return r; };
    auto move = [&] (const String& port, int n, int from, int to, int ch = 1) { for (int i = 0; i <= 10; ++i) cc (port, n, from + (to - from) * i / 10, ch); };
    auto vol = [&] (int i) { return te::decibelsToVolumeFaderPosition (se.mixChannels()[i]->getVolumePlugin()->getVolumeDb()); };
    auto near = [] (float a, float b) { return std::abs (a - b) < 0.02f; };

    ok (! cc (box, 70, 40), "before it is taught, its messages go on to the tracks");
    /* one after the other: 8 faders on strange numbers, one of them on another channel */
    const int num[8] = { 12, 13, 14, 15, 80, 81, 82, 7 };
    ok (se.mixCount (mixmap::volume) == 8, "the nanoKONTROL2 has its eight without teaching"); const int own = 8;
    se.mixTeach (mixmap::volume, 0, true); ok (se.mixTeaching(), "TEACH FADERS: it listens");
    cc (box, 99, 64); cc (box, 99, 65); ok (se.mixCount (mixmap::volume) == own, "a knob that only trembles is not taken");
    for (int i = 0; i < 8; ++i) move (box, num[i], 10, 90, i == 7 ? 3 : 1);
    ok (se.mixCount (mixmap::volume) == own + 8, "eight faders moved, eight taught (" + String (se.mixCount (mixmap::volume)) + ")"); move (box, num[2], 90, 30); ok (se.mixCount (mixmap::volume) == own + 8, "the same one again counts once");
    se.mixTeachStop();
    se.mixTeach (mixmap::master); move (box, 90, 0, 60); ok (! se.mixTeaching() && se.mixCount (mixmap::master) == 1, "one for the MASTER, then it stops listening");
    se.mixTeach (mixmap::mute, 0, true); for (int i = 0; i < 3; ++i) { send (box, MidiMessage::noteOn (1, 40 + i, (uint8) 127)); se.mixTick(); send (box, MidiMessage::noteOff (1, 40 + i)); se.mixTick(); } se.mixTeachStop(); ok (se.mixCount (mixmap::mute) == own + 3, "buttons that send notes: MUTE 1 - 3");
    se.mixTeach (mixmap::bankUp); cc (box, 50, 127); cc (box, 50, 0); se.mixTeach (mixmap::bankDown); cc (box, 51, 127); cc (box, 51, 0); ok (se.mixCount (mixmap::bankUp) == 2 && se.mixCount (mixmap::bankDown) == 2, "BANK, both ways");

    /* pick-up: nothing jumps */
    se.setMixPickUp (true); for (auto* t : se.mixChannels()) t->getVolumePlugin()->setVolumeDb (0.0f);
    const float zero = vol (2); ok (cc (box, num[2], 5), "a taught fader's messages are the mixer's alone"); ok (near (vol (2), zero), "a fader far away moves nothing yet (" + String (vol (2), 2) + ")");
    move (box, num[2], 5, 127); ok (near (vol (2), 1.0f), "once it has met the channel, it moves it (" + String (vol (2), 2) + ")"); move (box, num[2], 127, 40); ok (near (vol (2), 40.0f / 127.0f) && near (vol (1), zero) && near (vol (3), zero), "and only this one");
    se.mixChannels()[2]->getVolumePlugin()->setVolumeDb (0.0f); cc (box, num[2], 41); ok (near (vol (2), zero), "moved with the mouse since: it waits again");
    se.setMixPickUp (false); cc (box, num[2], 20); ok (near (vol (2), 20.0f / 127.0f), "pick-up off: it jumps");
    cc (box, num[7], 100, 3); ok (near (vol (7), 100.0f / 127.0f), "the one on another MIDI channel"); ok (! cc (box, num[7], 100, 1), "the same number on channel 1 is not it");
    { auto m = se.edit->getMasterVolumePlugin(); cc (box, 90, 64); ok (near (te::decibelsToVolumeFaderPosition (m->getVolumeDb()), 64.0f / 127.0f), "the MASTER"); m->setVolumeDb (0.0f); }
    { auto* t = se.mixChannels()[1]; auto press = [&] { send (box, MidiMessage::noteOn (1, 41, (uint8) 127)); send (box, MidiMessage::noteOff (1, 41)); se.mixTick(); }; press(); ok (t->isMuted (false), "MUTE 2: pressed and let go between two looks, it counts"); press(); ok (! t->isMuted (false), "MUTE 2 once more"); }

    /* the bank */
    ok (se.mixFaderOf (*se.mixChannels()[2]) == 3 && se.mixFaderOf (*se.mixChannels()[9]) == 0, "fader 3 is channel 3, channel 10 has none");
    cc (box, 50, 127); cc (box, 50, 0); cc (box, num[1], 30); ok (near (vol (9), 30.0f / 127.0f) && near (vol (1), zero) && se.mixFaderOf (*se.mixChannels()[9]) == 2, "BANK: fader 2 is channel 10 now");
    cc (box, 50, 127); cc (box, 50, 0); ok (se.mixFaderOf (*se.mixChannels()[9]) == 2, "no further than there are channels"); cc (box, num[6], 30); ok (true, "a fader without a channel does no harm"); cc (box, 51, 127); cc (box, 51, 0); ok (se.mixFaderOf (*se.mixChannels()[0]) == 1, "and back");
    v.setView (2); wait (300); pic ("faders-mix.png"); v.setView (1); v.track.setLower (TrackView::mixT); wait (300); pic ("faders-small.png");

    /* the nanoKONTROL2, known without teaching */
    ok (cc (nano, 4, 50) && near (vol (4), 50.0f / 127.0f), "nanoKONTROL2: slider 5 at once"); cc (nano, 34, 127); cc (nano, 34, 0); ok (se.mixChannels()[2]->isSolo (false), "nanoKONTROL2: S 3"); se.mixChannels()[2]->setSolo (false); ok (! cc (nano, 16, 50), "nanoKONTROL2: its knobs still go to the selected track");

    /* kept: all let go and read again, as after a restart. Another USB socket is the same device */
    const auto was = se.mixSummary(); se.mixReadAgainForTest(); ok (se.mixSummary() == was && was.contains ("master"), "after a restart: " + se.mixSummary()); ok (cc (box, num[0], 77) && near (vol (0), 77.0f / 127.0f), "and it works");
    se.mixTeach (mixmap::volume, 3); move (box, num[0], 20, 90); ok (se.mixFaderOf (*se.mixChannels()[3]) == 4 && se.mixFaderOf (*se.mixChannels()[0]) == 1 && cc (box, num[0], 50) && near (vol (3), 50.0f / 127.0f), "taught anew: the first fader is channel 4's (channel 1 keeps the nanoKONTROL2's)");
    se.mixForget(); ok (se.mixCount() == 0 && ! cc (box, num[1], 50), "FORGET ALL: its messages are the tracks' again");
    { auto put = [] (const char* k, const String& x) { if (x.isEmpty()) Session::controllerSettings().removeValue (k); else Session::controllerSettings().setValue (k, x); }; put ("mixer", keep1); put ("mixerPorts", keep2); se.setMixPickUp (keep3); se.mixReadAgainForTest(); }

    /* LIVE into the arrangement */
    auto* a = se.mixChannels()[0]; auto* b = se.mixChannels()[1]; auto& ts = se.edit->tempoSequence;
    auto slotClip = [&] (te::AudioTrack& t, int scene, double beats, bool loop) { auto& l = t.getClipSlotList(); l.ensureNumberOfSlots (scene + 1); auto c = te::insertMIDIClip (*l.getClipSlots()[scene], { te::TimePosition(), ts.toTime (te::BeatPosition::fromBeats (beats)) });
        c->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr); if (loop) c->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (beats) }); return c; };
    auto c1 = slotClip (*a, 0, 4, true); auto c2 = slotClip (*b, 0, 16, true);
    auto from = [&] (te::Clip* c) { return ts.toBeats (c->getPosition().getStart()).inBeats(); }; auto len = [&] (te::Clip* c) { return ts.toBeats (c->getPosition().getEnd()).inBeats() - from (c); };
    double at = se.slotsToArrangement ({ c1.get() }, 5.0); ok (at == 8.0 && a->getClips().size() == 1 && std::abs (from (a->getClips()[0]) - 8.0) < 0.01 && c1->getClipSlot() != nullptr && c1->getTrack() == a, "a clip goes to the next bar line, the one in LIVE stays");
    at = se.slotsToArrangement ({ c1.get() }, 5.0); ok (at == 12.0, "something there already: behind it (" + String (at) + ")");
    at = se.slotsToArrangement ({ c1.get(), c2.get() }, 0.0); ok (at == 16.0 && b->getClips().size() == 1 && std::abs (from (b->getClips()[0]) - 16.0) < 0.01 && std::abs (len (b->getClips()[0]) - 16.0) < 0.01, "a scene: all tracks from one bar on (" + String (at) + ")");
    ok (std::abs (len (a->getClips().getLast()) - 16.0) < 0.01, "its short loop goes round until the long one ends (" + String (len (a->getClips().getLast())) + ")");
    se.edit->getUndoManager().undo(); ok (a->getClips().size() == 2 && b->getClips().isEmpty(), "one UNDO takes the scene back");
    std::printf ("faders: %s\n", fails == 0 ? "ok" : "FAILED"); std::fflush (stdout);
    return fails;
}
