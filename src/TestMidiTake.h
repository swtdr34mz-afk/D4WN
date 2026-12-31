/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `miditake`: the song really runs (a sound card is needed, ALSA's null will do), keys are pressed on the beat, and the notes have to lie where they
 * were played: with and without PRE, from bar 1 and from bar 3, with LOOP, into a running song, with AUTO Q, in 7/8 */
#pragma once
#include "Session.h"
#include "ui/Views.h"

inline int midiTakeTest (MainView& v)
{
    auto& se = v.session; int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&] (bool good, const String& w) { std::printf ("miditake: %s %s\n", good ? "ok  " : "FAIL", w.toRawUTF8()); if (! good) ++fails; return good; };
    wait (4000);      /* the sound card is looked at once more shortly after the start */
    if (auto* d = se.engine.getDeviceManager().deviceManager.getCurrentAudioDevice(); d == nullptr) { std::printf ("miditake: no sound card here, nothing tried\n"); return 0; }
    else std::printf ("miditake: %s, %.0f Hz, %d samples, late %.1f ms\n", d->getName().toRawUTF8(), d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples(), 1000.0 * se.engine.getDeviceManager().getOutputLatencySeconds());
    for (auto& d : se.engine.getDeviceManager().getMidiInDevices()) if (d != nullptr && d->getName() == "D4WN KEYS") std::printf ("miditake: taken off %.1f ms\n", d->getManualAdjustmentMs());

    /* a slow screen must not decide when a key was pressed: the position comes from the sound itself, and the note is stamped with the moment it was meant for */
    auto now = [&] { auto* pc = se.edit->getCurrentPlaybackContext(); return pc != nullptr && pc->isPlaying() ? pc->getPosition() : se.edit->getTransport().getPosition(); };
    auto key = [&] (int note, bool on, double tooLate) {      /* tooLate: seconds since the moment that was meant */
        for (auto& d : se.engine.getDeviceManager().getMidiInDevices())
            if (d != nullptr && d->getName() == "D4WN KEYS")
            {
                auto m = on ? MidiMessage::noteOn (1, note, (uint8) 100) : MidiMessage::noteOff (1, note);
                m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001 - tooLate);
                d->handleIncomingMidiMessage (nullptr, m);
            } };

    struct Case { const char* name; double from; int pre; bool loop, running; double grid; int num, den; };
    const Case cases[] = {
        { "bar 1, no PRE",                 0, 0, false, false, 0,    4, 4 }, { "bar 1, PRE 1 bar",       0, 1, false, false, 0,    4, 4 },
        { "bar 1, PRE 2 bars",             0, 2, false, false, 0,    4, 4 }, { "bar 3, PRE 1 bar",       8, 1, false, false, 0,    4, 4 },
        { "bar 1, PRE, LOOP",              0, 1, true,  false, 0,    4, 4 }, { "bar 3, PRE, LOOP",       8, 1, true,  false, 0,    4, 4 },
        { "bar 1, LOOP",                   0, 0, true,  false, 0,    4, 4 }, { "REC while it plays",     0, 0, false, true,  0,    4, 4 },
        { "bar 1, PRE, AUTO Q",            0, 1, false, false, 0.25, 4, 4 }, { "REC while it plays, AUTO Q", 0, 0, false, true, 0.25, 4, 4 },
        { "bar 1, PRE, 7/8",               0, 1, false, false, 0,    7, 8 }, { "bar 3, PRE, 7/8",        7, 1, false, false, 0,    7, 8 } };
    for (auto& c : cases)
    {
        se.newSong(); wait (400); se.setBpm (150.0);
        auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence;
        se.setTimeSig (0, { c.num, c.den });
        auto* t = se.addTrack (nullptr); se.selectTrack (t); se.setComputerKeys (true); wait (700);
        const auto id = t->itemID;
        auto time = [&] (double b) { return ts.toTime (te::BeatPosition::fromBeats (b)); };
        auto beat = [&] { return ts.toBeats (now()).inBeats(); };
        se.edit->setCountInMode (c.pre == 0 ? te::Edit::CountIn::none : c.pre == 1 ? te::Edit::CountIn::oneBar : te::Edit::CountIn::twoBar);
        se.setAutoQuantize (c.grid > 0); if (c.grid > 0) se.setAutoQuantizeGrid (c.grid);
        tr.setLoopRange ({ time (c.from), time (c.from + 16) }); tr.looping = c.loop; tr.setPosition (time (c.from)); wait (100);
        if (c.running) { tr.play (false); while (beat() < 1.37) wait (1); }
        se.toggleRecord();
        const double first = c.running ? 4.0 : c.from + 0.05;      /* the 1, a hair early to the ear, a short hit: over before the 1 is there */
        std::vector<double> played;
        const double end = Time::getMillisecondCounterHiRes() + 20000; bool down = false;
        while (played.size() < 4 || down)
        {
            wait (1);
            if (Time::getMillisecondCounterHiRes() > end) break;
            if (! tr.isPlaying()) continue;      /* (not: is it recording? who plays does not ask) */
            const double b = beat();
            if (! down && played.size() < 4 && b >= first + (double) played.size()) { const double at = first + (double) played.size(); key (60 + (int) played.size(), true, (b - at) * 0.4); played.push_back (at); down = true; }
            else if (down && b >= played.back() + (played.size() == 1 ? 0.03 : 0.5)) { key (60 + (int) played.size() - 1, false, (b - played.back() - (played.size() == 1 ? 0.03 : 0.5)) * 0.4); down = false; }
        }
        se.stopPlay(); wait (1600);
        std::vector<std::pair<int, double>> got;
        t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, id));
        String where;
        if (t != nullptr) for (auto* cl : t->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (cl))
        {
            const double start = mc->getStartBeat().inBeats(), off = mc->getOffsetInBeats().inBeats();
            where << " clip " << String (start, 3) << " to " << String (start + mc->getLengthInBeats().inBeats(), 3) << " offset " << String (off, 3);
            for (auto* n : mc->getSequence().getNotes()) got.push_back ({ n->getNoteNumber(), start - off + n->getStartBeat().inBeats() });
        }
        String text; bool good = got.size() == 4 && played.size() == 4;
        const double late = se.midiTimingMs() / 1000.0 * 2.5;      /* (taken off on purpose: one plays to what one hears) */
        for (size_t i = 0; i < got.size() && i < played.size(); ++i)
        {
            const double want = c.grid > 0 ? std::round ((played[i] - late) / c.grid) * c.grid : c.running ? played[i] - late : jmax (c.from, played[i] - late);
            good = good && got[i].first == 60 + (int) i;
            text << String (played[i], 3) << "->" << String (got[i].second, 3) << " ";
            good = good && std::abs (got[i].second - want) < (c.grid > 0 ? 0.002 : 0.03);
        }
        if (t != nullptr) for (auto* cl : t->getClips()) good = good && cl->getStartBeat().inBeats() > c.from - 0.01;
        ok (good, String (c.name) + ": " + text + "(" + where.trim() + ", " + String (got.size()) + " notes)");
    }
    /* LOOP in MERGE: round after round, stopped late, REC once more: one clip, as long as the loop, with all of it */
    auto keysAt = [&] (const std::vector<std::pair<double, int>>& notes, int rounds, double stopAt) {
        /* notes: beat from the first loop's start on, counted through all rounds */
        auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence; const auto lr = tr.getLoopRange();
        const double a = ts.toBeats (lr.getStart()).inBeats(), len = ts.toBeats (lr.getEnd()).inBeats() - a;
        double last = -100; int round = -1; size_t i = 0; int held = -1; double since = 0; const double end = Time::getMillisecondCounterHiRes() + 60000;
        for (;;)
        {
            wait (1); if (Time::getMillisecondCounterHiRes() > end) return false;
            const double b = ts.toBeats (now()).inBeats() - a;
            if (! tr.isPlaying() || b < -0.001) { continue; }
            if (round < 0) { if (! tr.isRecording()) continue; round = 0; } else if (b < last - 1.0) ++round;
            last = b; const double at = round * len + b;
            if (held >= 0 && at >= since + 0.2) { key (held, false, (at - since - 0.2) * 0.4); held = -1; }
            if (held < 0 && i < notes.size() && at >= notes[i].first) { held = notes[i].second; since = notes[i].first; key (held, true, (at - since) * 0.4); ++i; }
            if (i >= notes.size() && held < 0 && round >= rounds - 1 && b >= stopAt) return true;
        } };
    auto midiClips = [&] (te::AudioTrack& t) { Array<te::MidiClip*> out; for (auto* c : t.getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c)) out.add (m); return out; };
    auto heard = [&] (te::AudioTrack& t, int pitch) { String s; for (auto* m : midiClips (t)) { std::vector<double> at; for (auto* n : m->getSequence().getNotes()) if (n->getNoteNumber() == pitch) at.push_back (m->getStartBeat().inBeats() - m->getOffsetInBeats().inBeats() + n->getStartBeat().inBeats()); std::sort (at.begin(), at.end()); for (auto x : at) s << String (x, 2) << " "; } return s.trim(); };
    for (int kind = 0; kind < 4; ++kind)      /* from bar 1 / from bar 3, with PRE / a drum track / a drum track with steps */
    {
        se.newSong(); wait (400); se.setBpm (150.0); se.setAutoQuantize (true); se.setAutoQuantizeGrid (0.25); se.setRecMode (Session::recMerge);
        auto& tr = se.edit->getTransport(); auto& ts = se.edit->tempoSequence; auto time = [&] (double b) { return ts.toTime (te::BeatPosition::fromBeats (b)); };
        auto* lead = se.addTrack (nullptr); lead->setName ("LEAD"); te::AudioTrack* t = lead;
        if (kind >= 2) { se.selectTrack (lead); se.armForRecord(); t = se.newDrumRack(); if (auto* sc = se.stepClip()) { sc->state.setProperty ("d4wnOnce", true, nullptr); sc->getPattern (0).clear(); if (kind == 3) sc->getPattern (0).setNote (1, 4, true); se.fitPatterns(); } }
        const double from = kind == 1 ? 8.0 : 0.0; const auto id = t->itemID; const int before = se.tracks().size();
        se.selectTrack (t); se.setComputerKeys (true); wait (700);
        tr.setLoopRange ({ time (from), time (from + 16) }); tr.looping = true; tr.setPosition (time (from));
        se.edit->setCountInMode (kind == 1 ? te::Edit::CountIn::oneBar : te::Edit::CountIn::none); wait (60);
        const double late = se.midiTimingMs() / 1000.0 * 2.5;
        se.toggleRecord();
        bool played = keysAt ({ { 1 + late, 36 }, { 4 + late, 36 }, { 8 + late, 36 }, { 16 + 2 + late, 38 }, { 16 + 6 + late, 38 }, { 32 + 0.01 + late, 42 }, { 32 + 3 + late, 42 } }, 4, 5.0);      /* 36 round 1, 38 round 2, 42 round 3; stopped in round 4 */
        se.stopPlay(); wait (1500);
        t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (*se.edit, id));
        auto tell = [&] { String s; for (auto* c : t->getClips()) s << c->getName() << " " << String (c->getStartBeat().inBeats(), 2) << "+" << String (c->getLengthInBeats().inBeats(), 2) << "  "; return s + "| 36: " + heard (*t, 36) + " | 38: " + heard (*t, 38) + " | 42: " + heard (*t, 42); };
        const String name = kind == 0 ? "LOOP, MERGE" : kind == 1 ? "LOOP from bar 3 with PRE, MERGE" : kind == 2 ? "LOOP on a drum track" : "LOOP over steps";
        auto wants = [&] (std::vector<double> x) { String s; for (auto v0 : x) s << String (from + v0, 2) << " "; return s.trim(); };
        if (kind < 3)
        {
            ok (played && midiClips (*t).size() == 1 && heard (*t, 36) == wants ({ 1, 4, 8 }) && heard (*t, 38) == wants ({ 2, 6 }) && heard (*t, 42) == wants ({ 0, 3 }), name + ": three rounds, one clip: " + tell());
            if (auto m = midiClips (*t); ! m.isEmpty()) ok (std::abs (m[0]->getStartBeat().inBeats() - from) < 0.01 && std::abs (m[0]->getLengthInBeats().inBeats() - 16.0) < 0.01, name + ": as long as the loop");
        }
        else
        {
            auto* sc = se.stepClip(); auto st = [&] (int ch, int i) { return sc->getPattern (0).getNote (ch, i); };
            ok (played && midiClips (*t).isEmpty() && sc != nullptr && st (0, 4) && st (0, 16) && st (0, 32) && st (1, 4) && st (1, 8) && st (1, 24) && st (3, 0) && st (3, 12), name + ": the hits are steps beside the ones that were there: " + tell());
        }
        ok (se.tracks().size() == before && (kind < 2 || midiClips (*lead).isEmpty()), name + ": no other track got anything");
        if (kind == 0)      /* stopped, and later more on top */
        {
            tr.setPosition (time (from)); wait (100); se.toggleRecord();
            played = keysAt ({ { 5 + late, 46 }, { 7 + late, 46 } }, 1, 9.0); se.stopPlay(); wait (1500);
            ok (played && midiClips (*t).size() == 1 && heard (*t, 46) == wants ({ 5, 7 }) && heard (*t, 36) == wants ({ 1, 4, 8 }), name + ": REC once more, the same clip: " + tell() + " | 46: " + heard (*t, 46));
        }
    }
    {   /* audio from before the song: what is too early hides at the left edge, the rest is not moved */
        se.newSong(); wait (400); se.setBpm (150.0); auto* t = se.addAudioTrack(); se.selectTrack (t); se.edit->setCountInMode (te::Edit::CountIn::oneBar); auto& tr = se.edit->getTransport(); tr.looping = false; tr.setPosition ({}); wait (600);
        se.toggleRecord(); wait (4500); const bool ran = tr.isRecording(); se.stopPlay(); wait (2000);
        String s; bool good = false;
        for (auto* c : t->getClips()) if (dynamic_cast<te::WaveAudioClip*> (c) != nullptr) { const double a = c->getPosition().getStart().inSeconds(), o = c->getPosition().getOffset().inSeconds(); 
            /* the file's end is the clip's end: nothing was moved. It may also begin exactly on the 1, then nothing is hidden */
            const double e = c->getPosition().getEnd().inSeconds(), l = te::AudioFile (se.engine, c->getSourceFileReference().getFile()).getLength();
            s << "clip at " << String (a, 3) << " to " << String (e, 3) << " offset " << String (o, 3) << " file " << String (l, 3) << " "; good = (a < 0.001 && o >= 0.0 && o < 0.11 && std::abs (e + o - l) < 0.02) || (a > 0.0 && o < 0.001); }
        if (! ran) std::printf ("miditake: no audio input here, not tried\n"); else ok (good, "audio with PRE at bar 1: " + s);
    }
    se.setAutoQuantize (false); se.setComputerKeys (false); se.edit->setCountInMode (te::Edit::CountIn::none);
    se.newSong(); wait (300);
    std::printf ("miditake: %s\n", fails == 0 ? "ok" : "FAILED");
    return fails;
}
