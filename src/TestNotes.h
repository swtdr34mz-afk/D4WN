/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* self-test `notetools`: the note editor in real hands - every tool, the scroll bars, the zoom, the ruler, the lanes under the notes */
#pragma once
#include "Session.h"
#include "ui/Views.h"

struct NotesTest
{
    MainView& v;
    int fails = 0;
    bool ok (bool good, const String& what) { std::printf ("notes: %s %s\n", good ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); if (! good) ++fails; return good; }
    static void wait (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

    int run()
    {
        auto& se = v.session; auto& tv = v.track; auto& kr = tv.keys;
        const int left = ModifierKeys::leftButtonModifier, ctrl = ModifierKeys::ctrlModifier, shift = ModifierKeys::shiftModifier, alt = ModifierKeys::altModifier;
        auto ev = [] (Component& c, Point<float> p, Point<float> down, int mods, int clicks = 1) {
            return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (mods), 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, p != down); };
        auto drag = [&] (Component& c, Point<float> a, Point<float> b, int mods = 0, int clicks = 1) {
            c.mouseDown (ev (c, a, a, left | mods, clicks)); for (int i = 1; i <= 8; ++i) c.mouseDrag (ev (c, a + (b - a) * ((float) i / 8.0f), a, left | mods, clicks)); c.mouseUp (ev (c, b, a, left | mods, clicks)); };
        auto click = [&] (Point<float> p, int mods = 0, int clicks = 1) { kr.mouseDown (ev (kr, p, p, left | mods, clicks)); kr.mouseUp (ev (kr, p, p, left | mods, clicks)); };
        auto key = [&] (int code, int mods = 0) { return kr.keyPressed (KeyPress (code, ModifierKeys (mods), 0)); };
        auto pic = [&] (const char* name) { Image img (Image::RGB, v.getWidth(), v.getHeight(), true); Graphics g (img); v.paintEntireComponent (g, true);
            FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile (name)); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (img, os); };

        se.newSong(); wait (300); se.setMode (Session::Mode::pro); v.applyMode(); v.setView (1);
        for (auto* t : se.tracks()) se.edit->deleteTrack (t);
        auto* t = se.addTrack (nullptr); auto* other = se.addTrack (nullptr); wait (200);
        se.setSnap (true); se.setGrid (0.5);
        auto* c = se.addClip (*t, te::BeatPosition::fromBeats (4), te::BeatDuration::fromBeats (16));
        se.selectTrack (t); se.selectOnly (c); tv.setLower (TrackView::editT); tv.layout.setItemPosition (1, 200); tv.resized(); tv.bar.onMoved(); wait (300);
        auto& seq = c->getSequence();
        auto count = [&] { return seq.getNumNotes(); };
        auto note = [&] (double b, int n) { for (auto* x : seq.getNotes()) if (x->getNoteNumber() == n && std::abs (x->getStartBeat().inBeats() - b) < 0.02) return x; return (te::MidiNote*) nullptr; };
        auto len = [] (te::MidiNote* n) { return n != nullptr ? n->getLengthBeats().inBeats() : -1.0; };
        auto put = [&] (double b, int n, double l = 0.5) { return seq.addNote (n, te::BeatPosition::fromBeats (b), te::BeatDuration::fromBeats (l), 100, 0, nullptr); };
        auto empty = [&] { seq.clear (nullptr); kr.prune(); kr.setTool (1); kr.fitNow(); };
        auto mark = [&] { se.edit->getUndoManager().beginNewTransaction(); }; auto undo = [&] { se.edit->getUndoManager().undo(); kr.prune(); };
        const float rowWas = std::exchange (kr.noteH, 13.0f); const int laneWas = std::exchange (kr.laneSize, 70);
        kr.fitNow();
        if (! ok (kr.isVisible() && kr.getHeight() > 300, "NOTES is open: " + kr.getBounds().toString())) return fails;

        /* the arrow never draws by a click */
        const auto mid = kr.yToNote ((float) kr.area().getCentreY());
        click (kr.spot (2.1, mid)); click (kr.spot (5.1, mid + 3)); drag (kr, kr.spot (3, mid + 2), kr.spot (6, mid - 2));
        ok (count() == 0, "arrow: clicks and frames on nothing set no note (" + String (count()) + ")");
        click (kr.spot (2.1, mid), 0, 2); ok (count() == 1 && note (2.0, mid) != nullptr && std::abs (len (note (2.0, mid)) - 0.5) < 0.01, "arrow: a double-click sets one, as long as the grid");
        drag (kr, kr.spot (6.1, mid), kr.spot (7.9, mid), 0, 2); ok (std::abs (len (note (6.0, mid)) - 2.0) < 0.01, "arrow: a double-click that is dragged makes it longer (" + String (len (note (6.0, mid))) + ")");
        put (4, mid + 2); put (4.5, mid + 4);
        drag (kr, kr.spot (3.7, mid + 5), kr.spot (5.2, mid + 1)); ok (kr.selected().size() == 2, "arrow: a frame selects the notes in it (" + String (kr.selected().size()) + ")");
        click (kr.spot (2.2, mid), shift); ok (kr.selected().size() == 3, "shift+click: one more"); click (kr.spot (2.2, mid), shift); ok (kr.selected().size() == 2, "shift+click again: without it");
        drag (kr, kr.spot (4.2, mid + 2), kr.spot (5.2, mid + 3)); ok (note (5, mid + 3) != nullptr && note (5.5, mid + 5) != nullptr, "drag: all selected notes move, in time and pitch");
        click (kr.spot (5.2, mid + 3)); ok (kr.selected().size() == 1, "a click on one of several: only that one");
        drag (kr, kr.spot (5.2, mid + 3), kr.spot (7.2, mid + 3) + Point<float> (0, 1.0f), ctrl); ok (note (7, mid + 3) != nullptr, "ctrl: only to the side");
        const int before = count(); drag (kr, kr.spot (7.2, mid + 3), kr.spot (9.2, mid + 3), alt); ok (count() == before + 1 && note (7, mid + 3) != nullptr && note (9, mid + 3) != nullptr, "alt+drag: a copy, the note stays");
        { auto* n = note (9, mid + 3); const auto r = kr.placeOf (*n); drag (kr, { r.getRight() - 2.0f, r.getCentreY() }, kr.spot (10.5, mid + 3)); ok (std::abs (len (n) - 1.5) < 0.01, "its right end: longer (" + String (len (n)) + ")");
          const auto q = kr.placeOf (*n); drag (kr, { q.getX() + 2.0f, q.getCentreY() }, kr.spot (9.52, mid + 3)); ok (note (9.5, mid + 3) == n && std::abs (len (n) - 1.0) < 0.01, "its left end: later, the end stays"); }
        click (kr.spot (12, mid - 4)); ok (kr.selected().isEmpty(), "a click on nothing lets go");
        {   /* QUANTIZE: the button, Q, Ctrl + Q and Alt + Q; the picked notes, or all of them */
            const double g = se.autoQuantizeGridSetting(); se.setAutoQuantizeGrid (0.25); empty();
            auto loose = [&] { seq.clear (nullptr); kr.prune(); put (0.07, 60); put (1.31, 62); put (2.92, 64); put (15.95, 65); mark(); };
            auto all = [&] { return note (0, 60) != nullptr && note (1.25, 62) != nullptr && note (3, 64) != nullptr; };
            wait (200); pic ("notes-quantize.png");
            loose(); click (kr.quantBtn.toFloat().getCentre()); ok (all() && count() == 4 && note (15.95, 65) != nullptr, "QUANTIZE: nothing picked, all notes; one just before the end stays where it can be heard"); undo(); ok (note (1.31, 62) != nullptr && note (2.92, 64) != nullptr, "one UNDO takes it back");
            loose(); key ('q'); ok (all(), "Q"); loose(); key ('q', ModifierKeys::ctrlModifier); ok (all(), "Ctrl + Q"); loose(); key ('q', ModifierKeys::altModifier); ok (all(), "Alt + Q"); loose(); v.keyPressed (KeyPress ('q', ModifierKeys (ModifierKeys::ctrlModifier), 0)); ok (all(), "Ctrl + Q with the keyboard elsewhere in D4WN");
            loose(); ok (! key ('q', ModifierKeys::ctrlModifier | ModifierKeys::altModifier) && ! all(), "AltGr + Q is an @"); kr.fitNow(); click (kr.spot (1.4, 62)); ok (kr.selected().size() == 1, "one picked"); key ('q'); ok (note (1.25, 62) != nullptr && note (0.07, 60) != nullptr, "only the picked one");
            loose(); se.setAutoQuantizeGrid (1.0 / 3.0); key ('q'); ok (note (4.0 / 3.0, 62) != nullptr && note (3, 64) != nullptr, "triplets (" + Session::gridName (1.0 / 3.0) + ")");
            loose(); se.setAutoQuantizeGrid (1.0); key ('q'); ok (note (1, 62) != nullptr, "the grid at the top and here is the same one");
            {   /* a clip that lies beside the grid jumps onto it, with its notes */
                auto& ts = se.edit->tempoSequence; auto at = [&] { return ts.toBeats (c->getPosition().getStart()).inBeats(); }; const double was = at(), long0 = c->getPosition().getLength().inSeconds();
                seq.clear (nullptr); kr.prune(); put (1.02, 62); c->setStart (ts.toTime (te::BeatPosition::fromBeats (was + 0.07)), false, true); se.setAutoQuantizeGrid (0.25); mark(); se.quantizeClips (0.25);
                ok (std::abs (at() - was) < 1.0e-3 && note (1.0, 62) != nullptr && std::abs (c->getPosition().getLength().inSeconds() - long0) < 1.0e-3, "Q on a clip: it jumps onto the grid (" + String (at(), 3) + "), as long as before, its notes too");
            }
            se.setAutoQuantizeGrid (g); empty();
        }
        const int then = count(); click (kr.spot (12.1, mid - 4), alt); ok (count() == then + 1, "alt: the arrow is a pencil for a moment");

        /* pencil */
        empty(); key ('8'); ok (kr.tool == Arrange::draw, "key 8: the pencil");
        click (kr.spot (1.1, mid)); ok (count() == 1 && std::abs (len (note (1, mid)) - 0.5) < 0.01, "pencil: a click sets a note");
        drag (kr, kr.spot (2.1, mid), kr.spot (3.9, mid)); ok (std::abs (len (note (2, mid)) - 2.0) < 0.01, "pencil: dragged, its length");
        { const auto p = kr.spot (5.1, mid); drag (kr, p, p + Point<float> (0, 60)); auto* n = note (5, mid); ok (n != nullptr && n->getVelocity() < 75 && std::abs (len (n) - 0.5) < 0.01, "pencil: dragged down, softer (" + String (n != nullptr ? n->getVelocity() : -1) + ")"); }
        drag (kr, kr.spot (2.5, mid), kr.spot (2.9, mid)); ok (std::abs (len (note (2, mid)) - 1.0) < 0.01, "pencil: on a note, its end comes to the mouse"); ok (count() == 3, "pencil: no second note on top");

        /* scissors, glue, mute, eraser */
        empty(); auto* n4 = put (4, mid, 2.0); put (8, mid, 1.0); juce::ignoreUnused (n4); key ('3');
        click (kr.spot (5.05, mid)); ok (count() == 3 && std::abs (len (note (4, mid)) - 1.0) < 0.01 && std::abs (len (note (5, mid)) - 1.0) < 0.01, "scissors: cut on the grid");
        key ('4'); click (kr.spot (4.2, mid)); ok (count() == 2 && std::abs (len (note (4, mid)) - 2.0) < 0.01, "glue: one again"); click (kr.spot (4.2, mid)); ok (count() == 1 && std::abs (len (note (4, mid)) - 5.0) < 0.01, "glue: and the gap to the next one closed");
        empty(); for (int i = 0; i < 4; ++i) put (2 + i, mid); key ('7'); drag (kr, kr.spot (2.2, mid), kr.spot (4.2, mid));
        { int m = 0; for (auto* n : seq.getNotes()) m += n->isMute() ? 1 : 0; ok (m == 3, "mute: swept over three (" + String (m) + ")");
          juce::MidiMessageSequence out = seq.exportToPlaybackMidiSequence (*c, te::MidiList::TimeBase::beats, false); int on = 0; for (int i = 0; i < out.getNumEvents(); ++i) on += out.getEventPointer (i)->message.isNoteOn() ? 1 : 0; ok (on == 1, "mute: they are not played (" + String (on) + " of 4)"); }
        click (kr.spot (3.2, mid)); ok (! note (3, mid)->isMute(), "mute: once more and it sounds");
        key ('5'); mark(); drag (kr, kr.spot (3.2, mid), kr.spot (5.2, mid)); ok (count() == 1, "eraser: swept over three (" + String (count()) + " left)"); undo(); ok (count() == 4, "UNDO: they are back");
        /* line */
        empty(); key ('9'); drag (kr, kr.spot (0.05, mid - 3), kr.spot (3.95, mid + 4)); ok (count() == 8 && note (0, mid - 3) != nullptr && note (3.5, mid + 4) != nullptr, "line: a run of notes on the grid (" + String (count()) + ")");
        /* right-click: never deletes */
        kr.setTool (1); { const int was = count(); kr.sel.clear(); if (SystemStats::getEnvironmentVariable ("D4WN_MENU", {}).isNotEmpty()) { v.setOpaque (true); v.addToDesktop (0); v.setVisible (true); v.toFront (true); wait (400); } kr.mouseDown (ev (kr, kr.spot (0.2, mid - 3), kr.spot (0.2, mid - 3), ModifierKeys::rightButtonModifier)); wait (150); { auto& d = Desktop::getInstance(); bool shown = false; for (int i = 0; i < d.getNumComponents(); ++i) if (auto* m = d.getComponent (i); m != nullptr && m != &v && m->isVisible() && m->getHeight() > 200) { const auto im = m->createComponentSnapshot (m->getLocalBounds()); FileOutputStream os (File::getCurrentWorkingDirectory().getChildFile ("notes-menu.png")); os.setPosition (0); os.truncate(); PNGImageFormat().writeImageToStream (im, os); shown = true; } if (! shown) std::printf ("notes: (no picture of the menu here)\n"); } PopupMenu::dismissAllActiveMenus(); wait (60); kr.mouseUp (ev (kr, kr.spot (0.2, mid - 3), kr.spot (0.2, mid - 3), 0)); ok (count() == was && kr.selected().size() == 1, "right-click: the menu, the note stays"); }
        { const int was = count(), right = ModifierKeys::rightButtonModifier | alt; auto at = [&] (double b) { auto* n = seq.getNote (0); for (auto* x : seq.getNotes()) if (std::abs (x->getStartBeat().inBeats() - b) < 0.02) n = x; return kr.placeOf (*n).getCentre(); };
          const auto a = at (3.0), b = at (3.5); kr.sel.clear(); mark(); kr.mouseDown (ev (kr, a, a, right)); ok (count() == was - 1, "alt+right-click: deletes the note"); for (int i = 1; i <= 12; ++i) kr.mouseDrag (ev (kr, a + (b - a) * ((float) i / 12.0f), a, right)); kr.mouseUp (ev (kr, b, a, 0)); ok (count() == was - 2, "alt+right-click held and dragged: the next one too"); undo(); ok (count() == was, "UNDO: both are back"); }
        /* keys */
        kr.sel.clear(); key (KeyPress::rightKey); auto* first = kr.selected().getFirst(); key (KeyPress::rightKey); ok (kr.selected().size() == 1 && kr.selected().getFirst() != first && kr.selected().getFirst() == note (0.5, kr.selected().getFirst()->getNoteNumber()), "right: the next note");
        key (KeyPress::rightKey, shift); ok (kr.selected().size() == 2, "shift+right: one more"); key ('5'); key (KeyPress::escapeKey); ok (kr.tool == 1 && kr.selected().size() == 2, "Esc: back to the arrow"); key (KeyPress::escapeKey); ok (kr.selected().isEmpty(), "Esc: and nothing selected");
        { auto* n = seq.getNote (0); kr.sel.clear(); kr.sel.add (n); const int p = n->getNoteNumber(); key (KeyPress::upKey); ok (n->getNoteNumber() == p + 1, "up: a semitone"); key (KeyPress::downKey); const double b = n->getStartBeat().inBeats(); key (KeyPress::rightKey, ctrl); ok (std::abs (n->getStartBeat().inBeats() - b - 0.5) < 0.01, "ctrl+right: a step later"); key (KeyPress::leftKey, ctrl); }

        /* bars and zoom */
        kr.fitNow(); ok (kr.hBar.isVisible() && kr.vBar.isVisible() && kr.hZoom.isVisible() && kr.vZoom.isVisible() && kr.hBar.getWidth() > 200 && kr.vZoom.getHeight() > 40, "scroll bars and zoom sliders are there: " + kr.hBar.getBounds().toString() + "  " + kr.vBar.getBounds().toString() + "  " + kr.hZoom.getBounds().toString() + "  " + kr.vZoom.getBounds().toString());
        { const float w = kr.beatWidth(), h = kr.rowHeight();
          const auto k = kr.hZoom.knob(); drag (kr.hZoom, k, k.translated (14, 0)); ok (kr.beatWidth() > w * 1.2f, "zoom slider: wider (" + String (w) + ", " + String (kr.beatWidth()) + ")");
          const auto q = kr.vZoom.knob(); drag (kr.vZoom, q, q.translated (0, -8)); ok (kr.rowHeight() > h * 1.2f, "zoom slider: higher rows (" + String (h) + ", " + String (kr.rowHeight()) + ")");
          const double at = kr.scrollBeats; const auto th = kr.hBar.thumb().getCentre(); drag (kr.hBar, th, th.translated (60, 0)); ok (kr.scrollBeats > at + 0.5, "scroll bar: to the right (" + String (at) + ", " + String (kr.scrollBeats) + ")");
          const float tn = kr.topNote; const auto tv2 = kr.vBar.thumb().getCentre(); drag (kr.vBar, tv2, tv2.translated (0, 30)); ok (kr.topNote < tn - 2.0f, "scroll bar: down to lower notes");
          const auto e = kr.vBar.thumb(); const float rh = kr.rowHeight(); drag (kr.vBar, { e.getCentreX(), e.getBottom() - 2.0f }, { e.getCentreX(), e.getBottom() + 25.0f }); ok (kr.rowHeight() < rh, "scroll bar: its end pulled, lower rows");
          drag (kr.vBar, kr.vBar.thumb().getCentre(), kr.vBar.thumb().getCentre().translated (0, 900)); ok (kr.noteToY (0) + kr.noteH <= (float) kr.noteBottom() + 1.0f && kr.noteToY (0) > 0, "all the way down: the lowest note stands above the lanes");
          drag (kr.vBar, kr.vBar.thumb().getCentre(), kr.vBar.thumb().getCentre().translated (0, -900)); ok (std::abs (kr.noteToY (127) - (float) kr.top()) < 1.0f, "all the way up: the highest note under the ruler"); }
        { MouseWheelDetails wh; wh.deltaX = 0; wh.deltaY = 0.2f; wh.isReversed = wh.isSmooth = wh.isInertial = false; kr.fitNow(); const auto p = kr.spot (6, mid); const double b = kr.xToBeat (p.x); float w = kr.beatWidth(), h = kr.rowHeight();
          kr.mouseWheelMove (ev (kr, p, p, ctrl), wh); ok (kr.beatWidth() > w && std::abs (kr.xToBeat (p.x) - b) < 0.02, "ctrl+wheel: zoom around the mouse"); kr.mouseWheelMove (ev (kr, p, p, ctrl | shift), wh); ok (kr.rowHeight() > h, "ctrl+shift+wheel: higher rows");
          w = kr.beatWidth(); key ('h'); ok (kr.beatWidth() > w, "H: in"); key ('g'); h = kr.rowHeight(); key ('H', shift); ok (kr.rowHeight() > h, "shift+H: higher"); key ('z'); ok (kr.notesInView() && std::abs (kr.xToBeat ((float) kr.keyW + kr.viewW()) - 16.0) < 0.5 && kr.scrollBeats == 0.0, "Z: the whole clip"); }
        { key ('6'); const float w = kr.beatWidth(); drag (kr, kr.spot (2, mid + 4), kr.spot (6, mid - 4)); ok (kr.beatWidth() > w * 3.0f && std::abs (kr.scrollBeats - 2.0) < 0.1, "zoom tool: a frame fills the picture"); const float x = kr.beatWidth(); click (kr.spot (4, mid), alt); ok (kr.beatWidth() < x, "zoom tool: alt-click, out"); kr.setTool (1); kr.fitNow(); }
        { const Point<float> p (kr.beatToX (6.0) + 1.0f, (float) PianoRoll::headH + 8.0f); click (p); ok (std::abs (se.beatsNow() - 10.0) < 0.05, "ruler: a click puts the playhead there, bar " + String (se.beatsNow())); }

        /* the velocity: the arrow moves a bar, the pencil draws, the line makes a ramp */
        empty(); for (int i = 0; i < 8; ++i) put (i, mid + i % 3);
        { auto* n = seq.getNote (2); auto at = [&] (double b, float val) { return Point<float> (kr.beatToX (b) + 2.0f, kr.yOf (val, 0)); };
          drag (kr, at (2, 100.0f / 127.0f), at (2, 0.4f)); ok (std::abs (n->getVelocity() - 51) < 4 && seq.getNote (3)->getVelocity() == 100, "velocity: the arrow takes one bar (" + String (n->getVelocity()) + ")");
          kr.sel.clear(); drag (kr, at (3.5, 0.95f), at (6.5, 0.3f)); ok (kr.selected().size() == 3 && seq.getNote (5)->getVelocity() == 100, "velocity: a frame there selects, nothing changes");
          key ('8'); kr.sel.clear(); drag (kr, at (0, 0.2f), at (7, 0.2f)); bool all = true; for (auto* x : seq.getNotes()) all = all && std::abs (x->getVelocity() - 25) < 4; ok (all, "velocity: the pencil across");
          key ('9'); drag (kr, at (0, 0.1f), at (7, 1.0f)); ok (seq.getNote (0)->getVelocity() < 20 && seq.getNote (7)->getVelocity() > 120 && std::abs (seq.getNote (4)->getVelocity() - 78) < 8, "velocity: a ramp with the line"); kr.setTool (1); }

        /* a knob of the track: the very curve TRACK shows */
        auto* vol = t->getVolumePlugin()->volParam.get(); const PianoRoll::Lane knob { PianoRoll::Lane::knob, 0, t->getVolumePlugin()->itemID.toString(), vol->paramID };
        kr.addLane (knob); ok (kr.lanes.size() == 2 && kr.knobOf (knob) == vol && kr.noteBottom() + 2 * kr.laneH() == kr.getHeight() - SongBar::thick, "a lane for VOLUME under the velocity");
        { auto& cv = vol->getCurve(); auto at = [&] (double b, float val) { return Point<float> (kr.beatToX (b), kr.yOf (val, 1)); };
          const float now = vol->valueRange.convertTo0to1 (vol->getCurrentValue());
          click (at (3, 0.1f)); ok (cv.getNumPoints() == 0, "automation: a click beside the line sets nothing");
          click (at (2, now)); ok (cv.getNumPoints() == 1 && std::abs (beatOf (*se.edit, cv.getPointTime (0)) - 6.0) < 0.05, "automation: a click on the line sets a point, at the right bar of the song"); click (at (6, now)); click (at (10, now)); ok (cv.getNumPoints() == 3, "automation: two more");
          drag (kr, at (6, now), at (7, 0.2f)); ok (cv.getNumPoints() == 3 && std::abs (beatOf (*se.edit, cv.getPointTime (1)) - 11.0) < 0.05 && std::abs (vol->valueRange.convertTo0to1 (cv.getPointValue (1)) - 0.2f) < 0.04f, "automation: a point is dragged");
          mark(); drag (kr, at (7, 0.2f), at (14, 0.2f)); ok (beatOf (*se.edit, cv.getPointTime (1)) < beatOf (*se.edit, cv.getPointTime (2)), "automation: never past its neighbour"); undo();
          drag (kr, at (1, 0.98f), at (15, 0.02f)); ok (kr.ptSel.size() == 3, "automation: a frame around points (" + String ((int) kr.ptSel.size()) + ")"); key (KeyPress::deleteKey); ok (cv.getNumPoints() == 0 && count() == 8, "Del: the points go, the notes stay");
          key ('9'); drag (kr, at (2, 0.1f), at (8, 0.8f)); ok (cv.getNumPoints() == 2 && std::abs (vol->valueRange.convertTo0to1 (cv.getValueAt (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (9)), 0)) - 0.45f) < 0.08f, "automation: a ramp with the line");
          key ('8'); drag (kr, at (3, 0.9f), at (6, 0.6f)); ok (cv.getNumPoints() >= 6, "automation: the pencil draws a curve (" + String (cv.getNumPoints()) + " points)"); kr.setTool (1); }
        /* a controller of the clip */
        const PianoRoll::Lane bend { PianoRoll::Lane::midi, te::MidiControllerEvent::pitchWheelType }, mod { PianoRoll::Lane::midi, 1 };
        kr.setLane (1, mod);
        { auto at = [&] (double b, float val) { return Point<float> (kr.beatToX (b), kr.yOf (val, 1)); };
          key ('8'); drag (kr, at (1, 0.0f), at (5, 1.0f)); const auto pts = kr.pointsOf (mod); bool up = pts.size() > 30; for (size_t i = 1; i < pts.size(); ++i) up = up && pts[i].v >= pts[i - 1].v - 0.001f; ok (up && pts.back().v > 0.98f, "mod wheel: the pencil, every step filled (" + String ((int) pts.size()) + ")");
          juce::MidiMessageSequence out = seq.exportToPlaybackMidiSequence (*c, te::MidiList::TimeBase::beats, false); int cc = 0; for (int i = 0; i < out.getNumEvents(); ++i) cc += out.getEventPointer (i)->message.isControllerOfType (1) ? 1 : 0; ok (cc == (int) pts.size(), "mod wheel: it is played (" + String (cc) + ")");
          key ('5'); drag (kr, at (0.5, 0.5f), at (5.5, 0.5f)); ok (kr.pointsOf (mod).empty(), "mod wheel: the eraser over it (" + String ((int) kr.pointsOf (mod).size()) + " left)");
          key ('9'); drag (kr, at (2, 0.2f), at (4, 0.9f)); kr.setTool (1); ok (std::abs (kr.pointsOf (mod).front().beat - 2.0) < 0.01 && std::abs (kr.pointsOf (mod).back().beat - 4.0) < 0.01, "mod wheel: a ramp"); }
        kr.addLane (knob); kr.addLane (bend); ok (kr.lanes.size() == 4 && kr.viewH() >= 40.0f, "four lanes, room for the notes stays (" + String (kr.viewH()) + ")"); kr.addLane ({ PianoRoll::Lane::midi, 64 }); ok (kr.lanes.size() == 4, "and no fifth");
        { const auto r = Point<float> (300.0f, (float) kr.noteBottom()); kr.removeLane (3); kr.removeLane (1); const int h = kr.laneH(); const Point<float> edge (300.0f, (float) kr.noteBottom()); drag (kr, edge, edge.translated (0, -40)); ok (kr.laneH() > h + 10, "the lanes' upper edge: taller (" + String (h) + ", " + String (kr.laneH()) + ")"); juce::ignoreUnused (r); }
        kr.setTool (1); se.setMode (Session::Mode::pro); kr.sel.clear(); kr.sel.add (seq.getNote (2));
        { const auto size = v.getBounds(); v.setSize (1580, 900); const float tallRow = std::exchange (kr.noteH, 15.0f); kr.fitNow(); wait (60); pic ("notes-lanes.png"); kr.noteH = tallRow; v.setSize (1100, 700); kr.fitNow(); wait (60); pic ("notes-small.png"); v.setBounds (size); wait (30); }
        { kr.fitNow(); se.edit->getTransport().setPosition (te::TimePosition()); const auto im = kr.createComponentSnapshot (kr.getLocalBounds(), false, 1.0f); auto lit = [&] (float val) { return im.getPixelAt ((int) kr.beatToX (4.6), (int) kr.yOf (val, 1)); };
          const float val = vol->valueRange.convertTo0to1 (vol->getCurve().getValueAt (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (8.6)), 0)); float line = 0; for (int d = -2; d <= 2; ++d) line = jmax (line, im.getPixelAt ((int) kr.beatToX (4.6), (int) kr.yOf (val, 1) + d).getBrightness());
          ok (line > 0.5f && lit (0.1f).getBrightness() > lit (0.98f).getBrightness() + 0.05f, "automation: the line is drawn and filled below (" + String (line, 2) + ", " + String (lit (0.1f).getBrightness(), 2) + ", " + String (lit (0.98f).getBrightness(), 2) + ")"); }
        /* every track keeps its own lanes */
        auto* c2 = se.addClip (*other, te::BeatPosition::fromBeats (0), te::BeatDuration::fromBeats (8)); se.selectTrack (other); se.selectOnly (c2); wait (100); ok (kr.lanes.size() == 1, "another track: its own lanes"); se.selectTrack (t); se.selectOnly (c); wait (100); ok (kr.lanes.size() == 2 && kr.lanes[1] == knob, "and back: VOLUME is still there");
        kr.laneSize = 70; se.setUiSetting ("noteLaneH", 70); kr.moved();

        kr.noteH = 13.0f;
        /* a clip whose left end was cut off: what one sees stands where it sounds */
        c->setStart (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (6)), true, false); wait (60); kr.fitNow();
        ok (std::abs (kr.span().home - 4.0) < 0.01 && std::abs (kr.span().from - 2.0) < 0.01 && std::abs (kr.scrollBeats - 2.0) < 0.01, "a clip cut on its left: the bars are right (" + String (kr.span().home) + ", " + String (kr.span().from) + ")");
        se.edit->getTransport().setPosition (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (9))); ok (std::abs (kr.headHere() - 5.0) < 0.01, "and the playhead stands on the note it plays");
        { const int was = count(); click (kr.spot (3.1, mid + 5), 0, 2); juce::MidiMessageSequence out = seq.exportToPlaybackMidiSequence (*c, te::MidiList::TimeBase::beats, false); bool there = false; for (int i = 0; i < out.getNumEvents(); ++i) { auto& m = out.getEventPointer (i)->message; there = there || (m.isNoteOn() && m.getNoteNumber() == mid + 5 && std::abs (m.getTimeStamp() - 1.0) < 0.02); } ok (count() == was + 1 && there, "a note set there sounds there"); }

        /* what is played lights up: KEYS / KEYBOARD, a MIDI keyboard (the ring of live notes), CHORD MODE's chords */
        {
            c->setStart (se.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (4)), true, false); empty(); wait (60);
            const bool keysWas = se.computerKeys, chordsWas = chordmode::Shared::get().on.load(); chordmode::Shared::get().on = false;
            auto& ring = surface::Shared::get(); const int hi = kr.yToNote ((float) kr.top()) + 9, lo = kr.yToNote ((float) kr.noteBottom()) - 9;
            int white = mid; while (white % 12 != 4) ++white; const int dark = white - 1;
            auto shot = [&] { return kr.createComponentSnapshot (kr.getLocalBounds(), false, 1.0f); };
            auto same = [] (Colour x, Colour y) { return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue()) < 24; };
            auto at = [&] (const Image& im, int n, int x) { return im.getPixelAt (x, (int) (kr.noteToY (n) + kr.noteH * 0.5f)); };
            wait (60); const auto quiet = shot();
            se.keysNote (white, true); se.keysNote (dark, true); wait (120); const auto loud = shot();
            ok (kr.glows (white) && kr.glows (dark) && ! kr.glows (white + 1), "played with KEYS: these keys are on, their neighbour is not");
            ok (! same (at (quiet, white, 22), at (loud, white, 22)) && ! same (at (quiet, dark, 3), at (loud, dark, 3)), "played: the white and the black key are lit");
            ok (! same (at (quiet, white, 90), at (loud, white, 90)) && same (at (quiet, white + 1, 90), at (loud, white + 1, 90)), "played: the row beside the key too, and only that one");
            se.setComputerKeys (true); wait (60); pic ("notes-played.png"); ok (kr.letterOf (se.keysOctave * 12 + 12) == "A" && kr.letterOf (se.keysOctave * 12 + 13) == "W" && kr.letterOf (se.keysOctave * 12 + 11).isEmpty(), "KEYS on: the letters stand on the keys"); se.setComputerKeys (keysWas); if (! keysWas) ok (kr.letterOf (60).isEmpty(), "KEYS off: no letters");
            se.keysNote (white, false); se.keysNote (dark, false); wait (120); ok (kr.glowing.none() && same (at (quiet, white, 22), at (shot(), white, 22)), "let go: dark again");
            ring.note (0x90, white, 90); ring.note (0x90, white, 90); ring.note (0x90, white + 3, 90); wait (100); ok (kr.glows (white) && kr.glows (white + 3), "a MIDI keyboard: lit"); ring.note (0x80, white, 0); ring.note (0x90, white + 3, 0); wait (100); ok (kr.glowing.none(), "a MIDI keyboard: let go, dark (heard by two tracks, or a note-on with velocity 0)");
            for (int i = 0; i < 400; ++i) ring.note (i % 2 == 0 ? 0x90 : 0x80, 40 + i % 7, 90); wait (100); ring.note (0x90, white, 90); wait (100); ok (kr.glowing.count() == 1 && kr.glows (white), "hundreds of notes at once: nothing stays lit"); ring.note (0x80, white, 0); wait (100);
            se.keysNote (hi, true); se.keysNote (lo, true); wait (120); { const auto im = shot(); ok (same (im.getPixelAt (58, kr.top() + 3), theme::GLOW) && same (im.getPixelAt (58, kr.noteBottom() - 4), theme::GLOW), "played above and below the picture: a mark at both edges"); pic ("notes-beyond.png"); } se.keysNote (hi, false); se.keysNote (lo, false);
            chordmode::Shared::get().on = true; se.keysNote (white, true); wait (60); const bool chordKey = kr.glows (white) && ! kr.played.down[(size_t) white]; ring.note (0x90, white + 1, 90); wait (100); ok (! chordKey && kr.glows (white + 1), "CHORD MODE: the chord's notes, not the key that made it"); se.keysNote (white, false); ring.note (0x80, white + 1, 0); chordmode::Shared::get().on = chordsWas; wait (100);
            ring.note (0x90, white, 90); wait (100); se.selectTrack (other); se.selectOnly (c2); wait (150); ok (! kr.glows (white), "another clip: nothing stays lit from before"); se.selectTrack (t); se.selectOnly (c); wait (100); ring.note (0x80, white, 0); wait (60);
            put (1, white); put (2, white + 5); kr.toggleFold(); se.keysNote (white + 5, true); se.keysNote (white + 2, true); wait (100); { const auto im = shot(); const int y = (int) (kr.noteToY (white + 2) + kr.noteH); int hit = 0; for (int d = -2; d <= 1; ++d) hit += im.getPixelAt (70, y + d).getBrightness() > 0.45f ? 1 : 0; ok (kr.glows (white + 5) && hit > 0, "FOLD: a note the clip does not have is a line between the rows"); } se.keysNote (white + 5, false); se.keysNote (white + 2, false); kr.toggleFold(); wait (60);
        }

        { PianoRoll flat (se); flat.setSize (900, 130); flat.fitNow(); ok (flat.viewH() >= 36.0f && flat.laneH() >= 24, "a flat one (LIVE on a small screen): notes and lane both have room (" + String (flat.viewH()) + ", " + String (flat.laneH()) + ")"); se.noteSelection = &kr.sel; }
        se.setMode (Session::Mode::beginner); v.applyMode(); wait (60); { int n = 0; for (int k = 1; k <= 9; ++k) n += kr.toolShown (k) ? 1 : 0; ok (n == 4, "BEGINNER: arrow, scissors, eraser, pencil (" + String (n) + ")"); } se.setMode (Session::Mode::pro); v.applyMode();
        kr.noteH = rowWas; kr.laneSize = laneWas; se.setUiSetting ("noteLaneH", laneWas); kr.keepRowH(); kr.moved();
        std::printf ("notes: %s\n", fails == 0 ? "ok" : "FAILED"); std::fflush (stdout);
        return fails;
    }
};
