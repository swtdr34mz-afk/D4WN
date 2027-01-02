/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The note editor's hands: tools, mouse, keys, scrolling and zoom. Wanted: it behaves like Cubase's Key Editor. The arrow
   never draws by a click: a click on nothing lets go, dragging there is a selection frame, a double-click sets a note.
   Right-click is the toolbox and the menu, alt + right-click deletes. */
#include "Views.h"
#include "HeadHand.h"

/* ------------------------------------------------------------------------------ the tools --- */
String PianoRoll::toolName (int t)
{
    switch (t)
    {
        case Arrange::select: return "1 ARROW: select, move, drag the ends, double-click for a note";
        case Arrange::split:  return "3 SCISSORS: click a note to cut it there";
        case Arrange::glue:   return "4 GLUE: click a note to join it with the next one";
        case Arrange::erase:  return "5 ERASER: click or sweep over notes to delete them";
        case Arrange::zoom:   return "6 ZOOM: click in, or drag a frame, alt-click out";
        case Arrange::mute:   return "7 MUTE: click or sweep over notes to mute them";
        case Arrange::draw:   return "8 PENCIL: click for a note, drag for its length";
        case lineTool:        return "9 LINE: drag a line of notes, or a ramp in a lane below";
        default:              return {};
    }
}

void PianoRoll::setTool (int t)
{
    if (t != Arrange::select && (t < Arrange::split || t > lineTool)) return;
    tool = t; ptSel.clear();
    hand (getMouseXYRelative().toFloat());
    s.say (toolName (t));
    repaint();
}

int PianoRoll::handOver (Point<float> p, const ModifierKeys& mods) const
{
    if (tool != Arrange::select || ! mods.isAltDown()) return tool;
    if (area().toFloat().contains (p)) return noteAt (p) == nullptr ? (int) Arrange::draw : tool;      /* (on a note alt copies) */
    return laneAt (p.toInt()) >= 0 ? (int) Arrange::draw : tool;
}

int PianoRoll::edgeAt (te::MidiNote& n, float x) const
{
    const float x0 = beatToX (n.getStartBeat().inBeats()), x1 = beatToX ((n.getStartBeat() + n.getLengthBeats()).inBeats());
    const float edge = jmin (7.0f, (x1 - x0) * 0.3f);
    return x > x1 - edge ? 1 : x < x0 + edge ? -1 : 0;
}

void PianoRoll::hand (Point<float> p)
{
    const auto q = p.toInt();
    if (s.selectedClip() == nullptr || q.y < headH || q.x < keyW) { setMouseCursor (MouseCursor::NormalCursor); return; }
    if (q.y < top()) { setMouseCursor (MouseCursor::PointingHandCursor); return; }
    if (! lanes.empty() && std::abs (q.y - noteBottom()) <= 3) { setMouseCursor (MouseCursor::UpDownResizeCursor); return; }
    const int h = handOver (p, ModifierKeys::currentModifiers);
    if (h == Arrange::select && area().contains (q)) if (auto* n = noteAt (p); n != nullptr && edgeAt (*n, p.x) != 0) { setMouseCursor (MouseCursor::LeftRightResizeCursor); return; }
    setMouseCursor (Arrange::toolCursor (h));
}

String PianoRoll::tipHere()
{
    const auto p = getMouseXYRelative();
    for (int t = 1; t <= lineTool; ++t) if (toolButton (t).contains (p)) return toolName (t) + "  (key " + String (t) + ")";
    if (quantBtn.contains (p)) return "QUANTIZE (Q): the picked notes go onto the grid, or all notes when none is picked";
    if (quantMore.contains (p)) return "The grid for QUANTIZE and for AUTO Q at the top";
    if (stepBtn.contains (p)) return "STEP: with the song stopped, every chord you play goes in at the marker";
    if (laneAddBtn().contains (p)) return "Another lane under the notes: automation of any knob, pitch bend, mod wheel, sustain ...";
    if (p.y >= headH && p.y < top()) return "Click: the playhead goes there  |  drag down / up: zoom in / out  |  left / right: move the notes";
    if (! lanes.empty() && std::abs (p.y - noteBottom()) <= 3) return "Drag: taller or flatter lanes";
    if (const int i = laneAt (p); i >= 0)
    {
        if (p.x < keyW) return "Click: what this lane shows  |  x: take it away";
        if (lanes[(size_t) i].kind == Lane::velocity) return "Drag a bar: louder / softer (with it all selected notes)  |  pencil: draw across  |  line: a ramp";
        return lanes[(size_t) i].kind == Lane::knob ? "Click the line: a point  |  drag a point, or a frame around several  |  Del: delete  |  alt or pencil: draw  |  line: a ramp  |  right-click: more"
                                                    : "Alt or pencil: draw  |  line: a ramp  |  drag a point, or a frame around several  |  Del: delete  |  right-click: more";
    }
    if (tool == Arrange::select) return "Double-click: a note  |  drag a note: move, its ends: length  |  alt+drag: copy  |  drag on nothing: select  |  alt: pencil  |  right-click: tools and menu  |  alt+right-click: delete";
    return toolName (tool) + "  |  Esc or 1: back to the arrow";
}

/* -------------------------------------------------------------------------- scroll and zoom --- */
void PianoRoll::resized()
{
    const int k = SongBar::thick, w = getWidth(), h = getHeight();
    const int across = jlimit (0, 104, (w - keyW - k) / 4), up = jlimit (0, 84, (h - top() - k) / 3);
    hBar.setBounds (keyW, h - k, jmax (0, w - keyW - k - across), k);
    hZoom.setBounds (w - k - across, h - k, across, k);
    vBar.setBounds (w - k, top(), k, jmax (0, h - top() - k - up));
    vZoom.setBounds (w - k, h - k - up, k, up);
    clampView(); syncBars();
}

void PianoRoll::clampView()
{
    const auto sp = span();
    scrollBeats = jlimit (0.0, jmax (0.0, sp.to - 1.0), scrollBeats);
    const float most = (float) (rowCount() - 1);
    topNote = jlimit (jmin (most, viewH() / noteH - 1.0f), jmax (0.0f, most), topNote);
}

void PianoRoll::syncBars()
{
    const bool on = s.selectedClip() != nullptr;
    for (Component* c : { (Component*) &hBar, (Component*) &vBar, (Component*) &hZoom, (Component*) &vZoom }) if (c->isVisible() != on) c->setVisible (on);
    if (! on) return;
    const double seen = viewW() / pxPerBeat, there = viewH() / noteH;
    hBar.set (jmax (span().to, scrollBeats + seen), scrollBeats, seen);
    vBar.set (jmax ((double) rowCount(), there), jmax (0.0, (double) ((float) rowCount() - 1.0f - topNote)), there);
    hZoom.set (std::log (pxPerBeat / minPx) / std::log (maxPx / minPx));
    vZoom.set (std::log (noteH / minRow) / std::log (maxRow / minRow));
}

float PianoRoll::headOrMiddle() const
{
    if (const double b = headHere(); b >= 0) if (const float x = beatToX (b); x >= (float) keyW && x <= (float) keyW + viewW()) return x;
    return (float) keyW + viewW() * 0.5f;
}

void PianoRoll::zoomX (float x, float to)
{
    x = jmax ((float) keyW, x);
    const double at = xToBeat (x);
    pxPerBeat = jlimit (minPx, maxPx, to);
    scrollBeats = at - (x - (float) keyW) / pxPerBeat;
    moved();
}

void PianoRoll::zoomY (float y, float to)
{
    const float at = topNote - (y - (float) top()) / noteH;
    noteH = jlimit (minRow, maxRow, to);
    topNote = at + (y - (float) top()) / noteH;
    keepRowH(); moved();
}

void PianoRoll::keepRowH() { rowHChanged = Time::getMillisecondCounter() | 1u; }

void PianoRoll::timerCallback()
{
    if (stepInput) stepTick();
    watchKeys();
    autoFit();
    if (isShowing()) syncBars();
    if (rowHChanged != 0 && Time::getMillisecondCounter() - rowHChanged > 700) { rowHChanged = 0; s.setUiSetting ("noteRowH", roundToInt (noteH * 10.0f)); }
    const auto b = s.beatsNow();
    if (b == shownBeat) return;
    shownBeat = b;
    /* FOLLOW: a page further when the playhead leaves the picture (never while something is in the hand) */
    if (s.follow() && s.edit->getTransport().isPlaying() && mode == none && ! banding && ! isMouseButtonDownAnywhere())
        if (const double here = headHere(); here >= 0 && (here < scrollBeats || here > scrollBeats + viewW() / pxPerBeat)) { scrollBeats = here; clampView(); syncBars(); }
    repaint();
}

void PianoRoll::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = std::abs (w.deltaY) >= std::abs (w.deltaX) ? w.deltaY : w.deltaX;
    const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown();
    if (ctrl && e.mods.isShiftDown()) zoomY ((float) jlimit (top(), noteBottom(), e.y), noteH * (d > 0 ? 1.12f : 1 / 1.12f));
    else if (ctrl) zoomX ((float) e.x, pxPerBeat * (d > 0 ? 1.15f : 1 / 1.15f));      /* around the mouse: the beat under it stays */
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY)) { scrollBeats -= (e.mods.isShiftDown() ? d : w.deltaX) * 100.0f / pxPerBeat; moved(); }
    else { topNote += w.deltaY * 156.0f / noteH; moved(); }
}

/* ---------------------------------------------------------------------- what the tools do --- */
void PianoRoll::takeStarts()
{
    starts.clear(); velStart.clear();
    for (auto* n : sel) { starts.add ({ n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getNoteNumber() }); velStart.add (n->getVelocity()); }
}

te::MidiNote* PianoRoll::newNote (Point<float> p)
{
    auto* c = s.selectedClip();
    const auto sp = span();
    const double b = snap (xToBeat (p.x));
    if (c == nullptr || xToBeat (p.x) < sp.from || b >= sp.to - 1.0e-9) return nullptr;
    const int note = yToNote (p.y);
    if (note < 0 || note > 127) return nullptr;
    auto* n = c->getSequence().addNote (note, te::BeatPosition::fromBeats (jmax (sp.from, b)), te::BeatDuration::fromBeats (s.snapOn() ? grid : lastLen), 100, 0, &s.edit->getUndoManager());
    sel.clear(); sel.add (n);
    audition (note);
    return n;
}

/* the note under the mouse, and with it all selected ones that lie across that place */
void PianoRoll::splitAt (te::MidiNote& hit, float x, bool noGrid)
{
    auto* c = s.selectedClip();
    auto* um = &s.edit->getUndoManager();
    const double raw = xToBeat (x), line = bars::snap (*s.edit, raw + songOf(), grid) - songOf();
    auto inside = [] (te::MidiNote& n, double b) { return b > n.getStartBeat().inBeats() + 0.01 && b < (n.getStartBeat() + n.getLengthBeats()).inBeats() - 0.01; };
    const double at = ! noGrid && inside (hit, line) ? line : raw;      /* a note shorter than the grid: where the scissors are */
    if (! inside (hit, at)) return;
    Array<te::MidiNote*> cut; if (sel.contains (&hit)) cut = sel; else cut.add (&hit);
    for (auto* n : cut)
    {
        if (! inside (*n, at)) continue;
        const double st = n->getStartBeat().inBeats(), end = st + n->getLengthBeats().inBeats();
        n->setStartAndLength (n->getStartBeat(), te::BeatDuration::fromBeats (at - st), um);
        auto* r = c->getSequence().addNote (n->getNoteNumber(), te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (end - at), n->getVelocity(), n->getColour(), um);
        if (n->isMute()) r->setMute (true, um);
        if (sel.contains (n)) sel.addIfNotAlreadyThere (r);
    }
}

void PianoRoll::glueNext (te::MidiNote& n)
{
    auto* c = s.selectedClip();
    auto* um = &s.edit->getUndoManager();
    te::MidiNote* next = nullptr;
    for (auto* o : c->getSequence().getNotes())
        if (o != &n && o->getNoteNumber() == n.getNoteNumber() && o->getStartBeat() >= n.getStartBeat() && (next == nullptr || o->getStartBeat() < next->getStartBeat())) next = o;
    if (next == nullptr) { s.say ("GLUE: no other " + noteName (n.getNoteNumber()) + " behind this note"); return; }
    const double st = n.getStartBeat().inBeats(), end = jmax (st + n.getLengthBeats().inBeats(), (next->getStartBeat() + next->getLengthBeats()).inBeats());
    sel.removeAllInstancesOf (next);
    c->getSequence().removeNote (*next, um);
    n.setStartAndLength (n.getStartBeat(), te::BeatDuration::fromBeats (end - st), um);
}

void PianoRoll::eraseAt (Point<float> p)
{
    auto* c = s.selectedClip();
    auto* n = noteAt (p);
    if (c == nullptr || n == nullptr) return;
    auto* um = &s.edit->getUndoManager();
    if (sel.contains (n) && sel.size() > 1) { const auto all = sel; sel.clear(); for (auto* x : all) c->getSequence().removeNote (*x, um); }
    else { sel.removeAllInstancesOf (n); c->getSequence().removeNote (*n, um); }
    repaint();
}

void PianoRoll::muteAt (Point<float> p)
{
    auto* n = noteAt (p);
    if (n == nullptr || std::find (swept.begin(), swept.end(), n) != swept.end()) return;
    if (swept.empty()) muteTo = ! n->isMute();
    Array<te::MidiNote*> all; if (sel.contains (n)) all = sel; else all.add (n);
    for (auto* x : all) { x->setMute (muteTo, &s.edit->getUndoManager()); swept.push_back (x); }
    repaint();
}

/* LINE over the notes: one note in every step of the grid along it (in the key, when one is set) */
void PianoRoll::lineOfNotes (Point<float> a, Point<float> b)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    if (a.x > b.x) std::swap (a, b);
    const auto sp = span();
    const double from = jmax (sp.from, snap (xToBeat (a.x))), to = jmin (sp.to, xToBeat (b.x));
    sel.clear();
    int guard = 0;
    for (double at = from; at < to - 1.0e-6 && ++guard <= 512; at += grid)
    {
        const float x = beatToX (at + grid * 0.5), f = b.x - a.x < 1.0f ? 0.0f : jlimit (0.0f, 1.0f, (x - a.x) / (b.x - a.x));
        const int note = jlimit (0, 127, yToNote (a.y + (b.y - a.y) * f));
        sel.add (c->getSequence().addNote (note, te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (jmin (grid, sp.to - at)), 100, 0, &s.edit->getUndoManager()));
    }
}

/* ------------------------------------------------------------------------------- the mouse --- */
void PianoRoll::mouseDown (const MouseEvent& e)
{
    followGrid();
    prune();
    mode = none; drag = nullptr; banding = false; bandZoom = false; bandLane = -1;
    wasMoved = copyDrag = togglePending = onePending = axisSet = false;
    downAt = e.position;
    auto* c = s.selectedClip();
    for (int t = 1; t <= lineTool; ++t) if (toolButton (t).contains (e.getPosition())) { grabKeyboardFocus(); setTool (t); return; }
    if (c == nullptr) return;
    if (e.y < headH)
    {
        if (stepBtn.contains (e.getPosition()))
        {
            if (! stepInput) { stepPos = jmax (span().from, bars::snap (*s.edit, playheadInClip() + songOf(), stepLen, true) - songOf()); stepDone.clear(); }
            toggleStepInput();
        }
        else if (quantBtn.contains (e.getPosition()) && ! e.mods.isPopupMenu()) quantizeSelected();
        else if (quantBtn.contains (e.getPosition()) || quantMore.contains (e.getPosition()))
        {
            PopupMenu m; m.addSectionHeader ("QUANTIZE ONTO"); addQuantizeGrids (m, s);
            m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (quantMore)));
        }
        else if (ghostBtn.contains (e.getPosition())) toggleGhosts();
        else if (lenBtn.contains (e.getPosition())) stepLengthMenu();
        else if (velBtn.contains (e.getPosition())) { stepVel = ! stepVel; saveStepPrefs(); s.say (stepVel ? "STEP: velocity as you play it" : "STEP: every note at velocity 100"); repaint(); }
        return;
    }
    grabKeyboardFocus();
    if (e.y < top())
    {
        if (e.x < keyW) return;
        mode = ruler; rulerBeat = xToBeat (e.position.x); rulerPx = pxPerBeat;
        return;
    }
    if (laneAddBtn().contains (e.getPosition())) { laneMenu (-1); return; }
    if (! lanes.empty() && std::abs (e.y - noteBottom()) <= 3) { mode = laneEdge; sizeFrom = laneH(); return; }
    if (const int i = laneAt (e.getPosition()); i >= 0)
    {
        if (e.x < keyW) { if (lanes.size() > 1 && laneShutBtn (i).contains (e.getPosition())) removeLane (i); else laneMenu (i); return; }
        laneDown (i, e, handOver (e.position, e.mods));
        return;
    }
    if (const int k = keyAt (e.position); k >= 0 && ! e.mods.isPopupMenu()) { holdKey (k); return; }
    if (! area().contains (e.getPosition())) return;

    ptSel.clear();
    auto* n = noteAt (e.position);
    if (e.mods.isPopupMenu() && e.mods.isAltDown()) { mode = erase; eraseAt (e.position); return; }      /* alt + right-click deletes, held and dragged every note on the way (wanted) */
    if (e.mods.isPopupMenu())      /* the toolbox and the menu, for the note under the mouse */
    {
        if (n != nullptr && ! sel.contains (n)) { sel.clear(); sel.add (n); }
        repaint(); noteMenu();
        return;
    }
    const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown(), shift = e.mods.isShiftDown(), alt = e.mods.isAltDown();
    const int h = handOver (e.position, e.mods);
    grabBeat = xToBeat (e.position.x); grabNote = yToNote (e.position.y);
    auto hold = [&] (te::MidiNote* x, int how) {
        drag = x; mode = (decltype (mode)) how; takeStarts();
        startBeat = x->getStartBeat().inBeats(); startLen = x->getLengthBeats().inBeats(); startNote = x->getNoteNumber(); };
    switch (h)
    {
        case Arrange::split: if (n != nullptr) splitAt (*n, e.position.x, shift); repaint(); return;
        case Arrange::glue:  if (n != nullptr) glueNext (*n); repaint(); return;
        case Arrange::erase: mode = erase; eraseAt (e.position); return;
        case Arrange::mute:  mode = mute; swept.clear(); muteAt (e.position); return;
        case Arrange::zoom:
            if (alt) { zoomX (e.position.x, pxPerBeat / 1.6f); return; }
            banding = bandZoom = true; bandStart = e.position; band = {};
            return;
        case lineTool: mode = line; lineA = lineB = e.position; repaint(); return;
        case Arrange::draw:
            if (n != nullptr) { sel.clear(); sel.add (n); hold (n, endHere); audition (n->getNoteNumber()); }
            else if (auto* made = newNote (e.position)) hold (made, insert);
            repaint();
            return;
        default: break;
    }
    /* the arrow */
    if (n == nullptr)
    {
        if (e.getNumberOfClicks() >= 2 && ! ctrl && ! shift)
        {
            if (auto* made = newNote (e.position)) { hold (made, insert); repaint(); }
            return;
        }
        banding = true; bandStart = e.position; band = {};
        bandBase = shift || ctrl ? sel : Array<te::MidiNote*>();
        if (bandBase.isEmpty()) sel.clear();
        repaint();
        return;
    }
    if (sel.contains (n)) { togglePending = shift || ctrl; onePending = ! togglePending && sel.size() > 1; }
    else { if (! shift && ! ctrl) sel.clear(); sel.add (n); }
    copyDrag = alt;
    const int edge = alt ? 0 : edgeAt (*n, e.position.x);
    hold (n, edge > 0 ? resize : edge < 0 ? resizeL : move);
    audition (n->getNoteNumber());      /* its ends too: a short note is hardly anything else */
    repaint();
}

void PianoRoll::mouseDrag (const MouseEvent& e)
{
    if (keyDown >= 0) { if (const int k = keyAt (e.position.withX (4.0f)); k >= 0 && k != keyDown) holdKey (k); return; }
    prune();
    const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown();
    const Point<float> by = e.position - downAt;
    if (! wasMoved && by.getDistanceFromOrigin() < 3.0f) return;      /* a click with a trembling hand moves nothing */
    const bool first = ! wasMoved;
    wasMoved = true; onePending = togglePending = false;
    if (banding)
    {
        band = Rectangle<float> (bandStart, e.position);
        if (bandLane >= 0) { laneDrag (e); return; }
        if (! bandZoom)
        {
            Array<te::MidiNote*> now = bandBase;
            if (auto* c = s.selectedClip()) for (auto* n : c->getSequence().getNotes()) if (placeOf (*n).withWidth (jmax (3.0f, placeOf (*n).getWidth())).intersects (band)) now.addIfNotAlreadyThere (n);
            sel = now;
        }
        repaint();
        return;
    }
    auto* um = &s.edit->getUndoManager();
    switch (mode)
    {
        case ruler:      /* as in TRACK: down and up zoom around the place in the hand, left and right move the notes */
            pxPerBeat = jlimit (minPx, maxPx, rulerPx * std::pow (1.012f, by.y));
            scrollBeats = rulerBeat - (e.position.x - (float) keyW) / pxPerBeat;
            moved();
            return;
        case laneEdge:
            laneSize = jlimit (30, 240, sizeFrom - roundToInt (by.y / (float) jmax ((size_t) 1, lanes.size())));
            s.setUiSetting ("noteLaneH", laneSize); moved();
            return;
        case erase: eraseAt (e.position); return;
        case mute:  muteAt (e.position); return;
        case line:  lineB = e.position; repaint(); return;
        case velHeights: case velPaint: case pen: case points: laneDrag (e); return;
        default: break;
    }
    if (drag == nullptr || starts.size() != sel.size()) return;
    const bool noGrid = e.mods.isShiftDown();
    const double d = xToBeat (e.position.x) - grabBeat, stepped = noGrid ? d : std::round (d / grid) * grid;
    const double least = noGrid ? 1.0 / 64.0 : grid;
    if (mode == move)
    {
        if (first && copyDrag)      /* alt: the notes stay, copies go along */
        {
            auto& seq = s.selectedClip()->getSequence();
            Array<te::MidiNote*> made;
            for (auto* n : sel) { auto* m = seq.addNote (n->getNoteNumber(), n->getStartBeat(), n->getLengthBeats(), n->getVelocity(), n->getColour(), um); if (n->isMute()) m->setMute (true, um); if (n == drag) drag = m; made.add (m); }
            sel = made;
        }
        double step = stepped;
        int dn = yToNote (e.position.y) - grabNote;
        if (ctrl) { if (! axisSet) { axisSet = true; axisX = std::abs (by.x) >= std::abs (by.y); } if (axisX) dn = 0; else step = 0; }      /* ctrl: one direction only */
        for (auto& st : starts) { step = jmax (step, -st.start); dn = jlimit (-st.note, 127 - st.note, dn); }
        for (int i = 0; i < sel.size(); ++i)
        {
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (starts[i].start + step), te::BeatDuration::fromBeats (starts[i].len), um);
            sel[i]->setNoteNumber (starts[i].note + dn, um);
        }
        if (drag->getNoteNumber() != lastHeard) audition (drag->getNoteNumber());
    }
    else if (mode == resizeL)      /* its start earlier or later, the end stays where it was */
    {
        for (int i = 0; i < sel.size(); ++i)
        {
            const double end = starts[i].start + starts[i].len, st = jlimit (0.0, jmax (0.0, end - jmin (least, starts[i].len)), starts[i].start + stepped);
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (st), te::BeatDuration::fromBeats (end - st), um);
        }
    }
    else if (mode == resize)
    {
        for (int i = 0; i < sel.size(); ++i)
            sel[i]->setStartAndLength (te::BeatPosition::fromBeats (starts[i].start), te::BeatDuration::fromBeats (jmax (jmin (least, starts[i].len), starts[i].len + stepped)), um);
        lastLen = jmax (least, startLen + stepped);
    }
    else if (mode == insert || mode == endHere)
    {
        /* a note just set: to the side its length, up and down its velocity, whichever the hand does first */
        if (! axisSet) { axisSet = true; axisX = mode == endHere || std::abs (by.x) >= std::abs (by.y); }
        if (axisX)
        {
            const double x = xToBeat (e.position.x), end = noGrid ? x : bars::snapUp (*s.edit, x + songOf() - 1.0e-4, grid) - songOf();
            lastLen = jmax (least, end - startBeat);
            drag->setStartAndLength (te::BeatPosition::fromBeats (startBeat), te::BeatDuration::fromBeats (lastLen), um);
        }
        else { drag->setVelocity (jlimit (1, 127, velStart[0] - roundToInt (by.y * 0.7f)), um); s.say ("VELOCITY " + String (drag->getVelocity())); }
    }
    repaint();
}

void PianoRoll::mouseUp (const MouseEvent& e)
{
    if (keyDown >= 0) { holdKey (-1); return; }
    prune();
    if (banding && bandZoom)
    {
        if (band.getWidth() > 8.0f || band.getHeight() > 8.0f)      /* what the frame holds fills the picture */
        {
            const auto b = band.getIntersection (area().toFloat());
            const double from = xToBeat (b.getX()); const float up = topNote - (b.getY() - (float) top()) / noteH;
            if (b.getWidth() > 8.0f) pxPerBeat = jlimit (minPx, maxPx, pxPerBeat * viewW() / b.getWidth());
            if (b.getHeight() > 8.0f) { noteH = jlimit (minRow, maxRow, noteH * viewH() / b.getHeight()); keepRowH(); }
            scrollBeats = from; topNote = up; moved();
        }
        else zoomX (e.position.x, pxPerBeat * 1.6f);
    }
    else if (mode == ruler && ! wasMoved)
        s.edit->getTransport().setPosition (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (jmax (0.0, free (e, rulerBeat) + songOf()))));
    else if (mode == line)
    {
        if (laneIn >= 0) lineLane (laneIn, lineA, lineB); else if (wasMoved) lineOfNotes (lineA, lineB);
    }
    else if (drag != nullptr && togglePending) sel.removeAllInstancesOf (drag);
    else if (drag != nullptr && onePending) { auto* n = drag; sel.clear(); sel.add (n); }
    banding = bandZoom = false; bandLane = -1; laneIn = -1;
    drag = nullptr; bandToggle = nullptr;
    mode = none;
    lastHeard = -1;
    lookAt (e.position); hand (e.position);
    repaint();
}

void PianoRoll::mouseMove (const MouseEvent& e) { lookAt (e.position); hand (e.position); }

/* -------------------------------------------------------------------------------- the keys --- */
void PianoRoll::show (te::MidiNote& n)
{
    const auto r = placeOf (n); const auto a = area().toFloat();
    if (r.getX() < a.getX() || r.getX() > a.getRight() - 10.0f) scrollBeats = n.getStartBeat().inBeats() - viewW() / pxPerBeat * 0.2;
    if (r.getY() < a.getY() || r.getBottom() > a.getBottom()) topNote += (a.getCentreY() - r.getCentreY()) / noteH;
    moved();
}

/* left and right: from note to note (Cubase), with shift one more to the selection */
void PianoRoll::walk (int dir, bool extend)
{
    auto* c = s.selectedClip();
    if (c == nullptr) return;
    std::vector<te::MidiNote*> all; for (auto* n : c->getSequence().getNotes()) all.push_back (n);
    if (all.empty()) return;
    std::stable_sort (all.begin(), all.end(), [] (te::MidiNote* a, te::MidiNote* b) { return a->getStartBeat() != b->getStartBeat() ? a->getStartBeat() < b->getStartBeat() : a->getNoteNumber() < b->getNoteNumber(); });
    int at = -1;
    for (int i = 0; i < (int) all.size(); ++i) if (sel.contains (all[(size_t) i])) { at = i; if (dir < 0) break; }
    int next = at < 0 ? (dir > 0 ? 0 : (int) all.size() - 1) : jlimit (0, (int) all.size() - 1, at + dir);
    auto* n = all[(size_t) next];
    if (! extend) sel.clear();
    sel.addIfNotAlreadyThere (n);
    audition (n->getNoteNumber()); show (*n);
}

bool PianoRoll::keyPressed (const KeyPress& k)
{
    prune();
    const auto cmd = ModifierKeys::commandModifier, shift = ModifierKeys::shiftModifier;
    const bool bare = ! k.getModifiers().isAnyModifierKeyDown();
    const int code = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
    if (bare && code >= '1' && code <= '9') { if (code != '2') setTool (code - '0'); return true; }      /* (2 is TRACK's range) */
    if (k == KeyPress ('a', cmd, 0)) { selectAll(); return true; }
    if (k == KeyPress ('f', 0, 0)) { toggleFold(); return true; }
    if (k == KeyPress ('i', 0, 0)) { toggleStepInput(); return true; }
    if (stepInput && (k == KeyPress::rightKey || k == KeyPress::spaceKey) && bare) { stepRest(); return true; }
    if (stepInput && k == KeyPress::leftKey && bare) { stepPos = jmax (0.0, stepPos - stepLen); stepDone.clear(); repaint(); return true; }
    if (stepInput && k == KeyPress::backspaceKey && ! stepDone.empty()) { stepUndo(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { if (! ptSel.empty()) deletePoints(); else deleteSelected(); return true; }
    if (k == KeyPress ('c', cmd, 0)) { copySelected(); return true; }
    if (k == KeyPress ('x', cmd, 0)) { copySelected(); deleteSelected(); return true; }
    if (k == KeyPress ('v', cmd, 0)) { paste (playheadInClip()); return true; }
    if (k == KeyPress ('d', cmd, 0)) { copySelected(); paste (selectionEnd()); return true; }
    if (isQuantizeKey (k)) { quantizeSelected(); return true; }
    if (code == 'g' || code == 'h')      /* as in TRACK: out, in; shift: the height */
    {
        const float f = code == 'h' ? 1.25f : 0.8f;
        if (bare) { zoomX (headOrMiddle(), pxPerBeat * f); return true; }
        if (k.getModifiers() == ModifierKeys (shift)) { zoomY ((float) top() + viewH() * 0.5f, noteH * f); return true; }
    }
    if (bare && code == 'z') { fitAll(); return true; }
    if (k == KeyPress (KeyPress::upKey, 0, 0)) { transposeSelected (1); return true; }
    if (k == KeyPress (KeyPress::downKey, 0, 0)) { transposeSelected (-1); return true; }
    if (k == KeyPress (KeyPress::upKey, shift, 0)) { transposeSelected (12); return true; }
    if (k == KeyPress (KeyPress::downKey, shift, 0)) { transposeSelected (-12); return true; }
    if (k == KeyPress (KeyPress::leftKey, cmd, 0)) { nudgeSelected (-grid); return true; }
    if (k == KeyPress (KeyPress::rightKey, cmd, 0)) { nudgeSelected (grid); return true; }
    if (k == KeyPress (KeyPress::leftKey, 0, 0) || k == KeyPress (KeyPress::leftKey, shift, 0)) { walk (-1, ! bare); return true; }
    if (k == KeyPress (KeyPress::rightKey, 0, 0) || k == KeyPress (KeyPress::rightKey, shift, 0)) { walk (1, ! bare); return true; }
    if (k == KeyPress::escapeKey) { if (tool != Arrange::select) setTool (Arrange::select); else { sel.clear(); ptSel.clear(); } repaint(); return true; }
    return false;
}

/* ------------------------------------------------------------------- the tools and the ruler --- */
void PianoRoll::paintTools (Graphics& g)
{
    using namespace theme;
    { Rectangle<int> f; for (int t = 1; t <= lineTool; ++t) if (const auto r = toolButton (t); ! r.isEmpty()) f = f.isEmpty() ? r : f.getUnion (r); if (! f.isEmpty()) group (g, f.expanded (3, 1).toFloat()); }
    for (int t = 1; t <= lineTool; ++t)
    {
        const auto r = toolButton (t).toFloat();
        if (r.isEmpty()) continue;
        const bool on = tool == t;
        const bool hot = r.contains (getMouseXYRelative().toFloat());
        flat (g, r.reduced (1.0f), on, hot, SODIUM);
        Arrange::toolIcon (g, t, r.withSizeKeepingCentre (on ? 15.0f : 17.0f, on ? 15.0f : 17.0f).translated (0, on ? -2.5f : 0.0f), flatInk (on, hot, SODIUM));
    }
}

void PianoRoll::paintRuler (Graphics& g, const Span& sp)
{
    using namespace theme;
    const auto r = Rectangle<int> (keyW, headH, jmax (0, getWidth() - keyW - SongBar::thick), rulerH);
    g.setColour (theme::dark (0xff14161a)); g.fillRect (r.withLeft (0));
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r);
    const float y0 = (float) r.getY(), y1 = (float) r.getBottom();
    auto& tr = s.edit->getTransport();
    if (tr.looping.get())      /* the song's loop */
    {
        const auto lr = tr.getLoopRange();
        const float a = beatToX (beatOf (*s.edit, lr.getStart()) - sp.home), b = beatToX (beatOf (*s.edit, lr.getEnd()) - sp.home);
        g.setColour (GLOW.withAlpha (0.16f)); g.fillRect (Rectangle<float>::leftTopRightBottom (a, y0, b, y1));
    }
    g.setColour (GLOW.withAlpha (0.55f)); g.fillRect (Rectangle<float>::leftTopRightBottom (beatToX (sp.from), y1 - 2.0f, beatToX (sp.to), y1));      /* the clip */
    g.setColour (Colour (0x40ffffff));
    bars::lines (*s.edit, sp.home + scrollBeats, sp.home + xToBeat ((float) r.getRight()), pxPerBeat, grid, [&] (double b, int k) {
        if (b >= -1.0e-6) g.fillRect (beatToX (b - sp.home), k <= 1 ? y0 + 4.0f : k == 2 ? y1 - 8.0f : y1 - 5.0f, 1.0f, k <= 1 ? 16.0f : k == 2 ? 6.0f : 3.0f); });
    bars::numbers (*s.edit, sp.home + scrollBeats, sp.home + xToBeat ((float) r.getRight()), pxPerBeat, [&] (const bars::Bar& bar) {
        if (bar.start >= -1.0e-6) print (g, String (bar.index + 1), { beatToX (bar.start - sp.home) + 4.0f, y0 + 1.0f, 44.0f, 14.0f }, Justification::centredLeft, 11.5f, TEXT); });
    if (const double b = headHere(); b >= 0) { g.setColour (GLOW); g.fillPath (HeadHand::grip (beatToX (b), y0 + 2.0f)); }
}
