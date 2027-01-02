/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* BEAT with TRACK's hands: clips, tools, ARRANGER, CHORDS, + TRACK and everything that is dragged in. An Arrange that is
   never seen gets BEAT's geometry (where a track's strip lies, how wide a beat is) and the mouse; so moving, copying,
   cutting, drawing ... is the same code in both views and stays the same. */
#include "Views.h"
#include "Sodium.h"

using namespace theme;

BeatGrid::BeatGrid (Session& se, Host& h) : s (se), hands (std::make_unique<Arrange> (se, h))
{
    setOpaque (true);
    setWantsKeyboardFocus (true);   /* or a click here hands the keyboard to the plugin search, and Space is a letter there */
    headW = jlimit (minHead, maxHead, s.uiSetting ("beatHead", 254));
    rowZoom = jlimit (0.6f, 4.0f, (float) s.uiSetting ("beatRow", 100) / 100.0f);
    s.addChangeListener (this);
    s.beforeSongChange.push_back ([this] { forget(); });
    addChildComponent (*hands);     /* unseen, but in the window: a clip can be dragged on to LIVE */
    hands->geo = Arrange::Borrowed {};
    hands->onTool = [this] { if (pickTool && toolNow && toolNow() != hands->tool) pickTool (hands->tool); };
    enrol();
    setupBars();
    screen.frame = [this] (double dt) { frame (dt); };
    startTimerHz (30);
}

BeatGrid::~BeatGrid()
{
    leave();
    watched.removeListener (this);
    s.removeChangeListener (this);
}

const BeatGrid::Row* BeatGrid::stripOf (te::AudioTrack& t) const
{
    const Row* head = nullptr; const Row* tall = nullptr; int n = 0;
    for (auto& r : rows)
        if (r.t == &t)
        {
            if (r.kind == Row::head) head = &r;
            else if (r.kind == Row::notes || r.kind == Row::audio) { tall = &r; ++n; }
        }
    return n == 1 ? tall : head;
}

void BeatGrid::lend()
{
    ensure();
    auto& g = *hands->geo;
    g.timeH = timeH; g.rows.clear();
    for (auto* t : s.tracks())
    {
        auto* st = stripOf (*t);
        int bottom = rulerH;
        for (auto& r : rows) if (r.t == t) bottom = yOf (r) + r.h;
        if (st != nullptr) g.rows.push_back ({ yOf (*st), st->h, bottom + 8 }); else g.rows.push_back ({ -1000, 0, rulerH });
    }
    g.end = (rows.empty() ? rulerH : yOf (rows.back()) + rows.back().h) + 4;
    hands->headerW = headW;
    hands->pxPerBeat = px; hands->scrollBeats = scroll;
    if (hands->tool != tool()) { hands->tool = tool(); if (hands->tool != Arrange::range) hands->rangeR0 = hands->rangeR1 = -1; }
    if (hands->getBounds() != getLocalBounds()) hands->setBounds (getLocalBounds());
}

void BeatGrid::takeBack()
{
    if (hands->pxPerBeat != px || std::abs (hands->scrollBeats - scroll) > 1.0e-4)
    {
        px = jlimit (minPx, maxPx, hands->pxPerBeat); scroll = jmax (0.0, hands->scrollBeats);
        syncBars();
    }
    dirty = layerDirty = true;
    repaint();
}

/* the mouse to them. toStrip: from the steps up to the track's strip (cut, glue, mute ... on the steps mean the clip) */
bool BeatGrid::lentDown (const MouseEvent& e, bool toStrip)
{
    lend();
    auto at = e.position;
    if (toStrip)
        if (auto* r = rowAt (e.position.y))
            if (auto* st = stripOf (*r->t)) at.y = (float) yOf (*st) + (float) st->h * 0.5f;
    hand = Hand::lent;
    hands->mouseDown (e.withNewPosition (at));
    clipHand = ! s.selectedClips().isEmpty();
    takeBack();
    return true;
}

/* ------------------------------------------------------------------------------------ dragged in --- */
bool BeatGrid::isInterestedInDragSource (const SourceDetails& d) { return hands->isInterestedInDragSource (d); }
void BeatGrid::itemDragMove (const SourceDetails& d) { lend(); hands->itemDragMove (d); repaint(); }
void BeatGrid::itemDragExit (const SourceDetails& d) { hands->itemDragExit (d); repaint(); }
void BeatGrid::itemDropped (const SourceDetails& d) { lend(); hands->itemDropped (d); takeBack(); }
bool BeatGrid::isInterestedInFileDrag (const StringArray& f) { return hands->isInterestedInFileDrag (f); }
void BeatGrid::filesDropped (const StringArray& f, int x, int y) { lend(); hands->filesDropped (f, x, y); takeBack(); }

/* ------------------------------------------------------------------------------------ to be seen --- */
/* a track's clips in the row with its name: the parts of the song, to grab */
void BeatGrid::drawStrip (Graphics& g, const Row& r, double from, double to)
{
    const float y = (float) yOf (r) + 3.0f, h = (float) r.h - 6.0f;
    const bool shut = folded (*r.t);
    for (auto* c : r.t->getClips())
    {
        const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
        if (ce <= from || cs >= to) continue;
        const Rectangle<float> b (xOf (cs) + 1.0f, y, jmax (3.0f, (float) ((ce - cs) * px) - 2.0f), h);
        const bool sel = clipHand && s.isClipSelected (c), off = c->isMuted();
        const Colour col = Session::clipColour (*c, s.colourOf (*r.t)).withMultipliedSaturation (0.75f);
        g.setColour (col.withAlpha (off ? 0.06f : shut ? 0.10f : sel ? 0.42f : 0.24f)); g.fillRoundedRectangle (b, 2.5f);
        g.setColour (sel ? sodium::HOT : col.withAlpha (off ? 0.25f : 0.7f)); g.drawRoundedRectangle (b.reduced (0.5f), 2.5f, sel ? 1.6f : 1.0f);
    }
}

void BeatGrid::drawNames (Graphics& g)
{
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (gridArea());
    const double from = jmax (0.0, scroll), to = beatAt ((float) getWidth());
    for (auto& r : rows)
    {
        if (r.kind != Row::head || folded (*r.t) || ! isStrip (r) || yOf (r) + r.h < rulerH || yOf (r) > getHeight()) continue;
        const float y = (float) yOf (r) + 3.0f, h = (float) r.h - 6.0f;
        for (auto* c : r.t->getClips())
        {
            const double cs = c->getStartBeat().inBeats(), ce = cs + c->getLengthInBeats().inBeats();
            if (ce <= from || cs >= to) continue;
            const bool off = c->isMuted(), sel = clipHand && s.isClipSelected (c);
            const float left = jmax (xOf (cs) + 1.0f, (float) headW) + 7.0f, right = xOf (ce) - 1.0f;
            if (right - left > 24.0f) print (g, c->getName().toUpperCase(), { left, y, right - left - 6.0f, h }, Justification::centredLeft, 10.5f, off ? sodium::ash (0.35f) : sodium::ash (sel ? 1.0f : 0.85f));
        }
    }
}

void BeatGrid::drawLanes (Graphics& g)
{
    g.setColour (sodium::ROOM); g.fillRect (0, timeH, getWidth(), rulerH - timeH);
    print (g, "ARRANGER", { 10, (float) timeH, 90, 22 }, Justification::centredLeft, 9.5f, sodium::ash (0.5f));
    print (g, "CHORDS", { 10, (float) chordY, 90, 22 }, Justification::centredLeft, 9.5f, sodium::ash (0.5f));
    g.setColour (sodium::ash (0.13f));
    for (int y : { timeH, chordY, rulerH - 1 }) g.fillRect (0, y, getWidth(), 1);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (headW, timeH, getWidth() - headW, rulerH - timeH);
    const auto secs = s.sections();
    for (auto* c : secs)
    {
        const double a = c->getStartBeat().inBeats(), b = a + c->getLengthInBeats().inBeats();
        const Rectangle<float> r (xOf (a) + 1.0f, (float) timeH + 2.0f, jmax (2.0f, (float) ((b - a) * px) - 2.0f), 18.0f);
        g.setColour (theme::lamp (c->getColour()).withMultipliedSaturation (0.75f).withAlpha (0.55f)); g.fillRoundedRectangle (r, 2.5f);
        const float left = jmax (r.getX(), (float) headW) + 7.0f;
        if (r.getRight() - left > 20.0f) print (g, c->getName(), { left, r.getY(), r.getRight() - left - 5.0f, r.getHeight() }, Justification::centredLeft, 11.0f, Colours::white);
    }
    if (secs.isEmpty()) print (g, "double-click: add a section (INTRO, VERSE, DROP ...)  |  drag it: move, its edges: length", { (float) headW + 8, (float) timeH, 640, 22 }, Justification::centredLeft, 10.0f, sodium::ash (0.4f));
    const auto cs = s.chords();
    for (auto& c : cs)
    {
        const Rectangle<float> r (xOf (c.start) + 1.0f, (float) chordY + 2.0f, jmax (2.0f, (float) (c.len * px) - 2.0f), 18.0f);
        g.setColour (sodium::ash (0.14f)); g.fillRoundedRectangle (r, 2.5f);
        g.setColour (sodium::LIT.withAlpha (0.7f)); g.fillRect (r.withWidth (2.0f));
        if (r.getWidth() > 16.0f) print (g, Session::chordName (c), r.withTrimmedLeft (7), Justification::centredLeft, 11.0f, sodium::ASH);
    }
    if (cs.isEmpty()) print (g, "double-click: add a chord  |  drag it: move, its edges: length  |  right-click: chord tools", { (float) headW + 8, (float) chordY, 640, 22 }, Justification::centredLeft, 10.0f, sodium::ash (0.4f));
}

/* what a tool is doing right now, + TRACK, and where something would land */
void BeatGrid::drawHands (Graphics& g)
{
    auto& a = *hands;
    const auto add = a.addButton().toFloat();
    if (add.getY() < (float) getHeight() && add.getBottom() > (float) rulerH)
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (0, rulerH, getWidth(), getHeight() - rulerH);
        g.setColour (sodium::ash (0.06f)); g.fillRoundedRectangle (add, 3.0f);
        g.setColour (sodium::ash (0.35f)); g.drawRoundedRectangle (add.reduced (0.5f), 3.0f, 1.0f);
        print (g, "+ TRACK", add, Justification::centred, 12.0f, sodium::ASH);
    }
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (0, rulerH, getWidth(), getHeight() - rulerH);
    if (a.dropRow > -2)
    {
        Rectangle<float> r = add.withWidth ((float) getWidth() - 20.0f);
        if (isPositiveAndBelow (a.dropRow, (int) a.geo->rows.size()))
        {
            auto* t = s.tracks()[a.dropRow];
            int top = 1 << 20, bottom = 0;
            for (auto& x : rows) if (x.t == t) { top = jmin (top, yOf (x)); bottom = jmax (bottom, yOf (x) + x.h); }
            r = Rectangle<int>::leftTopRightBottom (0, top, getWidth() - SongBar::thick, bottom).toFloat();
        }
        g.setColour (sodium::LIT.withAlpha (0.12f)); g.fillRect (r);
        g.setColour (sodium::LIT); g.drawRect (r, 1.5f);
    }
    if (a.headerDropAt >= 0)
    {
        int y = a.geo->end;
        for (auto& x : rows) if (x.kind == Row::head && s.tracks().indexOf (x.t) == a.headerDropAt) y = yOf (x);
        g.setColour (sodium::LIT); g.fillRect (0, y - 3, getWidth(), 3);
    }
    g.reduceClipRegion (headW, rulerH, getWidth() - headW, getHeight() - rulerH);
    auto span = [&] (int r0, int r1, double b0, double b1) {
        const int lo = jlimit (0, jmax (0, (int) a.geo->rows.size() - 1), jmin (r0, r1)), hi = jlimit (0, jmax (0, (int) a.geo->rows.size() - 1), jmax (r0, r1));
        int top = 1 << 20, bottom = 0;
        for (auto& x : rows) if (const int i = s.tracks().indexOf (x.t); i >= lo && i <= hi) { top = jmin (top, yOf (x)); bottom = jmax (bottom, yOf (x) + x.h); }
        return Rectangle<float>::leftTopRightBottom (xOf (b0), (float) top, xOf (b1), (float) bottom); };
    auto frame = [&g] (Rectangle<float> r) { g.setColour (sodium::HOT.withAlpha (0.13f)); g.fillRect (r); g.setColour (sodium::HOT.withAlpha (0.85f)); g.drawRect (r, 1.0f); };
    if (a.hasRange()) frame (span (a.rangeR0, a.rangeR1, a.rangeA, a.rangeB));
    if (a.drawRow >= 0 && isPositiveAndBelow (a.drawRow, (int) a.geo->rows.size()))
    {
        const auto& w = a.geo->rows[(size_t) a.drawRow];
        frame (Rectangle<float>::leftTopRightBottom (xOf (jmin (a.drawA, a.drawB)), (float) w.y + 2, jmax (xOf (jmax (a.drawA, a.drawB)), xOf (jmin (a.drawA, a.drawB)) + 2.0f), (float) (w.y + w.h) - 2));
    }
    if (a.stretching && a.stretchClip != nullptr)
        if (const int i = s.tracks().indexOf (dynamic_cast<te::AudioTrack*> (a.stretchClip->getTrack())); isPositiveAndBelow (i, (int) a.geo->rows.size()))
            frame ({ xOf (a.grabStart), (float) a.geo->rows[(size_t) i].y + 2, (float) (a.stretchLen * px), (float) a.geo->rows[(size_t) i].h - 4 });
    if (a.banding) frame (Rectangle<int> (a.band.getStart(), a.band.getEnd()).toFloat());
}

int BeatGrid::rowEdgeAt (Point<float> p) const
{
    if (p.x >= (float) headW - 5.0f || p.y < (float) rulerH + 3.0f) return -1;
    for (int i = 0; i < (int) rows.size(); ++i)
        if (rows[(size_t) i].kind != Row::head && std::abs (p.y - (float) (yOf (rows[(size_t) i]) + rows[(size_t) i].h)) <= 3.0f) return i;
    return -1;
}

/* -------------------------------------------------------------------------------------- the mouse --- */
void BeatGrid::mouseDown (const MouseEvent& e)
{
    if (isShowing()) grabKeyboardFocus();
    ensure();
    const bool hadClip = clipHand;
    hand = Hand::none; held.drop(); clipHand = false; foldOnUp = false; headDown = {}; s.headPicked = {};
    if (s.edit == nullptr) return;
    const auto p = e.position;
    if (hadClip) { layerDirty = true; repaint(); }
    if (onHeadEdge (p) && ! e.mods.isPopupMenu()) { hand = Hand::head; return; }
    if (flickerChip().contains (p)) { switchFlicker(); return; }
    if (p.y < (float) timeH) { if (p.x >= (float) headW) rulerDownAt (e); return; }
    if (p.y < (float) rulerH) { if (p.x >= (float) headW) lentDown (e); return; }
    /* the HAND, and the middle button with every tool: the picture goes along with the mouse */
    if (e.mods.isMiddleButtonDown() || (tool() == Arrange::hand && p.x >= (float) headW && ! e.mods.isPopupMenu())) { hand = Hand::pan; panBeats = scroll; panY = scrollY; return; }
    if (rows.empty()) { s.addBeatTrack(); s.changed(); return; }
    if (const int i = rowEdgeAt (p); i >= 0 && ! e.mods.isPopupMenu())
    {
        hand = Hand::edge; edgeRow = 1;
        auto& r = rows[(size_t) i];
        for (int k = 0; k < i; ++k) edgeRow += rows[(size_t) k].t == r.t && rows[(size_t) k].kind != Row::head;
        edgeTrack = r.t->itemID; edgeH = heightOf (*r.t); edgeZoom = rowZoom;
        return;
    }
    auto* hit = rowAt (p.y);
    if (hit == nullptr) { lentDown (e); return; }        /* under the last track: + TRACK, a frame to select */
    const Row r = *hit;   /* a copy: selecting a track rebuilds the rows */
    const int index = (int) (hit - rows.data());
    const bool strip = isStrip (*hit);
    if (r.kind == Row::lane && s.beatLane != r.ch) s.beatLane = r.ch;
    if (r.t != s.selectedTrack()) s.selectTrack (r.t);   /* the inspector shows what the hand is on */
    if (r.kind == Row::head && p.x < (float) headW) headDown = r.t->itemID;   /* Del: this track */

    for (int k = 0; k < 6; ++k)
        if (button (r, k).contains (p)) { buttonDown (r, k); return; }
    if (p.x < (float) headW)
    {
        if (e.mods.isPopupMenu()) headMenu (r);
        else if (r.kind == Row::lane) { s.previewLane (r.ch); if (showSynth) showSynth (*r.t); }
        else if (r.kind == Row::drumNotes)   /* the machine plays it */
        {
            if (showSynth) showSynth (*r.t);
            s.keysNote (r.ch, true);
            Timer::callAfterDelay (150, [me = Component::SafePointer<BeatGrid> (this), n = r.ch] { if (me != nullptr) me->s.keysNote (n, false); });
        }
        else   /* the arrow folds it, a click on the name selects it and brings its synth if one is open below (as in TRACK). Dragged up or down the track moves */
        {
            lentDown (e);
            foldOnUp = onArrow (r, p);
            if (! foldOnUp && showSynth) showSynth (*r.t);
        }
        return;
    }
    if (strip || r.kind == Row::head) { lentDown (e); return; }
    const int t = tool();
    if (t != Arrange::select && r.kind != Row::curve && ! (r.isSteps() && (t == Arrange::draw || t == Arrange::erase))) { lentDown (e, true); return; }
    stepDown (e, r, index);
}

void BeatGrid::trackMenu (const Row& r)
{
    lend();
    auto& g = *hands->geo;
    const int i = s.tracks().indexOf (r.t);
    if (! isPositiveAndBelow (i, (int) g.rows.size())) return;
    const Point<float> at (40.0f, (float) g.rows[(size_t) i].y + 6.0f);
    hands->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (ModifierKeys::rightButtonModifier), 0, 0, 0, 0, 0, hands.get(), hands.get(), Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false));
}

void BeatGrid::buttonDown (const Row& r, int k)
{
    if (r.kind != Row::head) { if (k == 0) s.setLaneMuted (r.ch, ! s.laneMuted (r.ch)); else s.soloLane (r.ch); }
    else if (k == 0) r.t->setMute (! r.t->isMuted (false));
    else if (k == 1) r.t->setSolo (! r.t->isSolo (false));
    else if (k == 3) s.setArmed (*r.t, ! s.isArmed (*r.t));
    else if (k == 4) s.setRepeat (*r.t, ! s.repeats (*r.t));
    else if (k == 5) { if (pressSound) pressSound (*r.t); }
    else
    {
        bool any = false;
        for (auto* p : r.t->pluginList.getPlugins()) for (auto* a : p->getAutomatableParameters()) any = any || a->getCurve().getNumPoints() > 0;
        if (curvesShown (*r.t) && Session::autoOn (*r.t))
        {
            if (any) r.t->state.setProperty ("d4wnBeatAuto", false, nullptr);
            else r.t->state.setProperty ("d4wnAuto", false, nullptr);
        }
        else
        {
            r.t->state.removeProperty ("d4wnBeatAuto", nullptr);
            if (! Session::autoOn (*r.t)) { r.t->state.setProperty ("d4wnAuto", true, nullptr); s.say ("A is on: turn a knob of this track, its automation lane shows up"); }
        }
    }
    dirty = layerDirty = true; repaint();
}

void BeatGrid::mouseDrag (const MouseEvent& e)
{
    if (s.edit == nullptr) return;
    if (hand == Hand::pan)
    {
        if (px > 0) scroll = jmax (0.0, panBeats - (double) e.getDistanceFromDragStartX() / (double) px);
        scrollY = jlimit (0, jmax (0, contentH - viewH()), panY - e.getDistanceFromDragStartY()); syncBars(); layerDirty = true; repaint();
        return;
    }
    if (hand == Hand::lent)
    {
        if (e.getDistanceFromDragStart() > 4) foldOnUp = false;
        hands->mouseDrag (e);
        takeBack();
        return;
    }
    if (hand == Hand::edge)
    {
        const float dy = (float) e.getDistanceFromDragStartY() / (float) jmax (1, edgeRow);
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { setRowZoom (edgeZoom * jmax (0.1f, 1.0f + dy / (36.0f * edgeZoom * edgeH)), (float) rulerH); return; }
        for (auto* t : s.tracks())
            if (t->itemID == edgeTrack)
            {
                float base = 36.0f * rowZoom;
                for (auto& r : rows) if (r.t == t && (r.kind == Row::notes || r.kind == Row::audio)) base = r.kind == Row::notes ? 84.0f * jmax (0.8f, rowZoom) : 64.0f;
                const float v = jlimit (0.5f, 4.0f, edgeH + dy / base);
                if (std::abs (v - 1.0f) < 0.03f) t->state.removeProperty ("d4wnBeatH", nullptr); else t->state.setProperty ("d4wnBeatH", v, nullptr);
            }
        dirty = layerDirty = true; repaint();
        return;
    }
    stepDrag (e);
}

void BeatGrid::mouseUp (const MouseEvent& e)
{
    if (hand == Hand::pan) { hand = Hand::none; return; }
    if (hand == Hand::lent)
    {
        hand = Hand::none;
        hands->mouseUp (e);
        clipHand = ! s.selectedClips().isEmpty();
        takeBack();
        if (foldOnUp && e.getDistanceFromDragStart() <= 4)
        {
            ensure();
            if (auto* r = rowAt (e.position.y); r != nullptr && r->kind == Row::head) setFolded (e.mods.isShiftDown() ? nullptr : r->t, ! folded (*r->t));   /* shift: every track */
        }
        foldOnUp = false;
        return;
    }
    if (hand == Hand::edge) { hand = Hand::none; return; }
    stepUp (e);
}

void BeatGrid::mouseDoubleClick (const MouseEvent& e)
{
    ensure();
    if (s.edit == nullptr || e.mods.isPopupMenu()) return;
    const auto p = e.position;
    if (const int i = rowEdgeAt (p); i >= 0) { rows[(size_t) i].t->state.removeProperty ("d4wnBeatH", nullptr); dirty = layerDirty = true; repaint(); return; }
    if (p.x < (float) headW || p.y < (float) timeH) return;
    auto* hit = rowAt (p.y);
    if (p.y >= (float) rulerH && (hit == nullptr || ! isStrip (*hit))) return;
    lend();
    if (hit != nullptr)
    {
        const Row r = *hit;
        if (auto* c = hands->clipAt (e.getPosition(), r.t))
        {
            if (dynamic_cast<te::MidiClip*> (c) != nullptr) { if (onEditNotes) onEditNotes(); return; }
        }
        else if (dynamic_cast<te::StepClip*> (s.addPattern (*r.t, bars::floorTo (*s.edit, jmax (0.0, beatAt (p.x))), bars::span (*s.edit, bars::floorTo (*s.edit, jmax (0.0, beatAt (p.x))), 4))) != nullptr) { clipHand = true; takeBack(); return; }
    }
    hands->mouseDoubleClick (e);
    clipHand = ! s.selectedClips().isEmpty();
    takeBack();
}

void BeatGrid::mouseMove (const MouseEvent& e)
{
    if (s.edit == nullptr) return;
    ensure();
    const auto p = e.position;
    handsTip = {};
    auto cursor = MouseCursor (MouseCursor::NormalCursor);
    auto* r = rowAt (p.y);
    if (onHeadEdge (p)) cursor = MouseCursor::LeftRightResizeCursor;
    else if (p.y >= (float) rulerH && rowEdgeAt (p) >= 0) { cursor = MouseCursor::UpDownResizeCursor; handsTip = "Drag: this track's rows higher or lower  |  ctrl+drag: every track  |  double-click: normal"; }
    else if (p.x > (float) headW && p.y < (float) timeH)
    {
        if (onPlayhead (p)) cursor = MouseCursor::UpDownLeftRightResizeCursor;
        else if (const auto lb = loopBar(); lb.getWidth() > 2 && lb.expanded (0, 1).contains (p) && (p.x < lb.getX() + 7 || p.x > lb.getRight() - 7)) cursor = MouseCursor::LeftRightResizeCursor;
    }
    else if (p.x > (float) headW && (p.y < (float) rulerH || r == nullptr || r->kind == Row::head || isStrip (*r) || (tool() != Arrange::select && r->kind != Row::curve)))
    {
        lend();
        hands->mouseMove (e);
        cursor = hands->getMouseCursor();
        handsTip = hands->tip;
        if (p.y < (float) chordY) { if (hands->grabAt (p) == Arrange::Grab::none) handsTip = "ARRANGER: double-click: a new section"; }
        else if (p.y < (float) rulerH) { if (hands->grabAt (p) == Arrange::Grab::none) handsTip = "CHORDS: double-click: a new chord  |  right-click: chord tools"; }
        else if (r != nullptr && r->isSteps() && (tool() == Arrange::draw || tool() == Arrange::erase)) handsTip = tool() == Arrange::draw ? "DRAW: steps on, as far as you drag" : "ERASE: steps off, as far as you drag";
    }
    else if (r != nullptr && p.y >= (float) rulerH && onArrow (*r, p)) cursor = MouseCursor::PointingHandCursor;
    else if (p.x < (float) headW && r == nullptr && p.y >= (float) rulerH) { lend(); if (hands->addButton().toFloat().contains (p)) handsTip = "+ TRACK: a synth, drums, a microphone or a synth beside the computer"; }
    setMouseCursor (cursor);
}

/* --------------------------------------------------------------------------------------- the keys --- */
bool BeatGrid::keyPressed (const KeyPress& k)
{
    if (s.computerKeys || s.edit == nullptr) return false;   /* the letters play notes */
    const int c = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
    const bool shift = k.getModifiers() == ModifierKeys (ModifierKeys::shiftModifier), bare = ! k.getModifiers().isAnyModifierKeyDown();
    const auto move = [this] { layerDirty = true; repaint(); syncBars(); return true; };
    if (shift && c == 'f') { fitSong(); return move(); }
    if (bare && c == 'z') { fitSong(); return move(); }
    if (k == KeyPress::homeKey) { scroll = 0; s.edit->getTransport().setPosition (te::TimePosition()); return move(); }
    if ((bare || shift) && (c == 'g' || c == 'h'))
    {
        if (shift) setRowZoom (rowZoom * (c == 'h' ? 1.2f : 1 / 1.2f), (float) rulerH);
        else
        {
            const float ph = xOf (s.beatsNow());
            zoomAt (ph >= (float) headW && ph < (float) headW + viewW() ? ph : (float) headW + viewW() * 0.5f, c == 'h' ? 1.25f : 0.8f);
        }
        return true;
    }
    if (headDown.isValid() && (k == KeyPress::deleteKey || k == KeyPress::backspaceKey))
    {
        s.headPicked = headDown; headDown = {};
        if (s.deletePickedTrack()) { dirty = layerDirty = true; repaint(); return true; }
    }
    lend();
    const bool toolKey = Arrange::toolOfKey (k) > 0;
    /* the clip a click took, with TRACK's keys; never one that was picked somewhere else */
    if (! toolKey && ! clipHand && ! hands->hasRange() && ! cmdKey (k, 'v') && ! cmdKey (k, 'a') && ! (k == KeyPress::escapeKey && tool() != Arrange::select)) return false;
    if (! hands->keyPressed (k)) return false;
    if (cmdKey (k, 'a') || cmdKey (k, 'v') || cmdKey (k, 'd')) clipHand = true;
    if (s.selectedClips().isEmpty()) clipHand = false;
    dirty = layerDirty = true; repaint();
    return true;
}

/* ----------------------------------------------------------------------------------- self-test --- */
String BeatGrid::handsTest()
{
    auto src = Desktop::getInstance().getMainMouseSource();
    const int left = ModifierKeys::leftButtonModifier;
    auto ev = [&] (Point<float> at, Point<float> down, int mods) { return MouseEvent (src, at, ModifierKeys (mods), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, at != down); };
    auto pull = [&] (Point<float> a, Point<float> b, int mods = ModifierKeys::leftButtonModifier) { mouseDown (ev (a, a, mods)); if (a != b) mouseDrag (ev (b, a, mods)); mouseUp (ev (b, a, mods)); ensure(); };
    auto* beat = s.beatTrack();
    if (beat == nullptr) return "no beat track";
    dirty = true; ensure();
    px = 20.0f; scroll = 0; scrollY = 0; s.setSnap (true); s.setGrid (4.0); if (pickTool) pickTool (Arrange::select);
    for (auto* t : s.tracks()) if (folded (*t)) setFolded (t, false);
    ensure();
    auto strip = [&] (te::AudioTrack* t, double b) { ensure(); auto* r = stripOf (*t); return Point<float> (xOf (b), (float) yOf (*r) + (float) r->h * 0.5f); };
    auto starts = [&] (te::AudioTrack* t) { Array<int> a; for (auto* c : t->getClips()) a.add (roundToInt (c->getStartBeat().inBeats())); a.sort(); String o; for (int x : a) o << x << " "; return o.trim(); };
    auto undo = [&] { s.stepBack(); dirty = true; ensure(); };
    /* one pattern over the first four bars */
    while (s.stepClips().size() > 1) s.stepClips().getLast()->removeFromParent();
    auto* c = s.stepClip();
    if (c == nullptr) return "no pattern";
    c->setStart (te::TimePosition(), false, true); c->setEnd (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (16)), true);
    c->getPattern (0).setNote (0, 0, true);
    dirty = true;
    /* the strip: move, edge, alt + drag a copy, delete */
    pull (strip (beat, 6), strip (beat, 14));
    if (starts (beat) != "8") return "the pattern does not move: " + starts (beat);
    pull (strip (beat, 14), strip (beat, 6));
    pull (strip (beat, 15.9), strip (beat, 8));
    if (std::abs (c->getLengthInBeats().inBeats() - 8.0) > 0.01) return "its edge does not make it shorter: " + String (c->getLengthInBeats().inBeats());
    pull (strip (beat, 3), strip (beat, 11), left | ModifierKeys::altModifier);
    if (starts (beat) != "0 8") return "alt + drag makes no copy: " + starts (beat);
    for (auto* x : s.stepClips()) if (! x->getPattern (0).getNote (0, 0)) return "the copy has no steps";
    pull (strip (beat, 9), strip (beat, 9));
    keyPressed (KeyPress (KeyPress::deleteKey)); ensure();
    if (starts (beat) != "0") return "Delete does not take the clip: " + starts (beat);
    /* a step was clicked last: Delete must not touch a clip */
    const Row* lane0 = nullptr; for (auto& r : rows) if (r.kind == Row::lane && r.ch == 1) { lane0 = &r; break; }
    if (lane0 == nullptr) return "no lane";
    auto stepAtPx = [&] (int ch, double b) { ensure(); for (auto& r : rows) if (r.kind == Row::lane && r.ch == ch) return Point<float> (xOf (b + 0.125), (float) yOf (r) + (float) r.h * 0.5f); return Point<float>(); };
    pull (stepAtPx (1, 2.0), stepAtPx (1, 2.0));
    keyPressed (KeyPress (KeyPress::deleteKey)); ensure();
    if (starts (beat) != "0") return "Delete after a step deleted the pattern";
    /* the tools: the pencil draws a pattern and steps, the eraser takes steps, the scissors cut, all through the bar above */
    if (pickTool && toolNow)
    {
        keyPressed (KeyPress ('8', 0, '8'));
        if (toolNow() != Arrange::draw) return "key 8 is not the pencil";
        pull (strip (beat, 16.5), strip (beat, 24));
        if (starts (beat) != "0 16") return "the pencil draws no pattern: " + starts (beat);
        c = s.stepClip();
        pull (stepAtPx (2, 0.0), stepAtPx (2, 1.75));
        for (int i = 0; i < 8; ++i) if (! c->getPattern (0).getNote (2, i)) return "the pencil draws no steps: " + String (i) + " " + c->getPattern (0).getChannel (2).toString (2) + " of " + String (s.stepClips().size()) + ", hand " + String (stepAtPx (2, 0.0).x) + " " + String (headW);
        keyPressed (KeyPress ('5', 0, '5'));
        pull (stepAtPx (2, 0.0), stepAtPx (2, 1.75));
        for (int i = 0; i < 8; ++i) if (c->getPattern (0).getNote (2, i)) return "the eraser leaves steps";
        keyPressed (KeyPress ('3', 0, '3'));
        const auto cut = stepAtPx (2, 3.95);
        pull (cut, cut);
        if (starts (beat) != "0 4 16") return "the scissors do not cut on the steps: " + starts (beat);
        keyPressed (KeyPress ('1', 0, '1'));
        if (tool() != Arrange::select) return "key 1 is not the arrow";
    }
    /* a synth's clip in its tall row, onto another track */
    auto* a = s.addTrack (nullptr); auto* b = s.addTrack (nullptr);
    if (a == nullptr || b == nullptr) return "no tracks";
    if (auto* mc = s.addClip (*a, te::BeatPosition(), te::BeatDuration::fromBeats (8))) mc->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1), 100, 0, nullptr);
    dirty = true;
    pull (strip (a, 3), strip (b, 7));
    if (starts (a).isNotEmpty() || starts (b) != "4") return "a clip does not move to another track: " + starts (a) + " | " + starts (b);
    /* A R, a track moved by its name, its height */
    dirty = true; ensure();
    auto head = [&] (te::AudioTrack* t) { ensure(); for (auto& r : rows) if (r.t == t && r.kind == Row::head) return r; return rows.front(); };
    const bool armed = s.isArmed (*b);
    if (const auto r = button (head (b), 3); ! r.isEmpty()) { s.setArmed (*b, ! armed); const bool can = s.isArmed (*b) != armed; s.setArmed (*b, armed); pull (r.getCentre(), r.getCentre()); if (can && s.isArmed (*b) == armed) return "R does not arm"; s.setArmed (*b, armed); }
    const int was = s.tracks().indexOf (b);
    { const auto h = head (b), to = head (a); const Point<float> p (60.0f, (float) yOf (h) + 13.0f); pull (p, { 60.0f, (float) yOf (to) - 6.0f }); }
    if (s.tracks().indexOf (b) >= was) return "dragging its name does not move the track";
    dirty = true; ensure();
    if (folded (*b)) return "moving it folded it";
    {
        int i = -1; for (int k = 0; k < (int) rows.size(); ++k) if (rows[(size_t) k].t == b && rows[(size_t) k].kind == Row::notes) i = k;
        if (i < 0) return "no notes row";
        const int h = rows[(size_t) i].h; const Point<float> e (40.0f, (float) (yOf (rows[(size_t) i]) + h));
        pull (e, e.translated (0, 40));
        for (auto& r : rows) if (r.t == b && r.kind == Row::notes && std::abs (r.h - h - 40) > 2) return "the row's edge: " + String (h) + " > " + String (r.h);
        for (auto& r : rows) if (r.t == a && r.kind == Row::notes && r.h != h) return "the other track got higher too";
    }
    /* ARRANGER and CHORDS */
    const int secs = s.sections().size(), chs = s.chords().size();
    double free = 4.0; for (auto* x : s.sections()) free = jmax (free, x->getStartBeat().inBeats() + x->getLengthInBeats().inBeats());
    for (auto& x : s.chords()) free = jmax (free, x.start + x.len);
    scroll = free; syncBars();
    const Point<float> sp (xOf (free + 1.0), (float) timeH + 11.0f), cp (xOf (free + 1.0), (float) chordY + 11.0f);
    mouseDoubleClick (ev (sp, sp, left)); mouseDoubleClick (ev (cp, cp, left)); PopupMenu::dismissAllActiveMenus();
    if (s.sections().size() != secs + 1) return "no new section";
    if (s.chords().size() != chs + 1) return "no new chord";
    pull (sp, sp.translated (8.0f * px, 0));
    if (auto* x = s.sections().getLast(); x == nullptr || std::abs (x->getStartBeat().inBeats() - free - 8.0) > 0.01) return "the section does not move";
    scroll = 0; syncBars();
    /* + TRACK and what is dragged in */
    lend();
    if (hands->addButton().getY() < yOf (rows.back()) + rows.back().h) return "+ TRACK lies on a track";
    const int n = s.tracks().size();
    auto effects = [&] { int k = 0; for (auto* p : a->pluginList.getPlugins()) k += Session::isVoiceTune (p->getName() == "STIMMBRUCH" ? Session::voiceTuneDesc() : PluginDescription()) ? 1 : 0; return k; };
    const int fx = effects();
    itemDropped ({ "fx:" + Session::voiceTuneDesc().createIdentifierString(), this, { headW + 60, yOf (head (a)) + 60 } });
    if (effects() != fx + 1) return "an effect dragged onto a track is not on it";
    lend();
    itemDropped ({ "inst:builtin", this, { 60, hands->addButton().getCentreY() } });
    if (s.tracks().size() != n + 1) return "an instrument dragged under the tracks makes no track";
    s.deleteTrack (s.tracks().getLast());
    ignoreUnused (undo);
    s.deleteTrack (a); s.deleteTrack (b);
    dirty = true; ensure();
    return {};
}
