/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "Tour.h"
#include "../Session.h"
#include "Views.h"

static const char* const praiseLines[] = {
    "Nice. You got it.",
    "Easy, right?",
    "See? You're fast.",
    "Perfect. Next one.",
    "Look at you go.",
    "Exactly like that.",
    "Smooth. I like it.",
    "That's the one.",
};

static double nowMs() { return Time::getMillisecondCounterHiRes(); }

Tour::Tour (Session& se) : s (se), holo (se)
{
    holo.guide = true;
    addAndMakeVisible (holo);
    for (auto* b : { &nextB, &skipB }) { addAndMakeVisible (*b); b->textHeight = 11.0f; }
    nextB.onClick = [this] { next(); };
    skipB.onClick = [this] { finish (false); };
    for (auto* b : { &smaller, &bigger }) { addAndMakeVisible (*b); b->textHeight = 13.0f; }
    smaller.onClick = [this] { changeSize (-1); };
    bigger.onClick = [this] { changeSize (1); };
    setVisible (false);
}

int Tour::sizeStep (int dir) const
{
    const auto screen = screenAt100 (this);
    const int now = roundToInt (Desktop::getInstance().getGlobalScaleFactor() * 100.0f);
    int to = 0;
    for (int p : uiSizes) if (uiSizeFits (p, screen) && (dir > 0 ? p > now && to == 0 : p < now)) to = p;
    return to;
}

void Tour::changeSize (int dir)
{
    const int q = sizeStep (dir);
    if (q == 0) return;
    uiSizeFile().getParentDirectory().createDirectory();
    uiSizeFile().replaceWithText (String (q));
    /* not in the middle of the click: the window changes its size under the mouse */
    MessageManager::callAsync ([safe = Component::SafePointer<Tour> (this), q]
    {
        if (safe == nullptr) return;
        applyUiSize (safe->getTopLevelComponent(), q);
        if (safe != nullptr) { safe->resized(); safe->repaint(); }
    });
}

bool Tour::offeredAlready (Session& se) { return se.uiSetting ("tour.offered", 0) != 0; }

void Tour::start (int from)
{
    if (steps.empty()) return;
    idx = jlimit (0, (int) steps.size() - 1, from);
    Hologram::touring = true;
    s.setUiSetting ("tour.offered", 1);
    setVisible (true);
    toFront (false);
    enter();
    startTimerHz (20);
}

void Tour::finish (bool completed)
{
    if (idx < 0) return;
    stopTimer();
    if (completed) s.setUiSetting ("tour.done", 1);
    idx = -1;
    hole = {};
    Hologram::touring = false;
    setVisible (false);
    if (onEnd) onEnd();
}

void Tour::next()
{
    if (idx < 0) return;
    if (idx + 1 >= (int) steps.size()) { finish (true); return; }
    ++idx;
    enter();
}

void Tour::enter()
{
    auto& st = steps[(size_t) idx];
    if (st.enter) st.enter();
    enteredAt = nowMs();
    enteredWall = Time::currentTimeMillis();
    praised = false;
    missing = 0;
    hole = st.target ? st.target() : Rectangle<int>();
    const bool last = idx == (int) steps.size() - 1;
    const bool waits = st.done != nullptr || st.clickInside;
    const bool startStep = idx == 0;
    nextB.text = startStep ? "START TOUR" : last ? "FINISH" : "NEXT";
    nextB.setVisible (! waits);
    skipB.text = startStep ? "LATER" : last ? "" : "SKIP TOUR";
    skipB.setVisible (! last);
    holo.say (st.text);
    layoutGuide();
    repaint();
}

bool Tour::clickedInSpot() const
{
    auto ms = Desktop::getInstance().getMainMouseSource();
    if (ms.getLastMouseDownTime().toMilliseconds() < enteredWall + 300) return false;
    return hole.expanded (6).contains (getLocalPoint (nullptr, ms.getLastMouseDownPosition()).toInt());
}

void Tour::timerCallback()
{
    if (idx < 0) return;
    auto& st = steps[(size_t) idx];
    const auto now = st.target ? st.target() : Rectangle<int>();
    if (st.target && now.isEmpty())
    {
        /* the spot is not there (a hidden zone, a mode without BEAT): don't get stuck, go on */
        if (++missing > 10) { next(); return; }
    }
    else missing = 0;
    if (now != hole) { hole = now; layoutGuide(); repaint(); }
    else if (! hole.isEmpty()) repaint (hole.expanded (16));
    if (praised)
    {
        if (nowMs() - praisedAt > 1900.0) next();
        return;
    }
    if (nowMs() - enteredAt < 400.0) return;   /* a click that started the step does not count for it */
    const bool ok = (st.done && st.done()) || (st.clickInside && clickedInSpot());
    if (ok)
    {
        praised = true;
        praisedAt = nowMs();
        holo.say (st.praise.isNotEmpty() ? st.praise : String (praiseLines[praiseN++ % (int) std::size (praiseLines)]));
    }
}

void Tour::layoutGuide()
{
    const int w = jmin (330, getWidth() / 3), h = jmin (getHeight() - 142, 720);
    /* she stands where there is room: away from the lit spot */
    const int freeL = hole.isEmpty() ? getWidth() : hole.getX(), freeR = hole.isEmpty() ? getWidth() : getWidth() - hole.getRight();
    guideLeft = hole.isEmpty() ? false : freeL >= freeR;
    int x = hole.isEmpty() ? (getWidth() - w) / 2 : guideLeft ? jmax (16, freeL / 2 - w / 2) : getWidth() - w - jmax (16, freeR / 2 - w / 2);
    x = jlimit (8, jmax (8, getWidth() - w - 8), x);
    const int y = jmax (40, (getHeight() - h - 76) / 2 + 10);
    holo.setBounds (x, y, w, h);
    auto row = Rectangle<int> (x + 12, y + h + 6, w - 24, 30);
    auto size = row.translated (0, 36).withHeight (26);
    smaller.setBounds (size.removeFromLeft (44));
    size.removeFromLeft (4);
    bigger.setBounds (size.removeFromLeft (44));
    sizeText = size.withTrimmedLeft (12);
    smaller.setEnabled (sizeStep (-1) != 0);
    bigger.setEnabled (sizeStep (1) != 0);
    if (skipB.isVisible() && nextB.isVisible())
    {
        const int bw = (row.getWidth() - 6) / 2;
        skipB.setBounds (row.removeFromLeft (bw));
        row.removeFromLeft (6);
        nextB.setBounds (row);
    }
    else if (nextB.isVisible()) nextB.setBounds (row.withSizeKeepingCentre (row.getWidth() / 2, 30).withX (row.getRight() - row.getWidth() / 2));
    else skipB.setBounds (row.withWidth (row.getWidth() / 2));
}

void Tour::resized() { if (idx >= 0) { hole = steps[(size_t) idx].target ? steps[(size_t) idx].target() : Rectangle<int>(); layoutGuide(); } }

bool Tour::hitTest (int x, int y)
{
    /* clicks into the lit spot go through to D4WN's real controls; everything else is blocked */
    if (idx < 0) return false;
    for (auto* b : { &nextB, &skipB, &smaller, &bigger }) if (b->isVisible() && b->getBounds().contains (x, y)) return true;   /* she may stand half over the spot */
    if (! hole.isEmpty() && hole.expanded (6).contains (x, y)) return false;
    return true;
}

bool Tour::buttonsWork()
{
    for (auto* b : { &nextB, &skipB, &smaller, &bigger })
        if (b->isVisible() && b->isEnabled() && getComponentAt (b->getBounds().getCentre()) != b) return false;
    return true;
}

void Tour::paint (Graphics& g)
{
    if (idx < 0) return;
    auto all = getLocalBounds().toFloat();
    Path dark;
    dark.addRectangle (all);
    const auto spotF = hole.toFloat().expanded (6.0f);
    if (! hole.isEmpty()) { dark.addRoundedRectangle (spotF, 9.0f); dark.setUsingNonZeroWinding (false); }
    g.setColour (Colours::black.withAlpha (0.84f));
    g.fillPath (dark);
    if (! hole.isEmpty())
    {
        const float pulse = 0.5f + 0.5f * std::sin ((float) (nowMs() / 1000.0 * MathConstants<double>::twoPi / 1.7));
        Path ring;
        ring.addRoundedRectangle (spotF, 9.0f);
        g.setColour (theme::GLOW.withAlpha (0.06f + 0.06f * pulse));
        g.strokePath (ring, PathStrokeType (14.0f));
        g.setColour (theme::GLOW.withAlpha (0.18f + 0.12f * pulse));
        g.strokePath (ring, PathStrokeType (5.0f));
        g.setColour (theme::GLOW.withAlpha (0.85f));
        g.strokePath (ring, PathStrokeType (1.3f));
    }
    theme::print (g, "SIZE  " + String (roundToInt (Desktop::getInstance().getGlobalScaleFactor() * 100.0f)) + " %", sizeText.toFloat(), Justification::centredLeft, 12.0f, theme::TEXT);
    /* where you are in the tour */
    const int n = (int) steps.size();
    if (idx > 0 && idx < n - 1)
    {
        auto bar = Rectangle<float> (all.getCentreX() - 120.0f, all.getBottom() - 18.0f, 240.0f, 3.0f);
        g.setColour (theme::GLOW.withAlpha (0.15f));
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (theme::GLOW.withAlpha (0.8f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) idx / (float) (n - 1)), 1.5f);
        theme::print (g, "TOUR  " + String (idx) + " / " + String (n - 2), bar.translated (0, -16).withHeight (12), Justification::centred, 9.0f, theme::DIM);
    }
}
