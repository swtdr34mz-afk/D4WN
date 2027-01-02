/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `audiorec`: a hit on every beat plays, comes back in over a cable (TestCard.h) and is recorded onto an audio track: from the
   start, from the middle, with a count-in, punched in, and round and round in a loop, with every REC mode. What was recorded has to
   lie exactly on what was played, once, and only there. And an EXTERNAL SYNTH recorded part by part */
#pragma once
#include "TestCard.h"
#include "StretchDsp.h"
#include "ui/Views.h"

struct AudioRecTest
{
    MainView& v; Session& se = v.session; int fails = 0;
    bool ok (bool good, const String& what) { std::printf ("audiorec: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    static te::TimePosition sec (double t) { return te::TimePosition::fromSeconds (t); }

    /* what one hears of this track: every hit in its clips that is not muted, at its place in the song */
    std::vector<double> lies (te::AudioTrack& t, String* told = nullptr)
    {
        std::vector<double> out;
        for (auto* c : t.getClips())
        {
            auto* w = dynamic_cast<te::WaveAudioClip*> (c); if (w == nullptr) continue; const auto p = c->getPosition();
            if (told != nullptr) *told << (c->isMuted() ? " (" : " [") << String (p.getStart().inSeconds(), 3) << "-" << String (p.getEnd().inSeconds(), 3) << " off " << String (p.getOffset().inSeconds(), 3) << (c->isMuted() ? ")" : "]");
            if (c->isMuted()) continue;
            std::unique_ptr<AudioFormatReader> r (te::AudioFileUtils::createReaderFor (se.engine, w->getOriginalFile())); if (r == nullptr) continue;
            AudioBuffer<float> b (1, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, false); const auto* x = b.getReadPointer (0); double last = -1;
            for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (x[i]) > 0.1f) { const double at = (double) i / r->sampleRate; if (last < 0 || at - last > 0.1) { const double s = p.getStart().inSeconds() + at - p.getOffset().inSeconds(); if (s > p.getStart().inSeconds() - 0.002 && s < p.getEnd().inSeconds() - 0.002) out.push_back (s); } last = at; }
        }
        std::sort (out.begin(), out.end()); return out;
    }
    static String said (const std::vector<double>& t) { String s; for (double x : t) s << String (x, 3) << " "; if (t.size() > 1) s << "(" << roundToInt ((t[1] - std::round (t[1] * 2.0) / 2.0) * 48000.0) << " samples off) "; return s.trim(); }
    static constexpr double slack = 0.02;      /* external synths: their notes go out by the clock of the computer, and a busy one is a few ms late (17.7: 6 ms on a build machine) */
    /* a hit on every beat (half a second) between a and b, each of them once */
    bool onBeat (const std::vector<double>& t, double a, double b, double off = 0.0025)
    {
        std::vector<double> want; for (double x = std::ceil (a * 2.0 - 0.01) / 2.0; x < b - 0.01; x += 0.5) want.push_back (x);
        if (t.size() != want.size()) return false; for (size_t i = 0; i < t.size(); ++i) if (std::abs (t[i] - want[i]) > off) return false; return true;
    }

    /* an external synth: first the loop in bar 3, then the one in bar 5, then from bar 7 until STOP. Each of them stays */
    void externals()
    {
        const String port ("Take 5 MIDI 1"); te::MidiOutputDevice::d4wnEars = [port] (te::MidiOutputDevice& d, const MidiMessage& m) { if (d.getName() == port) TestCard::synth().midi (m); }; te::MidiOutputDevice::d4wnStandIns = { port };
        se.engine.getDeviceManager().rescanMidiDeviceList(); for (int i = 0; i < 100 && ! se.midiOutputs().contains (port); ++i) wait (50);
        const auto desc = Session::externalDesc (port); auto* t = se.addTrack (&desc); if (! ok (t != nullptr && Session::isHardware (*t), "an external synth")) return;
        const auto ins = se.audioInputs(); if (auto* hw = se.hardwareOf (*t)) { hw->inputDevice = ins[0]; hw->manualAdjustMs = TestCard::synth().answer.load(); } for (int i = 0; i < 60 && ! se.externalHears (*t); ++i) wait (50); ok (se.externalHears (*t), "its sound comes in: " + ins[0]);
        auto* c = se.addClip (*t, te::BeatPosition::fromBeats (8), te::BeatDuration::fromBeats (12)); c->getSequence().clear (nullptr); for (int i = 0; i < 12; ++i) c->getSequence().addNote (60, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.2), 110, 0, nullptr); wait (300);
        auto& tr = se.edit->getTransport(); auto take = [&] (double a, double b, Session::ExternalPart part) { tr.setLoopRange ({ sec (a), sec (b) }); tr.looping = part == Session::extLoop; tr.setPosition (sec (a)); se.recordExternals ({ t }, {}, part); };
        auto done = [&] { for (int i = 0; i < 400 && se.externalJob != nullptr; ++i) wait (50); wait (300); };
        take (4.0, 6.0, Session::extLoop); done(); auto* snd = se.externalSound (*t); if (! ok (snd != nullptr && t->isMuted (false), "the loop is recorded, on a track of its own")) return; String told; auto got = lies (*snd, &told);
        ok (snd->getClips().size() == 1 && onBeat (got, 4.0, 6.0, slack) && std::abs (snd->getClips()[0]->getPosition().getStart().inSeconds() - 4.0) < 1.0e-6 && std::abs (snd->getClips()[0]->getPosition().getEnd().inSeconds() - 6.0) < 1.0e-3, "it lies where the loop is, as long as the loop: " + said (got) + told); ok (tr.looping.get() && std::abs (tr.getPosition().inSeconds() - 4.0) < 0.01, "and the loop is as it was");
        take (8.0, 10.0, Session::extLoop); done(); told = {}; got = lies (*snd, &told); ok (snd->getClips().size() == 2 && got.size() == 8 && onBeat ({ got.begin(), got.begin() + 4 }, 4.0, 6.0, slack) && onBeat ({ got.begin() + 4, got.end() }, 8.0, 10.0, slack), "the next loop: the first one stays: " + said (got) + told);
        take (5.0, 6.0, Session::extLoop); done(); told = {}; got = lies (*snd, &told); ok (got.size() == 8 && onBeat ({ got.begin(), got.begin() + 4 }, 4.0, 6.0, slack), "half of the first one again: only that is new: " + said (got) + told);
        c->removeFromParent(); wait (100); ok (Session::lastNoteOf (*t) == 0.0, "no notes any more: the synth plays its own sequencer"); TestCard::mic() = 0.3f; take (12.0, 14.0, Session::extOpen); wait (11000); ok (se.externalJob != nullptr, "until STOP: it goes on for more than eight seconds"); se.stop(); done(); TestCard::mic() = 0.0f;
        te::Clip* last = nullptr; for (auto* x : snd->getClips()) if (x->getPosition().getStart().inSeconds() > 11.9) last = x; ok (last != nullptr && std::abs (last->getPosition().getStart().inSeconds() - 12.0) < 1.0e-6 && last->getPosition().getLength().inSeconds() > 10.0 && last->getPosition().getLength().inSeconds() < 11.6 && snd->getClips().size() >= 4, "STOP: it is kept, from where it began (" + (last != nullptr ? String (last->getPosition().getLength().inSeconds(), 2) : String ("nothing")) + " s)");
        se.stepBack(); wait (100); ok (snd->getClips().size() == 3, "one UNDO takes this one back"); se.recordExternals ({ t }, {}, Session::extSong); wait (600); se.stop(); done();
    }

    int run()
    {
        ok (TestCard::plugIn (se.engine), "the test's sound card runs"); wait (400);
        se.newSong(); wait (300); se.setupSong (Session::beats, Session::Mode::pro); v.applyMode(); v.setView (1); wait (200); se.edit->tempoSequence.getTempo (0)->setBpm (120.0);
        for (auto* t : se.tracks()) for (int i = t->getClips().size(); --i >= 0;) t->getClips()[i]->removeFromParent();
        const File f = File::getCurrentWorkingDirectory().getChildFile ("audiorec-hits.wav"); f.deleteFile();
        {   const double sr = 48000.0; AudioBuffer<float> b (1, (int) (20 * sr)); b.clear(); for (int h = 0; h < 40; ++h) for (int i = 0; i < 960; ++i) b.setSample (0, (int) (h * 0.5 * sr) + i, 0.8f * std::exp (-(float) i / 200.0f) * (float) std::cos ((double) i * 0.5));
            std::unique_ptr<OutputStream> os (f.createOutputStream()); auto w = WavAudioFormat().createWriterFor (os, AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24)); if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        auto* hits = se.addAudioTrack(); hits->setName ("HITS"); hits->insertWaveClip ("Hits", f, { { sec (0.0), sec (20.0) }, {} }, false);
        auto* in = se.addAudioTrack (true); in->setName ("MIC"); se.setMonitor (*in, Session::monitorNever); TestCard::cable() = 0.9f; wait (300);
        if (auto* ctx = se.edit->getCurrentPlaybackContext()) std::printf ("audiorec:      the graph is %d samples late, the card says %d\n", ctx->getLatencySamples(), (int) se.engine.getDeviceManager().getRecordAdjustmentSamples());
        auto& tr = se.edit->getTransport(); const int modeWas = se.recMode(); se.selectTrack (in); se.setArmed (*in, true); wait (200);
        auto clean = [&] { se.stopPlay(); wait (150); for (int i = in->getClips().size(); --i >= 0;) in->getClips()[i]->removeFromParent(); tr.looping = false; se.edit->setCountInMode (te::Edit::CountIn::none); se.selectTrack (in); if (! se.isArmed (*in)) se.setArmed (*in, true); wait (150); };
        auto stop = [&] { se.stop(); for (int i = 0; i < 60 && tr.isRecording(); ++i) wait (50); wait (1000); };
        auto till = [&] (double t) { for (int i = 0; i < 400 && tr.getPosition().inSeconds() < t; ++i) wait (10); };
        const char* names[] = { "MERGE", "REPLACE", "STACKED", "ONE TAKE" }; const int modes[] = { Session::recMerge, Session::recReplace, Session::recStacked, Session::recOnce };

        for (int m = 0; m < 4; ++m)
        {
            se.setRecMode (modes[m]); const String n = names[m];
            {   clean(); tr.setPosition (sec (0.0)); se.toggleRecord(); wait (300); std::printf ("audiorec:      %s %s at %.2f\n", tr.isPlaying() ? "plays" : "stands", tr.isRecording() ? "records" : "does not record", tr.getPosition().inSeconds()); till (2.2); stop(); String told; const auto got = lies (*in, &told); ok (got.size() >= 4 && onBeat (got, 0.0, got.back() + 0.1) && got.back() < 2.6, n + ", from the start: " + said (got) + told); }
            {   clean(); tr.setPosition (sec (4.0)); se.toggleRecord(); till (6.2); stop(); String told; const auto got = lies (*in, &told); ok (got.size() >= 4 && onBeat (got, 4.0, got.back() + 0.1) && in->getClips().size() == 1, n + ", from bar 3: " + said (got) + told); }
            {   clean(); se.edit->setCountInMode (te::Edit::CountIn::oneBar); tr.setPosition (sec (4.0)); se.toggleRecord(); wait (2000); till (6.2); stop(); String told; const auto got = lies (*in, &told); ok (got.size() >= 4 && onBeat (got, 4.0, got.back() + 0.1) && in->getClips().size() == 1 && std::abs (in->getClips()[0]->getPosition().getStart().inSeconds() - 4.0) < 0.13, n + ", with a count-in: " + said (got) + told); }
            {   clean(); tr.setPosition (sec (4.0)); se.startPlay(); till (5.2); se.toggleRecord(); till (7.2); stop(); String told; const auto got = lies (*in, &told); ok (got.size() >= 3 && onBeat (got, got.front() - 0.1, got.back() + 0.1) && got.front() < 5.7, n + ", punched in: " + said (got) + told); }
            /* over what is there already: the new one is heard, not both */
            {   clean(); for (int k = 0; k < 2; ++k) { tr.setPosition (sec (4.0)); se.toggleRecord(); till (6.2); stop(); } String told; const auto got = lies (*in, &told); ok (got.size() >= 4 && onBeat (got, 4.0, got.back() + 0.1), n + ", the same place again: one of them is heard: " + said (got) + told); }
            /* a loop of a bar at bar 3, three rounds and a half */
            {
                clean(); tr.setLoopRange ({ sec (4.0), sec (6.0) }); tr.looping = true; tr.setPosition (sec (4.0)); se.toggleRecord(); wait (7200); stop(); String told; const auto got = lies (*in, &told);
                ok (onBeat (got, 4.0, 6.0), n + ", LOOP, three rounds: " + said (got) + told); bool inside = true; for (auto* c : in->getClips()) inside = inside && c->getPosition().getStart().inSeconds() > 3.99 && c->getPosition().getEnd().inSeconds() < 6.01; ok (inside && ! in->getClips().isEmpty(), n + ", LOOP: and only there");
                se.stepBack(); wait (100); ok (in->getClips().isEmpty(), n + ", LOOP: one UNDO takes it back (" + String (in->getClips().size()) + " left)");
            }
            /* REC while the loop goes round already, in its middle; with a count-in; and a short one */
            {
                clean(); tr.setLoopRange ({ sec (4.0), sec (6.0) }); tr.looping = true; tr.setPosition (sec (4.0)); se.startPlay(); wait (5000); se.toggleRecord(); wait (4600); stop(); String told; const auto got = lies (*in, &told);
                ok (got.size() >= (modes[m] == Session::recOnce ? 1u : 3u) && onBeat (got, got.front() - 0.1, got.back() + 0.1) && got.front() > 3.99 && got.back() < 6.0, n + ", LOOP, punched in in its third round: " + said (got) + told);
                clean(); se.edit->setCountInMode (te::Edit::CountIn::oneBar); tr.setLoopRange ({ sec (4.0), sec (6.0) }); tr.looping = true; tr.setPosition (sec (4.0)); se.toggleRecord(); wait (7300); stop(); told = {}; const auto pre = lies (*in, &told); ok (onBeat (pre, 4.0, 6.0), n + ", LOOP with a count-in: " + said (pre) + told);
                clean(); tr.setLoopRange ({ sec (4.0), sec (5.0) }); tr.looping = true; tr.setPosition (sec (4.0)); se.toggleRecord(); wait (3600); stop(); told = {}; const auto small = lies (*in, &told); ok (onBeat (small, 4.0, 5.0), n + ", LOOP of half a bar: " + said (small) + told);
            }
        }
        {   /* a sound card that tells a wrong delay: SETUP > RECORDING > AUDIO TIMING */
            clean(); se.setRecMode (Session::recOnce); se.setAudioTimingExtraMs (10); tr.setPosition (sec (4.0)); se.toggleRecord(); till (6.2); stop(); String told; const auto early = lies (*in, &told);
            ok (early.size() >= 3 && std::abs (std::fmod (early.back() + 0.25, 0.5) - 0.24) < 0.0005, "AUDIO TIMING, 10 ms earlier: " + said (early) + told); se.setAudioTimingExtraMs (0);
        }
        {   /* a MIDI device that appears in the middle of a take took the whole take with it */
            clean(); se.setRecMode (Session::recOnce); tr.setPosition (sec (4.0)); se.toggleRecord(); till (5.1); te::MidiOutputDevice::d4wnStandIns = { "A new keyboard" }; se.engine.getDeviceManager().rescanMidiDeviceList(); till (7.2);
            const bool on = tr.isRecording(); stop(); String told; const auto got = lies (*in, &told); ok (on && got.size() >= 6 && onBeat (got, 4.0, got.back() + 0.1), "a MIDI device appears while it records: the take goes on: " + said (got) + told);
            for (int i = 0; i < 60 && ! se.midiOutputs().contains ("A new keyboard"); ++i) wait (50); ok (se.midiOutputs().contains ("A new keyboard"), "and it is there after the take");
        }
        clean(); se.setRecMode (modeWas); se.setArmed (*in, false); TestCard::cable() = 0.0f;
        externals();
        std::printf ("audiorec: %s\n", fails == 0 ? "ok" : "FAIL"); return fails;
    }
};
