/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `templates`: a song becomes a template, the files it used are deleted, and a new song starts from it - once with the tracks
 * alone, once with everything; the card that asks, MINE on the start screen, a new song nobody saves leaves nothing behind */
#pragma once
#include "Session.h"
#include "ui/Views.h"

String mineTest (MainView&, const String& what);      /* MainView.cpp */

inline int templatesTest (MainView& v)
{
    auto& se = v.session;
    int fails = 0;
    auto ok = [&] (bool good, const String& what) { if (! good) { ++fails; std::printf ("templates: FAILED %s\n", what.toRawUTF8()); } return good; };
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto shot = [] (Component& c, const String& name) {
        Image img (Image::RGB, c.getWidth(), c.getHeight(), true); Graphics g (img); c.paintEntireComponent (g, true);
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); };
    auto place = [&] (const char* n) { return Session::templatesFolder().getChildFile (String (n) + ".d4wntemplate"); };
    const char* const bare = "zz selftest tracks"; const char* const full = "zz selftest all"; const char* const other = "zz selftest renamed";
    auto clean = [&] { for (auto* n : { bare, full, other }) place (n).deleteFile(); };
    clean();
    const int wasTab = se.uiSetting ("startMine", 0);
    const File box = File::getSpecialLocation (File::tempDirectory).getChildFile ("d4wn-templates"); box.deleteRecursively(); box.createDirectory();

    /* the song: a beat in 7/8 with a sample of its own, a synth with notes and a curve, a recording, a send, a fader, SOLO, a section */
    const File wav = box.getChildFile ("only here.wav"), hit = box.getChildFile ("my kick.wav");
    for (auto& f : { wav, hit })
    {
        AudioBuffer<float> b (1, 24000); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.3f * (float) std::sin (i * 0.05));
        WavAudioFormat w; if (std::unique_ptr<AudioFormatWriter> out { w.createWriterFor (new FileOutputStream (f), 48000, 1, 16, {}, 0) }) out->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    mineTest (v, "close");
    se.newSong(); wait (300);
    se.setupSong (Session::beats | Session::synths, Session::Mode::pro); wait (300);
    se.setBpm (133.0); se.setTimeSig (0, { 7, 8 }); wait (200);
    auto* beat = se.beatTrack(); auto* sc = se.stepClip(); auto* k = se.kit();
    auto* lead = se.tracks().getLast();
    if (! ok (beat != nullptr && sc != nullptr && k != nullptr && lead != beat, "the song to begin with")) return fails;
    beat->setName ("MY DRUMS"); lead->setName ("MY LEAD");
    { auto p = sc->getPattern (0); for (int s = 0; s < 14; s += 4) p.setNote (0, s, true); p.setNote (1, 6, true); }
    sc->getChannels()[2]->name = "TIK";
    k->ensurePad (36).setProperty ("file", hit.getFullPathName(), nullptr); k->refresh();      /* (not setPadFile: that keeps a copy in D4WN's own folder) */
    const auto secs = [&] (double b) { return se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (b)); };
    if (auto mc = lead->insertMIDIClip ("notes", { secs (0), secs (7) }, nullptr)) mc->getSequence().addNote (48, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
    if (auto* vol = lead->getVolumePlugin()) { vol->setVolumeDb (-7.5f); vol->panParam->getCurve().addPoint (secs (1), 0.4f, 0.0f, nullptr); vol->panParam->getCurve().addPoint (secs (3), -0.4f, 0.0f, nullptr); }
    auto* rec = se.addAudioTrack(); rec->setName ("VOCAL");
    rec->insertWaveClip ("only here", wav, { { te::TimePosition(), secs (1) }, {} }, false);
    se.setSendLevel (*lead, 0, 0.6f);
    se.addSection (0, 7);
    lead->setSolo (true);
    wait (300);
    auto steps = [&] { int x = 0; if (auto* c = se.stepClip()) for (auto p : c->getPatterns()) for (int ch = 0; ch < c->getChannels().size(); ++ch) x += p.getChannel (ch).countNumberOfSetBits(); return x; };
    auto clips = [&] { int x = 0; for (auto* t : se.tracks()) for (auto* c : t->getClips()) if (dynamic_cast<te::StepClip*> (c) == nullptr) ++x; return x; };
    const int n = se.tracks().size(), stepsWere = steps(), clipsWere = clips(), lenWas = sc->getPattern (0).getNumNotes();
    const String names = [&] { StringArray a; for (auto* t : se.tracks()) a.add (t->getName()); return a.joinIntoString (","); }();
    const float send = [&] { float d = -1; for (auto* p : lead->pluginList.getPlugins()) if (auto* a = dynamic_cast<te::AuxSendPlugin*> (p)) d = a->getGainDb(); return d; }();

    /* the card: its name, what it replaces, both ways to save */
    v.askTemplate(); wait (60);
    if (! ok (v.templateCard != nullptr, "the card opens")) return fails;
    ok (v.templateCard->misfit().isEmpty(), "the card: " + v.templateCard->misfit());
    v.templateCard->type (bare); ok (! v.templateCard->replaces(), "a new name replaces nothing");
    shot (v, "templates-card.png");
    v.templateCard->save(); wait (120);
    ok (v.templateCard == nullptr && place (bare).existsAsFile(), "saved, and the card is gone");
    v.askTemplate(); v.templateCard->type (String (bare).toUpperCase()); ok (v.templateCard->replaces(), "a name that is there is said to be replaced");
    wait (60); shot (v, "templates-replace.png");
    v.templateCard->type (full); v.templateCard->take (true); v.templateCard->save(); wait (120);
    ok (lead->isSolo (false) && se.tracks().size() == n && rec->getClips().size() == 1 && sc->getPattern (0).getNote (0, 0), "saving a template leaves the song as it was");
    v.askTemplate(); v.templateCard->type ("  "); v.templateCard->save(); wait (60); ok (v.templateCard != nullptr, "no name, no template");
    if (v.templateCard != nullptr) v.templateCard->keyPressed (KeyPress (KeyPress::escapeKey));
    wait (60); ok (v.templateCard == nullptr, "Esc closes the card");
    for (int w : { 1000, 1536 }) { const auto was = v.getBounds(); v.setSize (w, w == 1000 ? 600 : 864); v.askTemplate(); wait (30); ok (v.templateCard->misfit().isEmpty(), "the card at " + String (w) + ": " + v.templateCard->misfit()); v.templateCard.reset(); v.setBounds (was); }

    /* the files the song used are gone: the template has its own */
    se.newSong(); wait (300); wav.deleteFile(); hit.deleteFile();
    auto padFile = [&] { if (auto* q = se.kit()) for (auto pad : q->state) if (pad["file"].toString().isNotEmpty()) return File (pad["file"].toString()); return File(); };
    auto same = [&] (const String& which)
    {
        StringArray a; for (auto* t : se.tracks()) a.add (t->getName());
        ok (a.joinIntoString (",") == names, which + ": the tracks (" + a.joinIntoString (",") + ")");
        ok (std::abs (se.bpm() - 133.0) < 0.01 && bars::at (*se.edit, 0).sig.text() == "7/8", which + ": tempo and time signature");
        ok (se.soloed().isEmpty(), which + ": nothing on SOLO");
        ok (se.pro(), which + ": PRO stays PRO");
        ok (padFile().existsAsFile() && padFile().isAChildOf (se.file.getParentDirectory()), which + ": the kick's sample came along (" + padFile().getFullPathName() + ")");
        ok (se.whatIsMissing().isEmpty(), which + ": " + se.whatIsMissing());
        ok (! se.unsaved(), which + ": a new song has nothing to save yet");
        ok (! se.edit->getUndoManager().canUndo(), which + ": nothing to undo yet");
        auto* l = se.tracks().size() > 1 ? se.tracks()[1] : nullptr;
        if (l == nullptr) return;
        ok (l->getVolumePlugin() != nullptr && std::abs (l->getVolumePlugin()->getVolumeDb() + 7.5f) < 0.05f, which + ": the fader");
        float d = -1; for (auto* p : l->pluginList.getPlugins()) if (auto* x = dynamic_cast<te::AuxSendPlugin*> (p)) d = x->getGainDb();
        ok (std::abs (d - send) < 0.05f, which + ": the send (" + String (d) + ", was " + String (send) + ")");
        if (auto* c = se.stepClip(); ok (c != nullptr, which + ": the beat"))
            ok (c->getChannels()[2]->name.get() == "TIK" && c->getPattern (0).getNumNotes() >= (which == bare ? 56 : lenWas), which + ": the drum lanes (" + c->getChannels()[2]->name.get() + ") and " + String (c->getPattern (0).getNumNotes()) + " steps, were " + String (lenWas));
    };
    /* MINE on the start screen, and a click on it */
    v.askMode(); wait (100);
    auto list = mineTest (v, {});
    ok (list.startsWith ("MINE") && list.contains (String ("|") + bare + ":" + String (n) + ":133.0:7/8:0:" + String (n)) && list.contains (String ("|") + full + ":" + String (n) + ":133.0:7/8:1:" + String (n)), "MINE: " + list);
    for (auto [w, h] : { std::pair (1000, 640), std::pair (1100, 700), std::pair (1600, 1000) })
    {
        const auto was = v.getBounds(); v.setSize (w, h); wait (30); list = mineTest (v, {});
        ok (! list.contains ("MISFIT"), "MINE at " + String (w) + ": " + list); shot (v, "templates-mine-" + String (w) + ".png"); v.setBounds (was);
    }
    mineTest (v, "BASIC"); ok (mineTest (v, {}).startsWith ("BASIC"), "back to BASIC"); shot (v, "templates-basic.png"); mineTest (v, "MINE");
    ok (mineTest (v, bare) == "clicked", "a click"); wait (700);
    ok (mineTest (v, {}) == "no start screen", "the start screen is gone");
    same (bare);
    ok (steps() == 0 && clips() == 0 && se.sections().isEmpty(), "tracks alone: nothing played is left (" + String (steps()) + " steps, " + String (clips()) + " clips, " + String (se.sections().size()) + " sections)");
    { auto* l = se.tracks()[1]; ok (l->getVolumePlugin()->panParam->getCurve().getNumPoints() == 0, "tracks alone: no automation"); }
    ok (se.templateOfSong() == bare, "the song knows its template");
    const File dir = se.file.getParentDirectory();
    ok (dir.getChildFile ("audio").isDirectory() && ! dir.getChildFile ("audio/only here.wav").existsAsFile(), "tracks alone: the recording stays out of it");
    if (auto* c = se.stepClip()) { auto p = c->getPattern (0); p.setNote (0, 3, true); ok (steps() == 1, "the empty pattern takes a step"); }
    ok (std::abs (se.edit->tempoSequence.toBeats (se.stepClip()->getPosition().getEnd()).inBeats() - 14.0) < 0.01, "the pattern's clip is four bars long");
    v.askTemplate(); ok (v.templateCard->shownName() == bare && v.templateCard->replaces(), "saved again: under the same name"); v.templateCard.reset();
    wait (100); shot (v, "templates-song.png");

    /* nobody saves it: nothing stays */
    se.clearAutosave(); se.dropFresh(); wait (50);
    ok (! dir.exists(), "a song that nobody saved leaves nothing behind");

    /* with everything, and twice: two songs, two folders */
    const File parent = box.getChildFile ("songs"); parent.createDirectory();
    ok (se.songFromTemplate (place (full), parent, "one"), "from the full one"); wait (500);
    same (full);
    ok (steps() == stepsWere && clips() == clipsWere && stepsWere > 0 && clipsWere > 0 && se.sections().size() == 1, "with everything: " + String (steps()) + " steps, " + String (clips()) + " clips, " + String (se.sections().size()) + " sections");
    { bool there = false; for (auto* a : se.audioClips()) there = a->getSourceFileReference().getFile().isAChildOf (parent.getChildFile ("one")) && a->getSourceFileReference().getFile().existsAsFile(); ok (there, "with everything: the recording is the song's own"); }
    se.save(); const File one = se.file;
    ok (se.songFromTemplate (place (full), parent, "one"), "the same name again"); wait (300);
    ok (se.file != one && se.file.existsAsFile(), "a second song of that name does not touch the first (" + se.file.getFullPathName() + ")");
    se.dropFresh();
    ok (one.existsAsFile() && one.getSiblingFile ("audio").isDirectory(), "the saved one stays");

    /* another name; and no template at all */
    v.askMode(); wait (60);
    if (mineTest (v, {}).startsWith (String ("MINE|") + full)) { mineTest (v, String (">") + other); ok (place (other).existsAsFile() && ! place (full).exists(), "RENAME"); mineTest (v, String (">") + bare); ModalComponentManager::getInstance()->cancelAllModalComponents(); wait (60); ok (place (other).existsAsFile(), "RENAME never goes over another one"); }
    clean();
    mineTest (v, "close");
    if (Session::templates().empty())
    {
        se.setUiSetting ("startMine", 1); v.askMode(); wait (40); ok (mineTest (v, {}) == "BASIC", "without a template of your own the start screen shows BASIC");
        mineTest (v, "MINE"); shot (v, "templates-none.png"); mineTest (v, "close");
    }
    se.setUiSetting ("startMine", wasTab);
    se.newSong(); wait (200); box.deleteRecursively();
    std::printf ("templates: %s\n", fails == 0 ? "ok" : "FAILED");
    return fails;
}
