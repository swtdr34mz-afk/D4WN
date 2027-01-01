/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `ideas`, second half: what is typed into IDEA, guitar music, and that IDEA looks at the track one is on. With real plugins: `ideareal plugins=/folder`
 * (LUFTGITARRE, BRUMMBAER, BADUMTSSS): every guitar genre played on them and written as idea-NAME.wav */
#pragma once
#include "Session.h"
#include "ui/Views.h"

inline int ideaTest (MainView& v)
{
    auto& se = v.session; int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&] (bool good, const String& w) { if (! good) { ++fails; std::printf ("idea: FAIL %s\n", w.toRawUTF8()); } return good; };
    const auto& G = Session::ideaNames (0); auto bit = [] (int p) { return 1u << p; };
    enum { ch = 1 << Session::ipChords, pad = 1 << Session::ipPad, bs = 1 << Session::ipBass, ld = 1 << Session::ipLead, dr = 1 << Session::ipDrums, fl = 1 << Session::ipFill };

    struct T { const char* text; const char* genre; uint32 parts; int bars, bpm, key, section; const char* lost; };
    const T typed[] = {
        /* ruled out, doubled, a place instead of a name, endings, one word for two things */
        { "house chords, no drums", "House", ch, 4, 0, -1, -1, "" }, { "bass and lead, ohne Bass", "Techno", ld, 4, 0, -1, -1, "" }, { "traurige Flaeche, bloss kein Schlagzeug", "Techno", 0, 4, 0, -1, -1, "" }, { "house, no trance", "House", 0, 4, 0, -1, -1, "" },
        { "no intro please, trance, but not too fast", "Trance", 0, 4, 0, -1, -1, "" }, { "not only drums but bass too", "Techno", dr | bs, 4, 0, -1, -1, "" }, { "jungle drums, double the tempo of 87", "Drum & Bass", dr, 4, 174, -1, -1, "" }, { "hip hop, halb so schnell wie 170", "Hip-Hop", 0, 4, 85, -1, -1, "" },
        { "metal double bass drums 180", "Metal", dr, 4, 180, -1, -1, "" }, { "Basslinie aus einem Berliner Keller", "Techno", bs, 4, 0, -1, -1, "" }, { "beat zum kopfnicken, new york", "Hip-Hop", dr, 4, 0, -1, -1, "" }, { "house aus berlin", "House", 0, 4, 0, -1, -1, "berlin" },
        { "warehouse drums", "Techno", dr, 4, 0, -1, -1, "" }, { "a-moll Klavierakkorde", "Techno", ch, 4, 0, 9, -1, "" }, { "chords in a club", "House", ch, 4, 0, -1, -1, "" }, { "trance, the part before the drop", "Trance", 0, 4, 0, -1, 6, "" }, { "synthbass, vier Takte house", "House", bs, 4, 0, -1, -1, "" }, { "8-bar techno loop in f#", "Techno", 0, 8, 0, 6, -1, "" },
        { "punk drums and bass, 8 bars", "Punk", dr | bs, 8, 0, -1, -1, "" }, { "Punk Rock drums 180 bpm", "Punk", dr, 4, 180, -1, -1, "" }, { "metal riff in e minor", "Metal", ch, 4, 0, 4, -1, "" },
        { "drum and bass", "Drum & Bass", 0, 4, 0, -1, -1, "" }, { "Drum & Bass drums", "Drum & Bass", dr, 4, 0, -1, -1, "" }, { "rock drum and bass", "Rock", dr | bs, 4, 0, -1, -1, "" }, { "dnb bass", "Drum & Bass", bs, 4, 0, -1, -1, "" },
        { "deep house chords", "Deep House", ch, 4, 0, -1, -1, "" }, { "hip-hop beat", "Hip-Hop", dr, 4, 0, -1, -1, "" }, { "hip hop melody", "Hip-Hop", ld, 4, 0, -1, -1, "" }, { "lo-fi chords 2 bars", "Lo-Fi", ch, 2, 0, -1, -1, "" },
        { "metalcore breakdown", "Metalcore", 0, 4, 0, -1, -1, "" }, { "breakdown", "Metalcore", 0, 4, 0, -1, -1, "" }, { "house breakdown", "House", 0, 4, 0, -1, 8, "" }, { "heavy metal drums", "Metal", dr, 4, 0, -1, -1, "" }, { "hard rock guitar", "Hard Rock", ch, 4, 0, -1, -1, "" }, { "desert rock", "Stoner Rock", 0, 4, 0, -1, -1, "" },
        { "rockiges schlagzeug mit bass", "Rock", dr | bs, 4, 0, -1, -1, "" }, { "trauriger grunge refrain in a moll", "Grunge", 0, 4, 0, 9, 3, "" }, { "Metall Drums", "Metal", dr, 4, 0, -1, -1, "" }, { "indie rock pre chorus", "Indie Rock", 0, 4, 0, -1, 2, "" },
        { "reggae bass", "Techno", bs, 4, 0, -1, -1, "reggae" }, { "", "Techno", 0, 4, 0, -1, -1, "" }, { "bass", "Techno", bs, 4, 0, -1, -1, "" }, { "a lead in f#", "Techno", ld, 4, 0, 6, -1, "" }, { "synthwave melody 104", "Synthwave", ld, 4, 104, -1, -1, "" } };
    for (auto& t : typed)
    {
        Session::IdeaChoice c; c.genre = G.indexOf ("Techno"); c.parts = pad;
        const auto lost = Session::ideaWords (t.text, c).joinIntoString (" ");
        ok (G[c.genre] == t.genre && c.parts == (t.parts != 0 ? t.parts : (uint32) pad) && c.bars == t.bars && c.bpm == t.bpm && c.key == t.key && c.section == t.section && lost == t.lost,
            String ("\"") + t.text + "\": " + G[c.genre] + ", parts " + String ((int) c.parts) + ", " + String (c.bars) + " bars, " + String (c.bpm) + " bpm, key " + String (c.key) + ", section " + String (c.section) + ", not understood: " + lost);
    }
    for (int g = 0; g < G.size(); ++g) { Session::IdeaChoice c; c.genre = g == 0 ? 1 : 0; const auto lost = Session::ideaWords (G[g], c); ok (c.genre == g && lost.isEmpty(), "its own name finds " + G[g] + " (" + G[c.genre] + ")"); }
    { Session::IdeaChoice c; c.bpm = 180; c.tempo = true; ok (Session::IdeaChoice::fromText (c.toText()).bpm == 180 && Session::IdeaChoice::fromText ("3 128 -1 0 1 4 -1 0 7").genre == 3, "the tempo is kept, an old choice is read"); }

    /* what the instruments are for */
    for (auto [name, p] : { std::pair ("BRUMMBAER", (int) Session::ipBass), std::pair ("BADUMTSSS", (int) Session::ipDrums), std::pair ("KONSEQUENT 73", (int) Session::ipBass), std::pair ("LUFTGITARRE", (int) Session::ipChords), std::pair ("HEISSE LUFT", (int) Session::ipLead),
                            std::pair ("NACHTEULE", (int) Session::ipChords), std::pair ("Addictive Drums 2", (int) Session::ipDrums), std::pair ("HARTERMIST", (int) Session::ipPad), std::pair ("YR-1998", (int) Session::ipLead), std::pair ("Vital", -1) })
        ok (Session::ideaPartFor (name) == p, String (name) + " is for " + String (Session::ideaPartFor (name)));

    /* the track one is on */
    se.newSong(); wait (300);
    auto* syn = se.addTrack (nullptr); syn->setName ("MY BASS"); se.selectTrack (syn);
    auto notes = [] (te::AudioTrack& t) { int n = 0; for (auto* c : t.getClips()) if (auto* m = dynamic_cast<te::MidiClip*> (c)) n += m->getSequence().getNumNotes(); return n; };
    auto steps = [] (te::AudioTrack& t) { int n = 0; for (auto* c : t.getClips()) if (auto* sc = dynamic_cast<te::StepClip*> (c)) for (int i = 0; i < sc->getChannels().size(); ++i) n += sc->getPattern (0).getChannel (i).countNumberOfSetBits(); return n; };
    ok (se.ideaFit().part == Session::ipBass, "a synth on a track called MY BASS: a bass");
    Session::IdeaChoice c; c.genre = G.indexOf ("Punk"); c.parts = bs;
    int before = se.tracks().size(); se.makeIdea (c); ok (se.tracks().size() == before && notes (*syn) > 20 && se.ideaTracks.isEmpty(), "the bass is on that track (" + String (notes (*syn)) + " notes)");
    const int first = notes (*syn); se.undoIdea(); ok (notes (*syn) == 0 && se.selectedTrack() == syn, "AGAIN takes it away"); se.makeIdea (c); ok (notes (*syn) == first || notes (*syn) > 20, "and writes there again");
    se.selectTrack (syn); se.makeIdea (c); ok (se.tracks().size() == before + 1, "a 4AM with notes keeps them, the next idea gets a track");
    auto* rack = se.newDrumRack(); if (auto* sc = se.stepClip()) sc->getPattern (0).clear(); rack->setName ("DRUMS"); se.selectTrack (rack);
    ok (se.ideaFit().drums && se.ideaFit().part == Session::ipDrums, "on a drum track: drums");
    before = se.tracks().size(); c.genre = G.indexOf ("Metal"); c.parts = dr; se.makeIdea (c);
    ok (se.tracks().size() == before && steps (*rack) > 20 && rack->getName() == "DRUMS", "the drums are in its pattern (" + String (steps (*rack)) + " steps)");
    if (auto* sc = se.stepClip()) { auto p = sc->getPattern (0); ok (p.getNote (0, 0) && p.getNote (1, 4) && p.getNote (1, 12), "metal: kick on 1, snare on 2 and 4"); }
    const int one = steps (*rack); se.makeIdea (c); ok (se.tracks().size() == before && steps (*rack) > one + 20, "a second one stands behind it"); se.undoIdea(); ok (steps (*rack) == one, "AGAIN: only the second goes");
    se.selectTrack (rack); c.parts = dr | bs; before = se.tracks().size(); se.undoIdea(); se.makeIdea (c); ok (se.tracks().size() == before + 1, "drums and bass on a drum track: the bass gets a track of its own");

    /* with LOOP on: on its 1, and if there is something, behind the last clip */
    {
        auto& tr = se.edit->getTransport(); auto beat = [&] (te::Clip& cl) { return se.edit->tempoSequence.toBeats (cl.getPosition().getStart()).inBeats(); };
        auto* lt = se.addTrack (nullptr); lt->setName ("LOOP BASS"); se.selectTrack (lt); Session::IdeaChoice l; l.genre = G.indexOf ("Rock"); l.parts = bs; l.bars = 2;
        tr.setLoopRange ({ se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (8)), se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (24)) }); tr.looping = true; tr.setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (17.3)));
        se.makeIdea (l); ok (lt->getClips().size() == 1 && std::abs (beat (*lt->getClips()[0]) - 8.0) < 0.01, "LOOP: the idea is on the loop's 1, wherever the playhead is");
        if (auto* mc = dynamic_cast<te::MidiClip*> (lt->getClips().getFirst())) { auto* far = se.addClip (*lt, te::BeatPosition::fromBeats (28), te::BeatDuration::fromBeats (4)); ignoreUnused (mc, far); }
        for (auto* pl : lt->pluginList) if (auto* fa = dynamic_cast<FourAmPlugin*> (pl)) { ignoreUnused (fa); }
        auto* lr = se.newDrumRack(); if (auto* sc = se.stepClip()) sc->getPattern (0).clear(); se.selectTrack (lr); l.parts = dr; const int had = lr->getClips().size(); se.makeIdea (l);
        double first = 1.0e9; for (auto* cl : lr->getClips()) if (! Session::isEmptyPattern (*cl)) first = jmin (first, beat (*cl));
        ok (std::abs (first - 8.0) < 0.01, "LOOP: drums too, an empty pattern does not count (" + String (first, 2) + ", " + String (had) + " before)");
        se.selectTrack (lr); se.makeIdea (l); double end = 0, last = 0; for (auto* cl : lr->getClips()) last = jmax (last, beat (*cl)); for (auto* cl : lr->getClips()) if (beat (*cl) < last) end = se.edit->tempoSequence.toBeats (cl->getPosition().getEnd()).inBeats(); ok (last > 8.0 && std::abs (last - end) < 0.01, "LOOP: the 1 is taken: behind the last clip (" + String (last, 2) + ")");
        se.selectTrack (lt); l.parts = dr | bs; const int all = se.tracks().size(); se.makeIdea (l); String at; bool together = se.tracks().size() == all + 2;
        for (int i = all; i < se.tracks().size(); ++i) for (auto* cl : se.tracks()[i]->getClips()) { at << String (beat (*cl), 2) << " "; together = together && std::abs (beat (*cl) - 8.0) < 0.01; }
        ok (together, "LOOP: new tracks for drums and bass, both on the 1 (" + at + ")");
        tr.looping = false;
    }

    /* the window says so */
    se.selectTrack (rack); String told; Session::IdeaChoice got;
    TrackView::ideaMenuPicture (se, "", &got, &told); ok (got.parts == dr && told.contains ("onto the track you are on"), "the window suggests drums: " + told);
    TrackView::ideaMenuPicture (se, "reggae bass ", &got, &told); ok (got.parts == bs && told.contains ("reggae"), "and says what it does not know: " + told);
    TrackView::ideaMenuPicture (se, "punk drums and bass, 8 bars, 180 bpm", &got, &told); ok (G[got.genre] == "Punk" && got.bpm == 180 && told.contains ("the rest gets"), "typed: " + told);
    if (auto* syn2 = se.addTrack (nullptr)) { se.selectTrack (syn2); for (const char* t : { "", "metal drums and bass, 8 bars in e minor" }) { auto im = TrackView::ideaMenuPicture (se, t); File f = File::getCurrentWorkingDirectory().getChildFile (*t ? "idea-typed.png" : "idea-menu.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (im, o); } }
    ignoreUnused (bit); se.newSong(); wait (300);
    std::printf ("idea: %s\n", fails == 0 ? "ok" : "FAILED");
    return fails;
}

inline int ideaReal (MainView& v, const StringArray& args)
{
    auto& se = v.session; int fails = 0;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ok = [&] (bool good, const String& w) { std::printf ("ideareal: %s %s\n", good ? "ok  " : "FAIL", w.toRawUTF8()); if (! good) ++fails; return good; };
    Array<File> found; for (auto& x : args) if (x.startsWith ("plugins=")) found = File (x.substring (8)).findChildFiles (File::findFilesAndDirectories, false, "*.vst3");
    Array<PluginDescription> all; for (auto& f : found) all.addArray (se.scanPluginFiles ({ f }));
    for (auto& d : all)
    {
        se.newSong(); wait (300); auto* t = se.addTrack (&d); wait (1500); se.selectTrack (t);
        const auto f = se.ideaFit(); ok (f.part == Session::ideaPartFor (d.name) && f.part >= 0, d.name + " picked: " + Session::ideaNames (1)[f.part] + (f.drums ? " (drums)" : ""));
        Session::IdeaChoice c; c.genre = Session::ideaNames (0).indexOf ("Rock"); c.parts = 1u << f.part; const int n = se.tracks().size(); se.makeIdea (c);
        ok (se.tracks().size() == n && ! t->getClips().isEmpty(), "and written on it");
    }
    fails += TakesTest { v, args }.panelsStay (all);
    for (int g = Session::ideaNames (0).indexOf ("Rock"); g < Session::ideaNames (0).size(); ++g)
    {
        se.newSong(); wait (300); Session::IdeaChoice c; c.genre = g; c.parts = (1u << Session::ipDrums) | (1u << Session::ipBass) | (1u << Session::ipChords) | (1u << Session::ipLead); c.bars = 4; c.tempo = true; c.variation = 1;
        se.makeIdea (c); wait (3000);
        for (auto* only : { "", "DRUMS", "BASS", "GUITAR", "LEAD" })
        {
            for (auto* t : se.tracks()) t->setMute (*only != 0 && ! t->getName().contains (only));
            const File f = File::getCurrentWorkingDirectory().getChildFile ("idea-" + Session::ideaNames (0)[g] + (*only ? String ("-") + only : String()) + ".wav");
            se.renderPiece (f, { te::TimePosition(), se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (17)) }, [] (const File&) {}); for (int i = 0; i < 2400 && se.exporting(); ++i) wait (25);
        }
        String names; for (auto* t : se.tracks()) names << t->getName() << " (" << Session::instrumentName (*t) << ")  ";
        std::printf ("ideareal: %s, %.0f BPM: %s\n", Session::ideaNames (0)[g].toRawUTF8(), se.bpm(), names.toRawUTF8());
    }
    return fails;
}
