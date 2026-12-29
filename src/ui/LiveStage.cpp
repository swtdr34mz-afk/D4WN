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

/* two lamps for the whole page: the cold haze of the city, and sodium for what is held or plays (StageLight.h) */
Colour LiveStage::cold() { return lamp (Colour (0xff3aa6bc)); }
Colour LiveStage::hot()  { return lamp (Colour (0xffff8a1f)); }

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
        const double bar = s.timeSig().beats();
        for (double l0 : loopLens) if (const double l = l0 < 4 ? l0 : l0 / 4 * bar; std::abs (std::log2 (took / l)) < std::abs (std::log2 (took / x.len))) x.len = l;
        const double fit = x.len / took;
        for (auto& m : x.move) m.beat *= fit;
    }
    if (x.on && forBars > 0)      /* its end lies on a beat */
    {
        const double unit = 4.0 / s.timeSig().den;
        x.until = std::round ((x.from + forBars * s.timeSig().beats()) / unit) * unit;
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
    startTimerHz (run || grabbed >= 0 ? 60 : alive ? 35 : 10);
    if (! alive && Time::getMillisecondCounter() - idleAt > 600) return;       /* silence: nothing is drawn */
    /* what is held moves with the screen, the others follow in turns: twelve pictures at once would be waste */
    since += dt; if (since < 0.030) { if (grid) rows.tick(); return; }
    const float step = (float) since; since = 0; ++turn;
    if (grid) { rows.tick(); render (rows.row(), side(), step); repaint (side().expanded (5).getSmallestIntegerContainer()); return; }
    for (int i = 0; i < numFx; ++i)
    {
        waited[(size_t) i] += step; const bool lively = f[(size_t) i].lit > 0 || over == i || learning == i;
        if (! lively && (light::now() || (turn + i) % 3 != 0)) continue;
        render (i, field (i), waited[(size_t) i]); waited[(size_t) i] = 0; repaint (field (i).expanded (5).getSmallestIntegerContainer());
    }
}

/* ------------------------------------------------------------------------------ the pictures --- */
/* one scene, as light, and then as a picture. Never more points than the eye needs */
void LiveStage::render (int i, Rectangle<float> r, float dt)
{
    const float k = jmin (1.0f, std::sqrt ((grid ? 30000.0f : 14000.0f) / jmax (1.0f, r.getWidth() * r.getHeight())));
    const int w = roundToInt (r.getWidth() * k), h = roundToInt (r.getHeight() * k); if (w < 16 || h < 16) return;
    auto& sc = scene[(size_t) i]; const auto& x = f[(size_t) i];
    sc.fx = i; sc.size (w, h);
    stagelight::Scene::What q; q.x = x.x; q.y = x.y; q.lit = x.lit;
    if (i == PerformFx::filter) { q.cut = PerformFx::xyFilter (x.x, q.low); q.res = 1.0f / (0.7f + 7.0f * x.y * x.y); }
    else if (i == PerformFx::stutter) q.parts = 16 >> PerformFx::stutterIdx (x.x);
    else if (i == PerformFx::echo) q.idx = PerformFx::echoIdx (x.x);
    else if (i == PerformFx::gate) { const int gi = PerformFx::gateIdx (x.x); q.parts = gi == 0 ? 8 : gi == 1 ? 16 : 32; }
    const stagelight::Sound snd { shape.data(), bands.data(), past.data(), loud, hit, jmax (0.0, beatNow()), (float) std::fmod (clock, 3000.0), jlimit (0.004f, 0.12f, dt) };
    sc.draw (snd, q, light::now());
    auto& im = pic[(size_t) i];
    if (im.getWidth() != w || im.getHeight() != h) im = Image (Image::RGB, w, h, false, SoftwareImageType());
    Image::BitmapData d (im, Image::BitmapData::writeOnly);
    const Colour c = cold(), o = hot();
    sc.show ([&d] (int px, int py, float R, float G, float B) {
        const PixelARGB v (255, (uint8) (R * 255.0f), (uint8) (G * 255.0f), (uint8) (B * 255.0f)); auto* to = d.getPixelPointer (px, py);
        if (d.pixelFormat == Image::RGB) reinterpret_cast<PixelRGB*> (to)->set (v); else reinterpret_cast<PixelARGB*> (to)->set (v);
    }, { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }, { o.getFloatRed(), o.getFloatGreen(), o.getFloatBlue() }, over == i ? 1.25f : 1.0f);
}

void LiveStage::drawField (Graphics& g, int i, Rectangle<float> r)
{
    auto& x = f[(size_t) i];
    const Colour c = hot(), pale = c.interpolatedWith (Colours::white, 0.55f), ice = cold().interpolatedWith (Colours::white, 0.45f);
    const float lit = x.lit; const auto in = r.reduced (6);
    const Point<float> hand (in.getX() + x.x * in.getWidth(), in.getBottom() - x.y * in.getHeight());
    const bool small = r.getHeight() < 80;
    if (pic[(size_t) i].isNull()) render (i, r, 0.03f);
    if (lit > 0) { g.setColour (c.withAlpha (0.05f * lit)); g.fillRect (r.expanded (4)); g.setColour (c.withAlpha (0.09f * lit)); g.fillRect (r.expanded (2)); }
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f); g.drawImage (pic[(size_t) i], r);
        /* the glass: dark towards the edges, so the writing stands on night */
        const float th = small ? 26.0f : 38.0f;
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.85f), 0, r.getY(), Colours::transparentBlack, 0, r.getY() + th, false)); g.fillRect (r.withHeight (th));
        g.setGradientFill (ColourGradient (Colours::transparentBlack, 0, r.getBottom() - 30, Colours::black.withAlpha (0.55f), 0, r.getBottom(), false)); g.fillRect (r.withTop (r.getBottom() - 30));
        /* its way */
        for (size_t k = 1; k < x.trail.size(); ++k)
        {
            auto at = [&] (Point<float> q) { return Point<float> (in.getX() + q.x * in.getWidth(), in.getBottom() - q.y * in.getHeight()); };
            const float u = (float) k / (float) x.trail.size(); g.setColour (pale.withAlpha (0.60f * u * u)); g.drawLine ({ at (x.trail[k - 1]), at (x.trail[k]) }, 0.8f + 0.9f * u);
        }
        /* the hand: a sight, like the machine that looks into photographs */
        auto sight = [&] (float s2, float len, Colour q, float w) {
            g.setColour (q);
            for (int sx = -1; sx <= 1; sx += 2) for (int sy = -1; sy <= 1; sy += 2)
            {
                const float X = hand.x + (float) sx * s2, Y = hand.y + (float) sy * s2;
                g.fillRect (sx < 0 ? X : X - len, Y - w * 0.5f, len, w); g.fillRect (X - w * 0.5f, sy < 0 ? Y : Y - len, w, len);
            }
        };
        if (lit > 0.02f)
        {
            g.setColour (pale.withAlpha (0.22f * lit)); g.fillRect (hand.x - 0.5f, r.getY(), 1.0f, r.getHeight()); g.fillRect (r.getX(), hand.y - 0.5f, r.getWidth(), 1.0f);
            const float rad = 15.0f + 11.0f * hit;
            g.setGradientFill (ColourGradient (pale.withAlpha (0.75f * lit), hand.x, hand.y, c.withAlpha (0.0f), hand.x + rad, hand.y, true)); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (hand));
            g.setColour (Colours::white.withAlpha (lit)); g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (hand));
            sight (12.0f + 3.0f * hit, 5.0f, pale.withAlpha (0.95f * lit), 1.2f);
        }
        else sight (6.0f, 3.0f, ice.withAlpha (over == i ? 0.95f : 0.45f), 1.0f);
        /* its name, what the hand does, how it runs */
        const auto top = r.withHeight (small ? 18.0f : 26.0f).reduced (10, 0), low = r.withTrimmedTop (r.getHeight() - 22.0f).reduced (10, 0);
        { auto fo = mono (small ? 10.5f : 11.5f); fo.setExtraKerningFactor (0.16f); g.setFont (fo); g.setColour (lit > 0.3f ? pale : ice.withAlpha (over == i ? 1.0f : 0.88f)); g.drawText (nameOf (i), top, Justification::centredLeft); }
        String how2;
        if (learning == i) how2 = (Time::getMillisecondCounter() / 300) % 2 == 0 ? "PRESS A PAD ..." : "";
        else if (x.on && x.len > 0) how2 = x.len < 1 ? String ("LOOP 1/2") : x.len < 4 ? "LOOP " + String (roundToInt (x.len)) + (x.len < 1.5 ? " BEAT" : " BEATS") : "LOOP " + String (roundToInt (x.len / s.timeSig().beats())) + (x.len < s.timeSig().beats() * 1.5 ? " BAR" : " BARS");
        else if (x.on && ! x.hand) how2 = x.until > 0 ? String() : String ("HOLD");
        else if (padText) how2 = padText (i);
        if (x.on && ! x.hand && x.until > 0)         /* the bars it still has */
        {
            const double left = jmax (0.0, x.until - beatNow());
            how2 = (how2.isNotEmpty() ? how2.upToFirstOccurrenceOf (" ", false, false) + "  " : String()) + String ((int) (left / s.timeSig().beats())) + "." + String ((int) (std::fmod (left, s.timeSig().beats()) * s.timeSig().den / 4.0) + 1);
        }
        print (g, how2, top, Justification::centredRight, 10.0f, x.on || learning == i ? pale : DIM);
        if (! small && (lit > 0.05f || over == i)) print (g, PerformFx::reading (i, x.x, x.y), low, Justification::centredLeft, 11.0f, lit > 0.3f ? pale : ice.withAlpha (0.8f));
        if (x.on && x.len > 0)       /* how far round the loop */
        {
            double at = std::fmod (beatNow() - x.from, x.len); if (at < 0) at += x.len;
            const float to = r.getX() + r.getWidth() * (float) (at / x.len);
            g.setGradientFill (ColourGradient (c.withAlpha (0.25f), r.getX(), 0, pale, to, 0, false)); g.fillRect (Rectangle<float>::leftTopRightBottom (r.getX(), r.getBottom() - 2.0f, to, r.getBottom()));
        }
    }
    g.setColour (lit > 0 ? ice.withAlpha (0.14f).interpolatedWith (c.withAlpha (0.95f), lit) : ice.withAlpha (over == i ? 0.45f : 0.14f)); g.drawRect (r, 1.0f);
}

void LiveStage::paint (Graphics& g)
{
    const auto d = g.getClipBounds().toFloat();
    if (grid) { drawSide (g); return; }
    for (int i = 0; i < numFx; ++i) if (field (i).expanded (5).intersects (d)) drawField (g, i, field (i));
}

void LiveStage::drawSide (Graphics& g)
{
    const auto r = side(); const int i = rows.row(); auto* b = rows.chosen(); auto& x = f[(size_t) i]; const Colour c = hot();
    if (b != nullptr && x.lit < 0.02f) { x.x = b->x0; x.y = b->y0; }
    drawField (g, i, r);
    if (b == nullptr) { print (g, "choose a block: its hand is here", r.withTrimmedTop (r.getHeight() - 42.0f).withHeight (18).reduced (10, 0), Justification::centredLeft, 10.5f, DIM); return; }
    const auto in = r.reduced (6); auto pt = [&] (float u, float v) { return Point<float> (in.getX() + u * in.getWidth(), in.getBottom() - v * in.getHeight()); };
    const auto A = pt (b->x0, b->y0), B = pt (b->x1, b->y1); const bool one = A.getDistanceFrom (B) < 2.0f;
    if (! one) { const float d[] = { 5, 4 }; g.setColour (Colours::white.withAlpha (0.6f)); g.drawDashedLine ({ A, B }, d, 2, 1.0f); }
    auto dot = [&] (Point<float> p, const char* t, bool full) {
        p = { jlimit (r.getX() + 10, r.getRight() - 10, p.x), jlimit (r.getY() + 10, r.getBottom() - 10, p.y) };
        const auto e = Rectangle<float> (16, 16).withCentre (p);
        g.setColour (full ? c : Colours::black.withAlpha (0.8f)); g.fillRect (e); g.setColour (full ? c.interpolatedWith (Colours::white, 0.6f) : c); g.drawRect (e, 1.0f);
        print (g, t, e, Justification::centred, 10.0f, full ? Colours::black : Colours::white);
    };
    if (! one) dot (B, "B", false);
    dot (A, "A", true);
    print (g, one ? "drag: the hand  |  SHIFT + drag: where it goes (B)" : "from A to B over the block", r.withTrimmedTop (r.getHeight() - 36.0f).withHeight (16).reduced (10, 0), Justification::centredLeft, 9.5f, Colours::white.withAlpha (0.8f));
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
