/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A scroll bar like Cubase's: the thumb is the part you see. Drag it to scroll, click beside it to go a page further,
   drag its ends to zoom (only where onZoom is set). Its look: a dark groove, a glass thumb, two grips. */
#pragma once
#include "../Common.h"
#include "Theme.h"

class SongBar : public Component, public SettableTooltipClient
{
public:
    explicit SongBar (bool isVertical) : vertical (isVertical) {}
    std::function<void (double start)> onScroll;
    std::function<void (double start, double len)> onZoom;   /* the ends dragged: the part to show now */
    std::function<void()> onFit;                             /* a double-click on the thumb */
    /* everything there is, and the part on screen (any unit) */
    void set (double newTotal, double newStart, double newLen);
    double total() const { return all; }
    Rectangle<float> thumb() const;
    static constexpr int thick = 13;
    std::optional<Colour> tint;                              /* BEAT's amber; else the theme's glow */
    void paint (Graphics&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseEnter (const MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const MouseEvent&) override { hot = 0; repaint(); }
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override { grab = 0; repaint(); }
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
private:
    enum { none, body, endA, endB, groove };
    int partAt (Point<float>) const;
    float length() const { return (float) (vertical ? getHeight() : getWidth()); }
    float along (Point<float> p) const { return vertical ? p.y : p.x; }
    bool vertical;
    double all = 1, from = 0, len = 1;
    int grab = 0, hot = 0;
    double grabFrom = 0, grabLen = 1, grabAll = 1;
};

/* the small zoom slider in the corner of an editor (Cubase): out at the left or the bottom, in at the right or the top */
class ZoomSlide : public Component, public SettableTooltipClient
{
public:
    explicit ZoomSlide (bool isVertical) : vertical (isVertical) {}
    std::function<void (double)> onMove;                     /* 0 all the way out ... 1 all the way in */
    void set (double v) { v = jlimit (0.0, 1.0, v); if (std::abs (v - at) > 1.0e-4) { at = v; repaint(); } }
    double value() const { return at; }
    Point<float> knob() const { const float r = travel(); return vertical ? Point<float> ((float) getWidth() * 0.5f, (float) getHeight() - ends - r * (float) at) : Point<float> (ends + r * (float) at, (float) getHeight() * 0.5f); }
    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override { held = false; repaint(); }
    void mouseEnter (const MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const MouseEvent&) override { hot = false; repaint(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { move (at + (w.deltaY > 0 ? 0.04 : -0.04)); }
private:
    static constexpr float ends = 16.0f;                     /* the - and the + */
    float travel() const { return jmax (1.0f, (float) (vertical ? getHeight() : getWidth()) - 2.0f * ends); }
    void move (double v) { set (v); if (onMove != nullptr) onMove (at); }
    bool vertical, held = false, hot = false;
    double at = 0.5;
};
