/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "StageRows.h"
#include "LiveStage.h"

using namespace theme;
namespace { constexpr int numFx = PerformFx::numFx; }

StageRows::StageRows (Session& x) : s (x)
{
    addAndMakeVisible (sheet); addAndMakeVisible (top);
    setTooltip ("Paint effects into the bars: click or drag. Right-click takes a block away, a name plays its effect while you press");
}
void StageRows::resized() { sheet.setBounds (getLocalBounds()); top.setBounds (getLocalBounds()); }

/* ---------------------------------------------------------------------------------- the song --- */
void StageRows::refresh()
{
    auto* pf = s.edit != nullptr ? s.perform() : nullptr;
    if (pf == nullptr || doing != nothing) return;
    const auto t = pf->state[PerformPlugin::gridID].toString(); const int b = bank(); const auto sg = s.timeSig();
    if (t == seen && b == seenBank && sg == sig) return;
    seen = t; seenBank = b; sig = sg;
    g = StageGrid::read (StringArray::fromTokens (t, "|", "")[b].toStdString(), numFx);
    pick = -1; sheet.repaint(); top.repaint(); if (onChange) onChange();
}
void StageRows::write()
{
    auto* pf = s.perform(); if (pf == nullptr) return;
    auto t = StringArray::fromTokens (pf->state[PerformPlugin::gridID].toString(), "|", "");
    while (t.size() < PerformPlugin::numBanks) t.add ("");
    seenBank = bank(); t.set (seenBank, String (g.text()));
    seen = t.joinIntoString ("|");
    pf->state.setProperty (PerformPlugin::gridID, seen, &s.edit->getUndoManager());
    sheet.repaint(); top.repaint(); if (onChange) onChange();
}
int StageRows::bank() const { auto* pf = s.perform(); return pf != nullptr ? jlimit (0, PerformPlugin::numBanks - 1, (int) pf->state.getProperty (PerformPlugin::bankID, 0)) : 0; }
void StageRows::setBank (int b) { if (auto* pf = s.perform()) pf->state.setProperty (PerformPlugin::bankID, b, nullptr); refresh(); }
bool StageRows::running() const { auto* pf = s.perform(); return pf != nullptr && (bool) pf->state.getProperty (PerformPlugin::onID, false); }
void StageRows::run (bool on) { if (auto* pf = s.perform()) pf->state.setProperty (PerformPlugin::onID, on, nullptr); if (onChange) onChange(); }
void StageRows::setLength (double b) { newUndoStep (*s.edit, "Stage grid length"); g.length = b; pick = -1; write(); }
void StageRows::clear() { newUndoStep (*s.edit, "Clear the stage grid"); g.blocks.clear(); pick = -1; write(); }
void StageRows::setHand (bool end, float x, float y, bool both)
{
    if (! isPositiveAndBelow (pick, (int) g.blocks.size())) return;
    auto& b = g.blocks[(size_t) pick];
    if (! end || both) { b.x0 = x; b.y0 = y; }
    if (end || both) { b.x1 = x; b.y1 = y; }
    write();
}

/* ------------------------------------------------------------------------------------ places --- */
Rectangle<float> StageRows::rowOf (int fx) const { const float h = ((float) getHeight() - ruler) / (float) numFx; return { 0, ruler + (float) fx * h, (float) getWidth(), h }; }
int StageRows::fxAt (float y) const { return y < ruler ? -1 : jlimit (0, numFx - 1, (int) ((y - ruler) / rowOf (0).getHeight())); }
double StageRows::beatAt (float x) const { return (x - names()) / jmax (1.0f, (float) getWidth() - names()) * g.length; }
Rectangle<float> StageRows::boxOf (const StageBlock& b) const
{
    const float w = ((float) getWidth() - names()) / (float) g.length; const auto r = rowOf (b.fx);
    return Rectangle<float>::leftTopRightBottom (names() + (float) b.start * w + 1, r.getY() + 1.5f, names() + (float) jmin (g.length, b.end()) * w - 1, r.getBottom() - 1.5f);
}

/* ------------------------------------------------------------------------------------- hands --- */
void StageRows::mouseMove (const MouseEvent& e)
{
    const int f = fxAt (e.position.y), i = f < 0 || e.position.x < names() ? -1 : g.at (f, beatAt (e.position.x));
    const bool edge = i >= 0 && boxOf (g.blocks[(size_t) i]).getRight() - e.position.x < jmin (8.0f, boxOf (g.blocks[(size_t) i]).getWidth() * 0.35f);
    setMouseCursor (edge ? MouseCursor::LeftRightResizeCursor : i >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void StageRows::mouseDown (const MouseEvent& e)
{
    refresh();
    const int f = fxAt (e.position.y); if (f < 0) return;
    if (e.position.x < names()) { lane = f; pick = -1; naming = f; if (onName) onName (f, true); if (onChange) onChange(); sheet.repaint(); return; }
    const double b = beatAt (e.position.x); const int i = g.at (f, b);
    lane = f; newUndoStep (*s.edit, "Stage grid"); before = g; from = b;
    if (e.mods.isPopupMenu()) { doing = erasing; pick = -1; erase (e.position); return; }
    if (i >= 0)
    {
        pick = i; hand = g.blocks[(size_t) i]; grip = b - hand.start; const auto r = boxOf (hand);
        doing = r.getRight() - e.position.x < jmin (8.0f, r.getWidth() * 0.35f) ? sizing : moving;
        before.blocks.erase (before.blocks.begin() + i);
        sheet.repaint(); if (onChange) onChange();
        return;
    }
    if (g.blocks.empty() && ! running()) run (true);       /* the first block: you want to hear it */
    /* a new one takes its hand from the last of its row, else a good place */
    static const float good[numFx][2] = { { 0.32f, 0.6f }, { 0.55f, 0.2f }, { 0.5f, 0.0f }, { 0.4f, 0.6f }, { 0.6f, 0.6f }, { 0.6f, 0.7f }, { 0.5f, 0.9f }, { 0.4f, 0.9f }, { 0.6f, 0.9f }, { 0.4f, 0.7f }, { 0.5f, 0.9f }, { 0.55f, 0.6f } };
    StageBlock n; n.fx = f; n.x0 = n.x1 = good[f][0]; n.y0 = n.y1 = good[f][1];
    for (auto& o : g.blocks) if (o.fx == f) { n.x0 = o.x0; n.y0 = o.y0; n.x1 = o.x1; n.y1 = o.y1; }
    const double st = pen >= 1.0 && g.length <= 32 ? 1.0 : jmax (g.step(), jmin (pen, 1.0));
    n.start = std::floor (b / st + 1.0e-6) * st;           /* a long pen sits on the beats ... */
    if (g.at (f, n.start) >= 0) n.start = std::floor (b / g.step() + 1.0e-6) * g.step();
    n.len = jmin (jmax (pen, g.step()), g.length - n.start);
    for (auto& o : g.blocks) if (o.fx == f && o.start > n.start) n.len = jmin (n.len, o.start - n.start);     /* ... and does not run over the next one */
    hand = n; doing = painting; pick = g.put (n); write();
}

void StageRows::mouseDrag (const MouseEvent& e)
{
    if (doing == nothing) return;
    if (doing == erasing) { erase (e.position); return; }
    if (e.getDistanceFromDragStart() < 4) return;
    const double st = g.step(), b = jlimit (0.0, g.length, beatAt (e.position.x)); auto n = hand;
    if (doing == moving) n.start = jlimit (0.0, jmax (0.0, g.length - st), std::round ((b - grip) / st) * st);
    else if (doing == sizing) n.len = jmax (st, std::round (b / st) * st - n.start);
    else
    {
        /* painting: from where you pressed to where you are, to the left as well */
        const double a = std::floor (from / st + 1.0e-6) * st, z = std::floor (b / st + 1.0e-6) * st;
        n.start = jmin (a, z); n.len = jmin (g.length, jmax (a, z) + st) - n.start; if (n.len <= 0) return;
    }
    const double len = g.length; g = before; g.length = len; pick = g.put (n); write();
}

void StageRows::mouseUp (const MouseEvent&)
{
    if (naming >= 0) { if (onName) onName (naming, false); naming = -1; }
    if ((doing == painting || doing == sizing) && chosen() != nullptr) pen = chosen()->len;
    doing = nothing;
}
void StageRows::mouseDoubleClick (const MouseEvent& e)
{
    if (e.position.x < names() || e.mods.isPopupMenu()) return;
    newUndoStep (*s.edit, "Stage grid"); erase (e.position); doing = nothing;
}
void StageRows::erase (Point<float> p)
{
    const int f = fxAt (p.y), i = f < 0 || p.x < names() ? -1 : g.at (f, beatAt (p.x));
    if (i < 0) return;
    g.blocks.erase (g.blocks.begin() + i); pick = -1; write();
}

/* ----------------------------------------------------------------------------------- pictures --- */
/* a block is a strip of light behind black glass: brighter where its hand is further right, its up and down a fine line. When it
 * plays it burns down like a fuse: what is over glows, the rest is still cold */
void StageRows::drawBlock (Graphics& q, const StageBlock& b, bool on, bool picked, float at)
{
    const auto r = boxOf (b); if (r.getWidth() < 1) return;
    const Colour c = LiveStage::cold(), o = LiveStage::hot(), pale = o.interpolatedWith (Colours::white, 0.6f);
    q.setColour (dark (0xff04070a)); q.fillRect (r);
    auto strip = [&] (Rectangle<float> part, Colour k, float g0, float g1) {
        Graphics::ScopedSaveState ss (q); q.reduceClipRegion (part.getSmallestIntegerContainer());
        q.setGradientFill (ColourGradient (k.withAlpha (g0), r.getX(), 0, k.withAlpha (g1), r.getRight(), 0, false)); q.fillRect (r);
        /* a tube: light in the middle, night at the edges */
        ColourGradient tube (Colours::black.withAlpha (0.55f), 0, r.getY(), Colours::black.withAlpha (0.62f), 0, r.getBottom(), false); tube.addColour (0.42, Colours::transparentBlack); tube.addColour (0.55, Colours::transparentBlack);
        q.setGradientFill (tube); q.fillRect (r);
    };
    const float e0 = 0.16f + 0.42f * b.x0, e1 = 0.16f + 0.42f * b.x1;
    strip (r, c, on ? e0 * 1.25f : e0, on ? e1 * 1.25f : e1);
    if (on && at >= 0)
    {
        const float x = r.getX() + at * r.getWidth(); const auto past = r.withRight (jmax (r.getX() + 1, x));
        q.setColour (o.withAlpha (0.10f)); q.fillRect (past.expanded (0, 4)); q.setColour (o.withAlpha (0.16f)); q.fillRect (past.expanded (0, 2));
        strip (past, o, 0.45f + 0.35f * b.x0, 0.45f + 0.35f * b.x1);
        const float w = jmin (past.getWidth(), 60.0f); q.setGradientFill (ColourGradient (pale.withAlpha (0.0f), x - w, 0, pale.withAlpha (0.85f), x, 0, false)); q.fillRect (past.withLeft (x - w));
    }
    const auto in = r.reduced (0, 3); auto y = [&] (float v) { return in.getBottom() - v * in.getHeight(); };
    q.setColour ((on ? pale : c.interpolatedWith (Colours::white, 0.5f)).withAlpha (on ? 0.9f : 0.75f)); q.drawLine (r.getX(), y (b.y0), r.getRight(), y (b.y1), 1.0f);
    q.setColour ((on ? o : c).withAlpha (on ? 0.9f : 0.55f)); q.fillRect (r.withWidth (1.5f));
    if (picked)      /* the sight */
    {
        const auto a = r.expanded (1.0f); const float l = jmin (6.0f, a.getWidth() * 0.3f, a.getHeight() * 0.35f), w = 1.4f; q.setColour (Colours::white.withAlpha (0.95f));
        for (float X : { a.getX(), a.getRight() - l }) for (float Y : { a.getY(), a.getBottom() - w }) q.fillRect (X, Y, l, w);
        for (float X : { a.getX(), a.getRight() - w }) for (float Y : { a.getY(), a.getBottom() - l }) q.fillRect (X, Y, w, l);
    }
}

void StageRows::drawSheet (Graphics& q)
{
    const float w = (float) getWidth(), nx = names(), bw = (w - nx) / (float) g.length, H = (float) getHeight(); const Colour c = LiveStage::cold(), ice = c.interpolatedWith (Colours::white, 0.45f);
    const int every = g.length > 32 ? 4 : 1; const auto all = Rectangle<float> (nx, ruler, w - nx, H - ruler);
    q.setColour (dark (0xff04070a)); q.fillRect (all);
    q.setGradientFill (ColourGradient (c.withAlpha (0.0f), 0, ruler, c.withAlpha (0.10f), 0, H, false)); q.fillRect (all);       /* the haze over the ground */
    const double bl = sig.beats(), unit = 4.0 / sig.den;
    for (int n = 0; n * bl <= g.length + 1.0e-6; ++n)
    {
        const float x = nx + (float) (n * bl) * bw; const bool in = n * bl < g.length - 1.0e-6;
        if (in && n % 2 == 0) { q.setColour (Colours::white.withAlpha (0.018f)); q.fillRect (Rectangle<float> (x, ruler, bw * (float) bl, H - ruler).getIntersection (all)); }
        q.setColour (ice.withAlpha (0.26f)); q.fillRect (jmin (x, w - 1), ruler - 5, 1.0f, H);
        if (in) print (q, String (n + 1), Rectangle<float> (x + 4, 0, 40, ruler - 2), Justification::centredLeft, 9.5f, DIM);
        if (in && every == 1) for (int b = 1; b < sig.num; ++b) { q.setColour (ice.withAlpha (0.08f)); q.fillRect (x + (float) (b * unit) * bw, ruler, 1.0f, H); }
    }
    if (g.length <= 8) { q.setColour (ice.withAlpha (0.035f)); for (int b = 0; b < (int) (g.length * 4.0); ++b) if (b % 4) q.fillRect (nx + (float) b * bw * 0.25f, ruler, 1.0f, H); }
    for (int f = 0; f < numFx; ++f)
    {
        const auto r = rowOf (f);
        q.setColour (Colours::black.withAlpha (0.55f)); q.fillRect (r.withLeft (nx).withTop (r.getBottom() - 1));
        if (f == lane) { q.setGradientFill (ColourGradient (c.withAlpha (0.26f), 0, 0, c.withAlpha (0.0f), nx, 0, false)); q.fillRect (r.withWidth (nx)); }
        q.setColour (ice.withAlpha (0.28f)); q.fillRect (Rectangle<float> (3, 3).withCentre ({ 9.0f, r.getCentreY() }));
        auto fo = mono (jlimit (8.5f, 11.0f, r.getHeight() * 0.58f)); fo.setExtraKerningFactor (0.10f); q.setFont (fo); q.setColour (f == lane ? Colours::white : ice.withAlpha (0.74f));
        q.drawText (LiveStage::nameOf (f), r.withLeft (18).withRight (nx - 2), Justification::centredLeft);
    }
    for (int i = 0; i < (int) g.blocks.size(); ++i) if (g.blocks[(size_t) i].start < g.length) drawBlock (q, g.blocks[(size_t) i], false, i == pick, -1);
    if (g.blocks.empty()) print (q, "PAINT HERE:  click or drag - the effects come in time with the song", all, Justification::centred, 14.0f, ice.withAlpha (0.6f));
}

void StageRows::drawTop (Graphics& q)
{
    auto* pf = s.perform(); if (pf == nullptr || ! s.edit->getTransport().isPlaying()) return;
    const double now = pf->beat.load(), pos = now - std::floor (now / g.length) * g.length; const bool on = running(); const Colour o = LiveStage::hot(), pale = o.interpolatedWith (Colours::white, 0.6f);
    if (on)
        for (int i = 0; i < (int) g.blocks.size(); ++i)
        {
            auto& b = g.blocks[(size_t) i]; if (pos < b.start || pos >= b.end()) continue;
            drawBlock (q, b, true, i == pick, (float) ((pos - b.start) / b.len));
            const Point<float> at (9.0f, rowOf (b.fx).getCentreY()); q.setGradientFill (ColourGradient (o.withAlpha (0.8f), at.x, at.y, o.withAlpha (0.0f), at.x + 9, at.y, true)); q.fillEllipse (Rectangle<float> (18, 18).withCentre (at)); q.setColour (pale); q.fillRect (Rectangle<float> (3.5f, 3.5f).withCentre (at));
        }
    /* a shaft of light that walks over the bars */
    const float x = names() + (float) (pos / g.length) * ((float) getWidth() - names()), h = (float) getHeight() - ruler;
    if (on) { const float a = jmax (names(), x - 70); q.setGradientFill (ColourGradient (o.withAlpha (0.0f), x - 70, 0, o.withAlpha (0.13f), x, 0, false)); q.fillRect (Rectangle<float>::leftTopRightBottom (a, ruler, x, ruler + h)); }
    q.setColour (on ? pale : DIM); q.fillRect (x - 0.6f, ruler - 3, 1.2f, h + 3);
}

/* --------------------------------------------------------------------------------- self-test --- */
void StageRows::demo()
{
    g = {}; g.length = 16;
    const StageBlock b[] = { { 0, 0, 8, 0.12f, 0.6f, 0.46f, 0.3f }, { 0, 12, 4, 0.55f, 0.5f, 0.95f, 0.7f }, { 1, 3, 1, 0.6f, 0.2f, 0.6f, 0.2f }, { 1, 7, 0.5, 0.6f, 0.2f, 0.6f, 0.2f }, { 1, 7.5, 0.5, 0.9f, 0.4f, 0.9f, 0.4f },
                             { 2, 15, 1, 0.5f, 0, 0.5f, 0 }, { 3, 6, 2, 0.4f, 0.7f, 0.4f, 0.7f }, { 4, 8, 4, 0.3f, 0.5f, 0.9f, 0.8f }, { 5, 8, 7, 0.2f, 0.3f, 1, 0.8f }, { 6, 2, 2, 0.4f, 0.9f, 0.8f, 0.9f }, { 7, 4, 4, 0.0f, 0.9f, 1, 0.9f },
                             { 8, 10, 2, 0.6f, 0.9f, 0.9f, 0.9f }, { 9, 0, 4, 0.2f, 0.7f, 0.6f, 0.7f }, { 10, 4, 4, 0.5f, 0.9f, 0.5f, 0.9f }, { 10, 12, 3, 0.9f, 0.9f, 0.9f, 0.9f }, { 11, 14, 2, 0.2f, 0.5f, 0.9f, 0.9f } };
    for (auto& x : b) g.put (x);
    pick = 0; lane = 0; write(); run (true);
}

String StageRows::selfTest()
{
    auto* pf = s.perform(); if (pf == nullptr) return "no PERFORM on the master";
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ev = [this] (Point<float> at, Point<float> down, bool right = false) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, right ? ModifierKeys::rightButtonModifier : ModifierKeys::leftButtonModifier, MouseInputSource::defaultPressure, 0, 0, 0, 0, this, this, Time(), down, Time(), 1, at != down); };
    auto at = [this] (int f, double b) { return Point<float> (names() + (float) (b / g.length) * ((float) getWidth() - names()), rowOf (f).getCentreY()); };
    auto click = [&] (Point<float> p, bool right = false) { mouseDown (ev (p, p, right)); mouseUp (ev (p, p, right)); };
    auto drag = [&] (Point<float> a, Point<float> b) { mouseDown (ev (a, a)); mouseDrag (ev (b, a)); mouseUp (ev (b, a)); };
    if (getWidth() < 300 || rowOf (0).getHeight() < 11) return "GRID: no room (" + String (getWidth()) + " x " + String (getHeight()) + ")";
    clear(); setLength (4); run (false); pen = 1;
    click (at (1, 1.3));
    if (g.blocks.size() != 1 || g.blocks[0].start != 1 || g.blocks[0].len != 1) return "GRID: a click does not paint a beat";
    if (! running()) return "GRID: the first block does not start it";
    drag (at (3, 0.1), at (3, 1.9)); if (g.at (3, 0) < 0 || chosen() == nullptr || chosen()->len != 2) return "GRID: dragging does not paint";
    drag (at (3, 1.0), at (3, 2.0)); if (chosen() == nullptr || chosen()->start != 1 || chosen()->len != 2) return "GRID: a block does not move";
    { const auto r = boxOf (*chosen()); drag ({ r.getRight() - 2, r.getCentreY() }, at (3, 2)); } if (chosen()->len != 1) return "GRID: the edge does not pull";
    setHand (true, 0.9f, 0.8f, false); if (std::abs (chosen()->x1 - 0.9f) > 0.01f || chosen()->x0 > 0.89f) return "GRID: the end hand";
    click (at (1, 1.5), true); if (g.at (1, 1.5) >= 0) return "GRID: right-click does not take it away";
    s.edit->undo(); refresh(); if (g.at (1, 1.5) < 0) return "GRID: UNDO does not bring it back";
    setBank (2); if (! g.blocks.empty()) return "GRID: the four grids are not their own"; setBank (0); if (g.blocks.size() != 2) return "GRID: a grid is lost";
    /* does it come in time? STUTTER on beat 2 of the bar, and only there */
    auto& tr = s.edit->getTransport(); tr.setPosition (te::TimePosition()); tr.play (false);
    int right = 0, wrong = 0; const int blocks = pf->blocks.load();
    for (int k = 0; k < 160; ++k)
    {
        wait (15); const double b = pf->beat.load(), pos = b - std::floor (b / 4) * 4;
        if (pos > 1.15 && pos < 1.85) { if (pf->gridHeld[1] && pf->fx.held[1]) ++right; else ++wrong; }
        else if (pos < 0.85 || pos > 2.15) { if (pf->gridHeld[1]) ++wrong; }
    }
    tr.stop (false, false); wait (80);
    if (pf->blocks.load() - blocks > 20 && (right < 3 || wrong > 0)) return "GRID: it does not come in time (" + String (right) + " right, " + String (wrong) + " wrong)";
    /* is it in the exported file, in its place? RISER makes its own sound: in the first half of a bar only */
    clear(); { StageBlock b; b.fx = PerformFx::riser; b.start = 0; b.len = 2; b.x0 = 0.4f; b.x1 = 0.9f; b.y0 = b.y1 = 1; g.put (b); write(); run (true); }
    {
        const auto f = File::createTempFile (".wav"); auto p = s.renderParamsFor (f, true, s.tracks().getLast());     /* an empty track: nothing but the stage */
        const double beat = 60.0 / s.bpm(); p.time = { te::TimePosition(), te::TimePosition::fromSeconds (beat * 4) }; p.endAllowance = {};
        std::atomic<bool> done { false };
        { te::Edit::ScopedRenderStatus rs (*s.edit, true); auto h = te::EditRenderer::render (p, [&done] (tl::expected<File, std::string>) { done = true; }); for (int i = 0; i < 400 && ! done; ++i) wait (25); }
        WavAudioFormat wav; std::unique_ptr<AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
        if (r == nullptr) return "GRID: no export";
        AudioBuffer<float> o (2, (int) r->lengthInSamples); r->read (&o, 0, o.getNumSamples(), 0, true, true);
        auto loud = [&] (double from, double to) { const int a = (int) (from * beat * r->sampleRate), n = (int) ((to - from) * beat * r->sampleRate); return a + n <= o.getNumSamples() ? o.getRMSLevel (0, a, n) : -1.0f; };
        const float in = loud (0.5, 1.9), out = loud (2.6, 3.9); r.reset(); f.deleteFile();
        std::printf ("livegrid: GRID in the export, %.3f in the block, %.3f after it\n", in, out);
        if (in < 0.005f || out < 0 || out > in * 0.3f) return "GRID: not in the export (" + String (in, 4) + ", " + String (out, 4) + ")";
    }
    clear(); setLength (16); run (false); pen = 1;
    return {};
}
