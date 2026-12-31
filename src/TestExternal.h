/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `external`: an external synth from the menu to the finished export, on a sound card and a synth that are not there
 * (TestCard.h). In every build, on Linux and Windows. `extpics`: pictures of the panel and the inspector in the working folder. */
#pragma once
#include "TestCard.h"
#include "ui/Views.h"
#include "ui/CyberAlert.h"
#include "Copycat.h"

Component* externalPanel (Component&);                 /* BeatView.cpp */
bool d4wnCopyGuarded (char* to, const void* from, unsigned int n);     /* WinGpu.cpp */
bool externalTest (Component& panel, const String& what, String* answer);
bool startCardTest (MainView&, bool click);            /* MainView.cpp */

inline int testExternal (MainView& v, const StringArray& args)
{
    int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&fails] (bool good, const String& what) { std::printf ("external: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; };
    auto picture = [&args] (Component& c, const String& name, Rectangle<int> r, float scale = 1.0f) {
        if (! args.contains ("extpics")) return;
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
        PNGImageFormat().writeImageToStream (c.createComponentSnapshot (r, true, scale), os); };
    auto& se = v.session; auto& dm = se.engine.getDeviceManager();
    using Out = te::MidiOutputDevice;
    const String take5 ("Take 5 MIDI 1"), box ("MiniNova"), daw ("Launchkey Mini MK4 37 DAW In");
    auto& synth = TestCard::synth();

    Out::d4wnEars = [take5] (Out& d, const MidiMessage& m) { if (d.getName() == take5) TestCard::synth().midi (m); };
    Out::d4wnStandIns = { take5, box, daw };
    ok (TestCard::plugIn (se.engine), "the test's sound card runs");
    auto until = [&] (std::function<bool()> f, int ms = 12000) { for (int i = 0; i < ms / 50; ++i) { if (f()) return true; wait (50); } return f(); };
    dm.rescanMidiDeviceList();
    ok (until ([&] { return se.midiOutputs().contains (take5) && se.midiOutputs().contains (daw); }), "its MIDI ports are there");
    ok (se.externalPorts().contains (take5) && se.externalPorts().contains (box) && ! se.externalPorts().contains (daw), "offered: both synths, not the controller's own port");

    /* a track of it */
    const int before = se.tracks().size();
    const auto desc = Session::externalDesc (take5);
    auto* t = se.addTrack (&desc);
    openNew (t); wait (400);
    ok (t != nullptr && t->getName() == "TAKE 5" && Session::isHardware (*t) && Session::isInstrumentTrack (*t) && se.channelSetting (*t) == 1 && se.externalIsThere (*t) && ! se.externalHears (*t), "+ TRACK > External synth: TAKE 5, channel 1, only notes so far");
    if (t == nullptr) return ++fails;
    ok (se.canPrint (*t) == false && se.takesNoteFx (*t), "it counts as an instrument: NOTE FX yes, PRINT no");
    auto* panel = externalPanel (v);
    ok (panel != nullptr, "its panel opened down below");
    auto on = [&synth] (int from = 0) { const ScopedLock l (synth.lock); std::vector<std::pair<double, MidiMessage>> x; for (size_t i = (size_t) from; i < synth.got.size(); ++i) if (synth.got[i].second.isNoteOn()) x.push_back (synth.got[i]); return x; };
    auto off = [&synth] { const ScopedLock l (synth.lock); std::vector<std::pair<double, MidiMessage>> x; for (auto& g : synth.got) if (g.second.isNoteOff()) x.push_back (g); return x; };
    auto play = [&] (int channel, int note) { synth.clear(); t->injectLiveMidiMessage (MidiMessage::noteOn (channel, note, (uint8) 100), {}); wait (250); t->injectLiveMidiMessage (MidiMessage::noteOff (channel, note), {}); wait (250); };

    /* a key: without any sound input, on the channel of the track */
    wait (600);
    play (1, 60); ok (on().size() == 1 && off().size() == 1 && on()[0].second.getChannel() == 1, "a key without a sound input: the note goes out and ends (" + String (on().size()) + " on, " + String (off().size()) + " off)");
    se.setChannel (*t, 5); wait (100); play (1, 62); ok (on().size() == 1 && on()[0].second.getChannel() == 5 && off().size() == 1 && off()[0].second.getChannel() == 5, "channel 5: the same key goes out on 5");
    se.setChannel (*t, 0); wait (100); play (3, 64); ok (on().size() == 1 && on()[0].second.getChannel() == 3, "AS IT IS PLAYED: a key on 3 stays on 3 (MPE)");
    se.setChannel (*t, 1);

    /* four beats, round and round: every note is there and as long as it was written, nothing hangs */
    se.setBpm (120);
    auto* c = se.addClip (*t, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (4));
    for (int i = 0; i < 4; ++i) c->getSequence().addNote (60 + i, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
    auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence;
    tr.setLoopRange (ts.toTime (te::BeatRange (te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (4)))); tr.looping = true;
    for (int go = 1; go <= 3; ++go)      /* real time: a build machine that stood still for 400 ms once held back a whole release. A fault of D4WN is there every time */
    {
        synth.clear(); tr.setPosition ({}); se.startPlay(); wait (6600); se.stopPlay(); wait (400);
        const auto a = on(), b = off();
        double shortest = 1.0e9, worst = 0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            for (auto& x : b) if (x.first >= a[i].first && x.second.getNoteNumber() == a[i].second.getNoteNumber()) { if (i + 1 < a.size()) shortest = jmin (shortest, x.first - a[i].first); break; }
            if (i > 0) worst = jmax (worst, std::abs (a[i].first - a[i - 1].first - 500.0));
        }
        if (go < 3 && ! (a.size() >= 12 && a.size() <= 14 && shortest > 200.0 && shortest < 300.0 && worst < 25.0)) { std::printf ("external: once more, a note was %.1f ms off (%d notes)\n", worst, (int) a.size()); continue; }
        ok (a.size() >= 12 && a.size() <= 14, "three rounds of a loop: " + String (a.size()) + " notes");
        ok (shortest > 200.0 && shortest < 300.0, "the first note of a round is not cut off: the shortest is " + String (shortest, 0) + " ms of 250");
        ok (worst < 25.0, "a note every 500 ms, never more than " + String (worst, 1) + " ms off");
        if (b.size() < a.size()) { const ScopedLock l (synth.lock); for (size_t i = synth.got.size() > 8 ? synth.got.size() - 8 : 0; i < synth.got.size(); ++i) std::printf ("external:      %.1f ms  %s\n", synth.got[i].first - a[0].first, synth.got[i].second.getDescription().toRawUTF8()); }
        ok (b.size() >= a.size(), "STOP: nothing hangs (" + String (a.size()) + " on, " + String (b.size()) + " off)");
        break;
    }
    /* a key that is down while something happens: it always ends, on the channel it began on */
    {
        auto ends = [&] (const String& what, std::function<void()> f) {
            synth.clear(); t->injectLiveMidiMessage (MidiMessage::noteOn (1, 64, (uint8) 100), {}); wait (200); f(); wait (500);
            const auto a = on(), b = off();
            bool ended = false; for (auto& x : b) ended = ended || (a.size() == 1 && x.second.getNoteNumber() == 64 && x.second.getChannel() == a[0].second.getChannel());
            ok (ended, what + ": the note ends (" + String (a.size()) + " on, " + String (b.size()) + " off)"); };
        ends ("a jump in the song", [&] { tr.setPosition (te::TimePosition::fromSeconds (1.0)); });
        ends ("the track is muted", [&] { t->setMute (true); });
        synth.clear(); t->injectLiveMidiMessage (MidiMessage::noteOn (1, 65, (uint8) 100), {}); wait (200); t->injectLiveMidiMessage (MidiMessage::noteOff (1, 65), {}); wait (100); ok (on().empty(), "muted it gets no notes"); t->setMute (false); wait (200);
        ends ("the channel is changed, then the key goes up", [&] { se.setChannel (*t, 4); wait (100); t->injectLiveMidiMessage (MidiMessage::noteOff (1, 64), {}); }); se.setChannel (*t, 1); wait (100);
        ends ("the synth is switched off", [&] { se.hardwareOf (*t)->setEnabled (false); }); se.hardwareOf (*t)->setEnabled (true); wait (400);
        ends ("another port", [&] { se.setHardwareOut (*t, box); }); se.setHardwareOut (*t, take5); wait (400);
    }
    /* its clock on the same port */
    se.setClockOut (take5, true); synth.clear(); tr.setPosition ({}); se.startPlay(); wait (1100); se.stopPlay(); wait (200); se.setClockOut (take5, false);
    {
        const ScopedLock l (synth.lock); int ticks = 0, starts = 0, stops = 0, n = 0;
        for (auto& g : synth.got) { ticks += g.second.isMidiClock() ? 1 : 0; starts += g.second.isMidiStart() ? 1 : 0; stops += g.second.isMidiStop() ? 1 : 0; n += g.second.isNoteOn() ? 1 : 0; }
        ok (ticks > 40 && ticks < 62 && starts == 1 && stops == 1 && n >= 2, "clock and notes on one port: " + String (ticks) + " ticks in a second, " + String (starts) + " START, " + String (stops) + " STOP, " + String (n) + " notes");
    }
    tr.looping = false; tr.setPosition ({});
    ok (se.unheardExternals().size() == 1, "an export would miss it");
    v.exportDialog (false); wait (200);
    ok (CyberAlert::current() != nullptr, "and says so before"); 
    if (auto* a = CyberAlert::current()) { picture (*a, "external-alert.png", a->getLocalBounds()); a->keyPressed (KeyPress (KeyPress::escapeKey)); } wait (200);

    /* its sound comes in */
    const auto ins = se.audioInputs();
    ok (! ins.isEmpty(), "sound inputs: " + ins.joinIntoString (", "));
    se.setHardwareIn (*t, ins[0]); wait (800);
    ok (se.externalHears (*t), "SOUND IN: " + ins[0]);
    if (auto* m = t->getLevelMeterPlugin())
    {
        te::LevelMeasurer::Client cl; m->measurer.addClient (cl); wait (300); cl.getAndClearAudioLevel (0); cl.getAndClearAudioLevel (1);
        t->injectLiveMidiMessage (MidiMessage::noteOn (1, 60, (uint8) 100), {}); float db = -100;
        for (int i = 0; i < 12; ++i) { wait (40); db = jmax (db, cl.getAndClearAudioLevel (0).dB, cl.getAndClearAudioLevel (1).dB); }
        t->injectLiveMidiMessage (MidiMessage::noteOff (1, 60), {}); m->measurer.removeClient (cl);
        ok (db > -30.0f && db < 0.0f, "a key is heard on its channel: " + String (db, 1) + " dB");
    }
    /* MEASURE */
    for (double ms : { 23.0, 6.0 })
    {
        synth.answer = ms; wait (200);
        se.measureExternal (*t); ok (se.externalJob != nullptr, "MEASURE runs");
        until ([&] { return se.externalJob == nullptr; }, 15000); wait (300);
        ok (std::abs (se.externalMs (*t) - ms) < 4.0, "a synth that answers after " + String (ms, 0) + " ms: MEASURE says " + String (se.externalMs (*t), 1));
    }
    /* RECORD ITS SOUND: the notes stand where they were written */
    {
        const double asked = se.externalMs (*t);
        tr.looping = true;
        bool then = false;
        se.recordExternals ({ t }, [&then] { then = true; });
        ok (se.externalJob != nullptr && tr.isPlaying() && ! tr.looping.get(), "RECORD: the song plays from the start, once");
        if (panel != nullptr) { wait (900); picture (*panel, "external-recording.png", panel->getLocalBounds()); }
        until ([&] { return then; }, 15000); wait (300);
        ok (then && se.externalJob == nullptr && ! tr.isPlaying() && tr.looping.get(), "it ends by itself, and what comes after it goes on");
        tr.looping = false;
        auto* snd = se.externalSound (*t);
        ok (snd != nullptr && t->isMuted (false) && ! snd->isMuted (false) && snd->getClips().size() == 1 && ! Session::isInstrumentTrack (*snd) && snd->getName() == "TAKE 5 SOUND", "its sound is on a track of its own, the synth is muted");
        if (snd != nullptr && snd->getClips().size() == 1)
        {
            auto* w = dynamic_cast<te::WaveAudioClip*> (snd->getClips()[0]);
            AudioFormatManager fm; fm.registerBasicFormats();
            std::unique_ptr<AudioFormatReader> r (w != nullptr ? fm.createReaderFor (w->getCurrentSourceFile()) : nullptr);
            StringArray at; double worst = 0; int n = 0;
            if (r != nullptr)
            {
                AudioBuffer<float> b (jmax (1, (int) r->numChannels), (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, true);
                int quiet = 10000;
                for (int i = 0; i < b.getNumSamples(); ++i) { if (std::abs (b.getSample (0, i)) > 0.05f) { if (quiet > 4000) { const double ms = i / r->sampleRate * 1000.0; at.add (String (ms, 1)); worst = jmax (worst, std::abs (ms - 500.0 * n)); ++n; } quiet = 0; } else ++quiet; }
            }
            ok (n == 4 && worst < 5.0, "four notes in the file, at " + at.joinIntoString (", ") + " ms (asked for " + String (asked, 1) + ")");
        }
        ok (se.unheardExternals().isEmpty(), "an export misses nothing any more");
        wait (300); if (panel != nullptr) { picture (*panel, "external-recorded.png", panel->getLocalBounds()); String s; externalTest (*panel, "outside", &s); ok (s.isEmpty(), "panel with a recording: every word fits " + s); }
        if (panel != nullptr) { ok (externalTest (*panel, "LIVE", nullptr) && ! t->isMuted (false) && snd != nullptr && snd->isMuted (false), "LIVE: the synth again"); ok (externalTest (*panel, "RECORDED", nullptr) && t->isMuted (false), "RECORDED: its sound"); se.stepBack(); se.stepBack(); wait (100); ok (t->isMuted (false), "both on the UNDO list"); }
        { const int n = se.tracks().size(); se.setExternalLive (*t, true); se.stepBack(); wait (100); ok (t->isMuted (false) && se.externalSound (*t) == snd && se.tracks().size() == n, "UNDO: LIVE goes back to RECORDED"); }
        se.stepBack(); wait (200); ok (se.externalSound (*t) == nullptr && ! t->isMuted (false), "UNDO after the recording: its track is gone and the synth plays, not silence");
        se.stepBack (true); wait (200); snd = se.externalSound (*t); ok (snd != nullptr && t->isMuted (false), "REDO: both are back");
        const int k = se.tracks().size();
        se.recordExternals ({ t }); wait (700); se.stop(); until ([&] { return se.externalJob == nullptr; }); wait (200);
        ok (se.tracks().size() == k && se.externalSound (*t) == snd && t->isMuted (false), "STOP in the middle: everything as before");
        se.setExternalLive (*t, true);
    }
    /* in time with what D4WN plays itself: a click on every off-beat, its notes on the beats */
    {
        auto* a = se.addAudioTrack();
        const auto f = File::getCurrentWorkingDirectory().getChildFile ("external-click.wav");
        AudioBuffer<float> b (1, 480); for (int i = 0; i < 480; ++i) b.setSample (0, i, 0.4f * std::sin ((float) i * 0.4f + 1.2f) * (1.0f - (float) i / 480.0f));
        f.deleteFile(); if (auto os = f.createOutputStream()) if (auto* w = WavAudioFormat().createWriterFor (os.get(), TestCard::rate, 1, 24, {}, 0)) { os.release(); w->writeFromAudioSampleBuffer (b, 0, 480); delete w; }
        for (int i = 0; i < 4; ++i) a->insertWaveClip ("click", f, { { te::TimePosition::fromSeconds (0.25 + 0.5 * i), te::TimeDuration::fromSeconds (0.01) }, {} }, false);
        c->getSequence().clear (nullptr); for (int i = 0; i < 4; ++i) c->getSequence().addNote (72, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.1), 100, 0, nullptr);
        a->setSolo (true); t->setSolo (true);
        wait (1200); TestCard::heard().clear(); TestCard::heard().reserve (48000 * 6); tr.setPosition ({}); TestCard::keep() = true; se.startPlay(); wait (2400); se.stopPlay(); TestCard::keep() = false; wait (100);
        std::vector<double> at; int quiet = 5000;
        for (size_t i = 0; i < TestCard::heard().size(); ++i) { if (std::abs (TestCard::heard()[i]) > 0.03f) { if (quiet > 2500) at.push_back ((double) i / TestCard::rate * 1000.0); quiet = 0; } else ++quiet; }
        double worst = 0; for (size_t i = 1; i < at.size(); ++i) worst = jmax (worst, std::abs (at[i] - at[i - 1] - 250.0));
        ok (at.size() == 8 && worst < 6.0, "heard together: synth, click, synth ... " + String (at.size()) + " of 8, never more than " + String (worst, 1) + " ms apart from where they should be");
        /* without a sound input the notes wait for D4WN's own sound: they leave the port when the click leaves the card */
        se.setHardwareIn (*t, {}); wait (600); synth.clear(); tr.setPosition ({}); se.startPlay(); wait (900); 
        ok (se.hardwareOf (*t)->d4wnLater.load() > 0.005, "only notes: they wait " + String (se.hardwareOf (*t)->d4wnLater.load() * 1000.0, 1) + " ms for D4WN's own sound"); se.stopPlay(); wait (300);
        ok (on().size() >= 1 && se.hardwareOf (*t)->d4wnLater.load() == 0.0, "stopped nothing waits");
        se.setHardwareIn (*t, ins[0]); se.deleteTrack (a); t->setSolo (false); f.deleteFile();
    }
    /* the cable is pulled, and is back */
    Out::d4wnStandIns = { box, daw }; dm.rescanMidiDeviceList();
    ok (until ([&] { return ! se.externalIsThere (*t); }), "unplugged: it says so"); wait (500);
    ok (se.whatIsMissing().contains ("TAKE 5"), "a song that opens without it says it too");
    if (panel != nullptr) picture (*panel, "external-gone.png", panel->getLocalBounds());
    Out::d4wnStandIns = { take5, box, daw }; dm.rescanMidiDeviceList();
    ok (until ([&] { return se.externalIsThere (*t); }), "plugged in again"); wait (900);
    play (1, 60); ok (on().size() == 1, "and it plays, without a click from you");

    /* the second one, another instrument, undo, the file */
    auto* t2 = se.addTrack (&desc); wait (200);
    ok (t2 != nullptr && se.channelSetting (*t2) == 2, "a second track on the same port: channel 2");
    if (t2 != nullptr) { se.setInstrument (*t2, nullptr); wait (200); ok (! Session::isHardware (*t2) && Session::isInstrumentTrack (*t2), "another instrument on it: it is no external synth any more"); se.setInstrument (*t2, &desc); wait (200); ok (Session::isHardware (*t2), "and back"); se.deleteTrack (t2); }
    { const int n = se.tracks().size(); const auto d2 = Session::externalDesc (Session::anyExternal); auto* t3 = se.addTrack (&d2); wait (200); ok (t3 != nullptr && t3->getName() == "MININOVA", "from the shelf: the port nobody plays on"); se.stepBack(); wait (300); ok (se.tracks().size() == n, "one UNDO takes the whole track back"); }
    se.setChannel (*t, 7); se.selectTrack (t); wait (900);
    {
        auto& i = v.insp(); i.showNow(); wait (200);
        ok (i.externalWords().contains ("TAKE 5") && i.externalWords().contains ("CH 7"), "inspector: " + i.externalWords());
        picture (v, "external-main.png", v.getLocalBounds());
        picture (i, "external-inspector.png", i.getLocalBounds(), 1.5f);
    }
    if ((panel = externalPanel (v)) != nullptr)
    {
        String s; externalTest (*panel, "outside", &s); ok (s.isEmpty(), "panel: every word fits, nothing touches " + s);
        externalTest (*panel, "look", nullptr); wait (200); picture (*panel, "external-panel.png", panel->getLocalBounds()); picture (*panel, "external-panel-2x.png", panel->getLocalBounds(), 2.0f);
    }
    const double ms = se.externalMs (*t);
    const File f = File::getCurrentWorkingDirectory().getChildFile ("external-test.d4wn");
    se.saveTo (f); wait (200); se.newSong(); wait (400);
    ok (se.hardwareTracks().isEmpty(), "a new song has none"); 
    ok (se.load (f), "the song opens again"); wait (900);
    {
        auto h = se.hardwareTracks();
        auto* x = h.size() == 1 ? h[0] : nullptr;
        ok (x != nullptr && x->getName() == "TAKE 5" && se.channelSetting (*x) == 7 && se.externalIsThere (*x) && se.externalHears (*x) && std::abs (se.externalMs (*x) - ms) < 0.01 && se.externalSound (*x) != nullptr, "port, channel, sound input, time and its recorded sound are in the song");
        if (x != nullptr) { t = x; play (1, 60); ok (on().size() == 1 && on()[0].second.getChannel() == 7, "and it plays at once"); }
    }
    f.deleteFile();

    /* RECORD A SYNTH: over to C0PYC4T and back. With D4WN_COPYCAT=<its .vst3> the real one, else what D4WN does of it */
    {
        const StringArray known { "GENERIC CC", "PROPHET REV2", "SEQUENTIAL TAKE 5", "SEQUENTIAL PROPHET 6", "ALESIS ANDROMEDA A6", "MOOG MATRIARCH", "MOOG SUB 37", "WALDORF M", "ARTURIA POLYBRUTE 12", "SEQUENTIAL PROPHET 12", "SEQUENTIAL PROPHET-5 / PROPHET-10", "GENERIC DRUMS", "ELEKTRON DIGITONE II" };
        String wrong;
        for (auto [port, synth] : { std::pair (take5.toRawUTF8(), 2), std::pair ("Prophet 6", 3), std::pair ("Prophet Rev2 MIDI 1", 1), std::pair ("Moog Subsequent 37", 6), std::pair ("PolyBrute 12", 8), std::pair ("Prophet 12 Desktop", 9), std::pair ("Elektron Digitone II", 12),
                                    std::pair ("Moog Matriarch", 5), std::pair ("Waldorf M", 7), std::pair ("Prophet-5", 10), std::pair ("MiniNova", -1), std::pair ("USB MIDI Interface", -1), std::pair ("Moog Minitaur", -1), std::pair ("Launchkey Mini MK4 37 MIDI Out", -1), std::pair ("Microsoft GS Wavetable Synth", -1) })
            if (const int g = copycat::guess (port, known); g != synth) wrong << port << " is " << (g < 0 ? String ("nothing") : known[g]) << "  ";
        ok (wrong.isEmpty(), "the synth by the name of its port " + wrong);

        MemoryBlock chunk; XmlElement xml ("STATE"); xml.createNewChildElement ("SYNTH")->setAttribute ("outPort", ""); AudioProcessor::copyXmlToBinary (xml, chunk); chunk.append ("behind it", 9);
        MemoryBlock state; { XmlElement o ("VST3PluginState"); o.createNewChildElement ("IComponent")->addTextElement (chunk.toBase64Encoding()); AudioProcessor::copyXmlToBinary (o, state); }
        String back;
        const bool wrote = copycat::editState (state, [&] (XmlElement& x) { x.setAttribute ("outPort", String::fromUTF8 ("Größe & \"5\"")); return true; });
        const bool read = copycat::editState (state, [&] (XmlElement& x) { back = x.getStringAttribute ("outPort"); return false; });
        auto o = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()); MemoryBlock c2; if (o != nullptr) c2.fromBase64Encoding (o->getChildByName ("IComponent")->getAllSubText());
        ok (wrote && read && back == String::fromUTF8 ("Größe & \"5\"") && c2.getSize() > 9 && std::memcmp (static_cast<const char*> (c2.getData()) + c2.getSize() - 9, "behind it", 9) == 0, "its state: the port is changed, the rest stays");

        auto isOn = [&dm] (const String& n) { for (int k = 0; k < dm.getNumMidiOutDevices(); ++k) if (auto* d = dm.getMidiOutDevice (k); d != nullptr && d->getName() == n) return d->isEnabled(); return false; };
        ok (isOn (take5) && isOn (box), "both ports are D4WN's");
        se.copycatHas = { take5 }; se.lendPorts (se.copycatHas);
        ok (! isOn (take5) && isOn (box), "one is lent, the other one stays");
        ok (until ([&] { return isOn (take5) && te::IODevice::d4wnLent().isEmpty(); }, 4000), "nobody has it: it comes back by itself");
        wait (300); play (1, 62); ok (on().size() == 1, "and plays again");

        const auto path = SystemStats::getEnvironmentVariable ("D4WN_COPYCAT", {});
        if (path.isNotEmpty())
        {
            OwnedArray<PluginDescription> found; auto& pm = se.engine.getPluginManager();
            for (auto* fm : pm.pluginFormatManager.getFormats()) if (fm->getName() == "VST3") pm.knownPluginList.scanAndAddFile (path, true, found, *fm);
        }
        panel = externalPanel (v);
        if (panel == nullptr) { openNew (t); wait (400); panel = externalPanel (v); }
        ok (panel != nullptr && externalTest (*panel, "plugin page", nullptr), "the page for C0PYC4T");
        wait (2500);
        String out; externalTest (*panel, "outside", &out); ok (out.isEmpty(), "every word fits there " + out);
        const auto one = Session::shortPort (take5);
        if (se.copycatPlugin() == nullptr)
        {
            ok (externalTest (*panel, "has GET C0PYC4T", nullptr) && se.lendToCopycat (*t).contains ("P0RT4L") && isOn (take5), "not installed: P0RT4L, and nothing is touched");
            picture (*panel, "record-none.png", panel->getLocalBounds());
        }
        else
        {
            ok (se.copycatSynths().size() > 10 && se.copycatSynth (*t) == "SEQUENTIAL TAKE 5", "it knows " + String (se.copycatSynths().size()) + " synths, and this one is a " + se.copycatSynth (*t));
            picture (*panel, "record-ready.png", panel->getLocalBounds());
            const int n = se.tracks().size();
            auto inState = [&] (const char* what) { String r; if (auto* p = se.copycatAt (*t)) if (auto* i = p->getAudioPluginInstance()) { MemoryBlock m; i->getStateInformation (m); copycat::editState (m, [&] (XmlElement& x) { r = x.getStringAttribute (what); return false; }); } return r; };
            ok (externalTest (*panel, "OPEN C0PYC4T", nullptr) && se.copycatAt (*t) != nullptr && se.tracks().size() == n + 1, "OPEN C0PYC4T: it has a track beside the synth");
            ok (until ([&] { return inState ("outPort") == take5; }, 4000), "it is set to the synth's port");
            ok (inState ("channel") == "7" && inState ("device").contains ("TAKE 5") && inState ("label").contains ("TAKE 5"), "its channel and the right synth (" + inState ("channel") + ", " + inState ("label") + ")");
            auto* ct = dynamic_cast<te::AudioTrack*> (se.copycatAt (*t)->getOwnerTrack());
            ok (ct != nullptr && se.inputOf (*ct) == ins[0] && se.isArmed (*ct) && ct->pluginList[0] == se.copycatAt (*t), "it hears the synth's sound input, first in its track");
            ok (! isOn (take5) && isOn (box) && ! se.hardwareOf (*t)->isEnabled(), "the port is its own, the synth's track sleeps");
            wait (4000); ok (! isOn (take5), "and stays its own");
            picture (v, "record-window.png", v.getLocalBounds());
            panel = externalPanel (v);
            if (panel == nullptr) { openNew (t); wait (400); panel = externalPanel (v); }
            externalTest (*panel, "outside", &out); ok (out.isEmpty() && externalTest (*panel, "has SHOW C0PYC4T", nullptr), "the panel says so " + out);
            picture (*panel, "record-lent.png", panel->getLocalBounds());

            /* the song is saved like that, closed and opened again */
            se.saveTo (f); wait (200); se.newSong(); 
            ok (until ([&] { return isOn (take5); }, 9000), "another song: the port is back");
            ok (se.load (f), "the song with it opens"); wait (500);
            t = se.hardwareTracks().isEmpty() ? nullptr : se.hardwareTracks()[0];
            ok (t != nullptr && se.copycatAt (*t) != nullptr && until ([&] { return ! isOn (take5); }, 6000) && inState ("outPort") == take5, "and C0PYC4T has the port again");
            if (t != nullptr)
            {
                openNew (t); wait (400);
                se.takeFromCopycat (*t);
                ok (se.copycatAt (*t) == nullptr && se.hardwareOf (*t)->isEnabled() && until ([&] { return isOn (take5); }, 6000), "DONE: its track is gone, the synth has its port");
                wait (600); play (1, 64); ok (on().size() == 1 && on()[0].second.getChannel() == 7, "and plays again");
                /* and the short way: somebody just deletes its track */
                ok (se.lendToCopycat (*t).isEmpty() && until ([&] { return inState ("outPort") == take5 && ! isOn (take5); }, 4000), "once more");
                if (auto* p = se.copycatAt (*t)) se.deleteTrack (dynamic_cast<te::AudioTrack*> (p->getOwnerTrack()));
                ok (until ([&] { return isOn (take5) && se.hardwareOf (*t)->isEnabled(); }, 9000), "its track deleted by hand: the same");
                until ([&] { return se.externalIsThere (*t); }, 2000);
                { const auto what = se.lendToCopycat (*t); ok (what.isEmpty(), "and again " + what); } se.edit->undo();
                ok (se.copycatAt (*t) == nullptr && se.hardwareOf (*t)->isEnabled() && until ([&] { return isOn (take5); }, 9000), "UNDO at once: as if nothing had been");
                wait (600);
            }
            f.deleteFile();
        }
    }
    /* a song goes while a menu with its plugins is open */
    {
        for (int round = 0; round < 2; ++round)
        {
            {
                PopupMenu m;
                for (auto* x : se.tracks()) for (auto* q : x->pluginList) m.addItem (q->getName(), [p = te::Plugin::Ptr (q)] { p->setEnabled (true); });
                m.showMenuAsync (PopupMenu::Options().withTargetScreenArea ({ 200, 200, 10, 10 }));
            }
            wait (150);
            se.newSong(); wait (200);
            ok (! PopupMenu::dismissAllActiveMenus(), "a new song: the old one's menu is gone");
        }
    }

    /* a knob is still held somewhere, its track is gone, and UNDO brings its curve back */
    {
        auto* x = se.addTrack (nullptr); wait (200);
        auto* vol = x != nullptr ? x->getVolumePlugin() : nullptr;
        if (ok (vol != nullptr, "a track with a fader"))
        {
            te::AutomatableParameter::Ptr held (vol->volParam.get());
            auto* um = &se.edit->getUndoManager();
            held->getCurve().addPoint (te::TimePosition::fromSeconds (1.0), 0.5f, 0.0f, um);
            se.edit->getUndoManager().beginNewTransaction ("clear"); held->getCurve().clear (um);
            se.edit->getUndoManager().beginNewTransaction ("track"); se.deleteTrack (x); wait (2500);      /* (the engine frees its plugins after a second) */
            const auto weak = te::makeSafeRef (*held);
            for (int i = 0; i < 3; ++i) { se.edit->undo(); wait (150); }
            ok (weak.get() != nullptr, "UNDO of a curve whose plugin is gone, with the knob still held");
        }
    }

    /* the tile on the start screen, in a big and in a small window */
    {
        const auto was = v.getLocalBounds();
        for (auto [w, h] : { std::pair (1100, 700), std::pair (1600, 1000) })
        {
            v.setSize (w, h); v.askMode(); wait (200);
            ok (startCardTest (v, false), "RECORD A SYNTH has its place on the start screen at " + String (w) + " x " + String (h));
            picture (v, "start-" + String (w) + ".png", v.getLocalBounds());
        }
        v.setSize (was.getWidth(), was.getHeight());
        const bool clicked = startCardTest (v, true); wait (900);
        const auto h = se.hardwareTracks();
        const auto on = h.size() == 1 ? se.hardwareOf (*h[0])->outputDevice.get() : String();
        ok (clicked && se.tracks().size() == 1 && (on == take5 || (on == box && se.copycatPlugin() == nullptr)), "a click: a song with the synth, on the port that C0PYC4T knows (" + on + ")");   /* (never Windows' own little synth) */
        auto* q = externalPanel (v);
        ok (q != nullptr && (externalTest (*q, "has OPEN C0PYC4T", nullptr) || externalTest (*q, "has GET C0PYC4T", nullptr)), "its panel is open on the page for C0PYC4T");
        if (q != nullptr) picture (v, "start-click.png", v.getLocalBounds());
        se.dropFresh();
    }
    ok (se.tracks().size() >= 1, "done");
   #if JUCE_WINDOWS
    /* (tools/engine_patch.cmake, setBinary) a plugin's message whose buffer is not there */
    { char to[64]; ok (! d4wnCopyGuarded (to, reinterpret_cast<const void*> ((pointer_sized_int) 0x10), 64) && d4wnCopyGuarded (to, "0123456789", 10), "a plugin's broken message is refused, D4WN stays"); }
   #endif
    Out::d4wnEars = nullptr; Out::d4wnStandIns.clear();
    std::printf ("external: %s\n", fails == 0 ? "PASSED" : "FAILED");
    return fails;
}
