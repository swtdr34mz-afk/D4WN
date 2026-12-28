/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Self-test `hands`: what a user of other DAWs does without thinking. Takes put together with the mouse, deleted without anything left
 * behind, a track deleted with Del, a clip dropped under the last track, the panel below with a double-click - and the notes of one
 * track played by another, heard in the finished file. With `handpics`: pictures in the working folder. */
#pragma once
#include "TestCard.h"
#include "ui/Views.h"

struct TakesTest
{
    MainView& v; const StringArray& args; int fails = 0;
    Session& se = v.session;
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    bool ok (bool good, const String& what) { std::printf ("hands: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }

    static MouseEvent ev (Component& c, Point<float> at, Point<float> down, int mods = ModifierKeys::leftButtonModifier, int clicks = 1)
    {
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (mods), 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, at != down);
    }
    void click (Arrange& a, Point<float> p) { a.mouseDown (ev (a, p, p)); a.mouseUp (ev (a, p, p)); }
    void drag (Arrange& a, Point<float> from, Point<float> to, bool letGo = true)
    {
        a.mouseDown (ev (a, from, from));
        for (float k : { 0.3f, 0.7f, 1.0f }) a.mouseDrag (ev (a, from + (to - from) * k, from));
        if (letGo) a.mouseUp (ev (a, to, from));
    }
    static File tone (const String& name, double hz, double secs)
    {
        auto f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
        const int n = (int) (secs * 48000);
        AudioBuffer<float> b (1, n);
        for (int i = 0; i < n; ++i) b.setSample (0, i, 0.4f * (float) std::sin (i * MathConstants<double>::twoPi * hz / 48000.0));
        auto os = f.createOutputStream();
        if (std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (os.release(), 48000, 1, 24, {}, 0)); w != nullptr) w->writeFromAudioSampleBuffer (b, 0, n);
        return f;
    }
    /* how loud a frequency is between two times of a file (hz 0: the loudest sample) */
    static double loud (const File& f, double from, double to, double hz)
    {
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr) return -1.0;
        const int n = (int) ((to - from) * r->sampleRate);
        AudioBuffer<float> x (2, n); x.clear(); r->read (&x, 0, n, (int64) (from * r->sampleRate), true, true);
        if (hz <= 0) return x.getMagnitude (0, n);
        double re = 0, im = 0;
        for (int i = 0; i < n; ++i) { const double w = i * MathConstants<double>::twoPi * hz / r->sampleRate; re += x.getSample (0, i) * std::cos (w); im += x.getSample (0, i) * std::sin (w); }
        return 2.0 * std::sqrt (re * re + im * im) / n;
    }
    File render (const String& name, te::AudioTrack* only)
    {
        auto f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile();
        auto p = se.renderParamsFor (f, only == nullptr, only);
        std::atomic<bool> done { false };
        te::Edit::ScopedRenderStatus rs (*se.edit, true);
        auto h = te::EditRenderer::render (p, [&done] (tl::expected<File, std::string> r) { if (! r.has_value()) std::printf ("hands: %s\n", r.error().c_str()); done = true; });
        for (int i = 0; i < 400 && ! done; ++i) wait (25);
        return f;
    }
    void picture (Component& c, const String& name)
    {
        if (! args.contains ("handpics")) return;
        FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate();
        PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), os);
    }

    /* what plays at a beat: the names of the clips, sorted */
    String at (te::AudioTrack& t, double beat)
    {
        StringArray n; const auto time = se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
        for (auto* c : t.getClips()) if (! c->isMuted() && c->getPosition().time.contains (time)) n.add (c->getName());
        n.sort (false); return n.joinIntoString ("+");
    }

    int run()
    {
        v.setView (1); wait (200);
        auto& arr = v.track.arrangement();
        auto& ts = se.edit->tempoSequence;
        const double beat = ts.toTime (te::BeatPosition::fromBeats (1)).inSeconds();
        if (! se.snapOn()) se.setSnap (true);

        /* ---- three rounds of a loop, never exactly as long as each other */
        auto* t = se.addAudioTrack(); t->setName ("VOICE");
        const char* names[] = { "one", "two", "three" }; const double hz[] = { 300, 700, 1900 }, more[] = { 0.0, 0.008, -0.006 };
        for (int i = 0; i < 3; ++i)
            t->insertWaveClip (names[i], tone (String ("hand-") + names[i] + ".wav", hz[i], 16 * beat + 0.1), { { te::TimePosition(), te::TimeDuration::fromSeconds (16 * beat + more[i]) }, {} }, false);
        se.showTakes (*t, true);
        ok (at (*t, 2) == "three" && at (*t, 14) == "three", "takes: the newest one plays (" + at (*t, 2) + ")");
        arr.pxPerBeat = 30.0f; arr.scrollBeats = 0;
        wait (150);
        const int row = se.tracks().indexOf (t);
        auto lanePt = [&] (int l, double b) { auto a = arr.takeArea (row); return Point<float> (arr.beatToX (b), (float) a.getY() + 2.0f + ((float) l + 0.5f) * (float) Arrange::takeRowH); };
        ok (arr.takeLanes (row).size() == 3, "takes: three lanes");

        drag (arr, lanePt (0, 4), lanePt (0, 8), false);
        picture (v, "hands-drag.png");
        arr.mouseUp (ev (arr, lanePt (0, 8), lanePt (0, 4)));
        drag (arr, lanePt (1, 11), lanePt (1, 8));         /* from right to left as well */
        ok (at (*t, 2) == "three" && at (*t, 6) == "one" && at (*t, 9) == "two" && at (*t, 14) == "three",
            "takes: dragged over, the parts play: " + at (*t, 2) + ", " + at (*t, 6) + ", " + at (*t, 9) + ", " + at (*t, 14));
        ok (at (*t, 7.9) == "one" && at (*t, 8.1) == "two", "takes: they hand over on the grid");
        picture (v, "hands-comp.png");
        auto song = render ("hands-takes.wav", t);
        auto lvl = [&] (double b, int which) { return loud (song, b * beat, (b + 1) * beat, hz[which]); };
        const double here = lvl (5, 0), wrong = lvl (5, 2) + lvl (5, 1);
        ok (here > 0.05 && wrong < here * 0.03 && lvl (9, 1) > 0.05 && lvl (13, 2) > 0.05, "takes: and that is what you hear (" + String (here, 3) + " against " + String (wrong, 4) + ")");
        double jump = 0;
        {
            AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (song));
            if (r != nullptr) { const int n = 4800; AudioBuffer<float> x (2, n); r->read (&x, 0, n, (int64) (8 * beat * r->sampleRate) - n / 2, true, true);
                for (int i = 2; i < n; ++i) jump = jmax (jump, (double) std::abs (x.getSample (0, i) - 2 * x.getSample (0, i - 1) + x.getSample (0, i - 2))); }
        }
        ok (jump < 0.4 * std::pow (MathConstants<double>::twoPi * 1900 / 44100.0, 2) * 2.0, "takes: no click where one hands over to the next (" + String (jump, 4) + ")");
        int pieces = t->getClips().size();
        drag (arr, lanePt (2, 0), lanePt (2, 16));
        ok (at (*t, 6) == "three" && t->getClips().size() == 3, "takes: the whole of one again, and every take is in one piece (" + String (pieces) + " -> " + String (t->getClips().size()) + ")");
        se.edit->getUndoManager().undo();
        ok (at (*t, 6) == "one" && at (*t, 9) == "two", "takes: UNDO brings the parts back");
        double shortest = 1000; for (auto* c : t->getClips()) shortest = jmin (shortest, c->getPosition().getLength().inSeconds());
        ok (shortest > beat * 0.9, "takes: no crumbs (shortest piece " + String (shortest, 3) + " s)");

        /* delete the take that plays in the middle: its lane goes, no hole */
        click (arr, lanePt (0, 6));
        arr.keyPressed (KeyPress (KeyPress::deleteKey));
        ok (arr.takeLanes (row).size() == 2 && at (*t, 6) == "three", "takes: Del deletes the take with every piece, another one plays there (" + at (*t, 6) + ", " + String ((int) arr.takeLanes (row).size()) + " lanes)");
        ok (se.deleteSilentTakes (*t) > 0 && at (*t, 9) == "two" && at (*t, 2) == "three", "takes: tidied up, what plays stays");
        for (auto* c : t->getClips()) if (c->isMuted()) ok (false, "takes: nothing silent is left");
        {   /* the x beside its name */
            const auto lanes = arr.takeLanes (row); const auto x = arr.takeX (row, 0).getCentre();
            click (arr, x);
            ok (arr.takeLanes (row).size() == lanes.size() - 1, "takes: the x deletes one too");
        }
        /* scissors still cut a take, and those cuts stay */
        if (! t->getClips().isEmpty())
        {
            auto* c = t->getClips()[0]; const int n = t->getClips().size(); const double b0 = ts.toBeats (c->getPosition().getStart()).inBeats();
            arr.setTool (Arrange::split); click (arr, lanePt (0, b0 + 1)); arr.setTool (Arrange::select);
            ok (t->getClips().size() == n + 1, "takes: the scissors cut in the lane");
            click (arr, lanePt (0, b0 + 0.5));
            ok (t->getClips().size() == n + 1, "takes: and the cut is still there after a click");
        }

        /* ---- the notes of another track */
        se.edit->getUndoManager().clearUndoHistory();
        auto* giver = se.addTrack (nullptr); giver->setName ("GIVER");
        auto* taker = se.addTrack (nullptr); taker->setName ("TAKER");
        if (auto* mc = se.addClip (*giver, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (8)))
            for (int i = 0; i < 8; ++i) mc->getSequence().addNote (60, te::BeatPosition::fromBeats (i), te::BeatDuration::fromBeats (0.7), 110, 0, nullptr);
        giver->setMute (true);
        for (auto* o : se.tracks()) if (o != taker) o->setMute (true);
        ok (loud (render ("hands-n0.wav", nullptr), 0, 3, 0) < 1.0e-4, "notes: without it the song is silent");
        ok (se.setNotesFrom (*taker, giver) && se.notesFrom (*taker) == giver, "notes: TAKER plays the notes of GIVER");
        const double whole = loud (render ("hands-n1.wav", nullptr), 0, 3, 0), alone = loud (render ("hands-n2.wav", taker), 0, 3, 0);
        ok (whole > 0.01, "notes: heard in the export, though GIVER is muted (" + String (whole, 3) + ")");
        ok (alone > 0.01, "notes: and in its own stem (" + String (alone, 3) + ")");
        ok (! se.setNotesFrom (*giver, taker), "notes: never round in a circle");
        if (auto* rack = se.beatTrack())
        {
            se.setNotesFrom (*taker, rack);
            const double r = loud (render ("hands-n3.wav", nullptr), 0, 3, 0);
            ok (r > 0.01, "notes: from the drum rack too, muted (" + String (r, 3) + ")");
        }
        /* live: the graph runs with it, start and stop, and the giver may go */
        se.togglePlay(); wait (400); se.togglePlay(); wait (150);
        se.setNotesFrom (*taker, giver);
        se.deleteTrack (giver);
        ok (se.notesFrom (*taker) == nullptr, "notes: the giver is deleted, nothing breaks");
        se.togglePlay(); wait (300); se.togglePlay(); wait (150);
        se.setNotesFrom (*taker, nullptr);
        for (auto* o : se.tracks()) o->setMute (false);

        /* ---- the note of a drum lane */
        if (se.beatTrack() != nullptr && se.stepClip() != nullptr)
        {
            const int was = se.laneNote (1);
            se.setLaneNote (1, 61); ok (se.laneNote (1) == 61, "drums: a lane plays another note");
            se.setLaneMuted (1, true); se.setLaneNote (1, 62); se.setLaneMuted (1, false);
            ok (se.laneNote (1) == 62, "drums: also while it is muted"); se.setLaneNote (1, was);
        }

        /* ---- a clip under the last track, Del on a track, the panel below */
        v.setView (1); wait (150);
        for (auto* c : t->getClips()) c->removeFromParent();
        auto* mc = se.addClip (*taker, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (4));
        arr.scrollBeats = 0; arr.pxPerBeat = 30.0f; wait (100);
        const int tracks = se.tracks().size(), tr = se.tracks().indexOf (taker);
        const Point<float> from (arr.beatToX (2), (float) arr.rowOf (tr).getCentreY()), under (arr.beatToX (2), (float) arr.rowTop (tracks) + 20.0f);
        drag (arr, from, under, false);
        picture (v, "hands-new.png");
        ok (arr.dropNew && se.tracks().size() == tracks, "new track: shown, not made before you let go");
        arr.mouseUp (ev (arr, under, from));
        auto* made = se.tracks().getLast();
        ok (se.tracks().size() == tracks + 1 && mc->getTrack() == made && made->getClips().size() == 1 && taker->getClips().isEmpty() && Session::isInstrumentTrack (*made), "new track: the clip is on it, with the same instrument");
        se.edit->getUndoManager().undo();
        ok (se.tracks().size() == tracks && taker->getClips().size() == 1, "new track: one UNDO takes it back");

        /* ---- a sample from the browser: exactly where the mouse is */
        {
            const auto wav = tone ("hand-drop.wav", 500, 0.8);
            auto* au = se.addAudioTrack(); au->setName ("AU"); wait (50);
            const int ar = se.tracks().indexOf (au); const int n0 = se.tracks().size();
            const StringArray f { wav.getFullPathName() };
            const int x = roundToInt (arr.beatToX (5.0)) + 2, y = arr.rowOf (ar).getCentreY();
            arr.fileDragMove (f, x, y);
            picture (v, "hands-drop.png");
            ok (arr.dropRow == ar && std::abs (arr.dropBeat - 5.0) < 0.01 && arr.dropLen > 0.5, "sample: seen where it will land");
            arr.filesDropped (f, x, y);
            const double b = au->getClips().isEmpty() ? -1 : ts.toBeats (au->getClips()[0]->getPosition().getStart()).inBeats();
            ok (se.tracks().size() == n0 && std::abs (b - 5.0) < 0.01, "sample: on the track under the mouse, at beat " + String (b, 2));
            Arrange::dropAnswer() = 2;
            arr.filesDropped (f, x, arr.rowTop (n0) + 30);
            auto* fresh = se.tracks().getLast();
            ok (se.tracks().size() == n0 + 1 && fresh->getClips().size() == 1 && fresh->state["d4wnFormat"].toString() == "stereo", "sample: under the last track a new one");
            Arrange::dropAnswer() = 1;
            arr.filesDropped (f, x, arr.rowOf (tr).getCentreY());
            ok (se.tracks().size() == n0 + 2 && se.tracks()[tr + 1]->getClips().size() == 1 && ! Session::isInstrumentTrack (*se.tracks()[tr + 1]), "sample: on an instrument it gets its own track right below");
            Arrange::dropAnswer() = -1;
            for (int i = 0; i < 6; ++i) se.setClickSound (i);
            ok (d4wnHome().getChildFile ("Clicks").getNumberOfChildFiles (File::findFiles, "*.wav") >= 10, "click: every sound is there"); se.setClickSound (0);
            while (se.tracks().size() > tracks) { auto* gone = se.tracks()[tr + 1]; se.deleteTrack (gone != nullptr ? gone : se.tracks().getLast()); }
            se.edit->getUndoManager().clearUndoHistory();
        }

        const Point<float> name (30.0f, (float) arr.rowOf (tr).getY() + 14.0f);
        click (arr, name);
        arr.keyPressed (KeyPress (KeyPress::deleteKey));
        ok (se.tracks().size() == tracks - 1 && ! se.tracks().contains (taker), "Del: the track whose name was clicked is gone");
        se.edit->getUndoManager().undo();
        ok (se.tracks().size() == tracks, "Del: UNDO brings it back");
        {   /* a clip picked after it: Del means the clip */
            auto* tk = se.tracks()[tr];
            if (tk != nullptr && tk->getClips().size() == 1)
            {
                click (arr, name); click (arr, from);
                arr.keyPressed (KeyPress (KeyPress::deleteKey));
                ok (se.tracks().size() == tracks && tk->getClips().isEmpty(), "Del: after a click on a clip it is the clip");
                arr.keyPressed (KeyPress (KeyPress::deleteKey));
                ok (se.tracks().size() == tracks, "Del: once more deletes no track");
            }
        }
        v.track.setLower (TrackView::mixT); wait (50);
        auto twice = [&] { click (arr, name); arr.mouseDown (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); arr.mouseDoubleClick (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); arr.mouseUp (ev (arr, name, name, ModifierKeys::leftButtonModifier, 2)); wait (50); };
        twice(); ok (v.track.lowerTab() < 0, "double-click on a name: the panel below closes");
        twice(); ok (v.track.lowerTab() == TrackView::mixT, "double-click again: it is back, the same tab");
        picture (v, "hands-end.png");
        /* ---- a microphone: mono, and heard with the speaker */
        ok (TestCard::plugIn (se.engine), "a sound card is there"); wait (400);
        const auto ins = se.audioInputs();
        ok (ins.size() == 3 && ! se.isMonoInput (ins[0]) && se.isMonoInput (ins[1]) && se.isMonoInput (ins[2]), "inputs: the pair and each one on its own (" + ins.joinIntoString (", ") + ")");
        auto* mic = se.addAudioTrack (true); auto* pair = se.addAudioTrack (false);
        ok (se.inputOf (*mic) == ins[1] && se.inputOf (*pair) == ins[0], "a mono and a stereo audio track");
        auto listen = [&] (float& l, float& r) { TestCard::peak (0) = 0; TestCard::peak (1) = 0; wait (350); l = TestCard::peak (0); r = TestCard::peak (1); };
        float l = 0, r = 0;
        TestCard::mic() = 0.3f; wait (300);
        listen (l, r); ok (l < 0.003f && r < 0.003f, "monitor: off, nothing is heard (" + String (l, 4) + ")");
        v.setView (1); wait (100);
        const int mr = se.tracks().indexOf (mic);
        click (arr, arr.headerButton (mr, 3).getCentre()); wait (500);
        listen (l, r); ok (l > 0.05f && std::abs (l - r) < 0.03f * l, "monitor: the speaker is on, you hear yourself in the middle (" + String (l, 3) + " / " + String (r, 3) + ")");
        ok (! se.isArmed (*mic), "monitor: and nothing records");
        picture (v, "hands-monitor.png");
        se.togglePlay(); wait (500); listen (l, r); ok (l > 0.05f, "monitor: while the song plays too"); se.togglePlay(); wait (300);
        se.setArmed (*mic, true); wait (300); se.setArmed (*mic, false); wait (400);
        listen (l, r); ok (l > 0.05f, "monitor: R on and off leaves it on");
        se.setInput (*mic, ins[2]); wait (500); listen (l, r); ok (l < 0.003f, "monitor: the other input is silent, the old one is gone (" + String (l, 4) + ")");
        se.setInput (*mic, ins[1]); wait (500); listen (l, r); ok (l > 0.05f, "monitor: back again");
        se.setMonitor (*mic, Session::monitorArmed); wait (400); listen (l, r); ok (l < 0.003f, "monitor: off again");
        se.setArmed (*mic, true); wait (500); listen (l, r); ok (l > 0.05f, "monitor: R alone still lets you hear it");
        se.setMonitor (*mic, Session::monitorNever); wait (400); listen (l, r); ok (l < 0.003f, "monitor: never, not even with R");
        se.setArmed (*mic, false); se.setMonitor (*mic, Session::monitorArmed); wait (300);
        /* STIMMBRUCH on the microphone: whoever hears himself is LIVE, played back and in a file it is STUDIO */
        {
            se.addEffect (*mic, Session::voiceTuneDesc()); wait (500);
            VoiceTunePlugin* tuner = nullptr; for (auto* p : mic->pluginList.getPlugins()) if (auto* x = dynamic_cast<VoiceTunePlugin*> (p)) tuner = x;
            ok (tuner != nullptr && ! tuner->isLiveNow(), "voice on a microphone: STUDIO while nobody listens");
            if (tuner != nullptr)
            {
                se.setMonitor (*mic, Session::monitorOn); wait (600); listen (l, r);
                ok (tuner->isLiveNow() && tuner->getLatencySeconds() < 0.002, "voice: the speaker makes it LIVE (" + String (tuner->getLatencySeconds() * 1000.0, 2) + " ms)");
                ok (l > 0.02f, "voice: and you hear yourself through it (" + String (l, 3) + ")");
                { te::Edit::ScopedRenderStatus rs (*se.edit, false); ok (! tuner->wantsLive(), "voice: a file gets STUDIO, speaker or not"); }
                se.togglePlay(); wait (500); se.setMonitor (*mic, Session::monitorArmed); wait (600);
                ok (! tuner->isLiveNow(), "voice: the speaker off while the song plays, STUDIO again");
                se.togglePlay(); wait (300);
                se.setArmed (*mic, true); wait (600); ok (tuner->isLiveNow(), "voice: R makes it LIVE");
                se.setMonitor (*mic, Session::monitorNever); wait (600); ok (! tuner->isLiveNow(), "voice: never heard, so no LIVE");
                se.setMonitor (*mic, Session::monitorArmed); wait (300);
                tuner->deleteFromParent(); wait (300);
            }
        }
        /* and what is recorded is one mono file */
        if (! se.isArmed (*mic)) { se.setArmed (*mic, true); wait (300); }
        const int had = mic->getClips().size();
        se.edit->getTransport().looping = false; se.edit->getTransport().setPosition ({}); se.toggleRecord(); wait (3200); se.toggleRecord(); wait (1500); if (se.edit->getTransport().isPlaying()) se.togglePlay(); wait (300);
        ok (mic->getClips().size() == had + 1 && pair->getClips().isEmpty(), "record: one take on the armed track (" + String (mic->getClips().size() - had) + ")");
        if (mic->getClips().size() > had)
            if (auto* w = dynamic_cast<te::WaveAudioClip*> (mic->getClips().getLast())) ok (te::AudioFile (se.engine, w->getCurrentSourceFile()).getNumChannels() == 1, "record: a mono file");
        se.setArmed (*mic, false); TestCard::mic() = 0.0f;
        std::printf (fails == 0 ? "hands: all good\n" : "hands: %d FAILED\n", fails);
        return fails;
    }
};
inline int testHands (MainView& v, const StringArray& args) { return TakesTest { v, args }.run(); }
