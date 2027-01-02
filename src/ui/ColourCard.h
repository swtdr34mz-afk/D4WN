/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* the colours COLOUR paints with: a click takes one, and clips that are marked get it at once */
#pragma once
#include "Views.h"

struct ColourCard : Component
{
    Arrange& a; Session& s; int over = -2;
    ColourCard (Arrange& ar, Session& se) : a (ar), s (se) { setSize (6 * 38 + 20, rows * 32 + 20 + 30 + 22); setMouseCursor (MouseCursor::PointingHandCursor); }
    static constexpr int rows = (theme::clipColours + 5) / 6;
    Rectangle<float> spot (int i) const { return i < 0 ? Rectangle<float> (10.0f, (float) (rows * 32 + 12), (float) getWidth() - 20.0f, 26.0f) : Rectangle<float> (10.0f + (float) (i % 6) * 38.0f, 10.0f + (float) (i / 6) * 32.0f, 38.0f, 32.0f).reduced (3.0f); }
    int at (Point<float> p) const { for (int i = -1; i < theme::clipColours; ++i) if (spot (i).contains (p)) return i; return -2; }
    void paint (Graphics& g) override
    {
        using namespace theme;
        const auto now = a.paintColour();
        for (int i = 0; i < clipColours; ++i)
        {
            const auto r = spot (i); const auto c = theme::clipColour (i); const bool on = c == now;
            if (over == i || on) { g.setColour (c.withAlpha (0.28f)); g.fillRoundedRectangle (r.expanded (3.0f), 5.0f); }
            g.setGradientFill (ColourGradient (c.interpolatedWith (Colours::white, 0.22f), 0, r.getY(), c.withMultipliedBrightness (0.78f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 3.0f);
            if (on) { g.setColour (Colours::white); g.drawRoundedRectangle (r, 3.0f, 1.6f); }
        }
        const auto r = spot (-1); flat (g, r, now.isTransparent(), over == -1, GLOW); print (g, "THE TRACK'S OWN COLOUR", r, Justification::centred, 11.0f, flatInk (now.isTransparent(), over == -1, GLOW));
        const int n = s.selectedClips().size();
        print (g, n > 1 ? String (n) + " clips are marked: they get it at once" : n == 1 ? String ("One clip is marked: it gets it at once") : String ("Then click clips, or sweep over them"),
               Rectangle<float> (10.0f, r.getBottom() + 3.0f, (float) getWidth() - 20.0f, 18.0f), Justification::centred, 11.0f, DIM);
    }
    void mouseMove (const MouseEvent& e) override { if (const int o = at (e.position); o != over) { over = o; repaint(); } }
    void mouseExit (const MouseEvent&) override { over = -2; repaint(); }
    void mouseDown (const MouseEvent& e) override { if (const int i = at (e.position); i > -2) pick (i); }
    void pick (int i)
    {
        const auto c = i < 0 ? Colour() : theme::clipColour (i); a.setPaintColour (c);
        if (s.selectedClips().isEmpty()) a.setTool (Arrange::tint); else { s.edit->getUndoManager().beginNewTransaction ("Colour"); s.colourClips (c); }
        a.repaint(); if (auto* box = findParentComponentOfClass<CallOutBox>()) box->dismiss();
    }
};
