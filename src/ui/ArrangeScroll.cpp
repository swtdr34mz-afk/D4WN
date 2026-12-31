/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* TRACK's scroll bars, the height of its tracks and its zoom (as in Cubase). */
#include "Views.h"

/* ------------------------------------------------------------------------------- the bar --- */
void SongBar::set (double newTotal, double newStart, double newLen)
{
    newTotal = jmax (1.0e-6, newTotal);
    if (grab == body || grab == endA || grab == endB) newTotal = all;   /* in the hand the scale stays, or the thumb would run away */
    if (std::abs (newTotal - all) < 1.0e-6 && std::abs (newStart - from) < 1.0e-6 && std::abs (newLen - len) < 1.0e-6) return;
    all = newTotal; from = newStart; len = newLen;
    repaint();
}

Rectangle<float> SongBar::thumb() const
{
    const float room = length();
    const float size = jlimit (jmin (28.0f, room), room, (float) (len / all) * room);
    const double span = all - len;
    const float at = span <= 1.0e-9 ? 0.0f : (float) jlimit (0.0, 1.0, from / span) * (room - size);
    return vertical ? Rectangle<float> (2.0f, at, (float) getWidth() - 4.0f, size)
                    : Rectangle<float> (at, 2.0f, size, (float) getHeight() - 4.0f);
}

int SongBar::partAt (Point<float> p) const
{
    auto t = thumb();
    const float a = vertical ? t.getY() : t.getX(), b = vertical ? t.getBottom() : t.getRight(), x = along (p);
    if (x < a || x > b) return groove;
    if (onZoom != nullptr && x < a + 8.0f) return endA;
    if (onZoom != nullptr && x > b - 8.0f) return endB;
    return body;
}

void SongBar::paint (Graphics& g)
{
    using namespace theme;
    const Colour glow = tint.value_or (GLOW);
    g.fillAll (theme::dark (0xff0c0d10));
    g.setColour (Colour (0x50000000));
    if (vertical) g.drawVerticalLine (0, 0.0f, (float) getHeight()); else g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    const bool full = len >= all - 1.0e-6;
    auto t = thumb();
    const float lit = grab != 0 ? 1.0f : hot == body || hot == endA || hot == endB ? 0.75f : 0.45f;
    g.setColour (glow.withAlpha (full ? 0.08f : 0.10f + 0.18f * lit)); g.fillRoundedRectangle (t, 3.0f);
    g.setColour (glow.withAlpha (full ? 0.20f : 0.35f + 0.5f * lit)); g.drawRoundedRectangle (t.reduced (0.5f), 3.0f, 1.0f);
    if (onZoom != nullptr)
        for (int k = 0; k < 2; ++k)
        {
            const int part = k == 0 ? endA : endB;
            auto e = vertical ? (k == 0 ? t.withHeight (4.0f).translated (0, 2) : t.withTop (t.getBottom() - 6.0f).withHeight (4.0f))
                              : (k == 0 ? t.withWidth (3.0f).translated (3, 0) : t.withLeft (t.getRight() - 6.0f).withWidth (3.0f));
            g.setColour (glow.withAlpha (hot == part || grab == part ? 1.0f : 0.55f));
            g.fillRect (vertical ? e.reduced (2, 0) : e.reduced (0, 2));
        }
}

void SongBar::mouseMove (const MouseEvent& e)
{
    const int h = partAt (e.position);
    setMouseCursor (h == endA || h == endB ? (vertical ? MouseCursor::UpDownResizeCursor : MouseCursor::LeftRightResizeCursor) : MouseCursor::NormalCursor);
    if (h != hot) { hot = h; repaint(); }
}

void SongBar::mouseDown (const MouseEvent& e)
{
    grab = partAt (e.position);
    grabFrom = from; grabLen = len; grabAll = all;
    if (grab == groove && onScroll != nullptr)   /* a page further, towards the click */
    {
        auto t = thumb();
        const bool back = along (e.position) < (vertical ? t.getY() : t.getX());
        onScroll (jlimit (0.0, jmax (0.0, all - len), from + (back ? -len : len) * 0.9));
    }
    repaint();
}

void SongBar::mouseDrag (const MouseEvent& e)
{
    const float d = (float) (vertical ? e.getDistanceFromDragStartY() : e.getDistanceFromDragStartX());
    auto t = thumb();
    if (grab == body && onScroll != nullptr)
    {
        const float room = length() - (vertical ? t.getHeight() : t.getWidth());
        if (room > 0.5f) onScroll (jlimit (0.0, jmax (0.0, grabAll - grabLen), grabFrom + (grabAll - grabLen) * d / room));
    }
    else if ((grab == endA || grab == endB) && onZoom != nullptr)
    {
        const double by = grabAll * d / jmax (1.0f, length()), least = grabAll * 0.002, end = grabFrom + grabLen;
        if (grab == endA) { const double a = jlimit (0.0, end - least, grabFrom + by); onZoom (a, end - a); }
        else              { const double b = jmax (grabFrom + least, end + by);        onZoom (grabFrom, b - grabFrom); }
    }
}

void SongBar::mouseDoubleClick (const MouseEvent& e) { if (onFit != nullptr && partAt (e.position) != groove) onFit(); }

void SongBar::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
    if (onScroll != nullptr) onScroll (jlimit (0.0, jmax (0.0, all - len), from - d * len * 0.5));
}

/* ----------------------------------------------------------------------- the zoom slider --- */
void ZoomSlide::paint (Graphics& g)
{
    using namespace theme;
    g.fillAll (theme::dark (0xff0c0d10));
    const float w = (float) getWidth(), h = (float) getHeight(), mid = (vertical ? w : h) * 0.5f;
    const Colour c = GLOW.withAlpha (held ? 1.0f : hot ? 0.85f : 0.55f);
    g.setColour (GLOW.withAlpha (0.22f));
    if (vertical) g.fillRoundedRectangle (mid - 1.0f, ends, 2.0f, h - 2.0f * ends, 1.0f); else g.fillRoundedRectangle (ends, mid - 1.0f, w - 2.0f * ends, 2.0f, 1.0f);
    g.setColour (c);
    const Point<float> minus = vertical ? Point<float> (mid, h - 8.0f) : Point<float> (8.0f, mid), plus = vertical ? Point<float> (mid, 8.0f) : Point<float> (w - 8.0f, mid);
    g.fillRect (Rectangle<float> (7.0f, 1.4f).withCentre (minus));
    g.fillRect (Rectangle<float> (7.0f, 1.4f).withCentre (plus)); g.fillRect (Rectangle<float> (1.4f, 7.0f).withCentre (plus));
    g.fillRoundedRectangle ((vertical ? Rectangle<float> (w - 4.0f, 6.0f) : Rectangle<float> (6.0f, h - 4.0f)).withCentre (knob()), 2.0f);
}

void ZoomSlide::mouseDown (const MouseEvent& e)
{
    const float len = (float) (vertical ? getHeight() : getWidth()), p = vertical ? len - e.position.y : e.position.x;
    if (p < ends) { move (at - 0.08); return; }
    if (p > len - ends) { move (at + 0.08); return; }
    held = true; move ((p - ends) / travel());
}

void ZoomSlide::mouseDrag (const MouseEvent& e)
{
    if (! held) return;
    move ((vertical ? (float) getHeight() - e.position.y - ends : e.position.x - ends) / travel());
}

/* --------------------------------------------------------------------- the arrangement's --- */
void Arrange::setupBars()
{
    addAndMakeVisible (hBar);
    addAndMakeVisible (vBar);
    hBar.setTooltip ("Drag: left / right through the song  |  drag an end: zoom  |  double-click: the whole song  |  click beside it: a page further");
    vBar.setTooltip ("Drag: up / down through the tracks  |  shift+G / shift+H: lower or higher tracks");
    hBar.onScroll = [this] (double b) { scrollBeats = b; repaint(); syncBars(); };
    hBar.onZoom = [this] (double b, double len) {
        pxPerBeat = jlimit (minPx, maxPx, (float) (viewW() / jmax (0.01, len)));
        scrollBeats = jmax (0.0, b);
        repaint(); syncBars();
    };
    hBar.onFit = [this] { fitSong(); syncBars(); };
    vBar.onScroll = [this] (double y) { scrollY = (int) y; repaint(); syncBars(); };
}

void Arrange::resized()
{
    const int k = SongBar::thick;
    hBar.setVisible (! compact);
    vBar.setVisible (! compact);
    hBar.setBounds (headerW, 0, jmax (0, getWidth() - headerW - k), k);
    vBar.setBounds (getWidth() - k, rulerH(), k, jmax (0, getHeight() - rulerH()));
    syncBars();
}

float Arrange::viewW() const { return (float) jmax (20, getWidth() - headerW - barW()); }
int Arrange::viewH() const { return jmax (20, getHeight() - rulerH()); }

double Arrange::songEnd() const
{
    double end = 0;
    for (auto* t : s.tracks()) for (auto* c : t->getClips()) end = jmax (end, s.edit->tempoSequence.toBeats (c->getPosition().getEnd()).inBeats());
    for (auto* c : s.sections()) end = jmax (end, s.edit->tempoSequence.toBeats (c->getPosition().getEnd()).inBeats());
    return end;
}

/* all rows, with the + TRACK button under them */
int Arrange::contentH() const
{
    const int rows = blockTop (s.tracks().size()) + scrollY - rulerH() + 50;
    return coveredBelow > 0 && rows > viewH() - coveredBelow ? rows + coveredBelow : rows;
}

void Arrange::clampScroll()
{
    scrollY = jlimit (0, jmax (0, contentH() - viewH()), scrollY);
    scrollBeats = jmax (0.0, scrollBeats);
}

void Arrange::syncBars()
{
    if (compact || geo) return;
    const int was = scrollY;
    clampScroll();
    if (was != scrollY) repaint();
    const double seen = viewW() / pxPerBeat;
    /* room after the last clip to go on writing: 16 bars, and always up to where you are */
    hBar.set (jmax (songEnd() + 64.0, 128.0, (double) scrollBeats + seen), scrollBeats, seen);
    vBar.set (jmax (contentH(), viewH()), scrollY, viewH());
}

/* zoom around a place on screen; the keys take the playhead while it is in sight, like Cubase */
void Arrange::zoomAround (float x, float factor)
{
    headHand.stop();
    const double at = xToBeat (x);
    pxPerBeat = jlimit (minPx, maxPx, pxPerBeat * factor);
    scrollBeats = jmax (0.0, at - (x - (float) headerW) / pxPerBeat);
    repaint(); syncBars();
}

void Arrange::zoomKeys (float factor)
{
    const float ph = beatToX (s.beatsNow());
    zoomAround (ph >= (float) headerW && ph <= (float) headerW + viewW() ? ph : (float) headerW + viewW() * 0.5f, factor);
}

/* ------------------------------------------------------------------------ track heights --- */
Arrange::Rows Arrange::allRows() const
{
    const int n = s.tracks().size();
    Rows q; int y = rulerH() - scrollY;
    for (int i = 0; i <= n; ++i)          /* one more than there are: where the next one would go */
    {
        const bool gone = hidden (i);
        q.block.push_back (y); y += shownHeads (i) * groupH;
        q.top.push_back (y); q.gone.push_back (gone ? 1 : 0); q.h.push_back (rowH (i)); q.lane.push_back (laneH (i)); q.take.push_back (takeH (i));
        if (! gone) y += q.h.back() + q.lane.back() + q.take.back();
    }
    return q;
}

int Arrange::rowH (int i) const
{
    if (known (i)) return rowsNow->h[(size_t) i];
    if (geo) return isPositiveAndBelow (i, (int) geo->rows.size()) ? geo->rows[(size_t) i].h : 40;
    if (compact) return 40;
    auto* t = s.tracks()[i];
    return t != nullptr ? jlimit (minRow, maxRow, (int) t->state.getProperty ("d4wnRowH", (int) normalRow)) : (int) normalRow;
}

void Arrange::setRowH (te::AudioTrack& t, int h)
{
    h = jlimit (minRow, maxRow, h);
    if (h == normalRow) t.state.removeProperty ("d4wnRowH", nullptr); else t.state.setProperty ("d4wnRowH", h, nullptr);
}

/* the lower edge of a track's header: drag it (ctrl: every track) */
int Arrange::rowEdgeAt (Point<float> p) const
{
    if (compact || geo || p.x >= (float) headerW || p.y < (float) rulerH() + 4.0f) return -1;
    for (int i = 0; i < s.tracks().size(); ++i)
        if (! hidden (i) && std::abs (p.y - (float) rowOf (i).getBottom()) <= 4.0f) return i;
    return -1;
}

void Arrange::setAllRows (int h)
{
    for (auto* t : s.tracks()) setRowH (*t, h);
    repaint(); syncBars();
}

/* every track by the same factor, the one at y stays under the mouse */
void Arrange::scaleRows (float factor, int y)
{
    if (compact || geo) return;
    const int row = jlimit (0, jmax (0, s.tracks().size() - 1), rowAt (jmax (rulerH(), y)));
    const int before = rowTop (row);
    for (int i = 0; i < s.tracks().size(); ++i)
        if (auto* t = s.tracks()[i])
        {
            const int h = rowH (i), n = roundToInt ((float) h * factor);
            setRowH (*t, n == h ? h + (factor > 1.0f ? 1 : -1) : n);
        }
    scrollY += rowTop (row) - before;
    repaint(); syncBars();
}

void Arrange::dragRowEdge (const MouseEvent& e)
{
    auto* t = s.tracks()[edgeRow];
    if (t == nullptr) { edgeRow = -1; return; }
    const int h = jlimit (minRow, maxRow, edgeH + e.getDistanceFromDragStartY());
    const int top = rowTop (edgeRow);
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        for (auto* o : s.tracks()) setRowH (*o, h);
        scrollY = jmax (0, scrollY + rowTop (edgeRow) - top);   /* the one in your hand stays where it is */
    }
    else setRowH (*t, h);
    repaint(); syncBars();
}

PopupMenu Arrange::heightMenu (te::AudioTrack& t)
{
    PopupMenu m;
    te::Track::Ptr keep (&t);
    const int now = (int) t.state.getProperty ("d4wnRowH", (int) normalRow);
    const std::pair<const char*, int> sizes[] = { { "Small", 30 }, { "Normal", normalRow }, { "Large", 96 }, { "Huge", 170 } };
    for (auto& z : sizes)
        m.addItem (z.first, true, now == z.second, [this, keep, h = z.second] { if (auto* at = dynamic_cast<te::AudioTrack*> (keep.get())) { setRowH (*at, h); repaint(); syncBars(); } });
    m.addSeparator();
    for (auto& z : sizes) m.addItem ("All tracks: " + String (z.first).toLowerCase(), [this, h = z.second] { setAllRows (h); });
    m.addSeparator();
    m.addItem ("Or drag a header's lower edge (ctrl: all tracks)", false, false, nullptr);
    return m;
}

/* ---------------------------------------------------------------------------- self-test --- */
String Arrange::scrollSelfTest()
{
    auto mouse = [this] (Component& c, Point<float> p, Point<float> down, int mods) {
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (mods), 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, p != down);
    };
    const int left = ModifierKeys::leftButtonModifier;
    while (s.tracks().size() < 24) s.addTrack (nullptr);
    setAllRows (normalRow);
    scrollY = 0; scrollBeats = 0; syncBars();
    if (contentH() <= viewH()) return "24 tracks fit?";
    /* the vertical bar down to its end: the + TRACK button is in sight */
    auto t = vBar.thumb();
    vBar.mouseDown (mouse (vBar, t.getCentre(), t.getCentre(), left));
    vBar.mouseDrag (mouse (vBar, t.getCentre().translated (0, 4000), t.getCentre(), left));
    vBar.mouseUp (mouse (vBar, t.getCentre(), t.getCentre(), left));
    if (scrollY != contentH() - viewH()) return "the bar's end is not the last track";
    if (addButton().getBottom() > getHeight()) return "+ TRACK is hidden at the end";
    /* the horizontal one: drag, then zoom with its right end */
    auto h = hBar.thumb();
    hBar.mouseDown (mouse (hBar, h.getCentre(), h.getCentre(), left));
    hBar.mouseDrag (mouse (hBar, h.getCentre().translated (60, 0), h.getCentre(), left));
    hBar.mouseUp (mouse (hBar, h.getCentre(), h.getCentre(), left));
    if (scrollBeats <= 0.5f) return "the horizontal bar does not scroll";
    const float px = pxPerBeat; const double sb = scrollBeats;
    h = hBar.thumb();
    const Point<float> end (h.getRight() - 3.0f, h.getCentreY());
    hBar.mouseDown (mouse (hBar, end, end, left));
    hBar.mouseDrag (mouse (hBar, end.translated (40, 0), end, left));
    hBar.mouseUp (mouse (hBar, end, end, left));
    if (pxPerBeat >= px || std::abs (scrollBeats - sb) > 0.01) return "the bar's end does not zoom out";
    /* the ruler: down zooms into the place in your hand, up out of it - also when it starts on the loop, which stays as it is */
    for (int onLoop = 0; onLoop < 2; ++onLoop)
    {
        auto& tr = s.edit->getTransport();
        tr.setLoopRange ({ s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (4.0)), s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (12.0)) });
        const auto loop = tr.getLoopRange(); const bool on = tr.looping.get();
        pxPerBeat = 22.0f; scrollBeats = 0; syncBars();
        const Point<float> at (beatToX (8.0), onLoop ? loopBar().getCentreY() : (float) barW() + 15.0f);
        const double beat = xToBeat (at.x);
        for (int dir : { 1, -1 })
        {
            const float before = pxPerBeat;
            mouseDown (mouse (*this, at, at, left));
            mouseDrag (mouse (*this, at.translated (0, 60.0f * (float) dir), at, left));
            mouseUp (mouse (*this, at.translated (0, 60.0f * (float) dir), at, left));
            if (dir > 0 ? pxPerBeat <= before * 1.5f : pxPerBeat >= before / 1.5f) return "the ruler does not zoom (" + String (onLoop) + ", " + String (dir) + ")";
            if (std::abs (xToBeat (at.x) - beat) > 0.02) return "the bar in the hand ran away";
        }
        if (tr.getLoopRange() != loop || tr.looping.get() != on) return "zooming on the loop changed it";
    }
    /* a header's edge: this track only, then with ctrl every one */
    scrollY = 0; syncBars();
    const Point<float> edge (40.0f, (float) rowOf (1).getBottom());
    if (rowEdgeAt (edge) != 1) return "no edge under the header";
    mouseDown (mouse (*this, edge, edge, left));
    mouseDrag (mouse (*this, edge.translated (0, 50), edge, left));
    mouseUp (mouse (*this, edge.translated (0, 50), edge, left));
    if (rowH (1) != normalRow + 50 || rowH (0) != normalRow || rowH (2) != normalRow) return "the edge made " + String (rowH (1));
    if (rowTop (2) != rowOf (1).getBottom() + laneH (1) + takeH (1) + shownHeads (2) * groupH) return "the next track does not follow";
    const Point<float> edge2 (40.0f, (float) rowOf (1).getBottom());
    mouseDown (mouse (*this, edge2, edge2, left | ModifierKeys::ctrlModifier));
    mouseDrag (mouse (*this, edge2.translated (0, -70), edge2, left | ModifierKeys::ctrlModifier));
    mouseUp (mouse (*this, edge2, edge2, left | ModifierKeys::ctrlModifier));
    for (int i = 0; i < s.tracks().size(); ++i) if (rowH (i) != normalRow - 20) return "ctrl does not take every track";
    /* every row is found where it is drawn */
    for (int i = 0; i < s.tracks().size(); ++i) if (! hidden (i) && rowAt (rowOf (i).getCentreY()) != i) return "row " + String (i) + " is not where it is drawn";
    scaleRows (1.25f, rulerH() + 60);
    if (rowH (3) <= normalRow - 20) return "shift+H does not make them higher";
    /* they are kept with the song */
    if ((int) s.tracks()[3]->state.getProperty ("d4wnRowH", 0) != rowH (3)) return "the height is not in the song";
    setAllRows (normalRow);
    if (s.tracks()[3]->state.hasProperty ("d4wnRowH")) return "normal leaves something in the song";
    return {};
}

void Arrange::demoRows()   /* a picture: different heights */
{
    const int h[] = { 58, 120, 30, 30, 90 };
    for (int i = 0; i < s.tracks().size(); ++i) setRowH (*s.tracks()[i], h[i % 5]);
    repaint(); syncBars();
}
