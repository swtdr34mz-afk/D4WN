/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The channel as quiet lines, shaped like the insert slots: a lamp, the name, the value - and the thin light along the
 * bottom is the control. Click: on / off. Drag left / right: how much. Right-click, or a click on the value: more.
 * One line replaces a button, a second button and a knob. */
#pragma once
#include "Theme.h"
#include "../Session.h"
#include "../Gate.h"
#include "../Pump.h"
#include "../StripEq.h"

class ChannelRows : public Component, public SettableTooltipClient
{
public:
    struct Row
    {
        String name, tip;
        std::function<bool()> on;
        std::function<void (bool)> setOn;
        std::function<float()> get;
        std::function<void (float)> set;
        std::function<String()> value;
        std::function<void()> menu;
        float reset = 0;
        bool bipolar = false;             /* the light starts in the middle: less | more */
        bool live = true;                 /* false: an empty slot, so the lines stand at the same height on every strip */
    };
    using TrackOf = std::function<te::AudioTrack*()>;

    ChannelRows (Session& se) : s (se) {}
    Colour light = theme::GLOW;
    int pitch = 20;
    std::vector<Row> rows;
    int only = -1;                        /* a low window shows this line alone */

    int count() const { return only >= 0 ? 1 : (int) rows.size(); }
    int wanted() const { return count() * pitch; }
    Rectangle<int> rowBounds (int i) const { return { 0, (only >= 0 ? 0 : i) * pitch, getWidth(), pitch - 1 }; }

    /* what a click on the lamp does */
    void toggle (int i) { auto& r = rows[(size_t) i]; if (r.live && r.setOn && r.on) r.setOn (! r.on()); repaint(); }

    void paint (Graphics& g) override
    {
        using namespace theme;
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            if (only >= 0 && i != only) continue;
            const auto& row = rows[(size_t) i];
            const auto r = rowBounds (i).toFloat();
            if (! row.live) continue;     /* not on this kind of channel: the space stays empty */
            g.setColour (theme::dark (0xff08090b)); g.fillRect (r);
            g.setColour (LINE); g.drawRect (r, 1.0f);
            const bool on = row.on && row.on(), over = i == hover || i == held;
            const Colour c = theme::lampTint (light, (uint32) (getX() * 31 + getScreenX() / 7 + i * 17), i);
            /* the lamp */
            const auto lamp = Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getX() + 8.0f, r.getCentreY() - 0.5f });
            if (on) { g.setColour (c.withAlpha (0.22f)); g.fillEllipse (lamp.expanded (3.0f)); }
            g.setColour (on ? c.interpolatedWith (Colours::white, 0.25f) : theme::dark (0xff2a2f36));
            g.fillEllipse (lamp);
            /* the light along the bottom: how much */
            const float v = row.get ? jlimit (0.0f, 1.0f, row.get()) : 0.0f, w = (r.getWidth() - 2.0f) * v;
            auto line = Rectangle<float> (r.getX() + 1.0f, r.getBottom() - 3.0f, w, 2.0f);
            if (row.bipolar) line = Rectangle<float>::leftTopRightBottom (r.getX() + 1.0f + (r.getWidth() - 2.0f) * jmin (0.5f, v), line.getY(), r.getX() + 1.0f + (r.getWidth() - 2.0f) * jmax (0.5f, v), line.getBottom());
            if (on)
            {
                g.setGradientFill (ColourGradient (c.withAlpha (0.0f), 0, r.getY() + 4.0f, c.withAlpha (0.16f), 0, r.getBottom(), false));
                g.fillRect (line.withTop (r.getY() + 4.0f));
            }
            if (on || over) { g.setColour (on ? c : DIM.withAlpha (0.6f)); g.fillRect (line); }   /* off is dark */
            if (over && row.get) { g.setColour (Colours::white.withAlpha (0.85f)); g.fillRect (jlimit (r.getX() + 1.0f, r.getRight() - 3.0f, r.getX() + w), r.getBottom() - 6.0f, 2.0f, 5.0f); }
            /* the print */
            const auto text = r.withTrimmedLeft (16.0f).withTrimmedRight (5.0f).withTrimmedBottom (2.0f);
            const float h = pitch >= 24 ? 11.5f : 10.5f;
            const String val = row.value ? row.value() : String();
            g.setFont (font (h, false));
            const float nameW = GlyphArrangement::getStringWidth (g.getCurrentFont(), row.name) + 6.0f;
            g.setColour (on ? TEXT : TEXT.withAlpha (over ? 0.8f : 0.55f));
            g.drawText (row.name, text, Justification::centredLeft, false);
            g.setColour (on ? c.interpolatedWith (Colours::white, 0.35f) : DIM.withAlpha (over ? 1.0f : 0.7f));
            g.drawFittedText (val, text.withTrimmedLeft (nameW).toNearestInt(), Justification::centredRight, 1, 0.75f);
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const int h = at (e.getPosition());
        if (h == hover) return;
        hover = h;
        setTooltip (h >= 0 ? rows[(size_t) h].tip : String());
        repaint();
    }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        held = at (e.getPosition()); moved = false;
        if (held < 0) return;
        auto& r = rows[(size_t) held];
        if (e.mods.isPopupMenu()) { held = -1; if (r.menu) r.menu(); return; }
        start = r.get ? r.get() : 0.0f;
        repaint();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (held < 0) return;
        auto& r = rows[(size_t) held];
        if (! moved)
        {
            if (std::abs (e.getDistanceFromDragStartX()) < 3 || ! r.set) return;
            moved = true;
            s.edit->getUndoManager().beginNewTransaction (r.name);
        }
        r.set (jlimit (0.0f, 1.0f, start + (float) e.getDistanceFromDragStartX() / (float) jmax (40, getWidth()) * (e.mods.isShiftDown() ? 0.2f : 1.0f)));
        repaint();
    }
    void mouseUp (const MouseEvent& e) override
    {
        const int i = held;
        held = -1;
        if (i >= 0 && ! moved && at (e.getPosition()) == i)
        {
            auto& r = rows[(size_t) i];
            /* the value of a line with more to choose (COMP's character) opens the choice, the rest is the switch */
            if (valueOpensMenu (i) && r.on && r.on() && e.x > getWidth() / 2) r.menu();
            else toggle (i);
        }
        repaint();
    }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int i = at (e.getPosition());
        if (i >= 0 && rows[(size_t) i].set && ! valueOpensMenu (i)) { rows[(size_t) i].set (rows[(size_t) i].reset); repaint(); }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const int i = at (e.getPosition());
        if (i < 0 || ! rows[(size_t) i].set || std::abs (w.deltaX) > std::abs (w.deltaY)) { Component::mouseWheelMove (e, w); return; }
        rows[(size_t) i].set (jlimit (0.0f, 1.0f, rows[(size_t) i].get() + w.deltaY * 0.1f));
        repaint();
    }

    enum { cutRow = 0, gateRow, compRow, pumpRow };

    /* LOW CUT, GATE, COMP, PUMP of a track, or COMP of the master. alive(): the track still exists */
    void channel (TrackOf track, std::function<bool()> alive, bool master, bool compactList)
    {
        rows.clear();
        auto* t = track();
        auto add = [this, compactList] (Row r) { if (r.live || ! compactList) rows.push_back (std::move (r)); };
        auto get = [track, alive]() -> te::AudioTrack* { return alive() ? track() : nullptr; };
        Session* se = &s;

        Row cut;
        cut.name = "LOW CUT"; cut.live = ! master && t != nullptr;
        cut.tip = "LOW CUT: takes the rumble out. Click: on / off, drag: the frequency, right-click: 40 to 300 Hz";
        cut.on = [=] { auto* x = get(); return x != nullptr && se->lowCutOf (*x) > 0; };
        cut.setOn = [=] (bool) { if (auto* x = get()) se->toggleLowCut (*x); };
        cut.get = [=] { auto* x = get(); return x != nullptr ? cutToPos (se->lowCutShown (*x)) : 0.0f; };
        cut.set = [=] (float v) { if (auto* x = get()) se->moveLowCut (*x, posToCut (v)); };
        cut.value = [=] { auto* x = get(); return x != nullptr ? String (roundToInt (se->lowCutShown (*x))) + " Hz" : String(); };
        cut.reset = cutToPos (80.0f);
        cut.menu = [=, this] {
            auto* x = get();
            if (x == nullptr) return;
            const auto id = x->itemID; const float now = se->lowCutOf (*x);
            PopupMenu m;
            m.addSectionHeader ("LOW CUT");
            for (int hz : { 40, 60, 80, 100, 120, 150, 200, 300 })
                m.addItem (String (hz) + " Hz", true, std::abs (now - (float) hz) < 0.5f, [se, id, hz] { for (auto* y : se->tracks()) if (y->itemID == id) se->setLowCut (*y, (float) hz); });
            show (m);
        };
        add (cut);

        Row gate;
        gate.name = "GATE"; gate.live = ! master && t != nullptr && ! Session::isInstrumentTrack (*t) && t != s.beatTrack();
        gate.tip = "GATE: below the threshold the track goes quiet - breaths, room, hiss. Click: on / off, drag: the threshold";
        gate.on = [=] { auto* g = se->gateOf (get()); return g != nullptr && g->isEnabled(); };
        gate.setOn = [=] (bool v) { if (auto* x = get()) if (auto* g = se->ensureGate (*x)) g->setEnabled (v); };
        gate.get = [=] { auto* g = se->gateOf (get()); return g != nullptr ? g->threshold->getCurrentNormalisedValue() : 0.5f; };
        gate.set = [=] (float v) { if (auto* x = get()) if (auto* g = se->ensureGate (*x)) { g->threshold->setNormalisedParameter (v, sendNotification); if (! g->isEnabled()) g->setEnabled (true); } };
        gate.value = [=] { auto* g = se->gateOf (get()); return String (g != nullptr ? roundToInt (g->threshold->getCurrentValue()) : -45) + " dB"; };
        gate.reset = 0.5f;
        add (gate);

        auto comp = [=] { return alive() && (master || get() != nullptr) ? se->compOf (get()) : nullptr; };
        Row co;
        co.name = "COMP"; co.live = master || t != nullptr;
        co.tip = "COMP: click: on / off, drag: how much. Click the value or right-click: GLUE, DRUMS, SYNTH, VOX/GTR, or duck under a track (or drag its name here)";
        co.on = [=] { auto* c = comp(); return c != nullptr && c->isEnabled(); };
        co.setOn = [=] (bool v) { if (auto* c = comp()) c->setEnabled (v); };
        co.get = [=] { auto* c = comp(); return c != nullptr ? Session::compAmount (*c) : 0.0f; };
        co.set = [=] (float v) { if (auto* c = comp()) { Session::setComp (*c, Session::compType (*c), v); if (! c->isEnabled() && v > 0.02f) c->setEnabled (true); } };
        co.value = [=] {
            auto* c = comp();
            if (c == nullptr) return String();
            if (auto* x = get()) if (auto* src = se->sidechainOf (*x)) return "DUCK " + src->getName();
            return String (Session::compTypeName (Session::compType (*c))) + "  " + String (roundToInt (Session::compAmount (*c) * 100)); };
        co.reset = 0.3f;
        co.menu = [=, this] {
            auto* c = comp();
            if (c == nullptr) return;
            PopupMenu m;
            for (int i = 0; i < Session::numCompTypes; ++i)
                m.addItem (Session::compTypeName (i), true, Session::compType (*c) == i, [=] { if (auto* k = comp()) { Session::setComp (*k, i, Session::compAmount (*k)); k->setEnabled (true); se->changed(); } });
            if (auto* x = get())
            {
                PopupMenu sc;
                for (auto* other : se->tracks())
                    if (other != x) { const auto id = other->itemID; sc.addItem (other->getName(), true, se->sidechainOf (*x) == other, [=] { if (auto* y = get()) for (auto* o : se->tracks()) if (o->itemID == id) se->setSidechain (*y, o); }); }
                m.addSeparator();
                m.addSubMenu ("Duck under (sidechain)", sc);
                m.addItem ("Sidechain off", se->sidechainOf (*x) != nullptr, false, [=] { if (auto* y = get()) se->setSidechain (*y, nullptr); });
            }
            show (m);
        };
        add (co);

        Row pu;
        pu.name = "PUMP"; pu.live = ! master && t != nullptr && t != s.beatTrack();
        pu.tip = "PUMP: ducks in time like a sidechained kick - no routing. Click: on / off, drag: how deep, right-click: rate and shape";
        pu.on = [=] { auto* p = se->pumpOf (get()); return p != nullptr && p->isEnabled(); };
        pu.setOn = [=] (bool v) { if (auto* x = get()) if (auto* p = se->ensurePump (*x)) p->setEnabled (v); };
        pu.get = [=] { auto* p = se->pumpOf (get()); return p != nullptr ? p->depth->getCurrentNormalisedValue() : 0.7f; };
        pu.set = [=] (float v) { if (auto* x = get()) if (auto* p = se->ensurePump (*x)) { p->depth->setNormalisedParameter (v, sendNotification); if (! p->isEnabled()) p->setEnabled (true); } };
        pu.value = [=] { auto* p = se->pumpOf (get()); return String (p != nullptr ? roundToInt (p->depth->getCurrentValue() * 100) : 70) + " %"; };
        pu.reset = 0.7f;
        pu.menu = [=, this] {
            auto* x = get();
            auto* p = x != nullptr ? se->ensurePump (*x) : nullptr;
            if (p == nullptr) return;
            PopupMenu m, rate, shape;
            for (int i = 0; i < PumpDsp::numRates; ++i) rate.addItem (PumpDsp::rateName (i), true, p->getRate() == i, [=] { if (auto* q = se->pumpOf (get())) { q->setRate (i); q->setEnabled (true); } });
            for (int i = 0; i < PumpDsp::numShapes; ++i) shape.addItem (PumpDsp::shapeName (i), true, p->getShape() == i, [=] { if (auto* q = se->pumpOf (get())) { q->setShape (i); q->setEnabled (true); } });
            m.addSubMenu (String ("Rate: ") + PumpDsp::rateName (p->getRate()), rate);
            m.addSubMenu (String ("Shape: ") + PumpDsp::shapeName (p->getShape()), shape);
            m.addSeparator();
            m.addItem ("PUMP all synth tracks like this", [=] { if (auto* y = get()) se->pumpAllLike (*y); });
            m.addItem ("PUMP off everywhere", [=] { se->pumpAllOff(); });
            show (m);
        };
        add (pu);
    }

    /* REVERB and DELAY */
    /* PRE: in front of the inserts. Nothing is made before one of them is used */
    void pre (TrackOf track, std::function<bool()> alive)
    {
        rows.clear();
        Session* se = &s;
        static const char* names[] = { "GAIN", "GATE", "LOW", "MID", "HIGH" };
        static const char* tips[] = { "PRE GAIN: louder or quieter into the inserts, 24 dB both ways", "PRE GATE: quiet below the threshold, before any effect hears it",
                                      "PRE EQ, the lows (120 Hz)", "PRE EQ, the mids (1 kHz)", "PRE EQ, the highs (6.5 kHz)" };
        for (int i = 0; i < PrePlugin::count; ++i)
        {
            auto get = [track, alive, se]() -> PrePlugin* { return alive() ? se->preOf (track()) : nullptr; };
            auto make = [track, alive, se]() -> PrePlugin* { auto* t = alive() ? track() : nullptr; return t != nullptr ? se->ensurePre (*t) : nullptr; };
            Row r;
            r.name = names[i]; r.tip = String (tips[i]) + ". Click: on / off, drag: how much, double-click: back"; r.bipolar = i != PrePlugin::GATE;
            r.on = [=] { auto* p = get(); return p != nullptr && p->isSet (i); };
            r.setOn = [=] (bool) { if (auto* p = make()) p->toggle (i); };
            r.get = [=] { auto* p = get(); return p != nullptr ? p->par[i]->getCurrentNormalisedValue() : i == PrePlugin::GATE ? 0.0f : 0.5f; };
            r.set = [=] (float v) { if (auto* p = make()) p->par[i]->setNormalisedParameter (i != PrePlugin::GATE && std::abs (v - 0.5f) < 0.012f ? 0.5f : v, sendNotification); };
            r.value = [=] { auto* p = get(); return p != nullptr ? p->par[i]->getCurrentValueAsString() : i == PrePlugin::GATE ? String ("off") : String ("0.0 dB"); };
            r.reset = i == PrePlugin::GATE ? 0.0f : 0.5f;
            rows.push_back (r);
        }
    }

    void sends (TrackOf track, std::function<bool()> alive, bool live)
    {
        rows.clear();
        Session* se = &s;
        auto get = [track, alive]() -> te::AudioTrack* { return alive() ? track() : nullptr; };
        for (int b = 0; b < 2; ++b)
        {
            Row r;
            r.name = b == 0 ? "REVERB" : "DELAY"; r.live = live;
            r.tip = String ("Send to the shared ") + r.name + " (the FX track appears by itself). Click: on / off, drag: how much";
            r.on = [=] { auto* x = get(); return x != nullptr && se->sendLevel (*x, b) > 0.001f; };
            r.setOn = [=] (bool v) { if (auto* x = get()) se->setSendLevel (*x, b, v ? (b == 0 ? 0.3f : 0.25f) : 0.0f); };
            r.get = [=] { auto* x = get(); return x != nullptr ? se->sendLevel (*x, b) : 0.0f; };
            r.set = [=] (float v) { if (auto* x = get()) se->setSendLevel (*x, b, v); };
            r.value = [=] { auto* x = get(); return String (x != nullptr ? roundToInt (se->sendLevel (*x, b) * 100) : 0) + " %"; };
            r.reset = 0.0f;
            rows.push_back (r);
        }
    }

    static float cutToPos (float hz) { return jlimit (0.0f, 1.0f, std::log (jmax (20.0f, hz) / 20.0f) / std::log (25.0f)); }
    static float posToCut (float v) { return 20.0f * std::pow (25.0f, v); }

private:
    Session& s;
    int hover = -1, held = -1;
    bool moved = false;
    float start = 0;
    bool valueOpensMenu (int i) const { return rows[(size_t) i].name == "COMP"; }
    int at (Point<int> p) const
    {
        for (int i = 0; i < (int) rows.size(); ++i)
            if ((only < 0 || i == only) && rows[(size_t) i].live && rowBounds (i).contains (p)) return i;
        return -1;
    }
    void show (PopupMenu& m) { m.showMenuAsync (PopupMenu::Options().withMousePosition()); }
};
