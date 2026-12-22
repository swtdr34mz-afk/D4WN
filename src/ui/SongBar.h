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
