/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `bars`: time signatures, one for the song and changing inside it - the arithmetic, what plugins are told, the click as it is
 * heard, inserted and deleted bars, UNDO, a saved song, patterns, IDEA and F1N1SH in 7/8 */
#pragma once
#include "Session.h"
#include "ui/Views.h"

struct BarsTest
{
template <typename Expect>
static void run (MainView& v, Expect expect)
{
    auto& se = v.session;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto shot = [] (Component& c, const String& name) {
        Image img (Image::RGB, c.getWidth(), c.getHeight(), true);
        Graphics g (img); c.paintEntireComponent (g, true);
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
        PNGImageFormat().writeImageToStream (img, os);
    };
    using bars::Sig;
    auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-6; };
    auto list = [&] { String t; for (auto& c : bars::changes (*se.edit)) t << c.sig.text() << "@" << c.start << " "; return t.trim(); };
    auto timeOf = [&] (double b) { return se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
    auto is = [&] (const String& want, const char* what) { if (list() != want) std::printf ("bars: %s, wanted %s\n", list().toRawUTF8(), want.toRawUTF8()); expect (list() == want, what); };
    se.newSong(); wait (300);
    is ("4/4@0", "bars: a new song is in 4/4");

    /* the engine agrees with Bars.h about every bar, and plugins are told the same (quarters since the start, the bar's first one) */
    auto agree = [&] {
        te::tempo::Sequence::Position p (se.edit->tempoSequence.getInternalSequence());
        for (double b = 0; b < 90.0; b += 0.25)
        {
            const auto x = bars::at (*se.edit, b); p.set (timeOf (b));
            auto bb = p.getBarsBeats();
            if (std::abs (bb.beats.inBeats() - bb.numerator) < 1.0e-6) { ++bb.bars; bb.beats = {}; }      /* a hair before the line */
            if (bb.bars != x.index || std::abs (bb.beats.inBeats() - (b - x.start)) > 1.0e-5) { std::printf ("bars: beat %g is bar %d + %g, the engine says %d + %g\n", b, x.index, b - x.start, bb.bars, bb.beats.inBeats()); return false; }
            p.set (timeOf (b) + te::TimeDuration::fromSeconds (1.0e-5));
            const auto y = bars::at (*se.edit, b);
            if (std::abs (p.getPPQTime() - b) > 0.001 || std::abs (p.getPPQTimeOfBarStart() - y.start) > 0.001) { std::printf ("bars: beat %g, a plugin hears %g, bar at %g instead of %g\n", b, p.getPPQTime(), p.getPPQTimeOfBarStart(), y.start); return false; }
            const auto ts = p.getTimeSignature(); if (ts.numerator != y.sig.num || ts.denominator != y.sig.den) return false;
            const auto back = se.edit->tempoSequence.toBeats (te::tempo::BarsAndBeats { x.index, te::BeatDuration::fromBeats (b - x.start), x.len() }).inBeats();
            if (std::abs (back - b) > 1.0e-5) { std::printf ("bars: bar %d + %g is beat %g, not %g\n", x.index, b - x.start, back, b); return false; }
            if (bars::number (*se.edit, x.index).start != x.start) return false;
            const auto a = SongBars::get().at (b); if (std::abs (a.first - x.start) > 1.0e-6 || std::abs (a.second - x.len()) > 1.0e-6) return false;
        }
        return true; };
    expect (agree(), "bars: 4/4, the engine and plugins count the same");
    se.setTimeSig (0, { 7, 8 }); is ("7/8@0", "bars: the song in 7/8");
    expect (agree(), "bars: 7/8, the engine and plugins count the same");
    expect (near (timeOf (3.5).inSeconds(), 3.5 * 60.0 / se.bpm()), "bars: a beat stays a quarter, the tempo is the same");
    expect (near (bars::snap (*se.edit, 5.0, 4.0), 3.5) && near (bars::snap (*se.edit, 5.6, 4.0), 7.0) && near (bars::snap (*se.edit, 4.4, 1.0), 4.5) && near (bars::snap (*se.edit, 6.9, 1.0), 7.0), "bars: the grid counts from every bar's own line");
    expect (Sig { 7, 8 }.groupStart (0) && Sig { 7, 8 }.groupStart (4) && Sig { 7, 8 }.groupStart (8) && ! Sig { 7, 8 }.groupStart (12) && Sig { 6, 8 }.groupStart (6) && ! Sig { 6, 8 }.groupStart (4), "bars: 7/8 is 2+2+3, 6/8 is 3+3");
    { const auto lr = se.edit->tempoSequence.toBeats (se.edit->getTransport().getLoopRange()); expect (near (lr.getStart().inBeats(), 0) && near (lr.getEnd().inBeats(), 14), "bars: a loop of four bars stays four bars"); }
    se.setTimeSig (0, { 0, 0 }); se.setTimeSig (0, { 4, 3 }); se.setTimeSig (0, { 99, 4 }); is ("7/8@0", "bars: nonsense is not taken");
    expect (Sig::parse ("15/16").ok() && ! Sig::parse ("abc").ok() && ! Sig::parse ("7").ok() && ! Sig::parse ("1/16").ok(), "bars: what can be typed in");

    /* changes inside the song */
    se.oneTimeSig ({ 4, 4 });
    se.setTimeSig (16.7, { 7, 8 }); se.setTimeSig (24.0, { 3, 4 });
    is ("4/4@0 7/8@16 3/4@23", "bars: a change lands on its bar's line");
    expect (agree(), "bars: changing, the engine and plugins count the same");
    se.setTimeSig (4, { 5, 4 }, true);
    is ("4/4@0 5/4@4 4/4@9 7/8@17 3/4@24", "bars: one bar in 5/4, the later changes stay on lines, by the music they were made for");
    expect (agree(), "bars: one odd bar, still agreed");
    se.edit->getUndoManager().undo(); wait (30); is ("4/4@0 7/8@16 3/4@23", "bars: UNDO takes the odd bar back");
    se.changed(); expect (agree(), "bars: after UNDO"); se.edit->getUndoManager().redo(); se.changed(); wait (30); is ("4/4@0 5/4@4 4/4@9 7/8@17 3/4@24", "bars: REDO"); se.edit->getUndoManager().undo(); wait (30);
    se.setTimeSig (16, { 4, 4 }); is ("4/4@0 3/4@24", "bars: a change that changes nothing goes");
    se.setTimeSig (16, { 7, 8 }); is ("4/4@0 7/8@16 3/4@23", "bars: and comes back");

    /* room put in and taken out: the changes move along with the clips */
    auto* t = se.addTrack (nullptr);
    auto* c = se.addClip (*t, te::BeatPosition::fromBeats (23), te::BeatDuration::fromBeats (3));
    auto at = [&] { return c->getStartBeat().inBeats(); };
    const auto src = bars::at (*se.edit, 16);
    se.insertBars (src.start, src.len()); is ("4/4@0 7/8@16 3/4@26.5", "bars: an empty bar put in at a change is like the bar there");
    expect (near (at(), 26.5), "bars: the clip moved along"); expect (agree(), "bars: after putting one in");
    se.deleteBars (16, 3.5); is ("4/4@0 7/8@16 3/4@23", "bars: and taken out again"); expect (near (at(), 23), "bars: the clip is back");
    se.deleteBars (16, 7); is ("4/4@0 3/4@16", "bars: a whole part taken out, its signature goes with it"); expect (near (at(), 16) && agree(), "bars: what came behind it follows");
    se.edit->getUndoManager().undo(); wait (30);

    /* saved and opened again */
    {
        const auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("bars-test.d4wn");
        const auto was = list();
        te::EditFileOperations (*se.edit).writeToFile (f, true);
        auto again = te::loadEditFromFile (se.engine, f);
        String t2; for (auto& x : bars::changes (*again)) t2 << x.sig.text() << "@" << x.start << " ";
        expect (t2.trim() == was, "bars: a saved song keeps them");
        f.deleteFile();
    }

    /* the metronome as it is heard: seven clicks a bar in 7/8, the first one another sound */
    {
        se.newSong(); wait (200);
        se.setBpm (120); se.setTimeSig (0, { 4, 4 }); se.setTimeSig (4, { 7, 8 }); se.setTimeSig (7.5, { 3, 4 });
        const double rate = 48000; const int block = 128;
        auto& dm = se.engine.getDeviceManager(); auto& io = dm.getHostedAudioDeviceInterface();
        te::HostedAudioDeviceInterface::Parameters hp; hp.sampleRate = rate; hp.blockSize = block; hp.inputChannels = 0;
        io.initialise (hp); io.prepareToPlay (rate, block); wait (200);
        if (auto* w = dm.getWaveOutDevice (0)) { w->setEnabled (true); dm.setDefaultWaveOutDevice (w->getDeviceID()); }
        auto& tr = se.edit->getTransport();
        for (auto* x : se.tracks()) for (auto* cl : Array<te::Clip*> (x->getClips())) cl->removeFromParent();
        tr.freePlaybackContext(); wait (50); tr.ensureContextAllocated(); wait (50);
        se.edit->clickTrackEnabled = true; se.edit->clickTrackRecordingOnly = false; se.edit->clickTrackEmphasiseBars = true;
        tr.looping = false; tr.setPosition (0s); tr.play (false);
        std::vector<float> out; MidiBuffer none; AudioBuffer<float> b (2, block);
        for (int i = 0; i < (int) (rate * 7.0 / block); ++i) { b.clear(); io.processBlock (b, none); for (int k = 0; k < block; ++k) out.push_back (b.getSample (0, k)); if (i % 40 == 0) wait (1); }
        tr.stop (false, true); se.edit->clickTrackEnabled = false;
        /* where it gets loud again after quiet, and how loud (in percent) */
        std::vector<std::pair<double, int>> hits; int quiet = 5000;
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (std::abs (out[i]) < 0.02f) { ++quiet; continue; }
            if (quiet > 2400) { float m = 0; for (size_t k = i; k < jmin (out.size(), i + 480); ++k) m = jmax (m, std::abs (out[k])); hits.push_back ({ (double) i / rate, roundToInt (m * 100) }); }
            quiet = 0;
        }
        String heard; for (auto& [s, z] : hits) heard << String (s * 2.0, 2) << "(" << z << ") ";
        const double want[] = { 0, 1, 2, 3, 4, 4.5, 5, 5.5, 6, 6.5, 7, 7.5, 8.5, 9.5, 10.5, 11.5 }; const bool big[] = { 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0 };
        bool good = hits.size() >= 14; const double off = good ? hits[0].first * 2.0 : 0; int same = 0, other = 0;
        for (int i = 0; good && i < 14; ++i)
        {
            good = std::abs (hits[(size_t) i].first * 2.0 - off - want[i]) < 0.03;
            const bool like = std::abs (hits[(size_t) i].second - hits[0].second) <= 4;
            if (big[i]) same += like; else other += ! like;
        }
        if (! good || same != 3 || other != 11) std::printf ("bars: heard %s\n", heard.toRawUTF8());
        expect (good, "bars: the click comes on the quarters of 4/4, the eighths of 7/8, the quarters of 3/4");
        expect (same == 3 && other == 11, "bars: the first click of every bar is the strong one");
        /* a clip in LIVE starts on the bar, or on the beat */
        auto next = [&] (te::LaunchQType q, double p) { return te::getNext (q, se.edit->tempoSequence, te::BeatPosition::fromBeats (p)).inBeats(); };
        expect (near (next (te::LaunchQType::bar, 4.2), 7.5) && near (next (te::LaunchQType::bar, 7.6), 10.5) && near (next (te::LaunchQType::quarter, 4.2), 5.0) && near (next (te::LaunchQType::quarter, 7.2), 7.5), "bars: LIVE starts on the bar and on the beat");
        /* the count-in is as long as the bar before */
        se.edit->setCountInMode (te::Edit::CountIn::oneBar); tr.setPosition (timeOf (7.5)); expect (near (se.countInLength (true), 3.5), "bars: one bar of count-in before 3/4 is the 7/8 bar");
        se.edit->setCountInMode (te::Edit::CountIn::twoBar); expect (near (se.countInLength (true), 7.5), "bars: two bars of count-in");
        tr.setPosition (0s); expect (near (se.countInLength (true), 8.0), "bars: a count-in before bar 1");
        se.edit->setCountInMode (te::Edit::CountIn::none);
    }

    /* patterns: a page is a bar */
    se.newSong(); wait (200); se.setTimeSig (0, { 7, 8 }); wait (100);
    {
        auto* r = se.newDrumRack(); if (r != nullptr) se.selectTrack (r); wait (100);
        auto* sc = se.stepClip();
        expect (sc != nullptr && se.barSteps() == 14 && se.patternLengths (sc) == std::vector<int> ({ 14, 28, 56, 112 }), "bars: 14 steps are a bar of 7/8");
        if (sc != nullptr)
        {
            se.setPatternLength (*sc, 14); auto p = sc->getPattern (0); p.clear(); p.setNote (0, 0, true);
            std::vector<double> on; for (auto* e : sc->generateMidiSequence (te::MidiList::TimeBase::beats)) if (e->message.isNoteOn()) on.push_back (e->message.getTimeStamp());
            expect (on.size() >= 3 && near (on[1] - on[0], 3.5) && near (on[2] - on[1], 3.5), "bars: a pattern of one bar comes round every 3.5 beats");
            v.setView (1); wait (100);  se.setTimeSig (0, { 7, 8 }); v.track.showTab (TrackView::drumsT, false); wait (400); shot (v, "bars-drums.png");
            v.setView (0); wait (400); shot (v, "bars-beat.png");
        }
    }
    /* what is still empty follows */
    {
        se.newSong(); wait (150); auto* r = se.newDrumRack(); auto* sc = se.stepClip();
        if (r != nullptr && sc != nullptr)
        {
            sc->getPattern (0).clear(); const bool round = se.repeats (*sc); sc->getPattern (0).setNumNotes (round ? 16 : 64);
            se.setTimeSig (0, { 3, 4 });
            expect (near (sc->getLengthInBeats().inBeats(), 12) && (! round || sc->getPattern (0).getNumNotes() == 12), "bars: an empty pattern of four bars stays four bars");
            sc->getPattern (0).setNote (0, 0, true); se.setTimeSig (0, { 4, 4 }); expect (near (sc->getLengthInBeats().inBeats(), 12), "bars: one with steps in it is left alone");
        }
        se.setTimeSig (0, { 6, 8 }); se.newDrumRack(); sc = se.stepClip(); expect (sc != nullptr && near (sc->getLengthInBeats().inBeats(), 12) && sc->getPattern (0).getNumNotes() % 12 == 0, "bars: a new drum track fits the song");
    }
    /* IDEA and F1N1SH */
    for (auto sig : { Sig { 7, 8 }, Sig { 3, 4 }, Sig { 5, 4 }, Sig { 12, 8 } })
    {
        se.newSong(); wait (150); for (auto* x : se.tracks()) for (auto* cl : Array<te::Clip*> (x->getClips())) cl->removeFromParent();
        se.setTimeSig (0, sig);
        Session::IdeaChoice ch; ch.genre = 2; ch.parts = (1u << Session::ipCount) - 1; ch.bars = 2; ch.variation = 3;
        se.makeIdea (ch); wait (150);
        bool inside = true, any = false, last = false; const double L = sig.beats() * 2;
        for (auto* x : se.tracks()) for (auto* cl : x->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (cl))
        {
            inside = inside && near (mc->getLengthInBeats().inBeats(), L); if (! near (mc->getLengthInBeats().inBeats(), L)) std::printf ("bars: %s is %g long\n", x->getName().toRawUTF8(), mc->getLengthInBeats().inBeats());
            for (auto* n : mc->getSequence().getNotes()) { any = true; const double e = (n->getStartBeat() + n->getLengthBeats()).inBeats(); const bool in = n->getStartBeat().inBeats() < L && e < L + 0.1; if (! in) std::printf ("bars: %s, a note from %g to %g of %g\n", x->getName().toRawUTF8(), n->getStartBeat().inBeats(), e, L); inside = inside && in; last = last || e > L - 0.6; }
        }
        expect (any && inside && last, ("bars: IDEA fills two bars of " + sig.text() + " and no more").toRawUTF8());
        expect (se.stepClip() != nullptr && se.stepClip()->getPattern (0).getNumNotes() == jmin (2, 128 / sig.steps()) * sig.steps(), ("bars: IDEA's drums are in " + sig.text()).toRawUTF8());
        auto& tr = se.edit->getTransport(); tr.setLoopRange ({ timeOf (0), timeOf (L) }); tr.looping = true;
        const auto loop = se.finishLoop();
        expect (loop.bars == 2 && near (loop.barBeats, sig.beats()), "bars: F1N1SH reads the loop's bars");
        const auto plan = finish::plan (0, loop.bars, loop.tracks, 0);
        se.finishSong (loop, plan); wait (100);
        double end = 0; for (auto* x : se.tracks()) for (auto* cl : x->getClips()) end = jmax (end, se.edit->tempoSequence.toBeats (cl->getPosition().getEnd()).inBeats());
        expect (end <= plan.bars() * sig.beats() + 0.01 && end > (plan.bars() - 9) * sig.beats(), "bars: F1N1SH's song is as long as planned");
        is (sig.text() + "@0", "bars: and in the loop's time signature");
    }
    /* a loop with an odd bar in it: the song keeps the odd bar in every round */
    {
        se.newSong(); wait (150); se.setTimeSig (4, { 7, 8 }, true);
        auto* x = se.addTrack (nullptr); auto* mc = se.addClip (*x, te::BeatPosition(), te::BeatDuration::fromBeats (7.5));
        mc->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
        auto& tr = se.edit->getTransport(); tr.setLoopRange ({ timeOf (0), timeOf (7.5) }); tr.looping = true;
        const auto loop = se.finishLoop(); expect (loop.bars == 2 && near (loop.bars * loop.barBeats, 7.5), "bars: a loop of 4/4 and 7/8");
        se.finishSong (loop, finish::plan (0, loop.bars, loop.tracks, 0)); wait (100);
        const auto all = bars::changes (*se.edit);
        expect (all.size() > 10 && all[1].sig == Sig { 7, 8 } && near (all[1].start, 4) && all[2].sig == Sig { 4, 4 } && near (all[2].start, 7.5) && near (all[3].start, 11.5), "bars: every round has its odd bar");
        expect (agree(), "bars: many changes, still agreed");
    }
    /* the pictures: the arrangement with changes, the key editor, LIVE's grid */
    {
        se.newSong(); wait (150); se.setTimeSig (8, { 7, 8 }); se.setTimeSig (15, { 3, 4 }); se.setTimeSig (27, { 4, 4 });
        auto* x = se.addTrack (nullptr); auto* mc = se.addClip (*x, te::BeatPosition::fromBeats (8), te::BeatDuration::fromBeats (7));
        for (int i = 0; i < 14; ++i) mc->getSequence().addNote (60 + i % 5 * 2, te::BeatPosition::fromBeats (i * 0.5), te::BeatDuration::fromBeats (0.4), 100, 0, nullptr);
        se.selectTrack (x); se.selectOnly (mc); se.selectClip (mc);
        v.setView (1); wait (200); v.track.showTab (0, false); se.edit->getTransport().setPosition (timeOf (10.25)); wait (500);
        shot (v, "bars-track.png");
        v.setView (4); wait (400); shot (v, "bars-live.png"); v.setView (1); wait (100);
    }
}
};
