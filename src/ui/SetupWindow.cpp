/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#include "../MixMap.h"
#include "../ClockIn.h"
#include "CityWindow.h"
#include "Views.h"
#include "Hologram.h"
#include "Light.h"
#include "SetupWindow.h"
#include "StartScreen.h"

using namespace setupui;

/* ------------------------------------------------------------------------------ the look --- */
namespace
{
    Font type (float px, bool bold = true) { return theme::font (10.0f, bold).withPointHeight (px); }
    Font spaced (float px, float kern) { auto f = type (px); f.setExtraKerningFactor (kern); return f; }
    Colour soft()  { return theme::graphite() ? Colour (0xff9ba1a5) : Colour (0xff84939a); }
    Colour edge()  { return theme::GLOW.withMultipliedSaturation (0.75f).withMultipliedBrightness (0.33f); }
    Colour ice()   { return theme::GLOW.interpolatedWith (Colours::white, 0.55f); }

    void text (Graphics& g, const String& t, Rectangle<float> r, Font f, Colour c, Justification j = Justification::centredLeft)
    { g.setFont (f); g.setColour (c); g.drawText (t, r, j, true); }

    /* light around a lit part; it runs out inside the space the control keeps for it */
    void halo (Graphics& g, Rectangle<float> r, Colour c, float strength = 1.0f)
    {
        if (theme::calm()) strength *= 0.35f;
        for (int k = 6; k >= 1; --k) { g.setColour (c.withAlpha (0.045f * strength)); g.drawRect (r.expanded ((float) k), (float) k * 2.0f); }
    }
    void lit (Graphics& g, Rectangle<float> r)
    {
        g.setGradientFill (ColourGradient (theme::GLOW.withMultipliedSaturation (0.85f).withMultipliedBrightness (0.76f), r.getCentreX(), r.getCentreY(),
                                           theme::GLOW.withMultipliedSaturation (0.95f).withMultipliedBrightness (0.42f), r.getX(), r.getBottom(), true));
        g.fillRect (r);
        g.setColour (theme::GLOW.interpolatedWith (Colours::white, 0.3f).withAlpha (0.85f));
        g.drawRect (r, 1.0f);
    }
    void neonText (Graphics& g, const String& t, Rectangle<float> r, Font f)
    {
        const float k0 = theme::calm() ? 0.35f : 1.0f;
        for (float rad : { 9.0f, 6.0f, 3.5f, 1.5f })
            for (int i = 0; i < 12; ++i)
            {
                const float a = (float) i * MathConstants<float>::twoPi / 12.0f;
                text (g, t, r.translated (std::cos (a) * rad, std::sin (a) * rad), f, theme::GLOW.withAlpha (k0 * (rad > 5 ? 0.018f : 0.045f)));
            }
        text (g, t, r, f, theme::GLOW.interpolatedWith (Colours::white, 0.85f));
    }
    Path cutPanel (Rectangle<float> r, float c)
    {
        Path p;
        p.startNewSubPath (r.getX(), r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c);
        p.lineTo (r.getRight(), r.getBottom()); p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.closeSubPath();
        return p;
    }

    /* ---------------------------------------------------------------------- the controls --- */
    constexpr int room = 8;       /* every control keeps this much around itself for its light */
    struct Ctl : Component
    {
        Ctl() { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); setRepaintsOnMouseActivity (true); }
        Rectangle<float> face() const { return getLocalBounds().reduced (room).toFloat(); }
        void size (int w, int h = 35) { setSize (w + 2 * room, h + 2 * room); }
        std::function<void()> after;
        virtual int count() const { return 0; }            /* tests */
        virtual int chosen() const { return -1; }
        virtual void press (int) {}
    };

    struct Seg : Ctl
    {
        struct Item { String name; bool can = true; };
        Seg (std::vector<Item> i, int on, std::function<void (int)> f) : items (std::move (i)), sel (on), pick (std::move (f))
        {
            float w = 58.0f;
            for (auto& x : items) w = jmax (w, GlyphArrangement::getStringWidth (type (14), x.name) + 26.0f);
            one = (int) w;
            size (one * (int) items.size());
        }
        Rectangle<float> cell (int i) const { return face().withWidth ((float) one).translated ((float) (i * one), 0); }
        void paint (Graphics& g) override
        {
            g.setColour (theme::WELL); g.fillRect (face());
            g.setColour (edge()); g.drawRect (face(), 1.0f);
            const int over = isMouseOver() ? ((int) getMouseXYRelative().x - room) / one : -1;
            for (int i = 0; i < (int) items.size(); ++i)
            {
                if (i > 0) { g.setColour (edge().withAlpha (0.6f)); g.fillRect (cell (i).withWidth (1.0f)); }
                if (i != sel) text (g, items[(size_t) i].name, cell (i), type (14), items[(size_t) i].can ? (i == over ? theme::TEXT : soft()) : soft().withAlpha (0.35f), Justification::centred);
            }
            if (isPositiveAndBelow (sel, (int) items.size())) { halo (g, cell (sel), theme::GLOW); lit (g, cell (sel)); text (g, items[(size_t) sel].name, cell (sel), type (14), Colours::white, Justification::centred); }
        }
        void mouseMove (const MouseEvent&) override { repaint(); }
        void mouseDown (const MouseEvent& e) override { if (face().contains (e.position)) press (((int) e.position.x - room) / one); }
        int count() const override { return (int) items.size(); }
        int chosen() const override { return sel; }
        void press (int i) override { if (isPositiveAndBelow (i, (int) items.size()) && items[(size_t) i].can && i != sel) { sel = i; repaint(); pick (i); if (after) after(); } }
        std::vector<Item> items; int sel, one = 60; std::function<void (int)> pick;
    };

    struct Switch : Ctl
    {
        Switch (bool o, std::function<void (bool)> f) : on (o), set (std::move (f)) { size (100, 27); }
        void paint (Graphics& g) override
        {
            auto r = face(); auto sw = r.withWidth (56.0f).reduced (0, 0.5f);
            if (on) halo (g, sw, theme::GLOW, 0.6f);
            g.setColour (on ? theme::GLOW.withMultipliedBrightness (0.24f) : theme::WELL); g.fillRect (sw);
            g.setColour (on ? theme::GLOW.withMultipliedBrightness (0.7f) : edge().withMultipliedSaturation (0.5f)); g.drawRect (sw, 1.0f);
            auto knob = sw.reduced (3.0f).withWidth (22.0f);
            if (on) knob.setX (sw.getRight() - 25.0f);
            if (on) { g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.95f), knob.getCentreX(), knob.getCentreY(), theme::GLOW.withMultipliedBrightness (0.92f), knob.getX() - 4, knob.getY() - 4, true)); }
            else g.setColour (soft().withMultipliedBrightness (isMouseOver() ? 0.7f : 0.42f));
            g.fillRect (knob);
            text (g, on ? "ON" : "OFF", r.withTrimmedLeft (68.0f), type (13), on ? ice() : soft());
        }
        void mouseDown (const MouseEvent&) override { press (0); }
        int count() const override { return 1; }
        int chosen() const override { return on ? 1 : 0; }
        void press (int) override { on = ! on; repaint(); set (on); if (after) after(); }
        bool on; std::function<void (bool)> set;
    };

    struct Push : Ctl
    {
        Push (const String& t, std::function<void()> f, bool r = false, bool can = true) : name (t), go (std::move (f)), red (r)
        { setEnabled (can); size (jmax (122, (int) GlyphArrangement::getStringWidth (spaced (14, 0.05f), t) + 34)); }
        void paint (Graphics& g) override
        {
            const auto c = (red ? theme::REC : theme::GLOW).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f);
            const bool hot = isEnabled() && isMouseOver();
            if (hot) halo (g, face(), c, 0.7f);
            g.setColour (theme::WELL); g.fillRect (face());
            g.setColour (c.withMultipliedAlpha (hot ? 0.26f : 0.09f)); g.fillRect (face());
            g.setColour (c.withMultipliedAlpha (hot ? 0.95f : 0.55f)); g.drawRect (face(), 1.0f);
            text (g, name, face(), spaced (14, 0.05f), c.interpolatedWith (Colours::white, 0.4f).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f), Justification::centred);
        }
        void mouseDown (const MouseEvent&) override { if (isEnabled()) { go(); if (after) after(); } }
        String name; std::function<void()> go; bool red;
    };

    struct Pushes : Ctl      /* several in a row */
    {
        explicit Pushes (std::vector<std::pair<String, std::function<void()>>> v)
        {
            int x = 0;
            for (auto& [n, f] : v) { auto* b = all.add (new Push (n, f)); b->setSize (84 + 2 * room, b->getHeight()); b->setTopLeftPosition (x, 0); addAndMakeVisible (b); x += 84 + 8; }
            setSize (x - 8 + 2 * room, 35 + 2 * room);
        }
        OwnedArray<Push> all;
    };

    struct Drop : Ctl
    {
        Drop (const String& t, std::function<PopupMenu()> m) : now (t), menu (std::move (m)) { size (332); }
        void paint (Graphics& g) override
        {
            g.setColour (theme::WELL); g.fillRect (face());
            g.setColour (isMouseOver() ? theme::GLOW.withAlpha (0.7f) : edge()); g.drawRect (face(), 1.0f);
            text (g, now, face().withTrimmedLeft (14).withTrimmedRight (36), type (14), theme::TEXT);
            const auto c = face().removeFromRight (32).getCentre();
            Path p; p.addTriangle (c.x - 5, c.y - 3, c.x + 5, c.y - 3, c.x, c.y + 4);
            g.setColour (theme::GLOW.withMultipliedBrightness (0.85f)); g.fillPath (p);
        }
        void mouseDown (const MouseEvent&) override
        {
            menu().showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (332), [sp = Component::SafePointer<Drop> (this)] (int r) { if (r != 0 && sp != nullptr && sp->after) sp->after(); });
        }
        String now; std::function<PopupMenu()> menu;
    };

    struct Pick : Ctl        /* one of a few, each on its own line */
    {
        Pick (StringArray n, int on, std::function<void (int)> f) : names (std::move (n)), sel (on), pick (std::move (f)) { size (300, names.size() * 33); }
        Rectangle<float> line (int i) const { return face().withHeight (33.0f).translated (0, (float) i * 33.0f); }
        void paint (Graphics& g) override
        {
            for (int i = 0; i < names.size(); ++i)
            {
                const auto l = line (i); const auto c = Point<float> (l.getX() + 10.0f, l.getCentreY());
                Path d; d.addQuadrilateral (c.x, c.y - 8, c.x + 8, c.y, c.x, c.y + 8, c.x - 8, c.y);
                if (i == sel)
                {
                    for (int k = 5; k >= 1; --k) { g.setColour (theme::GLOW.withAlpha (theme::calm() ? 0.02f : 0.07f)); g.strokePath (d, PathStrokeType ((float) k * 2.4f)); }
                    g.setColour (ice()); g.fillPath (d);
                }
                else { g.setColour (theme::WELL); g.fillPath (d); g.setColour (edge().brighter (0.5f)); g.strokePath (d, PathStrokeType (1.0f)); }
                text (g, names[i], l.withTrimmedLeft (30), type (14.5f), i == sel ? theme::TEXT : soft().brighter (0.15f));
            }
        }
        void mouseDown (const MouseEvent& e) override { press (((int) e.position.y - room) / 33); }
        int count() const override { return names.size(); }
        int chosen() const override { return sel; }
        void press (int i) override { if (isPositiveAndBelow (i, names.size()) && i != sel) { sel = i; repaint(); pick (i); if (after) after(); } }
        StringArray names; int sel; std::function<void (int)> pick;
    };

    struct Info : Ctl        /* only says something, with a lamp */
    {
        Info (const String& t, bool o) : said (t), on (o) { size (jlimit (80, 420, (int) GlyphArrangement::getStringWidth (type (14), t) + 26), 27); setInterceptsMouseClicks (false, false); }
        void paint (Graphics& g) override
        {
            auto r = face(); const auto lamp = Rectangle<float> (8, 8).withCentre ({ r.getRight() - 6, r.getCentreY() });
            if (on) halo (g, lamp, theme::GLOW, 0.6f);
            g.setColour (on ? ice() : soft().withAlpha (0.35f)); g.fillRect (lamp);
            text (g, said, r.withTrimmedRight (20), type (14), on ? theme::TEXT : soft(), Justification::centredRight);
        }
        String said; bool on;
    };

    struct Names : Ctl       /* a list of devices in two columns, each with its lamp */
    {
        explicit Names (std::vector<std::pair<String, bool>> n) : names (std::move (n)) { size (300, jmax (1, ((int) names.size() + 1) / 2) * 29); setInterceptsMouseClicks (false, false); }
        void paint (Graphics& g) override
        {
            const float w = face().getWidth() / 2.0f;
            for (int i = 0; i < (int) names.size(); ++i)
            {
                auto r = Rectangle<float> (face().getX() + (float) (i % 2) * w, face().getY() + (float) (i / 2) * 29.0f, w - 14.0f, 29.0f);
                const auto lamp = Rectangle<float> (8, 8).withCentre ({ r.getX() + 6, r.getCentreY() });
                const bool on = names[(size_t) i].second;
                if (on) halo (g, lamp, theme::GLOW, 0.6f);
                g.setColour (on ? ice() : soft().withAlpha (0.35f)); g.fillRect (lamp);
                text (g, names[(size_t) i].first, r.withTrimmedLeft (24), type (14), on ? theme::TEXT : soft());
            }
        }
        std::vector<std::pair<String, bool>> names;
    };

    /* a row per MIDI port: its name, what it does right now, and its switches */
    struct PortRows : Ctl, private Timer
    {
        struct Row { String name, what; int use = 0; bool lit = false; int hide = 0; };   /* hide: switches that mean nothing here */
        PortRows (std::vector<String> chips, std::function<std::vector<Row>()> l, std::function<void (const String&, int)> f)
            : names (std::move (chips)), look (std::move (l)), set (std::move (f)) { rows = look(); size (640, jmax (1, (int) rows.size()) * rowH - 8); startTimer (500); }
        static constexpr int rowH = 50, chipW = 76;
        Rectangle<float> line (int i) const { return face().withHeight ((float) rowH - 8.0f).translated (0, (float) (i * rowH)); }
        Rectangle<float> chip (int i, int k) const { auto r = line (i); return Rectangle<float> ((float) chipW, 27.0f).withCentre ({ r.getRight() - ((float) names.size() - (float) k - 0.5f) * (float) (chipW + 6) + 3.0f, r.getCentreY() }); }
        void timerCallback() override
        {
            auto n = look(); bool same = n.size() == rows.size();
            for (size_t i = 0; same && i < n.size(); ++i) same = n[i].name == rows[i].name;
            if (! same) return;                      /* (a port more or less: the page is made again when it is opened) */
            for (size_t i = 0; i < n.size(); ++i) if (n[i].what != rows[i].what || n[i].use != rows[i].use || n[i].lit != rows[i].lit) { rows = std::move (n); repaint(); return; }
        }
        void paint (Graphics& g) override
        {
            const auto at = getMouseXYRelative().toFloat();
            for (int i = 0; i < (int) rows.size(); ++i)
            {
                auto& p = rows[(size_t) i];
                auto r = line (i);
                if (i > 0) { g.setColour (edge().withAlpha (0.35f)); g.fillRect (r.withHeight (1.0f).translated (0, -4.0f)); }
                auto t = r.withTrimmedRight ((float) names.size() * (chipW + 6) + 12.0f);
                text (g, p.name, t.removeFromTop (22), type (14), p.use != 0 ? theme::TEXT : soft());
                text (g, p.what, t.withHeight (18), type (12), p.lit ? theme::GLOW : soft());
                for (int k = 0; k < (int) names.size(); ++k)
                {
                    if ((p.hide >> k & 1) != 0) continue;
                    const auto c = chip (i, k); const bool on = (p.use >> k & 1) != 0, over = isMouseOver() && c.contains (at);
                    if (on) { halo (g, c, theme::GLOW, 0.4f); lit (g, c); }
                    else { g.setColour (theme::WELL); g.fillRect (c); g.setColour (over ? theme::GLOW : edge()); g.drawRect (c, 1.0f); }
                    text (g, names[(size_t) k], c, type (13), on ? Colours::white : over ? theme::TEXT : soft(), Justification::centred);
                }
            }
        }
        void mouseMove (const MouseEvent&) override { repaint(); }
        void mouseDown (const MouseEvent& e) override { for (int i = 0; i < (int) rows.size(); ++i) for (int k = 0; k < (int) names.size(); ++k) if ((rows[(size_t) i].hide >> k & 1) == 0 && chip (i, k).contains (e.position)) { press (i * (int) names.size() + k); return; } }
        int count() const override { return rows.empty() ? 0 : 1; }
        int chosen() const override { return rows.empty() ? -1 : rows[0].use & 1; }
        void press (int n) override
        {
            const int i = n / (int) names.size(), k = n % (int) names.size();
            if (! isPositiveAndBelow (i, (int) rows.size())) return;
            set (rows[(size_t) i].name, rows[(size_t) i].use ^ (1 << k));
            rows = look(); repaint(); if (after) after();
        }
        std::vector<String> names; std::function<std::vector<Row>()> look; std::function<void (const String&, int)> set; std::vector<Row> rows;
    };

    std::vector<PortRows::Row> inputRows (Session& s)
    {
        std::vector<PortRows::Row> out;
        const auto master = s.clockMaster();
        for (auto& p : s.midiPorts())
        {
            const bool notes = (p.use & midiuse::notes) != 0, knobs = (p.use & midiuse::knobs) != 0, sync = p.name == master;
            const String tempo = String (p.clock, 1) + " BPM";
            String w;
            if (p.use == 0) w = "off";
            else if (sync) w = p.clock > 0 ? "D4WN follows it: " + tempo : String ("D4WN waits for its clock - does it send one?");
            else if (p.daw) w = "its pads, knobs, PLAY and REC";
            else if (notes) w = p.plays != nullptr ? "plays " + p.plays->getName() + " only" : String ("plays the selected track");
            else if (knobs) w = "knobs and buttons only, no notes";
            if (! sync && p.use != 0 && p.clock > 0) w << "  /  sends a clock: " << tempo;
            out.push_back ({ p.name, w, p.use, sync ? p.clock > 0 : notes && p.plays != nullptr, p.daw ? (int) midiuse::notes : 0 });
        }
        return out;
    }

    std::vector<PortRows::Row> outputRows (Session& s)
    {
        std::vector<PortRows::Row> out;
        for (auto& n : s.midiOutputs()) { const bool on = s.isClockOut (n); out.push_back ({ n, on ? "gets D4WN's tempo, START and STOP" : "no clock", on ? 1 : 0, on }); }
        return out;
    }

    struct Stage : Ctl       /* the hologram on her projector */
    {
        explicit Stage (Hologram& x) : h (x) { size (252, 470); addAndMakeVisible (h); h.setInterceptsMouseClicks (false, false); setInterceptsMouseClicks (false, false); }
        ~Stage() override { removeChildComponent (&h); }
        void resized() override { h.setBounds (face().toNearestInt().reduced (1)); }
        void paint (Graphics& g) override
        {
            const auto r = face();
            g.setGradientFill (ColourGradient (theme::GLOW.withMultipliedBrightness (0.30f), r.getCentreX(), r.getBottom() - 30, theme::WELL, r.getCentreX(), r.getY() + r.getHeight() * 0.35f, true));
            g.fillRect (r);
            g.setColour (theme::LINE_HI); g.drawRect (r, 1.0f);
        }
        void paintOverChildren (Graphics& g) override
        {
            const auto r = face();
            const auto e = Rectangle<float> (150, 22).withCentre ({ r.getCentreX(), r.getBottom() - 26 });
            for (int k = 6; k >= 1; --k) { g.setColour (theme::GLOW.withAlpha (theme::calm() ? 0.02f : 0.05f)); g.drawEllipse (e, (float) k * 2.5f); }
            g.setColour (theme::GLOW.withAlpha (0.8f)); g.drawEllipse (e, 1.3f);
        }
        Hologram& h;
    };

    template <typename T, typename... A> std::function<std::unique_ptr<Component>()> ctl (A... a) { return [a...] { return std::unique_ptr<Component> (new T (a...)); }; }

    struct Began { bool graphite = theme::graphite(), calm = theme::calm(), holo = Hologram::enabled(), gpu = gpuDrawing(); };
    const Began& began() { static const Began b; return b; }

    Path icon (int p)
    {
        auto svg = [] (const char* d) { return Drawable::parseSVGPath (d); };
        Path x;
        switch (p)
        {
            case audio:       return svg ("M3 12h3l3-7 4 14 3-10 2 3h3");
            case recording:   x.addEllipse (4, 4, 16, 16); x.addEllipse (10, 10, 4, 4); return x;
            case plugins:     return svg ("M9 3v5M15 3v5M6 8h12v4a6 6 0 0 1-12 0zM12 18v3");
            case controllers: return svg ("M3 6h18v12h-18zM8 6v7M12 6v7M16 6v7");
            case songs:       return svg ("M3 6h6l2 2h10v11h-18z");
            case look:        x = svg ("M2 12C6 6 9 5.5 12 5.5S18 6 22 12C18 18 15 18.5 12 18.5S6 18 2 12z"); x.addEllipse (9.4f, 9.4f, 5.2f, 5.2f); return x;
            default:          x = svg ("M5 21C5 15 8 13 12 13s7 2 7 8"); x.addEllipse (8.6f, 3.6f, 6.8f, 6.8f); return x;
        }
    }
    constexpr const char* pageNames[] = { "AUDIO", "RECORDING", "PLUGINS", "CONTROLLERS", "SONGS", "LOOK", "HOLOGRAM" };
    constexpr const char* pageSubs[]  = { "sound card, stop, panic", "MIDI timing, learned knobs", "find, open, windows", "keyboards, MIDI in and out", "where they are saved", "size, colour, graphics", "what she does, the tour" };
    constexpr const char* pageIntro[] = { "Everything between D4WN and your speakers.", "What you play lands where you played it.", "Your synths, drums and effects.",
                                          "Keyboards, pads and knobs, and what they do.", "Where your work lives on this computer.", "Easy to read, easy on the eyes, easy on the computer.",
                                          "She lives in the inspector. Tell her how to behave." };
    constexpr int headH = 76, footH = 44, navW = 262, navRow = 67;
}

namespace setupui
{
    void rememberStart() { began(); }
    bool restartPending()
    {
        const auto& b = began();
        return theme::graphiteNext() != b.graphite || theme::calmNext() != b.calm || Hologram::enabledNext() != b.holo || gpuDrawing() != b.gpu;
    }
}

/* ------------------------------------------------------------------------------ the parts of the window --- */
struct SetupWindow::Chrome : Component      /* everything that stands still, kept as a picture */
{
    Chrome() { setInterceptsMouseClicks (false, false); setBufferedToImage (true); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto shape = cutPanel (r.reduced (0.5f), 28.0f);
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape);
        g.setGradientFill (ColourGradient (theme::COAT_HI, 0, 0, theme::BG, r.getWidth() * 0.6f, r.getHeight(), false));
        g.fillRect (r);
        const auto head = r.withHeight ((float) headH);
        g.setGradientFill (ColourGradient (theme::COAT_HI.brighter (0.06f), 0, 0, theme::COAT, 0, (float) headH, false)); g.fillRect (head);
        g.setColour (theme::BG.withAlpha (0.6f));
        g.fillRect (0.0f, (float) headH, (float) navW, r.getHeight() - headH);
        g.fillRect (r.withTrimmedTop (r.getHeight() - footH));
        g.setColour (theme::LINE_HI);
        g.fillRect ((float) navW, (float) headH, 1.0f, r.getHeight() - headH - footH);
        g.fillRect (0.0f, r.getHeight() - footH, r.getWidth(), 1.0f);
        neonText (g, "SETUP", { 28, 8, 260, (float) headH - 14 }, spaced (30, 0.2f));
        if (! theme::calm())   /* its light on the panel below */
        {
            ColourGradient c (Colour (0x165b2bd0), 0, 0, Colour (0x1619c6e6), r.getWidth(), 0, false); c.addColour (0.25, Colour (0x18d8364f)); c.addColour (0.55, Colour (0x20ff9a2e));
            g.setGradientFill (c);
            for (float k : { 3.0f, 6.0f, 10.0f }) g.fillRect (0.0f, (float) headH, r.getWidth(), k);
        }
        theme::dawnLine (g, { 0, (float) headH - 2, r.getWidth(), 2 });
        for (uint32 i = 0; i < 9; ++i) theme::dust (g, Rectangle<float> (r.getWidth() / 3, r.getHeight() / 3).translated ((float) (i % 3) * r.getWidth() / 3, (float) (i / 3) * r.getHeight() / 3), 9100 + i, 0.8f);
        g.setColour (Colours::black.withAlpha (0.07f));
        for (float y = 2; y < r.getHeight(); y += 3.0f) g.fillRect (0.0f, y, r.getWidth(), 1.0f);
        g.setColour (theme::GLOW.withMultipliedSaturation (0.75f).withMultipliedBrightness (0.45f));
        g.strokePath (shape, PathStrokeType (1.4f));
    }
};

struct SetupWindow::Nav : Component
{
    explicit Nav (SetupWindow& x) : w (x) { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); setRepaintsOnMouseActivity (true); }
    int row() const { return jmin (navRow, (getHeight() - 20) / numPages); }
    void paint (Graphics& g) override
    {
        const int h = row(), over = isMouseOver() ? (getMouseXYRelative().y - 16) / h : -1;
        for (int i = 0; i < numPages; ++i)
        {
            auto r = Rectangle<float> (1, 16.0f + (float) (i * h), (float) getWidth() - 1, (float) h);
            const bool on = i == w.current && w.search.isEmpty();
            if (on)
            {
                g.setGradientFill (ColourGradient (theme::GLOW.withMultipliedBrightness (0.38f), r.getX(), 0, theme::GLOW.withMultipliedBrightness (0.38f).withAlpha (0.0f), r.getRight(), 0, false)); g.fillRect (r);
                for (int k = 6; k >= 1; --k) { g.setColour (theme::GLOW.withAlpha (theme::calm() ? 0.02f : 0.07f)); g.fillRect (r.withWidth (4.0f + (float) k * 2.5f)); }
                g.setColour (ice()); g.fillRect (r.withWidth (4.0f));
            }
            else if (i == over) { g.setColour (theme::GLOW.withAlpha (0.06f)); g.fillRect (r); }
            auto p = icon (i);
            p.applyTransform (AffineTransform::translation (24.0f, r.getCentreY() - 12.0f));
            g.setColour (on ? ice() : theme::GLOW.withMultipliedSaturation (0.55f).withMultipliedBrightness (0.58f));
            g.strokePath (p, PathStrokeType (1.6f));
            text (g, pageNames[i], { 63, r.getCentreY() - 21, 194, 23 }, spaced (15.5f, 0.07f), on ? Colours::white : theme::TEXT.withAlpha (0.82f));
            text (g, pageSubs[i], { 63, r.getCentreY() + 1, 194, 19 }, type (12.5f, false), on ? ice().withAlpha (0.85f) : soft());
        }
    }
    void mouseMove (const MouseEvent&) override { repaint(); }
    void mouseDown (const MouseEvent& e) override { const int i = (e.y - 16) / row(); if (e.y >= 16 && i < numPages) w.show (i); }
    SetupWindow& w;
};

struct SetupWindow::CloseX : Component
{
    explicit CloseX (SetupWindow& x) : w (x) { setRepaintsOnMouseActivity (true); setMouseClickGrabsKeyboardFocus (false); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::REC.withAlpha (isMouseOver() ? 0.35f : 0.07f)); g.fillRect (r);
        g.setColour (theme::REC.withAlpha (isMouseOver() ? 1.0f : 0.5f)); g.drawRect (r, 1.0f);
        const auto c = r.reduced (12.0f);
        g.setColour (theme::REC.interpolatedWith (Colours::white, 0.2f));
        g.drawLine ({ c.getTopLeft(), c.getBottomRight() }, 2.0f); g.drawLine ({ c.getTopRight(), c.getBottomLeft() }, 2.0f);
    }
    void mouseDown (const MouseEvent&) override { w.close(); }
    SetupWindow& w;
};

struct SetupWindow::Sheet : Component       /* one page (or what the search found) */
{
    struct Put { Rectangle<int> text; String title, hint; };
    struct Box { Rectangle<int> r; int n; String title; };
    Sheet() { setInterceptsMouseClicks (false, true); }
    void lay (const std::vector<Page>& pages, int width, bool found, std::function<void()> after, Component* stage)
    {
        int y = 20; const int L = 28, R = width - 30;
        for (auto& p : pages)
        {
            heads.push_back ({ { L, y, R - L, 26 }, p.name, found ? String() : p.intro });
            y += found ? 38 : 64;
            int left = L, n = 0;
            if (stage != nullptr && ! found) { stageC.reset (stage); addAndMakeVisible (stage); stage->setTopLeftPosition (L - room, y - room); left = L + stage->getWidth() - 2 * room + 18; }
            int halfY = 0, halfH = 0; bool second = false;
            for (auto& c : p.cards)
            {
                const bool half = c.half && ! found;
                const int w = half ? (R - left - 16) / 2 : R - left;
                const int x = half && second ? left + w + 16 : left;
                const int top = half && second ? halfY : y;
                int h = 36;
                for (auto& row : c.rows)
                {
                    auto k = row.make();
                    auto* cc = dynamic_cast<Ctl*> (k.get());
                    if (cc != nullptr) { cc->after = after; for (auto* ch : k->getChildren()) if (auto* cp = dynamic_cast<Ctl*> (ch)) cp->after = after; }
                    if (row.wide)
                    {
                        k->setSize (w - 24 + 2 * room - 8, k->getHeight());
                        k->setTopLeftPosition (x + 16 - room, top + h + 8 - room);
                        h += k->getHeight() - 2 * room + 16;
                    }
                    else
                    {
                        const int rh = jmax (55, k->getHeight() - 2 * room + 20);
                        k->setTopLeftPosition (x + w - 16 - k->getWidth() + room, top + h + (rh - k->getHeight()) / 2);
                        texts.push_back ({ { x + 16, top + h + rh / 2 - 21, k->getX() + room - x - 26, 42 }, row.title, row.hint });
                        if (h > 36) rules.push_back ({ x + 1, top + h, w - 2, 1 });
                        h += rh;
                    }
                    addAndMakeVisible (*k);
                    kids.push_back (std::move (k));
                    ++rows;
                }
                h += 1;
                boxes.push_back ({ { x, top, w, h }, ++n, c.title });
                if (half && ! second) { halfY = y; halfH = h; second = true; continue; }
                if (half) { h = jmax (h, halfH); boxes[boxes.size() - 1].r.setHeight (h); boxes[boxes.size() - 2].r.setHeight (h); second = false; }
                y = top + h + 16;
            }
            if (stageC != nullptr) y = jmax (y, stageC->getBottom() - room + 16);
            y += found ? 6 : 0;
        }
        if (rows == 0) { heads.push_back ({ { L, y, R - L, 26 }, "NOTHING FOUND", "Try another word: buffer, knob, size, folder ..." }); y += 64; }
        setSize (width, y + 4);
    }
    void paint (Graphics& g) override
    {
        for (auto& h : heads) { text (g, h.title, h.text.toFloat(), spaced (21, 0.08f), theme::TEXT); text (g, h.hint, h.text.translated (0, 25).withHeight (22).toFloat(), type (14, false), soft()); }
        for (auto& b : boxes)
        {
            const auto r = b.r.toFloat();
            g.setColour (theme::COAT.withAlpha (0.85f)); g.fillRect (r);
            g.setGradientFill (ColourGradient (theme::GLOW.withMultipliedBrightness (0.17f), r.getX(), 0, theme::COAT, r.getX() + 420, 0, false)); g.fillRect (r.withHeight (36));
            g.setColour (theme::LINE_HI); g.fillRect (r.getX(), r.getY() + 35, r.getWidth(), 1.0f); g.drawRect (r, 1.0f);
            text (g, String (b.n).paddedLeft ('0', 2), { r.getX() + 14, r.getY(), 28, 35 }, spaced (14, 0.08f), theme::WARN);
            text (g, b.title, { r.getX() + 44, r.getY(), r.getWidth() - 50, 35 }, spaced (14, 0.12f), theme::GLOW.interpolatedWith (Colours::white, 0.35f));
        }
        g.setColour (theme::LINE);
        for (auto& l : rules) g.fillRect (l);
        for (auto& t : texts)
        {
            const auto r = t.text.toFloat();
            text (g, t.title, r.withHeight (22), type (15), theme::TEXT);
            text (g, t.hint, r.withTrimmedTop (22).withHeight (19), type (12.5f, false), soft());
        }
    }
    std::vector<Put> heads, texts; std::vector<Box> boxes; std::vector<Rectangle<int>> rules;
    std::vector<std::unique_ptr<Component>> kids;
    std::unique_ptr<Component> stageC;
    int rows = 0;
};

/* ------------------------------------------------------------------------------ the window --- */
SetupWindow::SetupWindow (Session& x, Hooks h) : s (x), hooks (std::move (h))
{
    setName ("SETUP");
    setOpaque (false);
    setWantsKeyboardFocus (true);
    chrome = std::make_unique<Chrome>(); addAndMakeVisible (*chrome);
    nav = std::make_unique<Nav> (*this); addAndMakeVisible (*nav);
    closeX = std::make_unique<CloseX> (*this); addAndMakeVisible (*closeX);
    addAndMakeVisible (view);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (9);
    view.setWantsKeyboardFocus (false);
    addAndMakeVisible (search);
    search.setFont (type (14));
    search.setIndents (12, 9);
    search.setTextToShowWhenEmpty ("Find a setting ...", soft());
    search.setColour (TextEditor::backgroundColourId, theme::WELL);
    search.setColour (TextEditor::outlineColourId, edge());
    search.setColour (TextEditor::focusedOutlineColourId, theme::GLOW.withAlpha (0.7f));
    search.setColour (TextEditor::textColourId, theme::TEXT);
    search.onTextChange = [this] { rebuild(); view.setViewPosition (0, 0); nav->repaint(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) close(); else { search.clear(); grabKeyboardFocus(); } };
    dm().addChangeListener (this);
    setSize (1080, 760);
    startTimer (500);
}

SetupWindow::~SetupWindow()
{
    dm().removeChangeListener (this);
    view.setViewedComponent (nullptr, false);
    sheet.reset();
}

AudioDeviceManager& SetupWindow::dm() const { return s.engine.getDeviceManager().deviceManager; }

void SetupWindow::open (Component& over, int p)
{
    owner = &over;
    const auto a = over.getScreenBounds();
    setBounds (a.withSizeKeepingCentre (jmin (1080, a.getWidth() - 16), jmin (760, a.getHeight() - 16)));
    addToDesktop (ComponentPeer::windowIsTemporary, nullptr);
    show (p);
    setVisible (true);
    toFront (true);
    timerCallback();
    grabKeyboardFocus();
}

void SetupWindow::show (int p)
{
    current = jlimit (0, numPages - 1, p);
    search.setText ({}, false);
    rebuild();
    view.setViewPosition (0, 0);
    nav->repaint();
}

void SetupWindow::find (const String& t) { search.setText (t, true); }

void SetupWindow::close()
{
    if (closing) return;
    closing = true;
    stopTimer();
    setVisible (false);
    if (hooks.closed) hooks.closed();   /* the owner deletes this window once the click is over */
}

void SetupWindow::leaveFor (std::function<void()> f) { close(); MessageManager::callAsync (std::move (f)); }

void SetupWindow::later()
{
    if (pending || closing) return;
    pending = true;
    MessageManager::callAsync ([sp = Component::SafePointer<SetupWindow> (this)] { if (sp != nullptr) { sp->pending = false; if (! sp->closing) sp->rebuild(); } });
}

void SetupWindow::rebuild()
{
    const auto at = view.getViewPosition();
    std::vector<Page> pages;
    const auto words = StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
    const bool found = ! search.isEmpty();
    if (! found) pages.push_back (build (current));
    else
        for (int i = 0; i < numPages; ++i)
        {
            auto p = build (i);
            Page q { p.name, p.sub, p.intro, {} };
            for (auto& c : p.cards)
            {
                Card k { c.title, {}, false };
                for (auto& r : c.rows)
                {
                    const auto all = (p.name + " " + c.title + " " + r.title + " " + r.hint + " " + r.words).toLowerCase();
                    bool ok = true;
                    for (auto& w : words) ok = ok && all.contains (w);
                    if (ok) k.rows.push_back (r);
                }
                if (! k.rows.empty()) q.cards.push_back (std::move (k));
            }
            if (! q.cards.empty()) pages.push_back (std::move (q));
        }
    Component* stage = nullptr;
    view.setViewedComponent (nullptr, false);
    sheet.reset();
    if (! found && current == hologram)
    {
        if (holo == nullptr) { holo = std::make_unique<Hologram> (s); holo->guide = true; }
        stage = new Stage (*holo);
    }
    auto next = std::make_unique<Sheet>();
    next->lay (pages, view.getWidth(), found, [this] { later(); }, stage);
    shownRows = next->rows;
    sheet = std::move (next);
    view.setViewedComponent (sheet.get(), false);
    view.setViewPosition (at);
    timerCallback();
}

void SetupWindow::resized()
{
    auto r = getLocalBounds();
    chrome->setBounds (r);
    auto head = r.removeFromTop (headH);
    closeX->setBounds (head.getRight() - 70, 19, 36, 36);
    search.setBounds (closeX->getX() - 306, 19, 290, 36);
    r.removeFromBottom (footH);
    nav->setBounds (r.removeFromLeft (navW));
    view.setBounds (r.withTrimmedLeft (1).withTrimmedRight (2));
    if (sheet != nullptr) rebuild();
}

/* the foot: what the sound card does now, and what still waits */
void SetupWindow::paintOverChildren (Graphics& g)
{
    const auto f = getLocalBounds().removeFromBottom (footH).toFloat();
    const bool bad = error.isNotEmpty();
    const auto lamp = Rectangle<float> (8, 8).withCentre ({ 46, f.getCentreY() });
    halo (g, lamp, bad ? theme::REC : theme::GLOW, 0.6f);
    g.setColour (bad ? theme::REC : ice()); g.fillRect (lamp);
    text (g, status, f.withTrimmedLeft (62).withTrimmedRight (330), spaced (12.5f, 0.07f), bad ? theme::REC : soft());
    const bool wait = restartPending();
    text (g, wait ? "Restart D4WN to see all of it" : "Esc closes this window", f.withTrimmedRight (30), type (13, false), wait ? theme::WARN : soft(), Justification::centredRight);
}

void SetupWindow::timerCallback()
{
    /* above plugin windows while D4WN is in front, but never above other programs */
   #if ! JUCE_LINUX
    if (isOnDesktop() && ! closing) if (const bool top = Process::isForegroundProcess(); top != onTop) { onTop = top; setAlwaysOnTop (top); }
   #endif
    String t = "NO SOUND CARD OPEN";
    if (auto* d = dm().getCurrentAudioDevice())
        t = "OUT " + String (roundToInt (1000.0 * s.engine.getDeviceManager().getOutputLatencySeconds())) + " ms   /   " + String (d->getCurrentSampleRate() / 1000.0, 1).replace (".0", "")
          + " kHz   /   " + String (d->getCurrentBufferSizeSamples()) + " SAMPLES";
    if (error.isNotEmpty()) t = error;
    if (t != status) { status = t; repaint(); }
}

bool SetupWindow::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { close(); return true; }
    if (k == KeyPress ('f', ModifierKeys::commandModifier, 0)) { search.grabKeyboardFocus(); return true; }
    if (k == KeyPress::upKey || k == KeyPress::downKey) { show ((current + (k == KeyPress::upKey ? numPages - 1 : 1)) % numPages); return true; }
    return hooks.key && hooks.key (k);   /* Space plays, here too */
}

void SetupWindow::mouseDown (const MouseEvent& e) { if (e.y < headH) dragger.startDraggingComponent (this, e); }
void SetupWindow::mouseDrag (const MouseEvent& e) { if (e.getMouseDownY() < headH && isOnDesktop()) dragger.dragComponent (this, e, nullptr); }

/* a page lets the mouse through where there is no control on it, so the wheel over a text or beside a card came here and not to the page: it only scrolled over a button */
void SetupWindow::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (! view.useMouseWheelMoveIfNeeded (e.getEventRelativeTo (&view), w)) Component::mouseWheelMove (e, w); }

bool SetupWindow::setDevice (std::function<void (AudioDeviceManager::AudioDeviceSetup&)> change)
{
    /* a driver that crashes while it opens: the next start sees this file and uses the default device (see Main.cpp) */
    audioOpeningFile().getParentDirectory().createDirectory();
    audioOpeningFile().replaceWithText ("SETUP window");
    auto u = dm().getAudioDeviceSetup();
    change (u);
    error = dm().setAudioDeviceSetup (u, true);
    audioOpeningFile().deleteFile();
    later();
    return error.isEmpty();
}

/* ------------------------------------------------------------------------------ what is on the pages --- */
Page SetupWindow::build (int id)
{
    Page p { pageNames[id], pageSubs[id], pageIntro[id], {} };
    auto card = [&p] (const String& t, bool half = false) -> Card& { p.cards.push_back ({ t, {}, half }); return p.cards.back(); };
    const String restart ("starts with the next start of D4WN");

    if (id == audio)
    {
        auto& c = card ("SOUND CARD");
        auto* type = dm().getCurrentDeviceTypeObject();
        auto* dev = dm().getCurrentAudioDevice();
        const auto u = dm().getAudioDeviceSetup();
        if (dm().getAvailableDeviceTypes().size() > 1)
        {
            std::vector<Seg::Item> it; int on = -1; auto names = std::make_shared<StringArray>();
            for (auto* t : dm().getAvailableDeviceTypes()) { if (t == type) on = (int) it.size(); it.push_back ({ t->getTypeName() }); names->add (t->getTypeName()); }
            auto pick = [this, names] (int i) { audioOpeningFile().replaceWithText ("SETUP window"); dm().setCurrentAudioDeviceType ((*names)[i], true); audioOpeningFile().deleteFile(); error.clear(); };
            const String hint = names->contains ("ASIO") ? "ASIO is the fastest, if your sound card has it" : "how D4WN talks to the sound card";
            if (names->size() <= 3 && names->joinIntoString ("").length() < 40) c.rows.push_back ({ "Driver", hint, "driver type asio wasapi jack alsa coreaudio", ctl<Seg> (it, on, std::function<void (int)> (pick)) });
            else c.rows.push_back ({ "Driver", hint, "driver type asio wasapi exclusive shared directsound",
                    ctl<Drop> (on >= 0 ? (*names)[on] : String ("none"), std::function<PopupMenu()> ([names, on, pick] { PopupMenu m; for (int i = 0; i < names->size(); ++i) m.addItem ((*names)[i], true, i == on, [pick, i] { pick (i); }); return m; })) });
        }
        if (type != nullptr)
        {
            const bool two = type->hasSeparateInputsAndOutputs();
            auto devices = [this, type, two, u] (bool in) {
                return std::function<PopupMenu()> ([this, type, two, u, in] {
                    PopupMenu m;
                    const auto now = in ? u.inputDeviceName : u.outputDeviceName;
                    for (auto& n : type->getDeviceNames (in))
                        m.addItem (n, true, n == now, [this, n, in, two] { setDevice ([&] (AudioDeviceManager::AudioDeviceSetup& x) {
                            if (in || ! two) { x.inputDeviceName = n; x.useDefaultInputChannels = true; }
                            if (! in || ! two) { x.outputDeviceName = n; x.useDefaultOutputChannels = true; } }); });
                    m.addSeparator();
                    m.addItem ("none", true, now.isEmpty(), [this, in, two] { setDevice ([&] (AudioDeviceManager::AudioDeviceSetup& x) { if (in || ! two) x.inputDeviceName = {}; if (! in || ! two) x.outputDeviceName = {}; }); });
                    return m;
                });
            };
            c.rows.push_back ({ two ? "Output" : "Sound card", two ? "where you hear D4WN" : "in and out", "output speaker headphones device interface", ctl<Drop> (u.outputDeviceName.isEmpty() ? String ("none") : u.outputDeviceName, devices (false)) });
            if (two) c.rows.push_back ({ "Input", "microphone, guitar, hardware synths", "input mic record device interface", ctl<Drop> (u.inputDeviceName.isEmpty() ? String ("none") : u.inputDeviceName, devices (true)) });
        }
        if (dev != nullptr)
        {
            /* the usual values this card can do, and always the one it runs at */
            auto choose = [] (Array<double> can, std::initializer_list<double> usual, double now, int most) {
                std::vector<double> v;
                for (double x : usual) for (double y : can) if (std::abs (x - y) < 0.5) { v.push_back (x); break; }
                if (std::none_of (v.begin(), v.end(), [now] (double x) { return std::abs (x - now) < 0.5; })) { v.push_back (now); std::sort (v.begin(), v.end()); }
                while ((int) v.size() > most) { if (std::abs (v.front() - now) > std::abs (v.back() - now) || std::abs (v.back() - now) < 0.5) v.erase (v.begin()); else v.pop_back(); }
                return v; };
            Array<double> rates = dev->getAvailableSampleRates(), sizes;
            for (int b : dev->getAvailableBufferSizes()) sizes.add (b);
            const auto rv = choose (rates, { 44100, 48000, 88200, 96000, 176400, 192000 }, dev->getCurrentSampleRate(), 6);
            const auto bv = choose (sizes, { 32, 64, 128, 256, 512, 1024, 2048 }, dev->getCurrentBufferSizeSamples(), 6);
            auto items = [] (const std::vector<double>& v, double now, double div, int& on) { std::vector<Seg::Item> it; for (double x : v) { if (std::abs (x - now) < 0.5) on = (int) it.size(); it.push_back ({ String (x / div, div > 1 ? 1 : 0).replace (".0", "") }); } return it; };
            int ron = -1, bon = -1;
            const auto ri = items (rv, dev->getCurrentSampleRate(), 1000.0, ron), bi = items (bv, dev->getCurrentBufferSizeSamples(), 1.0, bon);
            c.rows.push_back ({ "Sample rate", "in kHz - 48 fits almost everything", "khz 44100 48000 96000", ctl<Seg> (ri, ron, std::function<void (int)> ([this, rv] (int i) { setDevice ([&] (AudioDeviceManager::AudioDeviceSetup& x) { x.sampleRate = rv[(size_t) i]; }); })) });
            c.rows.push_back ({ "Buffer", "small: plays faster. Big: runs safer", "latency samples delay crackle dropouts cpu", ctl<Seg> (bi, bon, std::function<void (int)> ([this, bv] (int i) { setDevice ([&] (AudioDeviceManager::AudioDeviceSetup& x) { x.bufferSize = roundToInt (bv[(size_t) i]); }); })) });
            if (dev->hasControlPanel())
                c.rows.push_back ({ "The driver's own panel", "some cards set their buffer only there", "asio control panel buffer", ctl<Push> (String ("OPEN PANEL"), std::function<void()> ([this] { auto* m = &dm(); leaveFor ([m] { if (auto* d = m->getCurrentAudioDevice()) if (d->showControlPanel()) { m->closeAudioDevice(); m->restartLastAudioDevice(); } }); })) });
        }
        c.rows.push_back ({ "Channels and MIDI inputs", "which ins and outs D4WN uses", "channels inputs outputs midi test", ctl<Push> (String ("ALL CHANNELS"), std::function<void()> ([this] { leaveFor (hooks.allAudio); })) });
        auto& st = card ("WHEN YOU STOP", true);
        st.rows.push_back ({ "When you stop", "", "stop playhead return start stay", ctl<Pick> (StringArray { "Back to the start (or the loop's)", "Back to where PLAY began", "Stay where it stopped" }, s.onStopMode(), std::function<void (int)> ([this] (int k) { s.setOnStopMode (k); })), true });
        st.rows.push_back ({ "PLAY or space while it plays", "", "play space pause stay start", ctl<Pick> (StringArray { "The same as STOP", "Back to the start (or the loop's)", "Back to where PLAY began", "Stay where it stopped (pause)" }, s.onPlayMode() + 1, std::function<void (int)> ([this] (int k) { s.setOnPlayMode (k - 1); })), true });
        auto& a = card ("FIRST AID", true);
        a.rows.push_back ({ "It crackles", "restart, safe buffer", "crackle safe audio restart interface noise", ctl<Push> (String ("SAFE AUDIO"), std::function<void()> ([this] {
            /* after a driver got confused (crackle that stays, whatever is picked): close, reopen, a safe buffer */
            int best = 256;
            if (auto* d = dm().getCurrentAudioDevice())
            {
                auto sz = d->getAvailableBufferSizes();
                for (int b : sz) if (b >= 256) { best = b; break; }
                if (! sz.isEmpty() && sz.getLast() < 256) best = sz.getLast();
            }
            auto u2 = dm().getAudioDeviceSetup();
            u2.bufferSize = best;
            dm().closeAudioDevice();
            error = dm().setAudioDeviceSetup (u2, true);
            if (error.isNotEmpty()) dm().restartLastAudioDevice();
            s.say (error.isNotEmpty() ? "Audio: " + error : "Audio restarted with " + String (best) + " samples"); })) });
        a.rows.push_back ({ "A note hangs", "Shift + Esc", "panic all notes off stuck", ctl<Push> (String ("PANIC"), std::function<void()> ([this] { s.panic(); }), true) });
    }
    else if (id == recording)
    {
        auto& c = card ("MIDI TIMING");
        c.rows.push_back ({ "The sound card's delay", "taken off by itself", "latency late early", ctl<Info> (String (roundToInt (1000.0 * s.engine.getDeviceManager().getOutputLatencySeconds())) + " ms", true) });
        const int ex = s.midiTimingExtraMs();
        auto to = [this] (int ms) { return std::function<void()> ([this, ms] { s.setMidiTimingExtraMs (ms); s.say ("MIDI recordings are moved back " + String (roundToInt (s.midiTimingMs())) + " ms now"); }); };
        c.rows.push_back ({ "Notes still land late", "move them earlier, 10 ms a click", "extra ms late timing", ctl<Push> (String ("EARLIER"), to (ex + 10), false, ex < 80) });
        c.rows.push_back ({ "Notes land too early", "move them later, 10 ms a click", "extra ms early timing", ctl<Push> (String ("LATER"), to (ex - 10), false, ex > -40) });
        c.rows.push_back ({ "Your own correction", ex == 0 ? "none" : ex > 0 ? "notes are moved earlier" : "notes are moved later", "extra ms timing zero",
                            ex == 0 ? ctl<Info> (String ("0 ms"), false) : ctl<Push> (String (std::abs (ex)) + " ms: BACK TO 0", to (0)) });
        auto& w = card ("AUDIO TIMING");
        const int aex = s.audioTimingExtraMs();
        auto move = [this] (int ms) { return std::function<void()> ([this, ms] { s.setAudioTimingExtraMs (ms); s.say (ms == 0 ? String ("Audio recordings land where the sound card says") : "Audio recordings land " + String (std::abs (ms)) + (ms > 0 ? " ms earlier now" : " ms later now")); }); };
        w.rows.push_back ({ "Recordings land late", "they should not. Some sound cards tell a wrong delay: move them earlier, 2 ms a click", "extra ms late timing audio latency", ctl<Push> (String ("EARLIER"), move (aex + 2), false, aex < 300) });
        w.rows.push_back ({ "Recordings land too early", "move them later, 2 ms a click", "extra ms early timing audio latency", ctl<Push> (String ("LATER"), move (aex - 2), false, aex > -300) });
        w.rows.push_back ({ "Your own correction", aex == 0 ? "none" : aex > 0 ? "recordings are moved earlier" : "recordings are moved later", "extra ms timing zero audio",
                            aex == 0 ? ctl<Info> (String ("0 ms"), false) : ctl<Push> (String (std::abs (aex)) + " ms: BACK TO 0", move (0)) });
        auto& k = card ("KNOBS");
        k.rows.push_back ({ "Learn a knob", "turn one in a plugin, then one on your controller (L)", "learn midi cc controller", ctl<Push> (String ("LEARN"), std::function<void()> ([this] { leaveFor ([x = &s] { x->startKnobLearn(); }); })) });
        k.rows.push_back ({ "Forget the learned knobs", "of the selected track", "learn forget reset cc", ctl<Push> (String ("FORGET"), std::function<void()> ([this] { s.forgetLearnedKnobs(); })) });
    }
    else if (id == plugins)
    {
        auto& c = card ("YOUR PLUGINS");
        const int n = s.engine.getPluginManager().knownPluginList.getNumTypes();
        c.rows.push_back ({ "Found on this computer", "SWTD plugins come first everywhere", "count list vst3 au", ctl<Info> (String (n) + (n == 1 ? " plugin" : " plugins"), n > 0) });
        if (const int bad = s.engine.getPluginManager().knownPluginList.getBlacklistedFiles().size(); bad > 0)
            c.rows.push_back ({ "Could not be loaded", "they crashed or hung when D4WN looked at them", "missing left out crashed skipped blacklist try again",
                                ctl<Push> (String (bad) + (bad == 1 ? " PLUGIN" : " PLUGINS") + ": SHOW", std::function<void()> ([this] { leaveFor (hooks.plugins); })) });
        c.rows.push_back ({ "Find, hide or remove plugins", "scan folders, by maker", "scan search vst vst3 au lv2 folder blacklist find plugins", ctl<Push> (String ("FIND PLUGINS"), std::function<void()> ([this] { leaveFor (hooks.plugins); })) });
        auto& w = card ("THEIR WINDOWS");
        w.rows.push_back ({ "Open inside D4WN", "off: every plugin gets a window of its own", "docked window float", ctl<Switch> (pluginsDocked(), std::function<void (bool)> ([] (bool on) { setPluginsDocked (on); })) });
        w.rows.push_back ({ "Open a new instrument or effect at once", "when you add it to the song", "instrument open window", ctl<Switch> (openNewInstrument(), std::function<void (bool)> ([] (bool on) { setOpenNewInstrument (on); })) });
    }
    else if (id == controllers)
    {
        auto& c = card ("YOUR CONTROLLER");
        const bool has = s.surfaceName.isNotEmpty();
        c.rows.push_back ({ "Controller", has ? "its knobs follow the selected track" : "plug one in, it sets itself up", "launchkey keyboard pads knobs", ctl<Info> (has ? (s.surfaceAll.isEmpty() ? s.surfaceName : s.surfaceAll.joinIntoString ("  +  ")) : String ("none found"), has) });
        c.rows.push_back ({ "Not there?", "look at the USB ports again", "rescan look again usb", ctl<Push> (String ("LOOK AGAIN"), std::function<void()> ([this] { s.engine.getDeviceManager().rescanMidiDeviceList(); Timer::callAfterDelay (800, [sp = Component::SafePointer<SetupWindow> (this), x = &s] { if (sp == nullptr) return; x->enableInputs(); x->refreshLiveInputs(); sp->later(); }); })) });
        if (has)
        {
            c.rows.push_back ({ "Teach the knobs again", "turn them from left to right", "relearn knobs", ctl<Push> (String ("TEACH"), std::function<void()> ([this] { leaveFor ([x = &s] { x->surfaceRelearn(); }); })) });
            std::vector<std::pair<String, std::function<void()>>> v;
            int w = 1;
            for (auto* t : { "PLAY", "STOP", "REC", "LOOP" }) { v.push_back ({ t, [this, w] { leaveFor ([x = &s, w] { x->teachTransport (w); }); } }); ++w; }
            c.rows.push_back ({ "Teach its transport", "click one, then press it there", "play stop rec loop buttons transport", ctl<Pushes> (v) });
            bool any = false; for (int i = 0; i < 5; ++i) any = any || s.controllerTaught (i);
            if (any) c.rows.push_back ({ "Forget what you taught", "its knobs, PLAY, STOP, REC, LOOP, one by one", "forget unteach unlearn reset clear remove knobs transport play stop rec loop", ctl<Drop> (String ("CHOOSE"), std::function<PopupMenu()> ([this] { return forgetMenu (s); })) });
        }
        if (s.surfaceName.startsWith ("Launchkey")) c.rows.push_back ({ "Launchkey: DAW mode", "switch it on again", "launchkey daw", ctl<Push> (String ("SWITCH ON"), std::function<void()> ([this] { s.launchkeyHandshake(); })) });
        c.rows.push_back ({ "MIDI monitor", "shows what arrives, in the help line", "midi monitor debug", ctl<Switch> (s.midiMonitor, std::function<void (bool)> ([this] (bool on) { s.midiMonitor = on; s.say (on ? "MIDI monitor on: play something" : "MIDI monitor off"); })) });
        {
            auto& mx = card ("THE MIXER ON YOUR CONTROLLER");
            const auto now = s.mixSummary();
            mx.rows.push_back ({ "Faders and buttons", now.isNotEmpty() ? "they move the mixer's channels, in every song" : "any controller with faders, taught in a moment", "mixer faders volume controller midi learn map nanokontrol", ctl<Info> (now.isNotEmpty() ? now.toUpperCase() : String ("NONE YET"), now.isNotEmpty()) });
            std::vector<std::pair<String, std::function<void()>>> rows, ones;
            for (auto [n, k] : { std::pair<const char*, int> { "FADERS", mixmap::volume }, { "PANS", mixmap::pan }, { "MUTES", mixmap::mute }, { "SOLOS", mixmap::solo } }) rows.push_back ({ n, [this, k = k] { leaveFor ([x = &s, k] { x->mixTeach (k, 0, true); }); } });
            for (auto [n, k] : { std::pair<const char*, int> { "MASTER", mixmap::master }, { "BANK <", mixmap::bankDown }, { "BANK >", mixmap::bankUp } }) ones.push_back ({ n, [this, k = k] { leaveFor ([x = &s, k] { x->mixTeach (k); }); } });
            ones.push_back ({ "RECS", [this] { leaveFor ([x = &s] { x->mixTeach (mixmap::arm, 0, true); }); } });
            mx.rows.push_back ({ "Teach a row", "click, then move them from left to right", "teach learn faders pans mutes solos", ctl<Pushes> (rows) });
            mx.rows.push_back ({ "And these", "BANK: on to the next channels", "teach learn master bank rec arm", ctl<Pushes> (ones) });
            mx.rows.push_back ({ "A fader waits until it meets the channel", "off: the volume jumps to the fader", "pick up pickup takeover jump soft", ctl<Switch> (s.mixPickUp(), std::function<void (bool)> ([this] (bool on) { s.setMixPickUp (on); })) });
            if (now.isNotEmpty()) mx.rows.push_back ({ "Start over", "one channel alone: right-click its fader in MIX", "forget reset clear mixer faders", ctl<Push> (String ("FORGET ALL"), std::function<void()> ([this] { leaveFor ([x = &s] { x->mixForget(); x->say ("The mixer's faders are forgotten"); }); })) });
        }
        const std::vector<std::pair<String, bool>> none { { "none found", false } };
        auto& mi = card ("MIDI INPUTS");
        if (s.midiPorts().empty()) mi.rows.push_back ({ "MIDI inputs", "", "midi in ports keyboards", ctl<Names> (none), true });
        else
        {
            mi.rows.push_back ({ "MIDI inputs", "", "midi in ports keyboards notes knobs sync clock follow tempo slave external mpc", ctl<PortRows> (std::vector<String> { "NOTES", "KNOBS", "SYNC" },
                                 std::function<std::vector<PortRows::Row>()> ([this] { return inputRows (s); }), std::function<void (const String&, int)> ([this] (const String& n, int use) {
                                     for (auto& p : s.midiPorts()) if (p.name == n && p.daw) use = (use & ~midiuse::notes) | ((use & midiuse::knobs) != 0 ? midiuse::notes : 0);   /* (a DAW port's notes are its buttons) */
                                     s.setPortUse (n, use); })), true });
            mi.rows.push_back ({ "NOTES", "keys, pads, bends, pedals", "notes keys pads", ctl<Info> (String ("plays your tracks"), false) });
            mi.rows.push_back ({ "KNOBS", "knobs, faders, buttons", "knobs control midi learn transport", ctl<Info> (String ("turns things in D4WN"), false) });
            mi.rows.push_back ({ "SYNC", "one device at a time", "sync clock tempo start stop follow", ctl<Info> (String ("D4WN follows its tempo, START and STOP"), false) });
        }
        mi.rows.push_back ({ "One keyboard for one track", "select the track, click IN: ALL KEYS on the left", "two keyboards split input track assign", ctl<Info> (String ("in the inspector"), false) });
        auto& mo = card ("MIDI OUTPUTS");
        if (s.midiOutputs().isEmpty()) mo.rows.push_back ({ "MIDI outputs", "", "midi out ports hardware", ctl<Names> (none), true });
        else mo.rows.push_back ({ "MIDI outputs", "", "midi out ports hardware clock sync send master", ctl<PortRows> (std::vector<String> { "CLOCK" },
                                  std::function<std::vector<PortRows::Row>()> ([this] { return outputRows (s); }), std::function<void (const String&, int)> ([this] (const String& n, int use) { s.setClockOut (n, (use & 1) != 0); })), true });
    }
    else if (id == songs)
    {
        auto& c = card ("SONGS FOLDER");
        c.rows.push_back ({ "New songs go to", Session::songsFolder().getFullPathName(), "folder save path location songs", ctl<Push> (String ("CHANGE"), std::function<void()> ([this] {
            /* the file window would open behind this one: step aside, come back when it is answered */
            leaveFor ([x = &s, back = hooks.reopen] {
                static std::unique_ptr<FileChooser> fc;
                fc = std::make_unique<FileChooser> ("Where should new songs go?", Session::songsFolder());
                fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [x, back] (const FileChooser& f) {
                    if (f.getResult().isDirectory()) { Session::setSongsFolder (f.getResult()); x->say ("New songs go to " + Session::songsFolder().getFullPathName() + " now"); }
                    if (back) back (songs);
                });
            }); })) });
        c.rows.push_back ({ "Look inside", "in the file manager", "folder show open explorer finder", ctl<Push> (String ("SHOW FOLDER"), std::function<void()> ([] { Session::songsFolder().createDirectory(); Session::songsFolder().revealToUser(); })) });
        if (Session::songsFolderSetting().existsAsFile())
            c.rows.push_back ({ "Back to the usual place", "the D4WN folder in your documents", "folder default reset", ctl<Push> (String ("RESET"), std::function<void()> ([this] { Session::setSongsFolder ({}); s.say ("New songs go to " + Session::songsFolder().getFullPathName() + " again"); })) });
    }
    else if (id == look)
    {
        auto& much = card ("HOW MUCH YOU SEE");
        much.rows.push_back ({ "The tools and tabs around your song", "BEGINNER: only what a first song needs. Nothing is lost, PRO has it", "beginner pro mode simple easy expert",
                               ctl<Seg> (std::vector<Seg::Item> { { "BEGINNER", true }, { "PRO", true } }, s.pro() ? 1 : 0, std::function<void (int)> ([this] (int i) { if ((i == 1) != s.pro() && hooks.mode) hooks.mode(); })) });
        auto& z = card ("SIZE");
        const auto screen = screenAt100 (owner != nullptr ? owner.getComponent() : this);
        const int now = roundToInt (Desktop::getInstance().getGlobalScaleFactor() * 100.0f);
        std::vector<Seg::Item> it; int on = -1; std::vector<int> v;
        for (int q : uiSizes) { if (q == now) on = (int) it.size(); it.push_back ({ String (q) + " %", uiSizeFits (q, screen) }); v.push_back (q); }
        z.rows.push_back ({ "Size of everything", "dark ones do not fit on this screen", "size zoom scale bigger font text small big percent", ctl<Seg> (it, on, std::function<void (int)> ([this, v] (int i) {
            const int q = v[(size_t) i];
            uiSizeFile().getParentDirectory().createDirectory(); uiSizeFile().replaceWithText (String (q));
            s.say ("Size: " + String (q) + " %");
            auto o = owner;
            leaveFor ([o, q, back = hooks.reopen] { if (o != nullptr) applyUiSize (o->getTopLevelComponent(), q); Timer::callAfterDelay (150, [back] { if (back) back (look); }); }); })) });
        auto& c = card ("COLOUR");
        c.rows.push_back ({ "GRAPHITE", "lighter, neutral grey - " + restart, "graphite grey night dark theme colour", ctl<Switch> (theme::graphiteNext(), std::function<void (bool)> ([] (bool o) { theme::setGraphite (o); })) });
        c.rows.push_back ({ "City in the mixer", "a window onto the city at night where the mixer is empty", "city window rain background mixer blade night", ctl<Switch> (CityWindow::wanted(), std::function<void (bool)> ([this] (bool o) { CityWindow::setWanted (o); s.changed(); })) });
        c.rows.push_back ({ "CALM LIGHTS", "softer, less blue, no flicker - " + restart, "calm lights blue flicker eyes neon", ctl<Switch> (theme::calmNext(), std::function<void (bool)> ([] (bool o) { theme::setCalm (o); })) });
        auto& tip = card ("TIPS");
        tip.rows.push_back ({ "Tips at the mouse", "what a button does pops up beside the mouse, not at the bottom", "tips tooltip balloon hover help mouse description hint info explain bottom line", ctl<Switch> (theme::tipsAtMouse(), std::function<void (bool)> ([] (bool o) { theme::setTipsAtMouse (o); })) });
        auto& b = card ("START");
        b.rows.push_back ({ "Loading screen", "the D4WN sign while it starts, a click skips it", "loading screen start splash intro logo skip", ctl<Switch> (StartScreen::wanted(), std::function<void (bool)> ([] (bool o) { StartScreen::setWanted (o); })) });
        auto& g = card ("GRAPHICS");
        g.rows.push_back ({ "Light graphics", light::now() ? "on right now: she stands still" : "AUTO: when the sound needs the power", "light graphics cpu slow old laptop battery", ctl<Seg> (std::vector<Seg::Item> { { "AUTO" }, { "ALWAYS" }, { "NEVER" } }, light::mode(), std::function<void (int)> ([] (int i) { light::setMode (i); })) });
       #if ! JUCE_WINDOWS   /* (Windows: Direct2D, always the card) */
        g.rows.push_back ({ "Draw with the graphics card", "off only for old drivers - " + restart, "gpu opengl graphics card driver", ctl<Switch> (gpuDrawing(), std::function<void (bool)> ([] (bool o) { setGpuDrawing (o); })) });
       #endif
    }
    else
    {
        auto& c = card ("PRESENCE");
        c.rows.push_back ({ "Show the hologram", restart, "hologram dawn figure on off", ctl<Switch> (Hologram::enabledNext(), std::function<void (bool)> ([] (bool o) { Hologram::setEnabled (o); })) });
        c.rows.push_back ({ "Dances to the beat", "while the song plays", "dance hologram move", ctl<Switch> (Hologram::dances(), std::function<void (bool)> ([] (bool o) { Hologram::setDances (o); })) });
        auto& v = card ("VOICE");
        v.rows.push_back ({ "D4WN talks", "compliments, tips, questions", "talk speak tips bubble quiet", ctl<Switch> (Hologram::talks(), std::function<void (bool)> ([] (bool o) { Hologram::setTalks (o); })) });
        v.rows.push_back ({ "Tour with D4WN", "a walk through everything", "tour help learn start", ctl<Push> (String ("START"), std::function<void()> ([this] { leaveFor (hooks.tour); })) });
    }
    return p;
}

/* ------------------------------------------------------------------------------ for the self-tests --- */
int SetupWindow::overlaps() const
{
    int bad = 0;
    for (size_t i = 0; i < sheet->kids.size(); ++i)
    {
        const auto a = sheet->kids[i]->getBounds().reduced (room);
        if (! sheet->getLocalBounds().contains (a)) ++bad;
        for (size_t j = 0; j < i; ++j) if (a.intersects (sheet->kids[j]->getBounds().reduced (room))) ++bad;
        for (auto& t : sheet->texts)
            if (a.intersects (t.text)) ++bad;
    }
    for (auto& t : sheet->texts)   /* nothing cut off with "..." (a folder's path may be) */
        for (auto [str, f] : { std::pair<String, Font> { t.title, type (15) }, { t.hint, type (12.5f, false) } })
            if (! str.containsAnyOf ("/\\") && GlyphArrangement::getStringWidth (f, str) > (float) t.text.getWidth()) { std::printf ("setup: \"%s\" does not fit\n", str.toRawUTF8()); ++bad; }
    return bad;
}

int SetupWindow::pressAll()
{
    int n = 0;
    for (auto& k : sheet->kids)
    {
        auto* c = dynamic_cast<Ctl*> (k.get());
        if (c == nullptr || c->count() == 0 || dynamic_cast<Seg*> (c) != nullptr) continue;   /* (sizes and devices close or rebuild) */
        const int was = c->chosen();
        const int other = c->count() == 1 ? 0 : (was + 1) % c->count();
        c->press (other);
        if (c->chosen() == was) return -1;
        c->press (c->count() == 1 ? 0 : was);
        if (c->chosen() != was) return -1;
        ++n;
    }
    return n;
}

static Ctl* ctlBeside (const std::vector<std::unique_ptr<Component>>& kids, Rectangle<int> r)
{
    for (auto& k : kids) if (auto* c = dynamic_cast<Ctl*> (k.get())) if (c->count() > 1 && c->getY() < r.getCentreY() && c->getBottom() > r.getCentreY() && c->getX() + room >= r.getRight()) return c;
    return nullptr;
}
int SetupWindow::pressOther (const String& title)
{
    for (auto& t : sheet->texts) if (t.title == title) if (auto* c = ctlBeside (sheet->kids, t.text)) { const int was = c->chosen(); c->press (was > 0 ? was - 1 : 1); return was; }
    return -1;
}
void SetupWindow::pressRow (const String& title, int i)
{
    for (auto& t : sheet->texts) if (t.title == title) if (auto* c = ctlBeside (sheet->kids, t.text)) { c->press (i); return; }
}
