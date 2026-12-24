/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* F1N1SH: the plan as a picture before anything is written - tracks down, the song's parts across. Click a field to
   switch a track on or off there, click a role to correct it, then BUILD IT. */
#pragma once
#include "../Session.h"
#include "Theme.h"

class FinishWindow : public Component, public SettableTooltipClient
{
public:
    explicit FinishWindow (Session& se) : s (se)
    {
        setWantsKeyboardFocus (true);
        for (int i = 0; i < finish::numForms; ++i)
        {
            auto* b = forms.add (new CapButton (finish::formName (i), (uint32) (1740 + i)));
            b->isOn = [this, i] { return form == i; };
            b->onClick = [this, i] { form = i; version = 0; think(); };
            b->textHeight = 11.0f;
            addAndMakeVisible (b);
        }
        for (auto* b : { &again, &build, &close }) { b->textHeight = 11.0f; addAndMakeVisible (b); }
        again.onClick = [this] { ++version; think(); };
        build.onClick = [this] { if (! plan.blocks.empty() && s.finishSong (loop, plan)) { shut(); if (onBuilt) onBuilt(); } };
        close.onClick = [this] { shut(); };
        loop = s.finishLoop();
        think();
    }
    std::function<void()> onClosed, onBuilt;            /* the owner deletes it once the click is over */
    void open (Component& over)
    {
        const auto a = over.getTopLevelComponent()->getScreenBounds();
        const int rows = jlimit (3, 40, (int) loop.tracks.size());
        setBounds (a.withSizeKeepingCentre (jmin (940, a.getWidth() - 16), jmin (212 + rows * 28, a.getHeight() - 16)));
        addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
    }
    void shut() { if (! closing) { closing = true; setVisible (false); if (onClosed) onClosed(); } }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey) shut();
        else if (k == KeyPress::returnKey) build.onClick();
        return true;
    }

    /* for the self-test */
    Session::FinishLoop loop;
    finish::Plan plan;
    int form = finish::club;
    uint32_t version = 0;
    void think()
    {
        plan = loop.tracks.empty() ? finish::Plan() : finish::plan (form, loop.bars, loop.tracks, version);
        build.setAlpha (plan.blocks.empty() ? 0.35f : 1.0f);
        repaint();
        for (auto* b : forms) b->repaint();
    }
    Rectangle<float> cell (int track, int block) const
    {
        const auto g = grid();
        const float w = g.getWidth() / (float) jmax (1, (int) plan.blocks.size()), h = rowH();
        return { g.getX() + w * (float) block, g.getY() + h * (float) track, w, h };
    }
    void clickCell (int t, int b)
    {
        auto& o = plan.blocks[(size_t) b].on[(size_t) t];
        const auto& tr = loop.tracks[(size_t) t];
        o = o != 0 ? 0 : tr.role == finish::drums ? (tr.lanes == 0 ? (int) finish::kit : tr.lanes) : 1;
        repaint();
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        g.fillAll (dark (0xff0c0d10));
        g.setColour (GLOW.withAlpha (0.45f)); g.drawRect (r, 1.0f);
        print (g, "F1N1SH", { 24, 16, 200, 30 }, Justification::centredLeft, 22.0f, TEXT);
        if (loop.tracks.empty())
        {
            print (g, "Nothing to build from yet: make a loop in the arrangement first (a few bars are enough).", { 24, 70, r.getWidth() - 48, 24 }, Justification::centredLeft, 13.0f, TEXT);
            return;
        }
        const double beats = plan.bars() * loop.barBeats;
        const int secs = roundToInt (s.edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beats)).inSeconds());
        print (g, String (plan.bars()) + " BARS   " + String (secs / 60) + ":" + String (secs % 60).paddedLeft ('0', 2), { r.getWidth() - 264, 16, 240, 30 }, Justification::centredRight, 13.0f, GLOW);
        const int first = roundToInt (loop.start / loop.barBeats) + 1;
        print (g, (loop.fromLoop ? "From LOOP, bar " : "From bar ") + String (first) + (loop.bars > 1 ? " to " + String (first + loop.bars - 1) : String())
                  + ".  Click a field: on / off there.  Click a role to change it.", { 24, 92, r.getWidth() - 48, 16 }, Justification::centredLeft, 10.5f, DIM);
        /* the parts on top */
        const auto gr = grid();
        for (int b = 0; b < (int) plan.blocks.size();)
        {
            int e = b + 1;
            while (e < (int) plan.blocks.size() && plan.blocks[(size_t) e].name == plan.blocks[(size_t) b].name) ++e;
            auto h = Rectangle<float> (cell (0, b).getX(), gr.getY() - 24, cell (0, b).getWidth() * (float) (e - b), 20).reduced (1.5f, 0);
            const bool top = finish::peak (plan.blocks[(size_t) b].name);
            g.setColour (top ? GLOW.withAlpha (0.22f) : Colour (0xff181a1f)); g.fillRect (h);
            print (g, plan.blocks[(size_t) b].name, h, Justification::centred, 9.5f, top ? GLOW : DIM);
            b = e;
        }
        for (int t = 0; t < (int) loop.tracks.size(); ++t)
        {
            const auto& tr = loop.tracks[(size_t) t];
            const auto c0 = cell (t, 0);
            print (g, String (tr.name), { 24, c0.getY(), 112, c0.getHeight() }, Justification::centredLeft, 11.0f, TEXT);
            auto chip = roleChip (t);
            g.setColour (Colour (0xff2c3038)); g.drawRoundedRectangle (chip.reduced (0.5f), 3, 1);
            print (g, finish::roleName (tr.role), chip, Justification::centred, 8.5f, DIM);
            for (int b = 0; b < (int) plan.blocks.size(); ++b)
            {
                auto c = cell (t, b).reduced (1.5f, 2.0f);
                const auto& blk = plan.blocks[(size_t) b];
                const int on = blk.on[(size_t) t];
                g.setColour (Colour (0xff14161a)); g.fillRect (c);
                if (on == 0) continue;
                const Colour col = finish::peak (blk.name) ? GLOW.withMultipliedBrightness (0.8f) : GLOW.withMultipliedSaturation (0.75f).withMultipliedBrightness (0.48f);
                if (tr.role == finish::drums && blk.cut) c.removeFromRight (jmax (2.0f, c.getWidth() * (float) 1 / (float) blk.bars));   /* the gap before the drop */
                g.setColour (col);
                if (tr.role != finish::drums || tr.lanes == 0) { g.fillRect (c); continue; }
                /* kick at the bottom, then snare, hats, the rest: only what this pattern has */
                int have = 0; for (int l = 0; l < 4; ++l) have += (tr.lanes >> l) & 1;
                const float h = c.getHeight() / (float) jmax (1, have);
                int n = 0;
                for (int l = 0; l < 4; ++l)
                    if ((tr.lanes >> l) & 1) { if ((on >> l) & 1) g.fillRect (c.getX(), c.getBottom() - h * (float) (n + 1), c.getWidth(), h - (have > 1 ? 1.0f : 0.0f)); ++n; }
            }
        }
        const float y = (float) build.getY() - 34.0f;
        const String warn = loop.ownSequencer.isNotEmpty() ? loop.ownSequencer + " runs its own sequencer and plays all the way through. Let BEAT play it first, then it follows the plan."
                          : loop.more ? String ("There is more in the song than this loop: it makes room. CTRL+Z brings everything back.")
                                      : String ("The loop becomes the song. CTRL+Z brings it back.");
        print (g, warn, { 24, y, r.getWidth() - 48, 18 }, Justification::centredLeft, 10.5f, loop.ownSequencer.isNotEmpty() || loop.more ? WARN : DIM);
    }
    void resized() override
    {
        auto top = getLocalBounds().reduced (24, 0).withTrimmedTop (54).withHeight (30);
        for (auto* b : forms) { b->setBounds (top.removeFromLeft (84)); top.removeFromLeft (6); }
        again.setBounds (top.removeFromRight (140));
        auto foot = getLocalBounds().reduced (24, 0).removeFromBottom (54).withTrimmedBottom (20);
        close.setBounds (foot.removeFromRight (90)); foot.removeFromRight (8);
        build.setBounds (foot.removeFromRight (120));
    }
    void mouseDown (const MouseEvent& e) override
    {
        dragging = false;
        for (int t = 0; t < (int) loop.tracks.size(); ++t)
        {
            if (roleChip (t).contains (e.position))
            {
                auto& r = loop.tracks[(size_t) t].role;
                r = (r + 1) % finish::numRoles;
                think();
                return;
            }
            for (int b = 0; b < (int) plan.blocks.size(); ++b) if (cell (t, b).contains (e.position)) { clickCell (t, b); return; }
        }
        dragging = true;
        dragger.startDraggingComponent (this, e);
    }
    void mouseDrag (const MouseEvent& e) override { if (dragging) dragger.dragComponent (this, e, nullptr); }

private:
    Session& s;
    OwnedArray<CapButton> forms;
    CapButton again { "OTHER VERSION", 1750 }, build { "BUILD IT", 1751 }, close { "CLOSE", 1752 };
    ComponentDragger dragger;
    bool closing = false, dragging = false;
    Rectangle<float> grid() const { return { 216.0f, 142.0f, (float) getWidth() - 240.0f, jmax (20.0f, (float) getHeight() - 142.0f - 94.0f) }; }
    float rowH() const { return jmin (28.0f, grid().getHeight() / (float) jmax (1, (int) loop.tracks.size())); }
    Rectangle<float> roleChip (int t) const { const auto c = cell (t, 0); return Rectangle<float> (140, c.getY(), 64, c.getHeight()).withSizeKeepingCentre (64, jmin (18.0f, c.getHeight() - 2)); }
};
