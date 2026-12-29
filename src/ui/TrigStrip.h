/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* SEQ: the HERZRASEN-style trig row under the BEAT rack. One voice at a time, a bar of big trigs per page (16 in 4/4),
   the voices of the machine (SWTD Link) or of the K1T on top. Works for every kit. */
#pragma once
#include "../Session.h"
#include "Theme.h"

class TrigStrip : public Component, private Timer
{
public:
    explicit TrigStrip (Session& se) : s (se) { setRepaintsOnMouseActivity (false); startTimerHz (20); }
    void timerCallback() override
    {
        if (! isShowing()) return;
        auto* c = s.stepClip();
        int now = -1;
        if (c != nullptr && s.edit->getTransport().isPlaying())
        {
            const int n = c->getPattern (0).getNumNotes();
            const double nl = c->getPattern (0).getNoteLength().inBeats();
            now = (int) std::floor ((s.beatsNow() - c->getStartBeat().inBeats()) / nl) % jmax (1, n);
            if (follow && now >= 0 && now / s.barSteps() != page) page = now / s.barSteps();   /* the page follows the playhead, like the machine */
        }
        const String sig = String (now) + "|" + String (s.beatLane) + "|" + String (c != nullptr ? c->getPattern (0).getNumNotes() : 0) + "|" + String (patternSig()) + s.sigAt (c).text();
        if (sig != shown) { shown = sig; playing = now; repaint(); }
    }
    std::function<void (int)> onSelectLane, onPreview;
    int playing = -1;                     /* the step that plays now, -1: stopped */

    static String shortName (const String& n)
    {
        auto w = StringArray::fromTokens (n.toUpperCase().trim(), " -_", "");
        w.removeEmptyStrings();
        if (w.isEmpty()) return "?";
        if (w.size() == 1) return w[0].substring (0, 4);
        String r; for (auto& x : w) r += x.substring (0, 1);
        return r.substring (0, 3);
    }
    Colour machineColour() const
    {
        auto* inst = s.beatInstrument();
        const String n = inst != nullptr ? inst->getName().toUpperCase() : String();
        auto* cd = card::of (n);
        if (cd != nullptr && cd->steps != 0) return Colour (cd->steps);
        if (n.contains ("HERZRASEN")) return Colour (0xffa86bff);
        if (n.contains ("DAUERWELLE")) return Colour (0xffff5fa8);
        if (n.contains ("DRUMFRUIT")) return Colour (0xffff8a3d);
        if (n.contains ("HEXENKESSEL")) return Colour (0xff7dff6b);
        if (n.contains ("T000R")) return Colour (0xffff4d3d);
        if (cd != nullptr && cd->accent != 0) return Colour (cd->accent);
        return theme::GLOW;
    }

    void paint (Graphics& g) override
    {
        using namespace theme;
        auto* c = s.stepClip();
        if (c == nullptr) return;
        auto p = c->getPattern (0);
        const auto& chans = c->getChannels();
        const int nCh = chans.size(), lane = jlimit (0, jmax (0, nCh - 1), s.beatLane);
        const auto sig = s.sigAt (c);
        const int pp = sig.steps(), n = p.getNumNotes(), pages = jmax (1, (n + pp - 1) / pp);
        page = jlimit (0, pages - 1, page);
        const Colour mc = machineColour();
        auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xff0f1115)); g.fillRoundedRectangle (r, 8);
        g.setColour (mc.withAlpha (0.45f)); g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);
        layout();
        auto* inst = s.beatInstrument();
        print (g, "SEQ  |  " + (inst != nullptr ? inst->getName().toUpperCase() : String ("K1T")) + (s.linked() ? "  (SWTD LINK)" : ""),
               titleR, Justification::centredLeft, 11.5f, mc);
        /* the voices */
        for (int i = 0; i < nCh && i < (int) voiceR.size(); ++i)
        {
            auto b = voiceR[(size_t) i];
            const bool sel = i == lane;
            g.setColour (sel ? mc.withAlpha (0.35f) : Colour (0xff1c1f25)); g.fillRoundedRectangle (b, 4);
            g.setColour (sel ? mc : Colour (0xff3a3e47)); g.drawRoundedRectangle (b.reduced (0.5f), 4, 1);
            print (g, shortName (chans[i]->name.get()), b, Justification::centred, 10.0f, sel ? Colours::white : TEXT.withAlpha (0.75f));
        }
        /* the pages: 1:4 ... */
        for (int i = 0; i < pages && i < (int) pageR.size(); ++i)
        {
            auto b = pageR[(size_t) i];
            const bool sel = i == page, here = playing >= 0 && playing / pp == i;
            g.setColour (sel ? mc.withAlpha (0.35f) : Colour (0xff1c1f25)); g.fillRoundedRectangle (b, 4);
            g.setColour (sel ? mc : here ? mc.withAlpha (0.6f) : Colour (0xff3a3e47)); g.drawRoundedRectangle (b.reduced (0.5f), 4, 1);
            print (g, String (i + 1) + ":" + String (pages), b, Justification::centred, 10.0f, TEXT);
        }
        /* the trigs: rubber keys, lit from inside like the machine */
        for (int k = 0; k < pp; ++k)
        {
            auto b = trigR[(size_t) k];
            const int st = page * pp + k;
            const bool exists = st < n, on = exists && lane < nCh && p.getNote (lane, st), now = st == playing;
            ColourGradient body (Colour (0xff34373e), b.getX(), b.getY(), Colour (0xff1d1f24), b.getX(), b.getBottom(), false);
            g.setGradientFill (body); g.fillRoundedRectangle (b, 7);
            g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (b.reduced (0.5f), 7, 1.2f);
            g.setColour (Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) b.getY() + 2, b.getX() + 6, b.getRight() - 6);
            if (! exists) { g.setColour (Colour (0xa00f1115)); g.fillRoundedRectangle (b, 7); continue; }
            if (on)
            {
                auto in = b.reduced (b.getWidth() * 0.12f);
                ColourGradient glow (Colours::white.interpolatedWith (mc, 0.35f), in.getCentreX(), in.getCentreY(), mc.withAlpha (0.15f), in.getX(), in.getY(), true);
                g.setGradientFill (glow); g.fillRoundedRectangle (in, 5);
                g.setColour (mc.withAlpha (0.75f)); g.drawRoundedRectangle (b.reduced (1.5f), 7, 1.5f);
            }
            if (now) { g.setColour (Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (b.reduced (0.5f), 7, 2.0f); }
            print (g, String (st + 1), b, Justification::centred, b.getHeight() > 40 ? 15.0f : 12.0f, on ? Colours::white : TEXT.withAlpha (0.55f));
            /* the bracket under every group: fours in 4/4, 2+2+3 eighths in 7/8 */
            if (sig.groupStart (k))
            {
                int e = k; while (e + 1 < pp && ! sig.groupStart (e + 1)) ++e;
                auto last = trigR[(size_t) e];
                g.setColour (Colour (0xff4a4f5a));
                g.drawHorizontalLine ((int) b.getBottom() + 6, b.getX() + 2, last.getRight() - 2);
            }
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        auto* c = s.stepClip();
        if (c == nullptr) return;
        auto p = c->getPattern (0);
        const int nCh = c->getChannels().size(), n = p.getNumNotes(), pp = s.barSteps();
        layout();
        for (int i = 0; i < nCh && i < (int) voiceR.size(); ++i)
            if (voiceR[(size_t) i].contains (e.position)) { if (onSelectLane) onSelectLane (i); if (onPreview) onPreview (i); repaint(); return; }
        for (int i = 0; i < (int) pageR.size(); ++i)
            if (pageR[(size_t) i].contains (e.position) && i * pp < n) { page = i; follow = false; repaint(); return; }
        const int lane = jlimit (0, jmax (0, nCh - 1), s.beatLane);
        for (int k = 0; k < (int) trigR.size(); ++k)
            if (trigR[(size_t) k].contains (e.position))
            {
                const int st = page * pp + k;
                if (st >= n || lane >= nCh) return;
                paintOn = ! p.getNote (lane, st);
                p.setNote (lane, st, paintOn);
                if (paintOn && onPreview) onPreview (lane);
                s.changed();
                repaint();
                return;
            }
    }
    void mouseDrag (const MouseEvent& e) override   /* drag across: paint the same value */
    {
        auto* c = s.stepClip();
        if (c == nullptr) return;
        auto p = c->getPattern (0);
        const int lane = jlimit (0, jmax (0, c->getChannels().size() - 1), s.beatLane);
        for (int k = 0; k < (int) trigR.size(); ++k)
            if (trigR[(size_t) k].contains (e.position))
            {
                const int st = page * s.barSteps() + k;
                if (st < p.getNumNotes() && p.getNote (lane, st) != paintOn) { p.setNote (lane, st, paintOn); repaint(); }
            }
    }

private:
    Session& s;
    int page = 0;
    bool follow = true;
    String shown;
    int64 patternSig() const
    {
        auto* c = s.stepClip();
        if (c == nullptr) return 0;
        auto p = c->getPattern (0);
        int64 h = 7;
        const int lane = s.beatLane;
        if (lane < c->getChannels().size()) for (int i = 0; i < p.getNumNotes(); ++i) h = h * 31 + (p.getNote (lane, i) ? 1 : 0);
        return h;
    }
    bool paintOn = true;
    Rectangle<float> titleR;
    std::vector<Rectangle<float>> voiceR, pageR, trigR;
    void layout()
    {
        auto r = getLocalBounds().toFloat().reduced (12, 8);
        auto top = r.removeFromTop (20);
        auto* c = s.stepClip();
        const int pp = s.barSteps(), n = c != nullptr ? c->getPattern (0).getNumNotes() : pp, pages = jmax (1, (n + pp - 1) / pp);
        pageR.clear();
        auto pr = top.removeFromRight ((float) pages * 50.0f);
        for (int i = 0; i < pages; ++i) { pageR.push_back (pr.removeFromLeft (46)); pr.removeFromLeft (4); }
        titleR = top;
        r.removeFromTop (6);
        auto vr = r.removeFromTop (22);
        const int nCh = c != nullptr ? c->getChannels().size() : 0;
        voiceR.clear();
        const float vw = jmin (64.0f, (vr.getWidth() - 4.0f * (float) jmax (0, nCh - 1)) / (float) jmax (1, nCh));
        for (int i = 0; i < nCh; ++i) { voiceR.push_back (vr.removeFromLeft (vw)); vr.removeFromLeft (4); }
        r.removeFromTop (10);
        r.removeFromBottom (12);
        const float gap = 8.0f, w = (r.getWidth() - gap * (float) (pp - 1)) / (float) pp, h = jmin (w, r.getHeight(), 72.0f);
        trigR.clear();
        const float y = r.getY() + jmax (0.0f, (r.getHeight() - h) * 0.4f);
        for (int k = 0; k < pp; ++k) trigR.push_back ({ r.getX() + (float) k * (w + gap), y, w, h });
    }
};
