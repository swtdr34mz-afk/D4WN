/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The GRID of the LIVE stage: twelve rows, one per effect, painted with the mouse and played in time with the song.
 *   on an empty place   paint: a click is as long as the last one was, or drag to the length you want
 *   on a block          choose it, drag it, pull its right edge; right-click (or drag) and double-click take blocks away
 *   on a name           hear the effect as long as you press
 * It is kept in the song (PerformPlugin's state), with UNDO. */
#pragma once
#include "Theme.h"
#include "../Session.h"
#include "../PerformPlugin.h"

class StageRows : public Component, public SettableTooltipClient
{
public:
    explicit StageRows (Session&);
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;

    void refresh();                                      /* what the song holds (UNDO, another song, another grid) */
    void tick() { top.repaint(); }                       /* the playhead and what is lit */
    const StageBlock* chosen() const { return isPositiveAndBelow (pick, (int) g.blocks.size()) ? &g.blocks[(size_t) pick] : nullptr; }
    void setHand (bool end, float x, float y, bool both);  /* the chosen block's hand */
    int row() const { return lane; }                     /* the effect shown at the side */
    bool isEmpty() const { return g.blocks.empty(); }
    double length() const { return g.length; }
    void setLength (double beats);
    int bank() const; void setBank (int);
    bool running() const; void run (bool);
    void clear();
    std::function<void (int fx, bool down)> onName;
    std::function<void()> onChange;

    void demo();
    String selfTest();
    Rectangle<float> rowOf (int fx) const;
    Rectangle<float> boxOf (const StageBlock&) const;

private:
    struct Sheet : Component { StageRows& o; explicit Sheet (StageRows& x) : o (x) { setBufferedToImage (true); setInterceptsMouseClicks (false, false); } void paint (Graphics& q) override { o.drawSheet (q); } };
    struct Top : Component { StageRows& o; explicit Top (StageRows& x) : o (x) { setInterceptsMouseClicks (false, false); } void paint (Graphics& q) override { o.drawTop (q); } };
    void drawSheet (Graphics&);
    void drawTop (Graphics&);
    void drawBlock (Graphics&, const StageBlock&, bool on, bool picked, float at);
    void write();
    void erase (Point<float>);
    double beatAt (float x) const;
    int fxAt (float y) const;
    float names() const { return getWidth() < 700 ? 74.0f : 96.0f; }
    static constexpr float ruler = 15.0f;

    Session& s; StageGrid g, before; String seen; int seenBank = -1; bars::Sig sig;
    int pick = -1, lane = 0, naming = -1; double pen = 1, grip = 0, from = 0;
    enum { nothing, painting, moving, sizing, erasing } doing = nothing;
    StageBlock hand;
    Sheet sheet { *this }; Top top { *this };
};
