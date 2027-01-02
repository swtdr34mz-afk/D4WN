/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `crate`: what is in the CRATE, what stays in it, names, hearing one, dragging one into the song */
#pragma once
#include "Crate.h"
#include "Session.h"
#include "ui/Views.h"

struct CrateTest
{
    MainView& v; Session& se = v.session; int fails = 0;
    bool ok (bool good, const String& what) { std::printf ("crate: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    te::MidiClip* clip (te::AudioTrack& t, double at, double beats, const char* name, std::initializer_list<int> keys)
    {
        auto* c = se.addClip (t, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (beats)); c->getSequence().clear (nullptr); if (*name != 0) c->setName (name);
        double b = 0; for (int k : keys) { c->getSequence().addNote (k, te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr); b += beats / (double) keys.size(); } return c;
    }
    const crate::Item* named (const String& n) { for (auto& i : v.track.crateView().records()) if (crate::shownName (se, i) == n) return &i; return nullptr; }
    void picture (const char* name) { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }

    int run()
    {
        auto& tv = v.track; auto& cv = tv.crateView(); const int sideWas = se.uiSetting ("controlRoom", 0), openWas = se.uiSetting ("shelf", 1);
        se.newSong(); wait (300); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); v.applyMode(); v.setView (1); wait (300); for (auto* t : se.tracks()) for (int i = t->getClips().size(); --i >= 0;) if (dynamic_cast<te::MidiClip*> (t->getClips()[i])) t->getClips()[i]->removeFromParent();
        if (! tv.crateShown()) tv.showSide (2);
        ok (cv.isVisible() && ! tv.zone.isVisible() && tv.crateTab.lit() && ! tv.zoneTab.lit() && cv.getWidth() >= 220, "CRATE: in the place of the instruments");
        tv.showSide (1); ok (! cv.isVisible() && tv.deskShown(), "the CONTROL ROOM in its place"); tv.showSide (2);

        auto* beat = se.beatTrack(); auto* sc = se.stepClip(); { auto p = sc->getPattern (0); for (int i = 0; i < 16; i += 4) p.setNote (0, i, true); for (int i = 2; i < 16; i += 4) p.setNote (3, i, true); p.setNote (1, 4, true); p.setNote (1, 12, true); }
        auto* bass = se.addTrack (nullptr); bass->setName ("BASS"); auto* lead = se.addTrack (nullptr); lead->setName ("LEAD"); wait (100);
        auto* verse = clip (*bass, 0, 8, "Verse Bass", { 36, 36, 39, 41, 36, 36, 34, 31 }); clip (*bass, 8, 8, "Verse Bass", { 36, 36, 39, 41, 36, 36, 34, 31 }); clip (*bass, 16, 8, "Hook Bass", { 43, 43, 46, 48 }); clip (*lead, 16, 4, "", { 72, 75, 79, 82 }); auto* none = clip (*lead, 24, 4, "nothing in it", {});
        ignoreUnused (none); wait (400); cv.refresh();
        ok (named ("Verse Bass") != nullptr && named ("Verse Bass")->count == 2 && named ("Hook Bass") != nullptr && named ("Hook Bass")->count == 1, "the same loop once, and how often it is used");
        ok (named ("nothing in it") == nullptr && cv.records().size() == 4, "an empty clip is no record (" + String ((int) cv.records().size()) + ")");
        ok (cv.records()[0].kind == crate::drums && cv.records()[0].track == beat->itemID && crate::notesOf (cv.records()[0]).size() >= 10, "the beat is in it, with its hits (" + String ((int) crate::notesOf (cv.records()[0]).size()) + ")");
        { const auto n = crate::notesOf (*named ("Hook Bass")); ok (n.size() == 4 && n[1].key == 43 && std::abs (n[1].at - 2.0) < 0.01 && std::abs (n[3].at - 6.0) < 0.01, "its notes, where they lie"); }
        ok (named ("LEAD") != nullptr, "a clip nobody named is called after its track, not \"Clip\"");
        { v.setSize (1600, 900); wait (300); cv.refresh(); picture ("crate.png"); }
        cv.filter = 1; cv.refresh(); ok (cv.cardOf (0).getHeight() > 20 && cv.cardOf (1).isEmpty(), "DRUMS: only the beat"); cv.filter = 2; cv.refresh(); ok (cv.cardOf (0).isEmpty() && ! cv.cardOf (1).isEmpty(), "NOTES: without it"); cv.filter = 0; cv.refresh();

        /* a name for all of them */
        crate::rename (se, crate::Item (*named ("Verse Bass")), "Verse 1"); cv.refresh(); ok (named ("Verse 1") != nullptr && named ("Verse 1")->count == 2 && verse->getName() == "Verse 1" && bass->getClips()[1]->getName() == "Verse 1", "a name: every copy of it has it");
        /* one of two is changed: it is another loop now */
        verse->getSequence().getNotes()[0]->setNoteNumber (38, nullptr); cv.refresh(); ok (cv.records().size() == 5, "one of two changed: two records"); verse->getSequence().getNotes()[0]->setNoteNumber (36, nullptr); cv.refresh(); ok (cv.records().size() == 4, "and one again");

        /* into the song */
        const int had = bass->getClips().size(); auto drop = [&] (const String& sig, te::AudioTrack* t, double b) {
            auto& a = tv.arrange; const Point<int> p (roundToInt (a.beatToX (b)) + 1, t != nullptr ? a.rowOf (se.tracks().indexOf (t)).getCentreY() : a.addButton().getBottom() + 20); DragAndDropTarget::SourceDetails d ("crate:" + sig, &cv, p);
            if (! a.isInterestedInDragSource (d)) return false; a.itemDragMove (d); const bool seen = a.dropBeat >= 0 && a.dropLen > 3; if (seen) picture ("crate-drag.png"); a.itemDropped (d); return seen; };
        const auto hook = named ("Hook Bass")->sig; ok (drop (hook, bass, 24), "dragged over the song: one sees where it will lie"); cv.refresh();
        ok (bass->getClips().size() == had + 1 && named ("Hook Bass") != nullptr && named ("Hook Bass")->count == 2 && std::abs (se.edit->tempoSequence.toBeats (bass->getClips().getLast()->getPosition().getStart()).inBeats() - 24.0) < 0.02, "dropped: it lies there, and it is the same record");
        ok (drop (hook, lead, 32) && lead->getClips().getLast()->getName() == "Hook Bass", "onto another synth: it plays there"); const int beats = beat->getClips().size(); drop (hook, beat, 40); ok (beat->getClips().size() == beats, "notes onto the drum track: no");
        drop (hook, nullptr, 48); ok (bass->getClips().size() == had + 2, "beside every track: onto its own"); se.stepBack(); ok (bass->getClips().size() == had + 1, "one UNDO takes it back");
        { const auto d = cv.records()[0].sig; drop (d, beat, 32); cv.refresh(); ok (beat->getClips().size() == beats + 1 && cv.records()[0].sig == d && cv.records()[0].count == 2, "the beat once more, and it is the same one (" + String (cv.records()[0].count) + ")"); }

        /* deleted in the song: it stays here */
        cv.refresh(); { Array<te::Clip*> all; for (auto* c : bass->getClips()) if (c->getName() == "Verse 1") all.add (c); se.setClipSelection (all); ok (all.size() == 2, "both of them picked"); se.edit->getUndoManager().beginNewTransaction(); se.deleteClips(); } wait (100); cv.refresh();
        ok (named ("Verse 1") != nullptr && named ("Verse 1")->kept && named ("Verse 1")->count == 0, "deleted in the song: it stays in the crate"); picture ("crate-kept.png");
        se.stepBack(); cv.refresh(); ok (named ("Verse 1") != nullptr && ! named ("Verse 1")->kept && named ("Verse 1")->count == 2, "UNDO: back in the song, once in the crate");
        { Array<te::Clip*> all; for (auto* c : bass->getClips()) if (c->getName() == "Verse 1") all.add (c); se.setClipSelection (all); se.deleteClips(); } cv.refresh(); const auto sig = named ("Verse 1")->sig;
        const File f = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-crate").getChildFile ("crate.d4wn"); f.getParentDirectory().deleteRecursively(); f.getParentDirectory().createDirectory();
        se.saveTo (f); wait (200); if (ok (f.existsAsFile(), "saved")) { ok (se.load (f), "opened again"); wait (500); cv.refresh(); ok (named ("Verse 1") != nullptr && named ("Verse 1")->kept && named ("Verse 1")->sig == sig, "saved and opened: still in the crate"); }
        bass = nullptr; for (auto* t : se.tracks()) if (t->getName() == "BASS") bass = t;
        if (bass != nullptr && named ("Verse 1") != nullptr) { const auto it = crate::Item (*named ("Verse 1")); auto* c = crate::put (se, it, *bass, 64); cv.refresh(); ok (c != nullptr && named ("Verse 1") != nullptr && ! named ("Verse 1")->kept && named ("Verse 1")->sig == sig && dynamic_cast<te::MidiClip*> (c)->getSequence().getNumNotes() == 8, "out of the crate into the song: the same notes"); }

        /* hearing one: its own synth plays it while the song stands */
        if (named ("Hook Bass") != nullptr)
        {
            auto* m = bass->getLevelMeterPlugin(); te::LevelMeasurer::Client cl; if (m != nullptr) m->measurer.addClient (cl); cl.getAndClearAudioLevel (0); cv.hear (named ("Hook Bass")->sig); ok (cv.hearing(), "a click: one hears it"); wait (900); const float db = cl.getAndClearAudioLevel (0).dB;
            std::printf ("crate:      heard at %.1f dB\n", (double) db); ok (! se.edit->getTransport().isPlaying(), "the song stands meanwhile"); cv.quiet(); ok (! cv.hearing(), "again: quiet"); if (m != nullptr) m->measurer.removeClient (cl);
        }
        cv.hear (cv.records()[0].sig); wait (200); se.newSong(); wait (300); ok (! cv.hearing() && cv.records().empty(), "another song while one is heard: quiet, and an empty crate");
        cv.refresh(); picture ("crate-empty.png"); f.getParentDirectory().deleteRecursively();
        se.setUiSetting ("controlRoom", sideWas); se.setUiSetting ("shelf", openWas); if (! tv.zoneShown() || tv.crateShown()) tv.showSide (0);
        std::printf ("crate: %s\n", fails == 0 ? "ok" : "FAILED"); return fails;
    }
};
