/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* AUTO GAIN: a line for every channel, what it measures while the song plays and what would be done. Nothing changes before SET LEVELS. */
#pragma once
#include "../Session.h"
#include "../GainStager.h"
#include "Theme.h"

class GainWindow : public Component, public SettableTooltipClient, private Timer
{
public:
    explicit GainWindow (Session& se) : s (se)
    {
        setWantsKeyboardFocus (true);
        static const char* names[] = { "HOT  -14", "NORMAL  -18", "SOFT  -23" };
        static const char* tips[] = { "Loud channels: effects are driven harder, less room on the master",
                                      "What most effects and mixers are made for. If you don't know: this one",
                                      "Much room, clean effects, a quiet master" };
        for (int i = 0; i < gain::numTargets; ++i)
        {
            auto* b = goals.add (new CapButton (names[i], (uint32) (1780 + i)));
            b->isOn = [this, i] { return target == i; };
            b->onClick = [this, i] { target = i; tick(); };
            b->setTooltip (tips[i]);
            b->textHeight = 11.0f; addAndMakeVisible (b);
        }
        for (auto* b : { &keep, &play, &again, &set, &close }) { b->textHeight = 11.0f; addAndMakeVisible (b); }
        keepMix = s.gain->mixed();
        keep.isOn = [this] { return keepMix; };
        keep.onClick = [this] { keepMix = ! keepMix; tick(); };
        keep.setTooltip ("On: the faders go the other way, so the mix sounds as balanced as before. Off: the faders stay where they are");
        play.isOn = [this] { return s.edit->getTransport().isPlaying(); };
        play.onClick = [this] { s.togglePlay(); tick(); };
        play.setTooltip ("Play or stop the song (Space)");
        again.onClick = [this] { s.gain->start(); tick(); };
        again.setTooltip ("Forget what was heard and measure again");
        set.onClick = [this] { doIt(); };
        close.onClick = [this] { shut(); };
        s.gain->start();
        tick();
        startTimerHz (10);
    }
    ~GainWindow() override { stopTimer(); if (s.gain != nullptr) s.gain->stop(); }

    std::function<void()> onClosed;                  /* the owner deletes it once the click is over */
    void open (Component& over)
    {
        const auto a = over.getTopLevelComponent()->getScreenBounds();
        const int rows = jlimit (4, 40, (int) now.rows.size());
        setBounds (a.withSizeKeepingCentre (jmin (820, a.getWidth() - 16), jmin (head + foot + rows * rowH, a.getHeight() - 16)));
        addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
    }
    void shut() { if (! closing) { closing = true; stopTimer(); s.gain->stop(); setVisible (false); if (onClosed) onClosed(); } }
    void doIt()
    {
        tick();
        if (now.count == 0) return;
        const float quieter = now.quieter;
        const int n = s.gain->apply (now);
        s.say ("AUTO GAIN: " + String (n) + (n == 1 ? " channel" : " channels") + " set" + (quieter > 0 ? ", the whole mix is " + String (quieter, 1) + " dB quieter" : String()) + ". CTRL+Z takes it back");
        shut();
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey) shut();
        else if (k == KeyPress::returnKey) doIt();
        else if (k == KeyPress::spaceKey) play.onClick();
        return true;
    }
    void tick()
    {
        if (closing) return;
        now = s.gain->plan (target, keepMix, leftOut);
        scroll = jlimit (0, jmax (0, (int) now.rows.size() - shownRows()), scroll);
        set.setAlpha (now.count > 0 ? 1.0f : 0.35f);
        const bool playing = s.edit->getTransport().isPlaying();
        play.text = playing ? "STOP" : "PLAY";
        repaint();
    }
    /* for the self-test too */
    GainStager::Plan now;
    int target = 1;
    bool keepMix = false;
    Array<te::EditItemID> leftOut;
    void clickRow (int i)
    {
        if (! isPositiveAndBelow (i, (int) now.rows.size())) return;
        const auto id = now.rows[(size_t) i].id;
        if (leftOut.contains (id)) leftOut.removeAllInstancesOf (id); else leftOut.add (id);
        tick();
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        g.fillAll (dark (0xff0c0d10));
        g.setColour (GLOW.withAlpha (0.45f)); g.drawRect (r, 1.0f);
        print (g, "AUTO GAIN", { 24, 14, 240, 30 }, Justification::centredLeft, 22.0f, TEXT);
        int heard = 0; for (auto& x : now.rows) heard += x.heard.ok() ? 1 : 0;
        print (g, String (heard) + " OF " + String ((int) now.rows.size()) + " HEARD", { r.getWidth() - 224, 14, 200, 30 }, Justification::centredRight, 12.0f, GLOW);
        print (g, "Play the loudest part of your song. Every channel gets the right level before its EQ and effects.",
               { 24, 88, r.getWidth() - 48, 16 }, Justification::centredLeft, 11.0f, DIM);
        const auto b0 = barOf (0);
        for (int db : { -48, -36, -24, -12, 0 }) print (g, String (db), Rectangle<float> (40, 12).withCentre ({ xOf (b0, (float) db), (float) head - 9 }), Justification::centred, 8.5f, DIM);
        const float goal = gain::targets[target];
        for (int k = 0; k < shownRows(); ++k)
        {
            const int i = k + scroll;
            if (i >= (int) now.rows.size()) break;
            const auto& x = now.rows[(size_t) i];
            const auto line = rowOf (k);
            const bool ok = x.heard.ok();
            const Colour ink = x.in ? TEXT : DIM.withAlpha (0.6f);
            /* the box: is it taken along */
            auto box = Rectangle<float> (10, 10).withCentre ({ line.getX() + 6, line.getCentreY() });
            g.setColour (x.in ? GLOW : DIM); g.drawRect (box, 1.0f);
            if (x.in) g.fillRect (box.reduced (2.5f));
            g.setColour (x.colour.withAlpha (x.in ? 1.0f : 0.3f)); g.fillRect (line.getX() + 20, line.getY() + 5, 3.0f, line.getHeight() - 10);
            print (g, x.name, line.withTrimmedLeft (30).withWidth (120), Justification::centredLeft, 11.5f, ink);
            const auto bar = barOf (k);
            g.setColour (WELL); g.fillRect (bar);
            if (ok)
            {
                const float to = xOf (bar, x.heard.level), after = xOf (bar, x.heard.level + x.change);
                g.setColour (x.colour.withAlpha (x.in ? 0.45f : 0.2f)); g.fillRect (bar.withRight (to));
                if (x.change != 0.0f) { g.setColour (GLOW.withAlpha (0.28f)); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (to, after), bar.getY(), jmax (to, after), bar.getBottom())); }
                g.setColour (x.in ? GLOW : DIM); g.fillRect (after - 1.0f, bar.getY() - 1, 2.0f, bar.getHeight() + 2);
                g.setColour (x.heard.peak > -0.1f ? WARN : ink.withAlpha (0.7f)); g.fillRect (xOf (bar, x.heard.peak) - 0.5f, bar.getY(), 1.5f, bar.getHeight());
            }
            g.setColour (TEXT.withAlpha (0.35f)); g.fillRect (xOf (bar, goal), bar.getY() - 3, 1.0f, bar.getHeight() + 6);
            auto right = line.withLeft (bar.getRight() + 14);
            const auto num = [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
            const String what = ! x.in ? String ("left out") : ! ok ? String (x.heard.pieces > 0 ? "listening ..." : "no sound yet") : x.change != 0.0f ? num (x.change) : x.why.isNotEmpty() ? String ("-") : String ("fits");
            print (g, what, right.withWidth (84), Justification::centredLeft, 11.5f, x.in && x.change != 0.0f ? GLOW : DIM);
            const String more = x.why.isNotEmpty() ? x.why : x.in && std::abs (x.fader) > 0.05f ? "fader " + num (x.fader) : String();
            print (g, more, right.withTrimmedLeft (88), Justification::centredLeft, 10.0f, x.why.isNotEmpty() ? WARN : DIM);
        }
        if ((int) now.rows.size() > shownRows())
        {
            const float h = (float) (shownRows() * rowH), part = (float) shownRows() / (float) now.rows.size();
            g.setColour (DIM.withAlpha (0.5f)); g.fillRect (r.getWidth() - 10, (float) head + h * (float) scroll / (float) now.rows.size(), 3.0f, h * part);
        }
        const String foots = now.rows.empty() ? String ("No channels in this song yet")
                           : now.quieter > 0 ? "The faders end at +6 dB, so to keep your mix everything gets " + String (now.quieter, 1) + " dB quieter. Turn it up on the master."
                           : keepMix ? String ("KEEP MY MIX: the faders go the other way, the balance stays.") : String ("The faders stay where they are. Mix from here.");
        print (g, foots, { 24, r.getHeight() - 74, r.getWidth() - 48, 16 }, Justification::centredLeft, 10.5f, now.quieter > 0 ? WARN : DIM);
    }
    void resized() override
    {
        auto top = getLocalBounds().reduced (24, 0).withTrimmedTop (50).withHeight (30);
        for (auto* b : goals) { b->setBounds (top.removeFromLeft (108)); top.removeFromLeft (6); }
        keep.setBounds (top.removeFromRight (130));
        auto low = getLocalBounds().reduced (24, 0).removeFromBottom (50).withTrimmedBottom (18);
        play.setBounds (low.removeFromLeft (90)); low.removeFromLeft (8);
        again.setBounds (low.removeFromLeft (130));
        close.setBounds (low.removeFromRight (90)); low.removeFromRight (8);
        set.setBounds (low.removeFromRight (130));
    }
    void mouseDown (const MouseEvent& e) override
    {
        dragging = false;
        for (int k = 0; k < shownRows(); ++k) if (k + scroll < (int) now.rows.size() && rowOf (k).contains (e.position)) { clickRow (k + scroll); return; }
        dragging = true;
        dragger.startDraggingComponent (this, e);
    }
    void mouseDrag (const MouseEvent& e) override { if (dragging) dragger.dragComponent (this, e, nullptr); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override { scroll -= w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0; tick(); }

private:
    Session& s;
    OwnedArray<CapButton> goals;
    CapButton keep { "KEEP MY MIX", 1784 }, play { "PLAY", 1785 }, again { "MEASURE AGAIN", 1786 }, set { "SET LEVELS", 1787 }, close { "CLOSE", 1788 };
    ComponentDragger dragger;
    int scroll = 0;
    bool closing = false, dragging = false;
    static constexpr int head = 130, foot = 88, rowH = 28;
    int shownRows() const { return jmax (1, (getHeight() > 0 ? getHeight() - head - foot : 40 * rowH) / rowH); }
    Rectangle<float> rowOf (int k) const { return { 24.0f, (float) (head + k * rowH), (float) getWidth() - 48.0f, (float) rowH }; }
    Rectangle<float> barOf (int k) const { return rowOf (k).withTrimmedLeft (156).withTrimmedRight (216).reduced (0, 9); }
    static float xOf (Rectangle<float> bar, float db) { return bar.getX() + bar.getWidth() * jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); }
    void timerCallback() override { tick(); }
};
