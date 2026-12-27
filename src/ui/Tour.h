/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The tour for the first start: everything goes dark except one spot, D4WN stands next to it and explains it.
   Most steps wait until you have really done the thing (clicked PLAY, made a track, ...), then she says
   something nice and the next spot lights up. SKIP ends it at any time; SETUP > HOLOGRAM starts it again. */
#pragma once
#include "../Common.h"
#include "Theme.h"
#include "Hologram.h"
class Session;

struct TourStep
{
    String text, praise;                        /* praise: said when the step is done (empty: one of hers) */
    std::function<Rectangle<int>()> target;     /* in the tour's coordinates; empty = no spot (just talk) */
    std::function<bool()> done;                 /* null: a NEXT button */
    bool clickInside = false;                   /* done once you clicked into the lit spot */
    std::function<void()> enter;                /* runs when the step starts (open the right view ...) */
};

class Tour : public Component, private Timer
{
public:
    explicit Tour (Session&);
    std::vector<TourStep> steps;
    std::function<void()> onEnd;
    void start (int from = 0);
    void finish (bool completed);
    bool running() const { return idx >= 0; }
    int step() const { return idx; }
    Rectangle<int> spot() const { return hole; }
    void changeSize (int dir);                  /* A - / A + */
    bool buttonsWork();                         /* tests: every button gets its click, also over the lit spot */
    void next();                                /* tests: as if the step was done */
    String saying() const { return holo.saying(); }
    static bool offeredAlready (Session&);
    void paint (Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;
private:
    void enter();
    void layoutGuide();
    void timerCallback() override;
    bool clickedInSpot() const;
    Session& s;
    Hologram holo;
    CapButton nextB { "NEXT", 961 }, skipB { "SKIP TOUR", 962 };
    CapButton smaller { "A -", 963 }, bigger { "A +", 964 };   /* the size of everything, right where it is noticed first */
    Rectangle<int> sizeText;
    int sizeStep (int dir) const;               /* the next size in that direction that fits this screen (0: none) */
    int idx = -1, missing = 0, praiseN = 0;
    double enteredAt = 0, praisedAt = 0;
    int64 enteredWall = 0;
    bool praised = false, guideLeft = true;
    Rectangle<int> hole;
};
