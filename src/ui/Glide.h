/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* What makes the song glide past the playhead, in TRACK and in BEAT:
     SongClock  the place in the song for the very frame being drawn. The engine only knows its place in audio blocks
                (steps of 5 - 40 ms); here it runs on with the screen and is pulled gently to the engine's
     Follow     where the view has to be so that the playhead stands still in the middle. A hand that scrolls wins; after
                it the view swings back softly
     Reel       the song's picture in strips. A strip is drawn once and then only moved, by whole pixels: text stays
                sharp while it runs, and a frame costs next to nothing */
#pragma once
#include "Light.h"
#include "../Session.h"

struct SongClock
{
    double beat = 0;
    bool playing = false, jumped = false;       /* jumped: a loop came round, or somebody put the playhead elsewhere */

    void tick (Session& s, double dt)
    {
        auto& tr = s.edit->getTransport();
        auto* pc = tr.getCurrentPlaybackContext();
        const bool was = playing;
        playing = tr.isPlaying() && pc != nullptr;
        double raw = playing ? pc->getPosition().inSeconds() : tr.getPosition().inSeconds();
        if (! std::isfinite (raw)) raw = tr.getPosition().inSeconds();
        step (raw, playing && was ? dt : -1.0);
        beat = s.edit->tempoSequence.toBeats (te::TimePosition::fromSeconds (at)).inBeats();
    }
    /* dt < 0: no running on, just take it */
    void step (double raw, double dt)
    {
        jumped = false;
        if (dt < 0) { at = raw; jumped = true; return; }
        at += dt;
        const double off = raw - at;
        if (std::abs (off) > 0.12) { at = raw; jumped = true; }
        else at += off * (1.0 - std::exp (-dt * 3.0));
    }
    double at = 0;
};

struct Follow
{
    bool locked = false;                        /* the playhead stands in the middle, to the pixel */
    void rest() { locked = false; fresh = true; known = false; until = 0; }

    /* the view's new left edge, in beats */
    double tick (double now, double dt, double scroll, float px, double view, double beat, bool jumped, bool handOn, bool looping, double loopA, double loopB)
    {
        locked = false;
        const double width = view / px;
        if (handOn) until = now + 0.5;
        else if (known && px == lastPx && std::abs (scroll - last) * px > 1.5) until = now + 1.5;   /* scrolled by hand: look around, it waits */
        const bool other = fresh || jumped || px != lastPx;
        lastPx = px; last = scroll; known = true;
        if (now < until) { fresh = true; return scroll; }
        double target = jmax (0.0, beat - width * 0.5);
        bool still = target <= 0;
        /* a loop that is in sight as a whole: nothing has to move, the playhead runs round in it */
        if (looping && beat >= loopA - 0.01 && beat <= loopB + 0.01 && (loopB - loopA) <= width * 0.96)
        {
            still = true;
            target = loopA >= scroll - 1.0 / px && loopB <= scroll + width + 1.0 / px ? scroll : jmax (0.0, (loopA + loopB - width) * 0.5);
        }
        if (other || still != wasStill)
        {
            lag = jlimit (-0.7 * width, 0.7 * width, scroll - target);
            if (fresh || jumped) speed = 0;
        }
        wasStill = still; fresh = false;
        if (std::abs (lag) * px > 1.0 || std::abs (speed) * px > 4.0)
        {
            /* a spring that never swings over */
            const double k = 13.0, e = std::exp (-k * dt), c = speed + k * lag;
            const double l = (lag + c * dt) * e;
            speed = (speed - c * k * dt) * e;
            lag = l;
        }
        else { lag = 0; speed = 0; locked = ! still; }
        last = jmax (0.0, target + lag);
        return last;
    }
private:
    bool fresh = true, known = false, wasStill = false;
    double last = 0, lag = 0, speed = 0, until = 0;
    float lastPx = 0;
};

/* the clock and the view, put through a song without a screen (Glide test in the app's self-tests); empty: all good */
String glideMathTest();

struct Reel
{
    int drawn = 0;                              /* tests: strips drawn so far */
    void stale() { for (auto& t : strips) t.good = false; }
    void clear() { strips.clear(); }
    /* one of them anew, each time another: never all in one frame */
    void freshen() { if (! strips.empty()) strips[(size_t) (turn++ % strips.size())].good = false; }

    /* the edge of the view on a whole pixel of the screen */
    static double onPixel (double scroll, float px, float scale) { const double k = (double) px * scale; return k > 0 ? std::round (scroll * k) / k : scroll; }

    /* area: where the song shows. strip (g, scroll, width): draws the song from scroll on, its left edge at area's.
       shape: anything else that makes the picture another one (the rows' place ...) */
    void draw (Graphics& g, Rectangle<int> area, double scroll, float px, float scale, int64 shape, bool ahead, bool software,
               const std::function<void (Graphics&, double scroll, int width)>& strip)
    {
        if (area.isEmpty() || px <= 0) return;
        if (px != myPx && scale == myScale && area.getHeight() == myH && software == mySoftware) { stale(); myPx = px; }      /* zoomed: the pictures are drawn anew, their memory stays */
        if (scale != myScale || area.getHeight() != myH || software != mySoftware) { clear(); myPx = px; myScale = scale; myH = area.getHeight(); mySoftware = software; w = widthFor (scale); }
        if (shape != myShape) { stale(); myShape = shape; }
        const double left = scroll * px;
        const int64 a = (int64) std::floor (left / w), b = (int64) std::floor ((left + area.getWidth() - 0.01) / w);
        /* strips long gone give their picture to the new ones */
        auto far = [&] (const Strip& t) { return t.k < a - 1 || t.k > b + 1; };
        auto get = [&] (int64 k) -> Strip& {
            for (auto& t : strips) if (t.k == k) return t;
            for (auto& t : strips) if (far (t)) { t.k = k; t.good = false; return t; }
            strips.push_back ({ k, {}, false });
            return strips.back(); };
        auto render = [&] (Strip& t) {
            const int iw = roundToInt ((float) w * scale), ih = jmax (1, roundToInt ((float) myH * scale));
            if (! t.im.isValid()) t.im = software ? Image (Image::RGB, iw, ih, false, SoftwareImageType()) : Image (Image::RGB, iw, ih, false);
            Graphics ig (t.im);
            ig.addTransform (AffineTransform::scale (scale));
            strip (ig, (double) t.k * w / px, w);
            t.good = true; ++drawn; };
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (area);
        g.setOpacity (1.0f);
        bool busy = false;
        for (int64 k = a; k <= b; ++k)
        {
            auto& t = get (k);
            if (! t.good) { render (t); busy = true; }
            const double x = std::round (((double) k * w - left) * scale) / scale;
            g.drawImageTransformed (t.im, AffineTransform::scale (1.0f / scale).translated ((float) (area.getX() + x), (float) area.getY()));
        }
        if (ahead && ! busy) if (auto& t = get (b + 1); ! t.good) render (t);   /* the next one, before it is needed */
    }
private:
    struct Strip { int64 k; Image im; bool good; };
    std::vector<Strip> strips; size_t turn = 0;
    float myPx = 0, myScale = 0; int myH = 0, w = 256; int64 myShape = 0; bool mySoftware = false;

    /* so wide that a strip is a whole number of pixels on the screen too (125 %, 150 % ...) */
    static int widthFor (float scale)
    {
        for (int i = 256; i < 356; ++i) if (std::abs ((float) i * scale - std::round ((float) i * scale)) < 0.002f) return i;
        return 256;
    }
};

/* the screen's own beat: frame (seconds since the last one), as often as this computer draws them easily */
struct ScreenBeat
{
    std::function<void (double)> frame;
    ScreenBeat (Component& c) : vb (&c, [this] (double t) { tick (t); }) {}
    double average() const { return cost; }
    void painted (double ms) { cost += (ms - cost) * 0.1; }
    /* a window without a screen (tests): the timer lends a hand */
    void backup() { const double t = now(); if (t - lastCall > 0.1) { lastTime = 0; run (t); lastTime = 0; } }
    static double now() { return Time::getMillisecondCounterHiRes() * 0.001; }
private:
    double cost = 0, lastTime = 0, lastCall = 0, lastRun = 0, period = 1.0 / 60.0; int count = 0;
    void tick (double t)
    {
        if (lastTime > 0 && t > lastTime && t - lastTime < 0.05) period += (t - lastTime - period) * 0.05;
        lastTime = t; lastCall = now();
        /* a screen with 144 pictures a second: every one, every second one ... never an uneven number */
        const int every = jlimit (light::now() ? 2 : 1, 8, (int) std::ceil (cost * 0.001 * 1.6 / jmax (0.002, period)));
        if (++count < every) return;
        count = 0;
        run (t);
    }
    void run (double t)
    {
        const double dt = lastRun > 0 && t > lastRun ? jmin (0.25, t - lastRun) : 0.0;
        lastRun = t;
        if (frame) frame (dt);
    }
    VBlankAttachment vb;
};
