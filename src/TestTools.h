/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `handtools`: HAND, WARP, COLOUR in the bar at the top, and MUTE / SOLO / READ / WRITE over the tracks. With the mouse, and
   what WARP does is listened to */
#pragma once
#include "Session.h"
#include "Warp.h"
#include "ui/Views.h"
#include "ui/ColourCard.h"
#include "ui/SetupWindow.h"

struct ToolsTest
{
    MainView& v; Session& se = v.session; int fails = 0;
    bool ok (bool good, const String& what) { std::printf ("handtools: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    static te::TimePosition sec (double t) { return te::TimePosition::fromSeconds (t); }
    void picture (const char* name) { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); }

    static MouseEvent mouse (Component& c, Point<float> p, Point<float> down, int mods, int clicks = 1)
    { return { Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (mods), MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, p != down }; }
    void drag (Component& c, Point<float> a, Point<float> b, int mods = ModifierKeys::leftButtonModifier, const char* half = nullptr)
    {
        c.mouseMove (mouse (c, a, a, 0)); c.mouseDown (mouse (c, a, a, mods));
        if (a != b) for (int i = 1; i <= 4; ++i) c.mouseDrag (mouse (c, a + (b - a) * ((float) i / 4.0f), a, mods));
        if (half != nullptr) picture (half);
        c.mouseUp (mouse (c, b, a, mods)); wait (30);
    }

    /* four seconds with a hit at each of these times */
    File hitsAt (const String& name, const std::vector<double>& at, double length = 4.0)
    {
        const File f = File::getCurrentWorkingDirectory().getChildFile (name); f.deleteFile(); const double sr = 48000.0; AudioBuffer<float> b (1, (int) (length * sr)); b.clear(); Random r (7);
        for (double t : at) for (int i = 0; i < 2400; ++i) if (const int p = (int) (t * sr) + i; p < b.getNumSamples()) b.addSample (0, p, 0.7f * std::exp (-(float) i / 420.0f) * (std::sin ((float) i * 0.13f) * 0.7f + (r.nextFloat() - 0.5f) * 0.6f));
        std::unique_ptr<OutputStream> os (f.createOutputStream()); auto w = WavAudioFormat().createWriterFor (os, AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24));
        if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); return f;
    }
    /* the song from a to b as it comes out: where it bangs */
    std::vector<double> heard (double a, double b, float* top = nullptr)
    {
        const File f = File::getCurrentWorkingDirectory().getChildFile ("handtools-out.wav"); f.deleteFile();
        se.renderPiece (f, { sec (a), sec (b) }, [] (const File&) {}); for (int i = 0; i < 1200 && (se.exporting() || ! f.existsAsFile()); ++i) wait (25);
        std::vector<double> out; std::unique_ptr<AudioFormatReader> r (WavAudioFormat().createReaderFor (f.createInputStream().release(), true)); if (r == nullptr) return out;
        AudioBuffer<float> w (1, (int) r->lengthInSamples); r->read (&w, 0, w.getNumSamples(), 0, true, false); const float m = w.getMagnitude (0, w.getNumSamples()); if (top != nullptr) *top = m; if (m < 0.01f) { std::printf ("handtools:      nothing but silence, %d frames, waited for files: %d\n", w.getNumSamples(), (int) se.stillMaking()); return out; }
        const auto* x = w.getReadPointer (0); double last = -1;
        for (int i = 0; i < w.getNumSamples(); ++i) if (std::abs (x[i]) > m * 0.3f) { const double t = a + (double) i / r->sampleRate; if (last < 0 || t - last > 0.09) out.push_back (t); last = t; }
        return out;
    }
    static String said (const std::vector<double>& t) { String s; for (double x : t) s << String (x, 3) << " "; return s.trim(); }
    static bool near (const std::vector<double>& a, const std::vector<double>& b, double off) { if (a.empty() || a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); ++i) if (std::abs (a[i] - b[i]) > off) return false; return true; }

    void warpTest (Arrange& a)
    {
        se.edit->tempoSequence.getTempo (0)->setBpm (120.0); wait (60);
        /* 120 BPM: a beat is half a second. The third and the sixth hit are late, the clip begins a quarter of a second into the file and lies on bar 2 */
        const std::vector<double> rec { 0.25, 0.75, 1.32, 1.75, 2.25, 2.83, 3.25 }; const File f = hitsAt ("handtools-hits.wav", rec);
        auto* t = se.addAudioTrack(); t->setName ("TAKE"); auto wc = t->insertWaveClip ("Take", f, { { sec (2.0), sec (5.5) }, te::TimeDuration::fromSeconds (0.25) }, false); auto& c = *wc; wait (200);
        const double b0 = c.getStartBeat().inBeats(); picture ("warp-over.png"); for (int i = 0; i < 80 && (a.thumbs.count (c.itemID) == 0 || a.thumbs[c.itemID]->getNumSamplesFinished() <= 0); ++i) { wait (50); picture ("warp-over.png"); }      /* (its wave is read) */
        ok (a.thumbs.count (c.itemID) != 0 && a.thumbs[c.itemID]->getNumSamplesFinished() > 0, "its wave is drawn");
        ok (std::abs (b0 - 4.0) < 1.0e-6 && std::abs (warp::toFile (c, 5.0) - 0.75) < 1.0e-6 && std::abs (warp::toBeat (c, 0.75) - 5.0) < 1.0e-6, "WARP: knows where in the recording a beat lies");
        const auto h = warp::hits (se, c, 0.0, 4.0); ok (near (h, rec, 0.004), "the hits are heard: " + said (h));
        float loud = 0; const auto before = heard (1.5, 6.0, &loud); ok (near (before, { 2.0, 2.5, 3.07, 3.5, 4.0, 4.58, 5.0 }, 0.004), "before: " + said (before));

        se.setSnap (true); se.setGrid (1.0); se.selectOnly (nullptr); a.pxPerBeat = 60.0f; a.scrollBeats = 0; a.repaint(); wait (60); const int row = se.tracks().indexOf (t); auto y = [&] { return (float) a.rowOf (row).getCentreY() + 6.0f; };
        v.keyPressed (KeyPress ('0', 0, '0')); ok (a.tool == Arrange::pull && v.track.tools.toolRect (Arrange::pull).getWidth() > 20, "key 0: WARP");
        /* the late hit onto beat 6: the mouse is a few pixels beside it */
        const float from = a.beatToX (warp::toBeat (c, 1.32)) + 4.0f; a.mouseMove (mouse (a, { from, y() }, { from, y() }, 0)); ok (a.warpOver == c.itemID && ! a.warpPin && std::abs (a.warpAt - 1.32) < 0.004, "under the mouse: the hit beside it"); picture ("warp-over.png");
        drag (a, { from, y() }, { a.beatToX (6.0) + 5.0f, y() }, ModifierKeys::leftButtonModifier, "warp-hand.png");
        auto p = warp::pins (c); const auto in = [&] { std::vector<warp::Pin> o; for (auto& q : warp::pins (c)) if (warp::inside (c, q)) o.push_back (q); return o; };
        ok (in().size() == 1 && std::abs (in()[0].src - 1.32) < 0.004 && std::abs (in()[0].at - 1.25) < 1.0e-4 && c.getWarpTime(), "pulled: the hit is pinned on the beat");
        const auto now = heard (1.5, 6.0, &loud); ok (near ({ now.begin(), now.begin() + jmin (3, (int) now.size()) }, { 2.0, 2.5, 3.0 }, 0.02) || (now.size() == 7 && std::abs (now[2] - 3.0) < 0.012), "one hears it on the beat: " + said (now)); ok (now.size() == 7 && std::abs (now[0] - 2.0) < 0.012 && loud > 0.2f, "and the first one stays");
        picture ("warp-done.png");
        /* between two pins only the sound between them moves */
        for (double hit : { 0.75, 1.75, 2.25 }) { const float x = a.beatToX (warp::toBeat (c, warp::place (warp::pins (c), hit))); drag (a, { x, y() }, { a.beatToX (std::round (a.xToBeat (x))) + 1.0f, y() }); }
        const auto pinned = heard (1.5, 6.0); ok (in().size() == 4 && near (pinned, { 2.0, 2.5, 3.0, 3.5, 4.0, 4.58, 5.0 }, 0.02), "four pins, the rest stays: " + said (pinned));
        { const auto one = in()[1]; const float x = a.beatToX (warp::toBeat (c, one.at)); drag (a, { x, y() }, { a.beatToX (40.0), y() }); const auto q = in(); ok (q.size() == 4 && q[1].at < q[2].at && q[1].at > one.at, "never over its neighbour"); se.stepBack(); wait (40); ok (std::abs (in()[1].at - one.at) < 1.0e-6, "one UNDO: back"); }
        /* out again, all of them by UNDO, and a new one after that is a real one */
        { const float x = a.beatToX (warp::toBeat (c, in()[3].at)); a.mouseDoubleClick (mouse (a, { x, y() }, { x, y() }, ModifierKeys::leftButtonModifier, 2)); wait (30); ok (in().size() == 3, "double-click: the pin is out"); }
        for (int i = 0; i < 12 && c.getWarpTime(); ++i) { se.stepBack(); wait (20); } ok (! c.getWarpTime() && in().empty(), "UNDO as far as it goes: as recorded"); ok (near (heard (1.5, 6.0), before, 0.002), "and it sounds like that");
        const int n = warp::ontoGrid (se, c, 1.0); const auto all = heard (1.5, 6.0); ok (n >= 5 && near (all, { 2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0 }, 0.02), "every hit onto the grid (" + String (n) + "): " + said (all)); picture ("warp-grid.png");
        ok (c.state.getChildWithName (te::IDs::WARPTIME).getChildWithName (te::IDs::WARPMARKERS).getNumChildren() >= 7, "the pins are in the song");
        /* cut in two: both halves sound as before; moved, it goes along */
        se.splitClipsAt (7.0, &c); wait (100); ok (t->getClips().size() == 2 && near (heard (1.5, 6.0), all, 0.01), "cut in two: it sounds the same"); se.stepBack(); wait (60);
        {   /* merged with another one: the warped sound is in the new file */
            auto more = t->insertWaveClip ("More", f, { { sec (6.5), sec (7.5) }, te::TimeDuration::fromSeconds (0.25) }, false); wait (60); se.setClipSelection ({ &c, more.get() }); warp::pull (se, c, in()[0].src, in()[0].at + 1.0e-3); se.setClipSelection ({ &c, more.get() }); se.glueClips();
            for (int i = 0; i < 600 && se.exporting(); ++i) wait (25); wait (300); auto both = all; both.push_back (6.5); both.push_back (7.0); const auto got = heard (1.5, 7.4); ok (t->getClips().size() == 1 && near (got, both, 0.01), "merged right after warping: the warped sound (" + said (got) + ")"); se.stepBack(); se.stepBack(); wait (60);
            for (auto* x : Array<te::Clip*> (t->getClips())) if (x->getName() == "More") x->removeFromParent(); wait (60);
        }
        c.setStart (sec (3.0), false, true); wait (60); { auto there = all; for (auto& x : there) x += 1.0; ok (near (heard (2.5, 7.0), there, 0.01), "moved by a bar: the hits go along"); } c.setStart (sec (2.0), false, true); wait (60);
        /* saved and opened */
        { const auto was = warp::pins (c); wc = nullptr;      /* (no hand on the old song's clip) */ const File song = File::getCurrentWorkingDirectory().getChildFile ("handtools.d4wn"); song.deleteFile(); se.saveTo (song); wait (200); ok (se.load (song), "opened again"); wait (500); te::AudioClipBase* back = nullptr; for (auto* x : se.tracks()) for (auto* k : x->getClips()) if (k->getName() == "Take") back = dynamic_cast<te::AudioClipBase*> (k);
          ok (back != nullptr && back->getWarpTime() && warp::pins (*back).size() == was.size(), "saved and opened: still warped"); ok (back != nullptr && near (heard (1.5, 6.0), all, 0.01), "and it sounds like that");
          if (back != nullptr)
          {
              /* the whole clip longer: the pins go along */
              se.stretchClip (*back, back->getLengthInBeats().inBeats() * 1.5); wait (400); const auto big = heard (1.5, 8.0); std::vector<double> want; for (double x : all) want.push_back (2.0 + (x - 2.0) * 1.5); ok (near (big, want, 0.03), "stretched as well: " + said (big));
              ok (std::abs (warp::toBeat (*back, 1.25) - (4.0 + 2.0 * 1.5)) < 0.01, "and a pin is drawn where it is heard"); picture ("warp-long.png");
              warp::clear (se, *back); ok (! back->getWarpTime() && ! warp::warped (*back), "as it was recorded");
          } }
        /* what can't be warped says so */
        String why; ok (! warp::can (nullptr, &why) && why.isNotEmpty(), "beside a clip: what to do"); auto* m = se.addTrack (nullptr); auto* mc = se.addClip (*m, te::BeatPosition(), te::BeatDuration::fromBeats (4)); ok (! warp::can (mc, &why) && why.contains ("notes"), "a clip of notes: says so");
        mc->getSequence().addNote (60, te::BeatPosition::fromBeats (2), te::BeatDuration::fromBeats (1), 100, 0, nullptr); wait (60); a.scrollBeats = 0; { const int r = se.tracks().indexOf (m); a.scrollY = 0; a.clampScroll(); const float yy = (float) a.rowOf (r).getCentreY(); drag (a, { a.beatToX (4.0) - 3.0f, yy }, { a.beatToX (8.0), yy }); ok (std::abs (mc->getLengthInBeats().inBeats() - 8.0) < 0.01 && std::abs (mc->getSequence().getNotes()[0]->getStartBeat().inBeats() - 4.0) < 0.01, "its right edge with WARP: all of it longer"); }
    }

    int run()
    {
        auto& tv = v.track; auto& a = tv.arrange; auto& bar = tv.tools; const auto was = v.getBounds(); const int colourWas = se.uiSetting ("paintColour", 0);
        se.newSong(); wait (300); se.setupSong (Session::beats | Session::synths, Session::Mode::pro); v.applyMode(); v.setView (1); v.setSize (1536, 864); wait (300);
        for (auto* t : se.tracks()) for (int i = t->getClips().size(); --i >= 0;) t->getClips()[i]->removeFromParent();

        /* the bar */
        { bool all = true; for (int t : Arrange::allTools()) { all = all && ! bar.toolRect (t).isEmpty(); bar.mouseDown (mouse (bar, bar.toolRect (t).getCentre(), bar.toolRect (t).getCentre(), ModifierKeys::leftButtonModifier)); all = all && a.tool == t; } ok (all && Arrange::allTools().size() == 11, "eleven tools in the bar, a click takes each of them"); }
        v.keyPressed (KeyPress ('9', 0, '9')); ok (a.tool == Arrange::hand, "key 9: the HAND"); v.keyPressed (KeyPress ('1', 0, '1')); ok (a.tool == Arrange::select, "key 1: the arrow");
        for (int w : { 1100, 1280, 1366, 1536, 1920 }) { v.setSize (w, w < 1300 ? 720 : 864); wait (40); String gone; for (int t : Arrange::allTools()) if (bar.toolRect (t).isEmpty()) gone << Arrange::toolName (t).upToFirstOccurrenceOf (":", false, false) << ", "; ok (! bar.item (8).isEmpty() && (w < 1280 || gone.isEmpty()), "at " + String (w) + (gone.isEmpty() ? String (": all of them") : ": without " + gone.dropLastCharacters (2))); } v.setSize (1536, 864); wait (60);

        /* the HAND */
        auto* syn = se.addTrack (nullptr); syn->setName ("LEAD"); auto* two = se.addTrack (nullptr); two->setName ("PAD"); wait (60);
        auto* c1 = se.addClip (*syn, te::BeatPosition(), te::BeatDuration::fromBeats (8)); auto* c2 = se.addClip (*syn, te::BeatPosition::fromBeats (8), te::BeatDuration::fromBeats (8)); auto* c3 = se.addClip (*two, te::BeatPosition(), te::BeatDuration::fromBeats (8)); wait (60);
        a.pxPerBeat = 40.0f; a.scrollBeats = 8.0; a.repaint(); wait (30); const float mid = (float) a.rulerH() + 90.0f; const Point<float> at ((float) a.headerW + 300.0f, mid);
        v.keyPressed (KeyPress ('9', 0, '9')); drag (a, at, at + Point<float> (120.0f, 0)); ok (std::abs (a.scrollBeats - 5.0) < 0.05 && c1->getStartBeat().inBeats() == 0.0, "the HAND takes the song along, and no clip"); drag (a, at, at - Point<float> (120.0f, 0)); ok (std::abs (a.scrollBeats - 8.0) < 0.05, "and back");
        v.keyPressed (KeyPress ('1', 0, '1')); drag (a, at, at + Point<float> (80.0f, 0), ModifierKeys::middleButtonModifier); ok (std::abs (a.scrollBeats - 6.0) < 0.05, "the middle button is a hand with every tool"); a.scrollBeats = 0; a.repaint();

        /* COLOUR */
        auto colourOf = [] (te::Clip* c) { return Session::clipColour (*c, Colours::black); }; auto spot = [&] (te::AudioTrack* t, double b) { return Point<float> (a.beatToX (b), (float) a.rowOf (se.tracks().indexOf (t)).getCentreY()); };
        a.setPaintColour (theme::clipColour (4)); se.selectOnly (nullptr); a.setTool (Arrange::tint); drag (a, spot (syn, 2.0), spot (syn, 12.0));
        ok (colourOf (c1) == theme::lamp (theme::clipColour (4)) && colourOf (c2) == colourOf (c1) && colourOf (c3) == Colours::black, "COLOUR: swept over two clips, both have it"); picture ("tools-colour.png");
        se.stepBack(); ok (colourOf (c1) == Colours::black && colourOf (c2) == Colours::black, "one UNDO for the sweep"); drag (a, spot (two, 2.0), spot (two, 2.0)); ok (colourOf (c3) == theme::lamp (theme::clipColour (4)), "a click: this one");
        { std::unique_ptr<Component> card (TrackView::Tools::colourCard (a)); auto& cc = dynamic_cast<ColourCard&> (*card); Image im (Image::RGB, cc.getWidth(), cc.getHeight(), true); { Graphics g (im); g.fillAll (theme::dark (0xff101216)); cc.paintEntireComponent (g, true); } FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("tools-card.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (im, os);
          se.setClipSelection ({ c1, c2 }); a.setTool (Arrange::select); cc.pick (10); ok (colourOf (c1) == theme::lamp (theme::clipColour (10)) && colourOf (c2) == colourOf (c1) && a.tool == Arrange::select && a.paintColour() == theme::clipColour (10), "marked clips get a colour at once"); cc.pick (-1); ok (colourOf (c1) == Colours::black, "and the track's own again");
          se.selectOnly (nullptr); cc.pick (2); ok (a.tool == Arrange::tint, "nothing marked: the brush is in the hand"); }
        a.setTool (Arrange::select);

        /* over the tracks */
        auto press = [&] (int i) { const auto p = a.allSwitch (i).getCentre(); drag (a, p, p); };
        ok (! a.allSwitch (3).isEmpty() && a.allSwitch (0).getX() > 4 && a.allSwitch (3).getRight() < (float) a.headerW && a.allSwitch (0).getBottom() < (float) a.timeH() && a.allSwitch (0).getY() > (float) a.barW(), "MUTE, SOLO, READ, WRITE stand over the tracks");
        syn->setMute (true); two->setMute (true); wait (20); ok (se.anyMuted(), "two are muted"); picture ("tools-mute.png"); press (0); ok (! syn->isMuted (false) && ! two->isMuted (false), "MUTE: every track is heard"); press (0); ok (syn->isMuted (false) && two->isMuted (false) && ! se.beatTrack()->isMuted (false), "once more: as before"); press (0);
        two->setSolo (true); wait (20); press (1); ok (! se.anySolo(), "SOLO: off"); press (1); ok (two->isSolo (false) && ! syn->isSolo (false), "once more: as before"); press (1);
        auto& arm = se.edit->getAutomationRecordManager(); press (3); ok (arm.isWritingAutomation() && v.top.autoW.lit(), "WRITE is AUTO"); press (3); ok (! arm.isWritingAutomation(), "and off");
        {   /* READ: a volume that runs down */
            auto* vp = syn->getVolumePlugin(); auto& ap = *vp->volParam; ap.getCurve().clear (nullptr); ap.getCurve().addPoint (sec (0.0), 0.8f, 0.0f, nullptr); ap.getCurve().addPoint (sec (8.0), 0.2f, 0.0f, nullptr); auto& tr = se.edit->getTransport();
            auto at2 = [&] (double t) { tr.setPosition (sec (t)); wait (250); vp->setAutomatableParamPosition (sec (t)); return ap.getCurrentValue(); };
            const float x = at2 (1.0), y = at2 (7.0); press (2); ok (! arm.isReadingAutomation(), "READ: off"); ap.setParameter (0.55f, sendNotification); const float p = at2 (1.0), q = at2 (7.0); ok (x - y > 0.3f && std::abs (p - 0.55f) < 0.02f && std::abs (q - 0.55f) < 0.02f && ! ap.getCurve().bypass.get(), "READ off: the fader stays where you put it (" + String (x, 2) + " " + String (y, 2) + " | " + String (p, 2) + " " + String (q, 2) + ")");
            press (2); const float r = at2 (1.0), t = at2 (7.0); ok (arm.isReadingAutomation() && std::abs (r - x) < 0.02f && std::abs (t - y) < 0.02f, "READ on: the curve has it again"); tr.setPosition (sec (0.0));
            press (2); press (3); ok (arm.isReadingAutomation() && arm.isWritingAutomation(), "WRITE puts READ on as well"); press (3);
        }
        {   /* the mouse wheel in SETUP: over a text, beside a card, over a control and over the list at the left */
            v.setSize (1200, 620); v.openSetup (0); wait (400); auto* w = v.setup(); bool any = false;
            if (ok (w != nullptr && w->getPeer() != nullptr, "SETUP is open"))
                for (int page = 0; page < setupui::numPages; ++page)
                {
                    w->show (page); wait (60); if (! w->scrolls()) continue; any = true; int dead = 0, spots = 0; MouseWheelDetails d; d.deltaX = 0; d.isReversed = d.isInertial = false; d.isSmooth = true;
                    for (int x = 20; x < w->getWidth() - 10; x += 47) for (int y = 90; y < w->getHeight() - 50; y += 61)
                    { ++spots; d.deltaY = 50.0f; w->getPeer()->handleMouseWheel (MouseInputSource::InputSourceType::mouse, { (float) x, (float) y }, Time::currentTimeMillis(), d); const int top = w->scrolled(); d.deltaY = -0.3f; w->getPeer()->handleMouseWheel (MouseInputSource::InputSourceType::mouse, { (float) x, (float) y }, Time::currentTimeMillis(), d); dead += w->scrolled() > top ? 0 : 1; }
                    ok (dead == 0, "SETUP, page " + String (page + 1) + ": the wheel scrolls, wherever the mouse is (" + String (dead) + " of " + String (spots) + " places dead)");
                }
            ok (any, "there is a page that scrolls"); v.closeSetup(); v.setSize (1536, 864); wait (200);
        }
        warpTest (a);
        a.setTool (Arrange::select); if (colourWas != 0) se.setUiSetting ("paintColour", colourWas); v.setBounds (was); se.newSong(); wait (200);
        std::printf ("handtools: %s\n", fails == 0 ? "ok" : "FAIL"); return fails;
    }
};
