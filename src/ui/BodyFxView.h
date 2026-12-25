/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* The panel of the NOTE FX that are played with the body (BodyFx.h), 1600 x 640 like the others: left the hand as the camera
 * sees it and the chord it holds, right the four movements - each a live bar, the knob it turns and how far. */
#pragma once
#include "KitView.h"
#include "../NoteFxPlugin.h"

void openPluginWindow (te::Plugin&);

class BodyFxView : public Component, public SettableTooltipClient, private Timer
{
public:
    BodyFxView (NoteFxPlugin& plug, Session* se) : p (&plug), keep (&plug), s (se)
    {
        build();
        p->movers->onHeard = [safe = SafePointer<BodyFxView> (this), se] (int m, te::AutomatableParameter& a) {
            if (se != nullptr) se->say (String (body::moveName (m)) + " turns " + a.getParameterName().toUpperCase());
            if (safe != nullptr) safe->redraw(); };
        startTimerHz (30);
    }
    void resized() override { cache = {}; dirty = true; }
    void paint (Graphics& g) override
    {
        const float sc = scale();
        const auto off = offset (sc);
        g.fillAll (Colour (0xff030509));
        if (cache.isNull() || cacheScale != sc) renderStill (sc);
        if (dirty || shot.isNull())
        {
            shot = cache.createCopy();
            { Graphics fg (shot); fg.addTransform (AffineTransform::scale (sc)); drawLive (fg); }
            nightPost (shot, sc, grain, { 6, 82, 320, 626 });
            dirty = false;
        }
        g.drawImageAt (shot, (int) off.x, (int) off.y);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        drag = -1;
        for (int m = 0; m < body::numMoves; ++m)
            if (bar (m).expanded (12, 10).contains (q))
            {
                const float v = along (m, q.x);
                begin(); drag = m; low = std::abs (v - p->movers->lo (m)) < std::abs (v - p->movers->hi (m)) || (p->movers->lo (m) == p->movers->hi (m) && v < p->movers->lo (m));
                mouseDrag (e); return;
            }
        for (auto& c : chips) if (c.r.contains (q)) { c.click(); redraw(); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        p->state.setProperty (body::Movers::id (low ? "lo" : "hi", drag), along (drag, toDesign (e.position).x), &p->edit.getUndoManager());
        redraw();
    }
    void mouseUp (const MouseEvent&) override { drag = -1; }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        for (int m = 0; m < body::numMoves; ++m) if (bar (m).expanded (12, 10).contains (q)) { p->state.removeProperty (body::Movers::id ("lo", m), &p->edit.getUndoManager()); p->state.removeProperty (body::Movers::id ("hi", m), &p->edit.getUndoManager()); redraw(); }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto q = toDesign (e.position);
        int h = -1; String tip;
        for (int i = 0; i < (int) chips.size(); ++i) if (chips[(size_t) i].r.contains (q)) { h = i; tip = chips[(size_t) i].tip; }
        for (int m = 0; m < body::numMoves; ++m) if (bar (m).expanded (12, 10).contains (q)) { h = 100 + m; tip = "How far this movement turns the knob: drag the two ends. Past each other: it turns the other way round. Double-click: as before"; }
        if (h != hover) { hover = h; setTooltip (tip); redraw(); }
    }
    void mouseExit (const MouseEvent&) override { if (hover >= 0) { hover = -1; redraw(); } }

    /* for the self-test */
    bool testClick (const String& label) { for (auto& c : chips) if (c.label() == label) { c.click(); redraw(); return true; } return false; }
    String outside() const   /* a word that does not fit into its button */
    {
        for (auto& c : chips) { const auto t = c.label(); if (GlyphArrangement::getStringWidth (theme::fontPt (size (c), 1), t) > c.r.getWidth() - 14.0f) return t; }
        for (size_t a = 0; a < chips.size(); ++a) for (size_t b = a + 1; b < chips.size(); ++b) if (chips[a].r.intersects (chips[b].r)) return chips[a].label() + " / " + chips[b].label();
        return {};
    }

private:
    struct Chip { Rectangle<float> r; std::function<String()> label; String tip; std::function<bool()> on; std::function<void()> click; float pt = 0; };
    NoteFxPlugin* p;
    te::Plugin::Ptr keep;
    Session* s;
    std::vector<Chip> chips;
    Image cache, shot; float cacheScale = 0; bool dirty = true, low = false;
    std::vector<uint8> grain;
    int drag = -1, hover = -1;
    String sig;

    static constexpr float DW = 1600, DH = 640;
    static Colour ON()  { return KitView::ON(); }
    static Colour ACC() { return KitView::ACC(); }
    static Colour LEG() { return KitView::LEG(); }
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }
    void redraw() { dirty = true; repaint(); }
    void begin() { p->edit.getUndoManager().beginNewTransaction ("Note fx"); }
    static void txt (Graphics& g, const String& t, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f)
    {
        auto f = theme::fontPt (pt, style);
        if (spacing > 0) f.setExtraKerningFactor (spacing / jmax (1.0f, f.getHeight()));
        GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0);
        const float w = ga.getBoundingBox (0, -1, true).getRight();
        g.setColour (c);
        ga.draw (g, AffineTransform::translation (j.testFlags (Justification::horizontallyCentred) ? x - w * 0.5f : j.testFlags (Justification::right) ? x - w : x, base));
    }

    Rectangle<float> window() const { return { 44, 128, 640, 334 }; }
    static float rowY (int m) { return 136.0f + (float) m * 98.0f; }
    static Rectangle<float> bar (int m) { return { 744, rowY (m) + 44, 520, 18 }; }
    static float along (int m, float x) { const auto b = bar (m); return jlimit (0.0f, 1.0f, (x - b.getX()) / b.getWidth()); }
    static float size (const Chip& c) { return c.pt > 0 ? c.pt : 13.0f; }
    void chip (Rectangle<float> r, std::function<String()> label, const String& tip, std::function<bool()> on, std::function<void()> click, float pt = 0) { chips.push_back ({ r, std::move (label), tip, std::move (on), std::move (click), pt }); }
    void put (const char* id, int v) { begin(); p->put (id, v); redraw(); }
    int val (const char* id, int def) const { return (int) p->state.getProperty (id, def); }
    void show (PopupMenu& m, std::function<void (int)> f)
    {
        SafePointer<BodyFxView> safe (this);
        m.showMenuAsync (PopupMenu::Options().withMousePosition(), [safe, f] (int r) { if (safe != nullptr && r > 0) { safe->begin(); f (r); safe->redraw(); } });
    }

    String targetText (int m) const
    {
        if (p->movers->listening == m) return "TURN THE KNOB NOW";
        if (auto a = p->movers->target (m)) return shorter (a->getParameterName().toUpperCase(), 20);
        return p->state[body::Movers::id ("to", m)].toString().isNotEmpty() ? "KNOB IS GONE" : "+ KNOB";
    }
    static String shorter (const String& t, int n) { return t.length() <= n ? t : t.substring (0, n - 1).trim() + "."; }
    void pick (int m)
    {
        if (p->movers->listening >= 0) { p->movers->listening = -1; return; }
        auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack());
        if (t == nullptr) return;
        PopupMenu menu;
        menu.addItem (1, "Turn the knob: I take the next one you move");
        if (p->state[body::Movers::id ("to", m)].toString().isNotEmpty()) menu.addItem (2, "Turn nothing");
        menu.addSeparator();
        auto all = std::make_shared<std::vector<te::AutomatableParameter::Ptr>>();
        for (auto* q : t->pluginList.getPlugins())
        {
            if (q == p || dynamic_cast<ChordModePlugin*> (q) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (q) != nullptr || (Session::isHiddenPlugin (*q) && dynamic_cast<NoteFxPlugin*> (q) == nullptr && ! Session::isStripPlugin (*q))) continue;
            PopupMenu sub, part; int n = 0; String first, last;
            const auto ps = q->getAutomatableParameters();
            for (auto* a : ps)
            {
                all->push_back (a); last = a->getParameterName(); if (n % 24 == 0) first = last;
                part.addItem (10 + (int) all->size(), last); ++n;
                if (ps.size() > 24 && (n % 24 == 0 || n == ps.size())) { sub.addSubMenu (shorter (first, 16) + " ... " + shorter (last, 16), part); part = {}; }
            }
            if (n > 0) menu.addSubMenu (q->getName(), n > 24 ? sub : part);
        }
        show (menu, [this, m, all, t] (int r) {
            if (r == 1)
            {
                p->movers->listen (m);
                for (auto* q : t->pluginList.getPlugins()) if (q->isSynth()) { openPluginWindow (*q); break; }
                if (s != nullptr) s->say (String (body::moveName (m)) + ": now turn the knob it should move, with the mouse");
            }
            else if (r == 2) p->movers->take (m);
            else if (r - 11 < (int) all->size()) p->movers->give (m, *(*all)[(size_t) (r - 11)]); });
    }

    void build()
    {
        auto none = [] { return false; };
        chip ({ 1376, 30, 200, 46 }, [] { return String ("START"); }, "Opens H4ND in your browser (Chrome or Edge). Start the camera there and allow it to reach apps on this computer - that is D4WN", none,
              [] { URL ("https://swtdr34mz-afk.github.io/H4ND/?d4wn").launchInDefaultBrowser(); }, 17.0f);
        for (int m = 0; m < body::numMoves; ++m)
            chip ({ 1290, rowY (m) + 28, 266, 44 }, [this, m] { return targetText (m); }, "The knob this movement turns. Click: turn one, or pick it from the list", [this, m] { return p->movers->listening == m; }, [this, m] { pick (m); });
        const float y = 540, h = 56;
        chip ({ 44, y, 118, h }, [] { return String ("NOTES"); }, "The fingers play chords: one finger a note, five a big chord. Off: the hand only turns knobs", [this] { return val ("notes", 1) != 0; }, [this] { put ("notes", val ("notes", 1) != 0 ? 0 : 1); });
        chip ({ 172, y, 178, h }, [this] { return keyText(); }, "The key of the chords. AUTO takes it from your song", none, [this] {
            PopupMenu m; m.addItem (1, "AUTO: the song's key", true, p->get ("key") < 0); m.addSeparator();
            for (int i = 0; i < 12; ++i) m.addItem (2 + i, MidiMessage::getMidiNoteName (i, true, false, 3), true, p->get ("key") == i);
            show (m, [this] (int r) { p->put ("key", r - 2); }); });
        chip ({ 360, y, 176, h }, [this] { return String (h4nd::scales()[(size_t) p->handSetup().scale].name); }, "The scale", none, [this] {
            PopupMenu m;
            for (int i = 0; i < 9; ++i) m.addItem (1 + i, h4nd::scales()[(size_t) i].name, true, p->handSetup().scale == i);
            show (m, [this] (int r) { if (p->get ("key") < 0) p->put ("key", p->handSetup().key); p->put ("scale", r - 1); }); });
        chip ({ 546, y, 138, h }, [this] { return "OCT " + String (val ("oct", 3)) + " - " + String (val ("oct", 3) + val ("range", 2)); }, "Which octaves the hand reaches from left to right. Click: higher, then from the bottom again. Right side of it is one step", none, [this] {
            PopupMenu m;
            for (int r = 1; r <= 3; ++r) for (int o = 1; o <= 6; ++o) m.addItem (r * 10 + o, "From octave " + String (o) + ", " + String (r) + (r == 1 ? " octave" : " octaves") + " wide", true, val ("oct", 3) == o && val ("range", 2) == r);
            show (m, [this] (int r) { p->put ("oct", r % 10); p->put ("range", r / 10); }); });
        chip ({ 724, y, 270, h }, [this] { static const char* f[] = { "FIST: SILENCE", "FIST: FREEZE", "FIST: ON / OFF" }; return String (f[jlimit (0, 2, val ("freeze", 1))]); },
              "What a fist does. FREEZE: chord and knobs stay while it is closed. ON / OFF: a fist freezes the chord, the next one lets go", none, [this] { put ("freeze", (val ("freeze", 1) + 1) % 3); });
        chip ({ 1004, y, 270, h }, [this] { return String (val ("stay", 0) != 0 ? "HAND GONE: STAYS" : "HAND GONE: BACK"); }, "When your hand leaves the picture. BACK: the knobs glide to where they were. STAYS: they stay where your hand left them", none, [this] { put ("stay", val ("stay", 0) != 0 ? 0 : 1); });
        chip ({ 1284, y, 272, h }, [] { return String ("KEEP THE NOTES"); }, "What your hand played last becomes a clip on this track (the same as CAPTURE at the top)", none, [this] {
            if (s == nullptr) return;
            if (auto* t = dynamic_cast<te::AudioTrack*> (p->getOwnerTrack())) s->selectTrack (t);
            s->say (s->captureMidi()); });
    }
    String keyText() const
    {
        const int k = p->get ("key"), song = p->getSongKey();
        if (k >= 0) return "KEY  " + MidiMessage::getMidiNoteName (k, true, false, 3);
        return song < 0 ? String ("KEY  AUTO") : "AUTO  " + MidiMessage::getMidiNoteName (song % 12, true, false, 3) + (song >= 12 ? " MINOR" : " MAJOR");
    }

    void timerCallback() override
    {
        const auto look = (*p->hub)->look();
        String now; now << (p->isEnabled() ? "+" : "-") << ((*p->hub)->linked() ? "l" : "x") << (look.age < h4nd::LOST_MS ? (int64) look.count : (int64) -1) << "/" << p->player.held.load() << (p->player.frozen.load() ? "f" : "") << p->getSongKey() << "L" << p->movers->listening;
        for (int m = 0; m < body::numMoves; ++m) if (auto a = p->movers->target (m)) now << a->paramID << roundToInt (a->getCurrentNormalisedValue() * 500.0f);
        if (now != sig) { sig = now; redraw(); }
    }

    /* ------------------------------------------------------------------------------- pictures --- */
    void renderStill (float sc)
    {
        cacheScale = sc; dirty = true;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true, SoftwareImageType());
        Graphics g (cache);
        g.addTransform (AffineTransform::scale (sc));
        g.setGradientFill (ColourGradient (Colour (0xff06101a), 0, 0, Colour (0xff030509), 0, DH, false));
        g.fillRect (0.0f, 0.0f, DW, DH);
        int seed = 2300;
        auto section = [&] (Rectangle<float> r, const char* n) {
            g.setColour (Colour (0xff03070b).withAlpha (0.84f)); g.fillPath (KitView::chamferPath (r, 14));
            KitView::worn (g, KitView::chamferPts (r, 14), ON().withAlpha (0.5f), 1.6f, ++seed);
            g.setColour (ACC()); g.fillRect (r.getX(), r.getY(), 6.0f, 24.0f);
            txt (g, n, r.getX() + 16, r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f); };
        section ({ 24, 94, 680, 384 }, "YOUR HAND");
        section ({ 724, 94, 852, 430 }, "WHAT IT MOVES");
        section ({ 24, 490, 680, 126 }, "THE FINGERS PLAY");
        GlyphArrangement ga; ga.addLineOfText (theme::fontPt (46.0f, 1), notefx::kindName (p->kind), 26.0f, 66.0f);
        Path lp; ga.createPath (lp);
        ColourGradient cg (Colours::white, 0, 28, Colour (0xffa8e8ff), 0, 68, false);
        cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff33404d));
        g.setGradientFill (cg); g.fillPath (lp);
        g.setColour (ACC()); g.strokePath (lp, PathStrokeType (1.3f));
        const float x = lp.getBounds().getRight() + 26.0f;
        txt (g, "D4WN  .  NOTE FX", x, 44, 14.0f, ACC(), 1, Justification::left, 3.0f);
        txt (g, "YOUR HAND PLAYS THIS TRACK", x, 64, 10.0f, LEG(), 0, Justification::left, 2.0f);
        grain = nightGrain (w, h, 0.3f);
    }

    void drawLive (Graphics& g)
    {
        const bool linked = (*p->hub)->linked();
        const auto look = (*p->hub)->look();
        const bool here = look.age < h4nd::LOST_MS && look.p.frame.n > 0;
        /* the lamp */
        const String state = ! p->isEnabled() ? "SWITCHED OFF" : ! linked ? "NOT CONNECTED" : here ? "I SEE YOU" : "CONNECTED, NO HAND";
        const Colour lamp = ! p->isEnabled() || ! linked ? ACC() : here ? ON() : LEG();
        g.setColour (lamp.withAlpha (0.25f)); g.fillEllipse (1343, 44, 18, 18); g.setColour (lamp); g.fillEllipse (1347, 48, 10, 10);
        txt (g, state, 1330, 58, 13.0f, lamp, 1, Justification::right, 0.8f);
        drawHand (g, look, linked, here);
        const auto mv = body::movesOf (look);
        for (int m = 0; m < body::numMoves; ++m) drawMove (g, m, mv.v[m]);
        for (int i = 0; i < (int) chips.size(); ++i)
        {
            auto& c = chips[(size_t) i];
            const bool on = c.on(), hov = hover == i, big = i == 0;
            const String t = c.label();
            const bool full = on || (big && ! linked);
            if (full) { g.setColour (on && i > 0 && i <= body::numMoves ? ACC() : ON().withMultipliedBrightness (hov ? 1.1f : 1.0f)); g.fillPath (KitView::chamferPath (c.r, 7)); }
            else KitView::worn (g, KitView::chamferPts (c.r, 7), ON().withAlpha (hov ? 0.85f : 0.42f), 1.2f, 6200 + i);
            txt (g, t, c.r.getCentreX(), c.r.getCentreY() + size (c) * 0.38f, size (c), full ? Colours::black : t == "+ KNOB" ? LEG().withAlpha (0.55f) : LEG(), full ? 1 : 0, Justification::horizontallyCentred);
        }
    }

    void drawMove (Graphics& g, int m, float v)
    {
        const auto b = bar (m);
        const auto a = p->movers->target (m);
        const float lo = p->movers->lo (m), hi = p->movers->hi (m), dim = a != nullptr ? 1.0f : 0.4f;
        static const char* what[] = { "low - high", "far - near", "left - right", "the other hand, low - high" };
        txt (g, body::moveName (m), b.getX(), rowY (m) + 28, 17.0f, LEG(), 1, Justification::left, 1.0f);
        txt (g, what[m], b.getRight(), rowY (m) + 28, 12.0f, LEG().withAlpha (0.6f), 0, Justification::right);
        g.setColour (Colour (0xff0b151d)); g.fillRoundedRectangle (b, 4);
        auto at = [&] (float x) { return b.getX() + b.getWidth() * x; };
        g.setColour (ON().withAlpha (0.22f * dim)); g.fillRect (jmin (at (lo), at (hi)), b.getY(), std::abs (at (hi) - at (lo)), b.getHeight());
        for (float e : { lo, hi }) { g.setColour (ON().withAlpha (dim)); g.fillRoundedRectangle (Rectangle<float> (7, 32).withCentre ({ at (e), b.getCentreY() }), 3); }
        if (lo > hi) txt (g, "TURNED ROUND", (at (lo) + at (hi)) * 0.5f, b.getBottom() + 22, 10.0f, ACC(), 0, Justification::horizontallyCentred, 1.0f);
        if (v >= 0)     /* where the hand has it now */
        {
            const float x = at (lo + (hi - lo) * v);
            g.setColour (Colours::white.withAlpha (0.22f)); g.fillEllipse (Rectangle<float> (30, 30).withCentre ({ x, b.getCentreY() }));
            g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (14, 14).withCentre ({ x, b.getCentreY() }));
        }
        else if (a != nullptr) { g.setColour (LEG().withAlpha (0.7f)); g.fillRect (Rectangle<float> (3, 18).withCentre ({ at (a->getCurrentNormalisedValue()), b.getCentreY() })); }
        if (a != nullptr) txt (g, shorter (a->getPlugin()->getName(), 22) + "   " + a->getCurrentValueAsString(), 1423, rowY (m) + 88, 11.0f, LEG().withAlpha (0.65f), 0, Justification::horizontallyCentred);
    }

    void drawHand (Graphics& g, const body::Hub::Seen& look, bool linked, bool here)
    {
        const auto w = window();
        g.setColour (Colour (0xff04090e)); g.fillRect (w);
        for (int i = 1; i < 4; ++i) { g.setColour (ON().withAlpha (0.06f)); g.fillRect (w.getX(), w.getY() + w.getHeight() * (float) i * 0.25f, w.getWidth(), 1.0f); g.fillRect (w.getX() + w.getWidth() * (float) i * 0.25f, w.getY(), 1.0f, w.getHeight()); }
        if (! here)
        {
            struct L { const char* n; const char* t; };
            const L steps[] = { { "1", "START opens H4ND in your browser (Chrome or Edge)" }, { "2", "START CAMERA there, then CONNECT and allow it" }, { "3", "Come back here and hold up your open hand" } };
            for (int i = 0; i < 3; ++i)
            {
                const float y = w.getY() + 96.0f + (float) i * 58.0f, a = linked && i < 2 ? 0.35f : 1.0f;
                txt (g, steps[i].n, w.getX() + 60, y, 30.0f, ON().withAlpha (a), 1);
                txt (g, steps[i].t, w.getX() + 104, y - 3, 17.0f, LEG().withAlpha (a), 0);
            }
            txt (g, "The camera picture stays on your computer.", w.getX() + 104, w.getBottom() - 28, 12.0f, LEG().withAlpha (0.5f), 0);
            return;
        }
        const float asp = jlimit (0.5f, 3.0f, look.p.aspect), hh = jmin (w.getHeight(), w.getWidth() / asp), ww = hh * asp;
        const auto pic = Rectangle<float> (ww, hh).withCentre (w.getCentre());
        const bool frozen = p->player.frozen.load();
        static const int bones[][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 0, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 5, 9 }, { 9, 10 }, { 10, 11 }, { 11, 12 }, { 9, 13 }, { 13, 14 }, { 14, 15 }, { 15, 16 }, { 13, 17 }, { 0, 17 }, { 17, 18 }, { 18, 19 }, { 19, 20 } };
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (w.getSmallestIntegerContainer());
        for (int k = 0; k < look.p.frame.n; ++k)
        {
            if (look.p.lmCount[(size_t) k] < 21) continue;
            const Colour c = frozen ? Colour (0xffdff7ff) : k == 0 ? ON() : ACC();
            auto at = [&] (int i) { return Point<float> (pic.getX() + pic.getWidth() * look.p.lm[(size_t) k][(size_t) i * 2], pic.getY() + pic.getHeight() * look.p.lm[(size_t) k][(size_t) i * 2 + 1]); };
            Path path; for (auto& b : bones) { path.startNewSubPath (at (b[0])); path.lineTo (at (b[1])); }
            for (auto [wd, al] : { std::pair (13.0f, 0.10f), { 7.0f, 0.22f }, { 2.4f, 0.95f } }) { g.setColour (c.withAlpha (al)); g.strokePath (path, PathStrokeType (wd, PathStrokeType::curved, PathStrokeType::rounded)); }
            for (int i : { 4, 8, 12, 16, 20 }) { g.setColour (Colours::white); g.fillEllipse (Rectangle<float> (8, 8).withCentre (at (i))); }
        }
        const auto notes = p->player.notesNow();
        const String chord = String::fromUTF8 (h4nd::chordName (notes).c_str());
        if (chord.isNotEmpty()) txt (g, chord, w.getX() + 20, w.getBottom() - 20, 40.0f, Colours::white, 1);
        if (frozen) txt (g, "FROZEN", w.getRight() - 18, w.getBottom() - 22, 18.0f, Colour (0xffdff7ff), 1, Justification::right, 2.0f);
    }
};
