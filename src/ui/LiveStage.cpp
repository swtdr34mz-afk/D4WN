/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "LiveStage.h"

using namespace theme;

namespace
{
constexpr int numFx = PerformFx::numFx;
constexpr float gap = 8.0f;
constexpr double loopLens[] = { 0.5, 1, 2, 4, 8, 16 };
float mixf (float a, float b, float t) { return a + (b - a) * t; }
float hash (int n) { uint32 x = (uint32) n * 0x9e3779b9u; x ^= x >> 15; x *= 0x85ebca6bu; x ^= x >> 13; return (float) (x & 0xffff) / 65535.0f; }

}

/* the night's neon signs: cyan, magenta, amber, violet ... quieter with CALM LIGHTS */
Colour LiveStage::colourOf (int i)
{
    static const uint32 c[numFx] = { 0xff00d4ff, 0xffff3d9a, 0xffffa726, 0xff9a6bff, 0xff3f8cff, 0xffff5a36,
                                     0xff23e0a4, 0xffff4fd0, 0xff39c6e0, 0xff4fe3ff, 0xffffc23d, 0xffff4646 };
    const Colour x (c[i]);
    return calm() ? x.withMultipliedSaturation (0.55f).withMultipliedBrightness (0.85f) : x;
}

const char* LiveStage::nameOf (int i)
{
    static const char* n[] = { "FILTER", "STUTTER", "TAPE STOP", "ECHO", "WASH", "RISER", "ERODE", "MORPH", "ENTANGLE", "RIPPLE", "GATE", "CRUSH" };
    return n[jlimit (0, numFx - 1, i)];
}

LiveStage::LiveStage (Session& x) : rows (x), s (x)
{
    addChildComponent (rows);
    rows.onName = [this] (int i, bool down) { auto& q = f[(size_t) i]; if (! down) { q.on = q.hand = false; } else { q.on = q.hand = true; q.len = q.until = 0; q.move.clear(); } push (i); startTimerHz (60); };
    rows.onChange = [this] { if (grid) repaint (side().expanded (4).getSmallestIntegerContainer()); };
    forBars = jlimit (0, 64, s.uiSetting ("stageBars", 0));
    setMouseCursor (MouseCursor::CrosshairCursor);
    s.beforeSongChange.push_back ([me = SafePointer<LiveStage> (this)] { if (me != nullptr) me->allOff(); });
    how = jlimit (0, 2, s.uiSetting ("stageMode", 0));
    startTimerHz (30);
}
LiveStage::~LiveStage() { if (s.edit != nullptr) allOff(); }

void LiveStage::setMode (int m)
{
    how = jlimit (0, 2, m);
    s.setUiSetting ("stageMode", how);
    if (how == playing) allOff();
    repaint();
}
/* bars: 0 until you click it away; a length only makes sense when it stays */
void LiveStage::setBars (int b) { forBars = b; s.setUiSetting ("stageBars", b); if (how == playing) setMode (holding); repaint(); }

void LiveStage::showGrid (bool on)
{
    grid = on; rows.setVisible (on); setMouseCursor (on ? MouseCursor::NormalCursor : MouseCursor::CrosshairCursor);
    if (on) rows.refresh();
    resized(); repaint();
}
Rectangle<float> LiveStage::side() const { return getLocalBounds().toFloat().removeFromRight (jlimit (190.0f, 330.0f, (float) getWidth() * 0.23f)); }
void LiveStage::resized() { rows.setBounds (getLocalBounds().withRight ((int) side().getX() - 10)); }

bool LiveStage::anyRunning() const { for (auto& x : f) if (x.on) return true; return false; }
void LiveStage::allOff()
{
    grabbed = -1;
    for (int i = 0; i < numFx; ++i) { auto& x = f[(size_t) i]; if (! x.on) continue; x.on = x.hand = false; x.len = 0; x.move.clear(); push (i); }
    repaint();
}

/* the song's beat; when it stands still time goes on by itself, so a loop can be tried without it */
double LiveStage::beatNow() const { return freeBeat; }

void LiveStage::push (int i)
{
    auto& x = f[(size_t) i];
    if (auto* pf = s.perform())
    {
        pf->uiX[i] = x.x; pf->uiY[i] = x.y;
        pf->until[i] = 0; pf->uiHeld[i] = x.on; if (x.on) pf->until[i] = x.until;
    }
}
void LiveStage::slide (int i) { if (auto* pf = s.perform()) { pf->uiX[i] = f[(size_t) i].x; pf->uiY[i] = f[(size_t) i].y; } }

Rectangle<float> LiveStage::field (int i) const
{
    const float w = ((float) getWidth() - 5 * gap) / 6.0f, h = ((float) getHeight() - gap) / 2.0f;
    return { (float) (i % 6) * (w + gap), (float) (i / 6) * (h + gap), w, h };
}

/* --------------------------------------------------------------------------------- the hand --- */
void LiveStage::place (int i, Point<float> at)
{
    auto& x = f[(size_t) i];
    const auto r = field (i).reduced (6);
    x.x = jlimit (0.0f, 1.0f, (at.x - r.getX()) / r.getWidth()); x.y = jlimit (0.0f, 1.0f, 1.0f - (at.y - r.getY()) / r.getHeight());
}

/* GRID: the block's hand. A is where it is at its beginning, B at its end */
void LiveStage::sideHand (Point<float> at, bool both)
{
    const auto r = side().reduced (6);
    rows.setHand (sideB, jlimit (0.0f, 1.0f, (at.x - r.getX()) / r.getWidth()), jlimit (0.0f, 1.0f, 1.0f - (at.y - r.getY()) / r.getHeight()), both);
}

void LiveStage::mouseDown (const MouseEvent& e)
{
    if (grid)
    {
        auto* b = rows.chosen();
        if (! side().contains (e.position)) return;
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu (rows.row()); return; }
        if (b == nullptr) return;
        /* A and B on one place: the hand stays still, and both go along. SHIFT (or a drag of B) pulls them apart */
        const auto r = side().reduced (6); auto pt = [&] (float x, float y) { return Point<float> (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight()); };
        const auto A = pt (b->x0, b->y0), B = pt (b->x1, b->y1); const bool one = A.getDistanceFrom (B) < 2.0f;
        newUndoStep (*s.edit, "Stage grid"); sideGrab = true; sideBoth = one && ! e.mods.isShiftDown();
        sideB = one ? e.mods.isShiftDown() : e.position.getDistanceFrom (B) < e.position.getDistanceFrom (A);
        sideHand (e.position, sideBoth);
        return;
    }
    for (int i = 0; i < numFx; ++i)
        if (field (i).contains (e.position))
        {
            if (e.mods.isPopupMenu()) { if (onMenu) onMenu (i); return; }
            auto& x = f[(size_t) i];
            x.wasOn = x.on; x.moved = false; x.on = x.hand = true; x.len = x.until = 0; x.move.clear(); x.from = beatNow();
            grabbed = i; place (i, e.position); x.move.push_back ({ 0.0, x.x, x.y }); push (i);
            startTimerHz (60); repaint();
            return;
        }
}

void LiveStage::mouseDrag (const MouseEvent& e)
{
    if (sideGrab) { sideHand (e.position, sideBoth); return; }
    if (grabbed < 0) return;
    auto& x = f[(size_t) grabbed];
    if (e.getDistanceFromDragStart() > 4) x.moved = true;
    place (grabbed, e.position); push (grabbed);
    const double b = beatNow() - x.from;
    if (b < 0) { x.from = beatNow(); x.move.clear(); }        /* the song went round its loop */
    if (x.move.size() < 4000) x.move.push_back ({ jmax (0.0, beatNow() - x.from), x.x, x.y });
}

void LiveStage::mouseUp (const MouseEvent&)
{
    sideGrab = false;
    if (grabbed < 0) return;
    auto& x = f[(size_t) grabbed];
    const int i = grabbed; grabbed = -1; x.hand = false;
    if (how == playing || (x.wasOn && ! x.moved)) { x.on = false; x.len = 0; x.move.clear(); }        /* a click takes it away */
    else if (how == looping && x.moved)
    {
        /* as long as the hand took, to the nearest musical length */
        const double took = jmax (0.05, beatNow() - x.from);
        x.len = loopLens[0];
        for (double l : loopLens) if (std::abs (std::log2 (took / l)) < std::abs (std::log2 (took / x.len))) x.len = l;
        const double fit = x.len / took;
        for (auto& m : x.move) m.beat *= fit;
    }
    if (x.on && forBars > 0)      /* its end lies on a beat */
    {
        x.until = std::round (x.from + forBars * 4.0);
        if (x.until <= beatNow() + 0.1) { x.on = false; x.len = x.until = 0; x.move.clear(); }
    }
    push (i); repaint();
}

void LiveStage::mouseMove (const MouseEvent& e)
{
    if (grid) return;
    int o = -1;
    for (int i = 0; i < numFx; ++i) if (field (i).contains (e.position)) o = i;
    if (o != over) { over = o; repaint(); }
}

/* ------------------------------------------------------------------------------- the sound --- */
void LiveStage::listen()
{
    auto* pf = s.perform();
    if (pf == nullptr) return;
    constexpr int N = 1024, S = PerformPlugin::scopeSize;
    std::array<float, 2048> x;
    const int w = pf->scopeAt.load (std::memory_order_acquire);
    float peak = 0;
    for (int i = 0; i < 2048; ++i) { x[(size_t) i] = sound ? pf->scope[(size_t) ((w - 2047 + i + S) & (S - 1))].load (std::memory_order_relaxed) : 0.0f; peak = jmax (peak, std::abs (x[(size_t) i])); }
    /* the wave stands still: it begins where it goes up through zero */
    int at = 0;
    for (int i = 1; i < 900; ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) { at = i; break; }
    const float g = peak > 0.02f ? 1.0f / jmax (0.25f, peak) : 0.0f;
    for (size_t i = 0; i < shape.size(); ++i) shape[i] = mixf (shape[i], x[(size_t) at + i * 4] * g, 0.6f);
    /* 28 bands, log spaced */
    if (window.empty()) for (int i = 0; i < N; ++i) window.push_back (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N));
    for (size_t k = 0; k < bands.size(); ++k)
    {
        const float hz = 45.0f * std::pow (300.0f, (float) k / (float) (bands.size() - 1)), c = 2.0f * std::cos (6.2831853f * hz / 44100.0f);
        float s1 = 0, s2 = 0;
        for (int i = 0; i < N; ++i) { const float y = x[(size_t) i + 1024] * window[(size_t) i] + c * s1 - s2; s2 = s1; s1 = y; }
        const float mag = std::sqrt (jmax (0.0f, s1 * s1 + s2 * s2 - c * s1 * s2)) / (N * 0.25f), v = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (mag * (1.0f + (float) k * 0.12f), -80.0f) + 62.0f) / 56.0f);
        bands[k] = v > bands[k] ? mixf (bands[k], v, 0.7f) : bands[k] * 0.86f;
    }
    const float now = jlimit (0.0f, 1.0f, peak * 1.2f);
    hit = jmax (hit * 0.86f, now > slow * 1.35f + 0.05f ? now : 0.0f);
    slow = mixf (slow, now, 0.12f); loud = now > loud ? now : loud * 0.9f;
    std::rotate (past.begin(), past.begin() + 1, past.end()); past.back() = now;
}

float LiveStage::wave (float t) const
{
    const float p = jlimit (0.0f, 1.0f, t) * (float) (shape.size() - 1); const size_t i = (size_t) p, j = jmin (i + 1, shape.size() - 1);
    return mixf (shape[i], shape[j], p - (float) i);
}

void LiveStage::timerCallback()
{
    const double ms = Time::getMillisecondCounterHiRes(), dt = lastMs > 0 ? jmin (0.1, (ms - lastMs) * 0.001) : 0.0; lastMs = ms;
    const bool play = s.edit != nullptr && s.edit->getTransport().isPlaying(), run = anyRunning();
    if (s.edit == nullptr) return;
    auto* pf = s.perform();
    /* the sound's own beat, as long as it runs */
    if (pf != nullptr)
    {
        const int b = pf->blocks.load(); if (b != seenBlocks) { seenBlocks = b; quiet = 0; } else quiet += dt;
        sound = quiet < 0.12;
        pf->songLoops = (bool) s.edit->getTransport().looping;
        for (int i = 0; i < numFx; ++i)      /* its bars are over */
            if (auto& x = f[(size_t) i]; x.on && ! x.hand && x.until > 0 && ! pf->uiHeld[i]) { x.on = false; x.len = x.until = 0; x.move.clear(); }
    }
    if (sound && pf != nullptr) freeBeat = pf->beat; else freeBeat += dt * s.bpm() / 60.0;
    /* the loops go on, on this page or not */
    if (run)
    {
        const double b = beatNow();
        for (int i = 0; i < numFx; ++i)
        {
            auto& x = f[(size_t) i];
            if (! x.on || x.hand || x.len <= 0 || x.move.empty()) continue;
            double at = std::fmod (b - x.from, x.len); if (at < 0) at += x.len;
            auto it = std::upper_bound (x.move.begin(), x.move.end(), at, [] (double v, const Step& m) { return v < m.beat; });
            const auto& q = it == x.move.end() ? x.move.front() : *it; const auto& p = it == x.move.begin() ? x.move.back() : *(it - 1);
            const double d = it == x.move.end() || it == x.move.begin() ? 1.0 : jmax (1.0e-6, q.beat - p.beat);
            const float t = it == x.move.end() || it == x.move.begin() ? 0.0f : (float) jlimit (0.0, 1.0, (at - p.beat) / d);
            x.x = mixf (p.x, q.x, t); x.y = mixf (p.y, q.y, t); slide (i);
        }
    }
    if (! isShowing() && ! posing) { startTimerHz (run ? 60 : 5); return; }
    clock += dt;
    if (grid) rows.refresh();
    bool lights = false;
    for (int i = 0; i < numFx; ++i)
    {
        auto& x = f[(size_t) i];
        const bool on = x.on || (pf != nullptr && pf->fx.held[i].load());        /* a controller's pad lights it too */
        const bool byGrid = ! x.on && pf != nullptr && pf->gridHeld[i].load();
        if (byGrid) { x.x = pf->gridX[i]; x.y = pf->gridY[i]; }
        const float to = on ? 1.0f : 0.0f; x.lit = std::abs (to - x.lit) < 0.01f ? to : mixf (x.lit, to, on ? 0.45f : 0.12f);
        if (x.lit > 0) lights = true;
        if (x.on || byGrid) { x.trail.push_back ({ x.x, x.y }); if (x.trail.size() > 40) x.trail.erase (x.trail.begin()); }
        else if (! x.trail.empty()) x.trail.erase (x.trail.begin(), x.trail.begin() + jmin ((int) x.trail.size(), 3));
    }
    listen();
    const bool alive = play || lights || grabbed >= 0 || learning >= 0 || loud > 0.01f;
    if (alive) idleAt = Time::getMillisecondCounter();
    startTimerHz (run || grabbed >= 0 ? 60 : alive ? 30 : 10);
    if (! alive && Time::getMillisecondCounter() - idleAt > 600) return;       /* silence: nothing is drawn */
    if (grid) { rows.tick(); repaint (side().expanded (4).getSmallestIntegerContainer()); return; }
    if (light::now()) { for (int i = 0; i < numFx; ++i) if (f[(size_t) i].lit > 0 || learning == i) repaint (field (i).getSmallestIntegerContainer()); return; }
    repaint();
}

/* ------------------------------------------------------------------------------ the pictures --- */
void LiveStage::neon (Graphics& g, const Path& p, Colour c, float width, float a)
{
    const auto j = PathStrokeType::curved; const auto e = PathStrokeType::rounded;
    if (a > 0.45f) { g.setColour (c.withAlpha (0.07f * a)); g.strokePath (p, PathStrokeType (width * 7.0f, j, e)); }
    g.setColour (c.withAlpha (0.18f * a)); g.strokePath (p, PathStrokeType (width * 3.0f, j, e));
    g.setColour (c.interpolatedWith (Colours::white, 0.35f * a).withAlpha (jmin (1.0f, 0.95f * a))); g.strokePath (p, PathStrokeType (width, j, e));
}

void LiveStage::picture (Graphics& g, int i, Rectangle<float> r, float a, Colour c)
{
    const auto& fd = f[(size_t) i];
    const float X = fd.x, Y = fd.y, W = r.getWidth(), H = r.getHeight(), cy = r.getCentreY(), lit = fd.lit;
    const double beat = beatNow(); const float t = (float) std::fmod (clock, 1000.0);
    auto px = [&] (float u) { return r.getX() + u * W; };
    Path p;
    auto line = [&] (int n, auto&& y) { Path q; for (int k = 0; k <= n; ++k) { const float u = (float) k / (float) n; const Point<float> at (px (u), y (u)); if (k == 0) q.startNewSubPath (at); else q.lineTo (at); } return q; };
    switch (i)
    {
        case PerformFx::filter:
        {
            bool low = true; const float hz = PerformFx::xyFilter (X, low), R = 1.0f / (0.7f + 7.0f * Y * Y);
            auto resp = [&] (float u) { if (hz <= 0) return 1.0f; const float w = 20.0f * std::pow (1000.0f, u) / hz, d = std::sqrt ((1 - w * w) * (1 - w * w) + w * w * R * R); return (low ? 1.0f : w * w) / jmax (0.02f, d); };
            const int n = (int) bands.size();
            for (int k = 0; k < n; ++k)
            {
                const float u = ((float) k + 0.5f) / (float) n, v = bands[(size_t) k] * mixf (1.0f, jmin (1.3f, resp (u)), lit), bh = jmax (1.5f, v * H * 0.62f);
                g.setGradientFill (ColourGradient (c.withAlpha (0.75f * a), 0, r.getBottom() - bh, c.withAlpha (0.08f * a), 0, r.getBottom(), false));
                g.fillRect (px ((float) k / (float) n) + 1.0f, r.getBottom() - bh, W / (float) n - 2.0f, bh);
            }
            p = line (90, [&] (float u) { return r.getBottom() - H * 0.5f - H * 0.22f * jlimit (-2.2f, 1.7f, std::log2 (jmax (0.05f, resp (u)))); });
            neon (g, p, c, 1.8f, a);
            break;
        }
        case PerformFx::stutter:
        {
            const int n = 16 >> PerformFx::stutterIdx (X), now = (int) (std::fmod (jmax (0.0, beat), 2.0) / 2.0 * n);
            for (int k = 0; k < n; ++k)
            {
                const auto b = Rectangle<float> (px ((float) k / (float) n), r.getY(), W / (float) n, H).reduced (1.5f, 0);
                const float amp = std::pow (1.0f - 0.3f * Y * lit, (float) k), h = k == now ? 1.0f : 0.42f;
                g.setColour (c.withAlpha ((k == now ? 0.20f : 0.05f) * a)); g.fillRect (b);
                Path q; const int m = jlimit (6, 40, (int) (b.getWidth() / 3));
                for (int j = 0; j <= m; ++j) { const float u = (float) j / (float) m; const Point<float> at (b.getX() + u * b.getWidth(), cy - wave (u * 0.55f) * H * 0.36f * amp); if (j == 0) q.startNewSubPath (at); else q.lineTo (at); }
                neon (g, q, c, 1.5f, a * h);
            }
            break;
        }
        case PerformFx::tapeStop:
        {
            const float stop = jlimit (0.12f, 1.0f, 0.12f + X * 0.95f), floor = 0.75f * Y;
            for (int k = 0; k < 4; ++k)
            {
                float ph = -t * mixf (1.6f, 3.0f, loud) + (float) k * 0.5f; Path q;
                for (int j = 0; j <= 120; ++j)
                {
                    const float u = (float) j / 120.0f, rate = jmax (floor, 1.0f - u / stop); ph += rate * 0.42f;
                    const Point<float> at (px (u), cy + std::sin (ph) * H * (0.12f + 0.24f * (0.35f + 0.65f * loud)) * jmin (1.0f, rate * 3.0f) * (1.0f - (float) k * 0.22f));
                    if (j == 0) q.startNewSubPath (at); else q.lineTo (at);
                }
                neon (g, q, c, k == 0 ? 2.0f : 1.0f, a * (1.0f - (float) k * 0.24f));
            }
            break;
        }
        case PerformFx::echo:
        {
            const float step = 0.07f + 0.06f * (float) PerformFx::echoIdx (X); const float fb = 0.35f + 0.6f * Y;
            const float run = (float) std::fmod (jmax (0.0, beat), 1.0);
            for (int k = 0; k < 14; ++k)
            {
                const float u = 0.08f + (float) k * step; if (u > 0.98f) break;
                const float v = std::pow (fb, (float) k), rad = H * 0.38f * v * (0.55f + 0.45f * (k == 0 ? jmax (hit, 0.3f) : past[(size_t) jmax (0, 95 - k * 6)])), side = (k & 1) ? 1.0f : -1.0f;
                Path q; q.addEllipse (Rectangle<float> (rad * 0.55f, rad * 1.7f).withCentre ({ px (u), cy + side * H * 0.06f * (float) (k > 0) }));
                neon (g, q, c, 1.6f, a * jmax (0.12f, v));
            }
            const float u = 0.08f + std::fmod (run * 4.0f, 14.0f) * step;
            if (u < 1.0f && lit > 0) { g.setColour (Colours::white.withAlpha (0.5f * lit)); g.fillEllipse (Rectangle<float> (5, 5).withCentre ({ px (u), cy })); }
            break;
        }
        case PerformFx::wash:
            for (int k = 0; k < 7; ++k)
            {
                const float o = (float) k / 6.0f, sp = 0.25f + 0.10f * (float) k, amp = H * (0.05f + 0.16f * (0.3f + 0.7f * loud)) * (0.5f + 0.9f * X);
                p = line (48, [&] (float u) { return r.getY() + H * (0.28f + 0.5f * o) + std::sin (u * (4.0f + (float) k) + t * sp * 2.0f + (float) k) * amp + std::sin (u * 9.0f - t * sp) * amp * 0.35f; });
                Path q (p); q.lineTo (r.getBottomRight()); q.lineTo (r.getBottomLeft()); q.closeSubPath();
                g.setGradientFill (ColourGradient (c.withAlpha ((0.05f + 0.10f * Y) * a), 0, r.getY() + H * (0.2f + 0.5f * o), c.withAlpha (0.0f), 0, r.getBottom(), false)); g.fillPath (q);
                g.setColour (c.interpolatedWith (Colours::white, 0.25f).withAlpha ((0.55f - 0.06f * (float) k) * a)); g.strokePath (p, PathStrokeType (1.2f));
            }
            break;
        case PerformFx::riser:
        {
            const float up = mixf (0.35f, X, lit);
            for (int k = 0; k < 15; ++k)
            {
                const float o = (float) k / 14.0f, bend = 1.4f + up * 5.0f;
                p = line (30, [&] (float u) { return r.getBottom() - H * (0.04f + 0.10f * o) - std::pow (u, bend) * H * (0.25f + 0.62f * o); });
                const float run = std::fmod (o + t * (0.15f + 0.8f * up), 1.0f);
                neon (g, p, c, k % 5 == 4 ? 1.6f : 0.9f, a * (0.18f + 0.6f * run * (0.4f + 0.6f * Y)));
            }
            for (int k = 0; k < 26; ++k)       /* sparks: the noise */
            {
                const float u = std::fmod (hash (k) + t * (0.10f + 0.5f * hash (k + 90)) * (0.4f + up), 1.0f), v = std::pow (u, 1.5f + up * 3.0f) * (0.4f + 0.5f * hash (k + 40));
                g.setColour (c.interpolatedWith (Colours::white, 0.5f).withAlpha (a * u * 0.8f)); g.fillEllipse (Rectangle<float> (2.4f, 2.4f).withCentre ({ px (u), r.getBottom() - 6 - v * H * 0.9f }));
            }
            break;
        }
        case PerformFx::erode:
        {
            const int n = 16, m = 6, now = (int) std::fmod (jmax (0.0, beat) * 4.0, 16.0), bar = (int) (beat / 4.0);
            const float bw = W / (float) n, bh = H * 0.8f / (float) m;
            for (int k = 0; k < n; ++k)
                for (int j = 0; j < m; ++j)
                {
                    const float h = hash (k * 31 + j * 7 + bar * 3), acid = mixf (0.12f, X, lit), gone = jlimit (0.0f, 1.0f, (acid * 1.25f - h) * 4.0f) * mixf (0.6f, Y, lit);
                    const float full = bands[(size_t) (k * 27 / 15)] * (float) m > (float) j ? 1.0f : 0.28f;
                    const auto b = Rectangle<float> (px ((float) k / (float) n), r.getBottom() - (float) (j + 1) * bh, bw, bh).reduced (1.5f + gone * bw * 0.28f, 1.5f + gone * bh * 0.28f).translated (0, gone * bh * (0.6f + h));
                    g.setColour (c.interpolatedWith (Colours::white, k == now ? 0.45f : 0.0f).withAlpha (a * (1.0f - 0.92f * gone) * full * (k == now ? 1.0f : 0.62f))); g.fillRect (b);
                }
            break;
        }
        case PerformFx::morph:
        {
            const float w = X * 3.999f; const int A = jmin (3, (int) w), B = jmin (3, A + 1); const float fr = w - (float) A;
            const float R = H * 0.30f * (0.85f + 0.35f * jmax (loud * 0.6f, hit));
            auto world = [&] (int k, float th) {
                switch (k) { case 0: return 1.0f / jmax (std::abs (std::cos (th)), std::abs (std::sin (th))) * 0.82f;                                       /* TOY: a brick */
                             case 1: { const float s6 = MathConstants<float>::twoPi / 6, q = std::fmod (th + 20 * s6, s6) - s6 / 2; return 0.95f / std::cos (q); }   /* GLASS: a cut stone */
                             case 2: return 1.0f + 0.16f * std::sin (th * 3 + t * 4) + 0.10f * std::sin (th * 5 - t * 6);                                    /* RUBBER */
                             default: return 1.0f + 0.42f * ((int) std::floor (th / MathConstants<float>::twoPi * 36.0f) & 1 ? 1.0f : -0.35f) * (0.7f + 0.6f * hash ((int) (th * 5.73f) + (int) (t * 9))); } };   /* BRUTAL */
            for (int ring = 0; ring < 3; ++ring)
            {
                Path q; const float sc = R * (1.0f - 0.28f * (float) ring), rot = t * 0.25f * (ring & 1 ? -1.0f : 1.0f);
                for (int k = 0; k < 144; ++k)
                {
                    const float th = (float) k / 144.0f * MathConstants<float>::twoPi, rr = sc * (mixf (world (A, th), world (B, th), fr) + wave ((float) (k % 72) / 72.0f) * 0.10f * (0.3f + Y));
                    const Point<float> at (r.getCentreX() + std::cos (th + rot) * rr, cy + std::sin (th + rot) * rr); if (k == 0) q.startNewSubPath (at); else q.lineTo (at);
                }
                q.closeSubPath();
                if (ring == 0) { g.setGradientFill (ColourGradient (c.withAlpha (0.22f * a * (0.4f + 0.6f * Y)), r.getCentreX(), cy, c.withAlpha (0.02f), r.getCentreX() + R * 1.3f, cy, true)); g.fillPath (q); }
                neon (g, q, c, ring == 0 ? 1.8f : 1.0f, a * (1.0f - 0.3f * (float) ring));
            }
            break;
        }
        case PerformFx::entangle:
        {
            const int n = 11; std::array<int, 11> to {}; for (int k = 0; k < n; ++k) to[(size_t) k] = k;
            const int seed = (int) (beat * 2.0); const float ch = mixf (0.2f, X, lit), into = (float) std::fmod (jmax (0.0, beat) * 2.0, 1.0);
            auto shuffled = [&] (int sd) { auto o = to; for (int k = 0; k < (int) (ch * 14.0f); ++k) std::swap (o[(size_t) (hash (sd * 17 + k) * 10.99f)], o[(size_t) (hash (sd * 23 + k + 5) * 10.99f)]); return o; };
            const auto was = shuffled (seed - 1), is = shuffled (seed); const float e = jmin (1.0f, into * 3.0f);
            for (int k = 0; k < n; ++k)
            {
                const float y0 = r.getY() + H * (0.08f + 0.84f * (float) k / (float) (n - 1)), y1 = r.getY() + H * (0.08f + 0.84f * mixf ((float) was[(size_t) k], (float) is[(size_t) k], e * e * (3 - 2 * e)) / (float) (n - 1));
                Path q; q.startNewSubPath (r.getX(), y0); q.lineTo (px (0.16f), y0); q.cubicTo (px (0.5f), y0, px (0.5f), y1, px (0.84f), y1); q.lineTo (r.getRight(), y1);
                const float v = bands[(size_t) (k * 27 / 10)];
                neon (g, q, c.withRotatedHue ((float) k * 0.018f), 1.0f + v * 1.6f, a * (0.25f + 0.75f * v) * (0.5f + 0.5f * Y));
            }
            break;
        }
        case PerformFx::ripple:
        {
            const Point<float> at (px (X), r.getBottom() - Y * H);
            for (int k = 0; k < 9; ++k)
            {
                const float u = std::fmod ((float) k / 9.0f + t * 0.35f, 1.0f), v = past[(size_t) jlimit (0, 95, 95 - (int) (u * 80.0f))], rad = 6 + u * W * 0.75f;
                Path q; q.addEllipse (Rectangle<float> (rad * 2, rad * 2 * 0.72f).withCentre (at));
                neon (g, q, c, 1.0f + 2.2f * v, a * (1.0f - u) * (0.25f + 0.75f * v));
            }
            break;
        }
        case PerformFx::gate:
        {
            const int gi = PerformFx::gateIdx (X), n = gi == 0 ? 8 : gi == 1 ? 16 : 32; const uint32 pat = 0xB6D6;
            const int now = (int) (std::fmod (jmax (0.0, beat), 4.0) / 4.0 * n);
            for (int k = 0; k < n; ++k)
            {
                const bool open = (pat >> (15 - (k & 15)) & 1) != 0; const float v = 0.25f + 0.75f * past[(size_t) (95 - ((now - k + n) % n) * 2)], h = H * 0.86f * (open ? v : jmax (0.06f, v * (1.0f - mixf (0.8f, Y, lit))));
                const auto b = Rectangle<float> (W / (float) n - (n > 16 ? 2.0f : 4.0f), h).withCentre ({ px (((float) k + 0.5f) / (float) n), cy });
                if (open && k == now) { g.setColour (c.withAlpha (0.20f * a)); g.fillRoundedRectangle (b.expanded (4), 5); }
                g.setColour (c.interpolatedWith (Colours::white, k == now ? 0.5f : 0.0f).withAlpha (a * (open ? (k == now ? 1.0f : 0.55f) : 0.22f))); g.fillRoundedRectangle (b, 2);
            }
            break;
        }
        default:   /* CRUSH: the wave as the box sees it */
        {
            const int n = jmax (7, roundToInt (mixf (64.0f, 9.0f, X))); const float q = std::pow (2.0f, mixf (5.0f, 1.0f, Y)); Path b;
            for (int k = 0; k < n; ++k)
            {
                const float v = std::round (wave (((float) k + 0.5f) / (float) n) * q) / q, y = cy - v * H * 0.40f, x0 = px ((float) k / (float) n), x1 = px ((float) (k + 1) / (float) n);
                g.setColour (c.withAlpha (0.13f * a)); g.fillRect (Rectangle<float>::leftTopRightBottom (x0 + 0.5f, jmin (y, cy), x1 - 0.5f, jmax (y, cy)));
                if (k == 0) b.startNewSubPath (x0, y); else b.lineTo (x0, y); b.lineTo (x1, y);
            }
            p = line (80, [&] (float u) { return cy - wave (u) * H * 0.40f; });
            g.setColour (c.withAlpha (0.22f * a)); g.strokePath (p, PathStrokeType (1.0f));
            neon (g, b, c, 1.8f, a);
            break;
        }
    }
}

void LiveStage::drawField (Graphics& g, int i, Rectangle<float> r)
{
    auto& x = f[(size_t) i];
    const Colour c = colourOf (i);
    const auto shape0 = chamfer (r, 9);
    const float lit = x.lit, a = jmin (1.0f, 0.42f + 0.12f * loud + (over == i ? 0.14f : 0.0f) + 0.62f * lit);
    const auto in = r.reduced (6);
    const Point<float> hand (in.getX() + x.x * in.getWidth(), in.getBottom() - x.y * in.getHeight());
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape0);
        g.setGradientFill (ColourGradient (dark (0xff0c1016), 0, r.getY(), dark (0xff050608).interpolatedWith (c, 0.05f + 0.10f * lit), 0, r.getBottom(), false)); g.fillRect (r);
        if (lit > 0) { g.setGradientFill (ColourGradient (c.withAlpha (0.30f * lit), hand.x, hand.y, c.withAlpha (0.0f), hand.x + r.getWidth() * 0.55f, hand.y, true)); g.fillRect (r); }
        g.setColour (Colours::white.withAlpha (0.030f + 0.02f * lit));
        for (int k = 1; k < 8; ++k) g.fillRect (r.getX() + r.getWidth() * (float) k / 8.0f, r.getY(), 1.0f, r.getHeight());
        for (int k = 1; k < 4; ++k) g.fillRect (r.getX(), r.getY() + r.getHeight() * (float) k / 4.0f, r.getWidth(), 1.0f);
        const bool small = r.getHeight() < 80;
        picture (g, i, r.withTrimmedTop (small ? 16.0f : 26.0f).withTrimmedBottom (small ? 4.0f : 22.0f).reduced (8, 0), a, c);
        /* the hand: its way, its cross, itself */
        if (x.trail.size() > 1)
            for (size_t k = 1; k < x.trail.size(); ++k)
            {
                auto at = [&] (Point<float> q) { return Point<float> (in.getX() + q.x * in.getWidth(), in.getBottom() - q.y * in.getHeight()); };
                const float u = (float) k / (float) x.trail.size();
                g.setColour (c.interpolatedWith (Colours::white, 0.4f).withAlpha (0.55f * u * u)); g.drawLine ({ at (x.trail[k - 1]), at (x.trail[k]) }, 1.0f + 3.0f * u);
            }
        if (lit > 0.02f)
        {
            g.setColour (Colours::white.withAlpha (0.16f * lit)); g.fillRect (hand.x - 0.5f, r.getY(), 1.0f, r.getHeight()); g.fillRect (r.getX(), hand.y - 0.5f, r.getWidth(), 1.0f);
            const float rad = 9.0f + 7.0f * hit;
            g.setGradientFill (ColourGradient (c.withAlpha (0.75f * lit), hand.x, hand.y, c.withAlpha (0.0f), hand.x + rad * 2.6f, hand.y, true)); g.fillEllipse (Rectangle<float> (rad * 5.2f, rad * 5.2f).withCentre (hand));
            g.setColour (Colours::white.withAlpha (lit)); g.fillEllipse (Rectangle<float> (8, 8).withCentre (hand));
            g.drawEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (hand), 1.4f);
        }
        else { g.setColour (c.withAlpha (over == i ? 0.8f : 0.42f)); g.drawEllipse (Rectangle<float> (9, 9).withCentre (hand), 1.3f); }
        /* its name, what the hand does, how it runs */
        const auto top = r.withHeight (small ? 18.0f : 26.0f).reduced (10, 0), low = r.withTrimmedTop (r.getHeight() - 20.0f).reduced (10, 0);
        print (g, nameOf (i), top, Justification::centredLeft, small ? 11.0f : 12.5f, lit > 0.3f ? Colours::white : TEXT.withAlpha (0.86f));
        String how2;
        if (learning == i) how2 = (Time::getMillisecondCounter() / 300) % 2 == 0 ? "PRESS A PAD ..." : "";
        else if (x.on && x.len > 0) how2 = x.len < 1 ? String ("LOOP 1/2") : x.len < 4 ? "LOOP " + String (roundToInt (x.len)) + (x.len < 1.5 ? " BEAT" : " BEATS") : "LOOP " + String (roundToInt (x.len / 4)) + (x.len < 5 ? " BAR" : " BARS");
        else if (x.on && ! x.hand) how2 = x.until > 0 ? String() : String ("HOLD");
        else if (padText) how2 = padText (i);
        if (x.on && ! x.hand && x.until > 0)         /* the bars it still has */
        {
            const double left = jmax (0.0, x.until - beatNow());
            how2 = (how2.isNotEmpty() ? how2.upToFirstOccurrenceOf (" ", false, false) + "  " : String()) + String ((int) (left / 4)) + "." + String ((int) std::fmod (left, 4.0) + 1);
        }
        print (g, how2, top, Justification::centredRight, 10.0f, x.on || learning == i ? c.interpolatedWith (Colours::white, 0.3f) : DIM);
        if (! small && (lit > 0.05f || over == i)) print (g, PerformFx::reading (i, x.x, x.y), low, Justification::centredLeft, 11.0f, lit > 0.3f ? c.interpolatedWith (Colours::white, 0.55f) : DIM);
        if (x.on && x.len > 0)       /* how far round the loop */
        {
            double at = std::fmod (beatNow() - x.from, x.len); if (at < 0) at += x.len;
            g.setColour (c); g.fillRect (r.getX(), r.getBottom() - 2.5f, r.getWidth() * (float) (at / x.len), 2.5f);
        }
    }
    if (lit > 0) { g.setColour (c.withAlpha (0.16f * lit)); g.strokePath (shape0, PathStrokeType (5.0f)); }
    g.setColour (c.withAlpha (mixf (over == i ? 0.55f : 0.26f, 1.0f, lit))); g.strokePath (chamfer (r.reduced (0.6f), 9), PathStrokeType (mixf (1.0f, 1.6f, lit)));
}

void LiveStage::paint (Graphics& g)
{
    const auto d = g.getClipBounds().toFloat();
    if (grid) { drawSide (g); return; }
    for (int i = 0; i < numFx; ++i) if (field (i).expanded (4).intersects (d)) drawField (g, i, field (i));
}

void LiveStage::drawSide (Graphics& g)
{
    const auto r = side(); const int i = rows.row(); auto* b = rows.chosen(); auto& x = f[(size_t) i]; const Colour c = colourOf (i);
    if (b != nullptr && x.lit < 0.02f) { x.x = b->x0; x.y = b->y0; }
    drawField (g, i, r);
    if (b == nullptr) { print (g, "choose a block: its hand is here", r.withTrimmedTop (r.getHeight() - 42.0f).withHeight (18).reduced (10, 0), Justification::centredLeft, 10.5f, DIM); return; }
    const auto in = r.reduced (6); auto pt = [&] (float u, float v) { return Point<float> (in.getX() + u * in.getWidth(), in.getBottom() - v * in.getHeight()); };
    const auto A = pt (b->x0, b->y0), B = pt (b->x1, b->y1); const bool one = A.getDistanceFrom (B) < 2.0f;
    if (! one) { const float d[] = { 5, 4 }; g.setColour (Colours::white.withAlpha (0.75f)); g.drawDashedLine ({ A, B }, d, 2, 1.6f); }
    auto dot = [&] (Point<float> p, const char* t, bool full) {
        p = { jlimit (r.getX() + 11, r.getRight() - 11, p.x), jlimit (r.getY() + 11, r.getBottom() - 11, p.y) };
        const auto e = Rectangle<float> (18, 18).withCentre (p);
        g.setColour (full ? c : dark (0xff07090c)); g.fillEllipse (e); g.setColour (full ? Colours::white : c); g.drawEllipse (e, 1.5f);
        print (g, t, e, Justification::centred, 10.5f, full ? Colours::black : Colours::white);
    };
    if (! one) dot (B, "B", false);
    dot (A, "A", true);
    print (g, one ? "drag: the hand  |  SHIFT + drag: where it goes (B)" : "from A to B over the block", r.withTrimmedTop (r.getHeight() - 36.0f).withHeight (16).reduced (10, 0), Justification::centredLeft, 9.5f, TEXT.withAlpha (0.6f));
}

/* ------------------------------------------------------------------------------- self-test --- */
String LiveStage::selfTest()
{
    auto* pf = s.perform();
    if (pf == nullptr) return "no PERFORM on the master";
    const int was = how;
    auto wait = [] (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    auto ev = [this] (Point<float> at, Point<float> down) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys::leftButtonModifier, MouseInputSource::defaultPressure, 0, 0, 0, 0, this, this, Time(), down, Time(), 1, at != down); };
    String bad;
    for (int i = 0; i < numFx && bad.isEmpty(); ++i)
    {
        const auto r = field (i); const auto a = r.getRelativePoint (0.2f, 0.3f), b = r.getRelativePoint (0.8f, 0.7f);
        how = playing;
        mouseDown (ev (a, a)); mouseDrag (ev (b, a));
        if (! pf->uiHeld[i] || std::abs (pf->uiX[i] - 0.8f) > 0.05f || std::abs (pf->uiY[i] - 0.3f) > 0.06f || (i == 0 && sound && (wait (120), ! pf->fx.play[i]))) bad = "the hand does not reach the sound";
        mouseUp (ev (b, a)); if (pf->uiHeld[i]) bad = "PLAY: it does not let go";
        how = holding;
        mouseDown (ev (a, a)); mouseUp (ev (a, a)); if (! pf->uiHeld[i]) bad = "HOLD: it does not stay";
        mouseDown (ev (a, a)); mouseUp (ev (a, a)); if (pf->uiHeld[i]) bad = "HOLD: a click does not take it away";
        how = looping;
        mouseDown (ev (a, a)); wait (60); mouseDrag (ev (b, a)); wait (60); mouseUp (ev (b, a));
        if (! pf->uiHeld[i] || f[(size_t) i].len <= 0) bad = "LOOP: it does not go on";
        if (i == 0) { float lo = 1, hi = 0; for (int k = 0; k < 30; ++k) { wait (20); lo = jmin (lo, pf->uiX[i].load()); hi = jmax (hi, pf->uiX[i].load()); } if (hi - lo < 0.2f) bad = "LOOP: the movement does not come again"; }
        if (bad.isNotEmpty()) bad = String (nameOf (i)) + ": " + bad;
    }
    if (bad.isEmpty()) { allOff(); for (int i = 0; i < numFx; ++i) if (pf->uiHeld[i]) bad = "ALL OFF leaves one on"; }
    /* an end after a bar: it is there, and then gone by itself */
    if (const int wasBars = forBars; bad.isEmpty())
    {
        const auto a = field (3).getCentre(); how = holding; forBars = 1; s.edit->getTransport().play (false); wait (200);
        if (sound)
        {
            mouseDown (ev (a, a)); mouseUp (ev (a, a)); wait (500); if (! pf->uiHeld[3]) bad = "1 BAR: it is gone at once";
            wait (2400); if (pf->uiHeld[3] || f[3].on) bad = "1 BAR: it does not end";
        }
        s.edit->getTransport().stop (false, false); forBars = wasBars;
    }
    allOff(); how = was;
    if (bad.isEmpty()) { showGrid (true); bad = rows.selfTest(); showGrid (false); }
    return bad;
}

/* a picture of it being played */
void LiveStage::demo()
{
    posing = true; setMode (looping);
    const float at[numFx][2] = { { 0.33f, 0.75f }, { 0.4f, 0.5f }, { 0.6f, 0.2f }, { 0.55f, 0.7f }, { 0.7f, 0.6f }, { 0.7f, 0.7f }, { 0.55f, 0.8f }, { 0.4f, 0.8f }, { 0.7f, 0.8f }, { 0.35f, 0.6f }, { 0.5f, 0.85f }, { 0.75f, 0.6f } };
    for (int i = 0; i < numFx; ++i)
    {
        auto& x = f[(size_t) i]; x.x = at[i][0]; x.y = at[i][1];
        if (i != PerformFx::filter && i != PerformFx::echo && i != PerformFx::morph && i != PerformFx::gate) continue;
        x.on = true;
        if (i != PerformFx::gate) { x.len = i == PerformFx::echo ? 2 : 4; x.from = beatNow(); for (int k = 0; k < 64; ++k) { const float u = (float) k / 64.0f * MathConstants<float>::twoPi; x.move.push_back ({ x.len * k / 64.0, at[i][0] + 0.2f * std::sin (u), at[i][1] - 0.22f + 0.22f * std::cos (u * 2) }); } }
        push (i);
    }
}

void LiveStage::demoGrid() { allOff(); posing = true; showGrid (true); rows.demo(); }
