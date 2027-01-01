/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `inputs`: real synths beside the computer, on a sound card that is not there (TestCard.h). They sound through audio tracks
 * and through an EXTERNAL SYNTH while the song stands still or plays and somebody picks one track after the other: the sound that comes
 * in must not miss a sample. And the card "which input is it" on a big interface. */
#pragma once
#include "TestCard.h"
#include "TestCrackle.h"
#include "ui/Views.h"

inline int testInputs (MainView& v, const StringArray&)
{
    int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&fails] (bool good, const String& what) { std::printf ("inputs: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; };
    auto& se = v.session;
    using Out = te::MidiOutputDevice;
    const String take5 ("Take 5 MIDI 1");
    Out::d4wnEars = [take5] (Out& d, const MidiMessage& m) { if (d.getName() == take5) TestCard::synth().midi (m); };
    Out::d4wnStandIns = { take5 };
    se.engine.getPluginManager().createBuiltInType<CrackleTest::Late>();
    ok (TestCard::plugIn (se.engine), "the test's sound card runs"); wait (400);
    se.engine.getDeviceManager().rescanMidiDeviceList(); wait (600);
    for (auto* t : se.tracks()) t->setMute (true);
    const auto ins = se.audioInputs();
    auto* in1 = se.addAudioTrack (false); in1->setName ("SYNTH IN"); se.setMonitor (*in1, Session::monitorOn);
    auto* a = se.addTrack (nullptr); auto* b = se.addTrack (nullptr);
    TestCard::mic() = 0.3f; wait (600);

    auto sweep = [&] (const String& how, std::function<void()> go)
    {
        TestCard::heard().clear(); TestCard::heard().reserve (48000 * 60); TestCard::keep() = true;
        go(); wait (300); TestCard::keep() = false; wait (20);
        const auto& x = TestCard::heard(); int breaks = 0, gone = 0; size_t last = 0;
        IIRFilter h[4]; for (auto& q : h) q.setCoefficients (IIRCoefficients::makeHighPass (TestCard::rate, 6000.0, 0.7));
        float top = 0, edge = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            float y = x[i]; top = jmax (top, std::abs (y)); gone += y == 0.0f ? 1 : 0;
            for (auto& q : h) y = q.processSingleSampleRaw (y);
            if (i > 4000) { edge = jmax (edge, std::abs (y)); if (std::abs (y) > 0.002f && i - last > 2000) { ++breaks; last = i; } }
        }
        ok (top > 0.02f && breaks == 0, how + ": " + String (breaks) + " breaks, hardest edge " + String (Decibels::gainToDecibels (edge / jmax (1.0e-6f, top)), 0) + " dB, " + String (gone) + " samples of nothing in " + String ((double) x.size() / TestCard::rate, 1) + " s");
    };
    auto around = [&] { for (int k = 0; k < 8; ++k) { se.selectTrack (k % 3 == 0 ? a : k % 3 == 1 ? in1 : b); wait (180); } };
    auto& tr = se.edit->getTransport();
    sweep ("nothing done", [&] { wait (1500); });
    sweep ("stopped, tracks picked", around);
    se.startPlay(); wait (500);
    sweep ("playing, nothing done", [&] { wait (1500); });
    sweep ("playing, tracks picked", around);
    {   /* a late instrument: everybody else is held back */
        auto p = se.edit->getPluginCache().createNewPlugin (CrackleTest::Late::xmlTypeName, {}); dynamic_cast<CrackleTest::Tone*> (p.get())->hz = 110;
        if (auto* own = instrumentOf (*b)) own->deleteFromParent();
        b->pluginList.insertPlugin (p, 0, nullptr); wait (600);
    }
    sweep ("playing, one late, nothing done", [&] { wait (1500); });
    sweep ("playing, one late, tracks picked", around);
    se.stopPlay(); wait (400);
    sweep ("stopped, one late, tracks picked", around);
    /* the same as an EXTERNAL SYNTH */
    in1->setMute (true);
    const auto desc = Session::externalDesc (take5);
    auto* ext = se.addTrack (&desc);
    if (ok (ext != nullptr, "an external synth"))
    {
        se.setHardwareIn (*ext, ins[0]); wait (800);
        auto picks = [&] { for (int k = 0; k < 8; ++k) { se.selectTrack (k % 3 == 0 ? a : k % 3 == 1 ? ext : b); wait (180); } };
        sweep ("external synth, stopped, nothing done", [&] { wait (1500); });
        sweep ("external synth, stopped, tracks picked", picks);
        se.setExternalMs (*ext, 12.0); wait (500); se.startPlay(); wait (500);
        sweep ("external synth, 12 ms late, playing, tracks picked", picks);
        se.stopPlay(); wait (300);
    }
    /* a drum machine hangs on D4WN's clock while somebody picks tracks: a tick that is missing, and it stays behind for the rest of the song */
    {
        auto& synth = TestCard::synth(); se.setBpm (120); tr.looping = false; se.setClockOut (take5, true); wait (200);
        for (bool picks : { false, true })
        {
            tr.setPosition ({}); synth.clear(); se.startPlay(); wait (700);
            for (int k = 0; k < 24; ++k) { if (picks) se.selectTrack (k % 3 == 0 ? a : k % 3 == 1 ? in1 : b); wait (170); }
            const double beats = se.edit->tempoSequence.toBeats (tr.getPosition()).inBeats();
            std::vector<std::pair<double, MidiMessage>> got; { const ScopedLock l (synth.lock); got = synth.got; }
            int ticks = 0, again = 0; double last = 0, gap = 0;
            for (auto& g : got)
            {
                if (g.second.isMidiClock()) { if (ticks > 0) gap = jmax (gap, g.first - last); last = g.first; ++ticks; }
                else if (ticks > 0 && (g.second.isMidiContinue() || g.second.isMidiStart() || g.second.isMidiStop() || g.second.isSongPositionPointer())) ++again;
            }
            se.stopPlay(); wait (300);
            ok (again == 0 && gap < 150.0 && std::abs (ticks - beats * 24.0) < 5.0, String (picks ? "clock, tracks picked: " : "clock, nothing done: ") + String (ticks) + " ticks in " + String (beats, 2) + " beats, longest gap " + String (gap, 1) + " ms, told " + String (again) + " times where it is");
        }
        se.setClockOut (take5, false);
    }
    /* recording ready: R on */
    in1->setMute (false); se.setArmed (*in1, true); wait (400);
    sweep ("R on, tracks picked", around);
    se.setArmed (*in1, false);
    /* the card "which input is it" on a big interface: the pairs are one click away, and nothing is out of reach */
    {
        for (auto* t : { in1 }) if (se.isArmed (*t)) se.setArmed (*t, false);
        const auto was = ins[0]; TestCard::inputs() = 32; TestCard::plugIn (se.engine); wait (400);
        v.askInput (*in1); wait (200);
        if (ok (v.newTrack != nullptr, "32 inputs: the card asks"))
        {
            auto& n = *v.newTrack; auto shot = [&] (const String& name) { FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (v.createComponentSnapshot (v.getLocalBounds()), os); };
            for (bool pairs : { false, true })
            {
                n.showPairs (pairs); wait (150); shot (pairs ? "inputs-stereo.png" : "inputs-mono.png"); bool right = true;
                for (int i = 0; i < n.numInputs(); ++i) right = right && se.isMonoInput (n.inputName (i)) != pairs;
                ok (right && n.numInputs() == (pairs ? 16 : 32) && n.misfit().isEmpty(), String (pairs ? "STEREO: " : "MONO: ") + String (n.numInputs()) + " inputs " + n.misfit());
            }
            n.pick (3); ok (! se.isMonoInput (se.inputOf (*in1)) && se.inputOf (*in1) == n.inputName (3), "a pair picked: " + se.inputOf (*in1));
            n.keyPressed (KeyPress (KeyPress::escapeKey)); wait (150);
        }
        TestCard::inputs() = 2; TestCard::plugIn (se.engine); wait (400); se.setInput (*in1, was); wait (200);
    }
    TestCard::mic() = 0.0f; tr.stop (false, true); wait (200);
    return fails;
}
