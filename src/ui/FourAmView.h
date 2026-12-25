/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* 4AM's own panel in the lower zone: the city at four in the morning, out of focus behind smoked glass. Eight panes, dark machined
 * knobs with their light around them, clean lines that glow. No noise, no shift, no torn lines: the light alone makes the mood.
 * Two skins: CYAN (with the amber of the street lamps) and PURPLE; click the 4AM logo to switch.
 * Positions are in design units (1600 x 640, text at its baseline, sizes in points); the panel scales to the zone. The still parts are
 * drawn once into an image, only knobs and displays are drawn on change. Knobs the panel has no room for (PM, F.MODE, H.SIZE,
 * D.TIME, VOLUME ...) are on 4AM's device card. */
#pragma once
#include "ShareCard.h"
#include "CityWindow.h"
#include "PanelPics.h"
#include "../FourAmPlugin.h"
#include "Theme.h"

class FourAmView : public Component, private Timer, public SettableTooltipClient
{
public:
    explicit FourAmView (FourAmPlugin& plug) : p (&plug)
    {
        skin = skinFile().loadFileAsString().getIntValue() == 1 ? 1 : 0;
        lastPreset = p->presetName();
        build();
        startTimerHz (30);
    }
    static File skinFile() { return d4wnHome().getChildFile ("4am-skin.txt"); }

    void resized() override { cache = {}; }
    void paint (Graphics& g) override
    {
        const float sc = scale();
        const auto off = offset (sc);
        if (cache.isNull() || cacheScale != sc) renderStill (sc);
        g.drawImageAt (cache, (int) off.x, (int) off.y);
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::scale (sc).translated (off));
        drawLive (g);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        drag = -1;
        for (int i = (int) ctls.size(); --i >= 0;)
            if (ctls[(size_t) i].hit.contains (d)) { click (i, d, e); return; }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        auto& c = ctls[(size_t) drag];
        const auto& in = fouram::info (c.par);
        const float v = jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f));
        param (c.par)->setParameter (in.lo + v * (in.hi - in.lo), sendNotification);
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) param (ctls[(size_t) drag].par)->parameterChangeGestureEnd(); drag = -1; }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls) if ((c.kind == Knob || c.kind == Big) && c.hit.contains (d)) { param (c.par)->setParameter (fouram::info (c.par).def, sendNotification); return; }
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto d = toDesign (e.position);
        for (auto& c : ctls)
            if ((c.kind == Knob || c.kind == Big) && c.hit.contains (d))
            {
                const auto& in = fouram::info (c.par);
                param (c.par)->setParameter (in.lo + jlimit (0.0f, 1.0f, norm (c.par) + w.deltaY * 0.08f) * (in.hi - in.lo), sendNotification);
                return;
            }
    }
    void mouseMove (const MouseEvent& e) override
    {
        const auto d = toDesign (e.position);
        int h = -1;
        for (int i = 0; i < (int) ctls.size(); ++i) if (ctls[(size_t) i].hit.contains (d)) h = i;
        if (h != hover)
        {
            hover = h;
            setTooltip (h >= 0 ? ctls[(size_t) h].tip : String());
            repaint();
        }
    }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }

private:
    enum Kind { Knob, Big, Choice, Pattern, ChopOn, Preset, PrevNext, Save, Share, Logo, Card, EngLabel };
    struct Ctl { Kind kind; int par; Rectangle<float> hit; float r = 0; int value = 0; String label; bool acc = false; int segs = 20; float th = 6; String tip; };
    FourAmPlugin* p;
    te::Plugin::Ptr keep { p };   /* (after p: members start in this order) */
    std::vector<Ctl> ctls;
    Image cache, city; float cacheScale = 0;
    int skin = 0, drag = -1, hover = -1;
    float dragStart = 0;
    std::vector<float> lastVals;
    String lastPreset;
    int lastPattern = -1;
    uint32 lastSecond = 0;

    static constexpr float DW = 1600, DH = 640;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }

    Colour ON() const   { return theme::lamp (skin == 0 ? Colour (0xff22d9ff) : Colour (0xffff4a6e)); }
    Colour ACC() const  { return theme::lamp (skin == 0 ? Colour (0xffffa23a) : Colour (0xffb77bff)); }
    Colour LEG() const  { return skin == 0 ? Colour (0xffc4dbe4) : Colour (0xffe6d2dc); }
    Colour OFF() const  { return Colour (0x14ffffff); }
    Colour DIM() const  { return Colour (0xb0030507); }
    Colour SUB() const  { return LEG().withMultipliedAlpha (0.62f); }

    te::AutomatableParameter* param (int k) const { return p->params[k].get(); }
    float val (int k) const { return param (k)->getCurrentValue(); }
    float norm (int k) const { const auto& in = fouram::info (k); return (val (k) - in.lo) / (in.hi - in.lo); }
    int choice (int k) const { return roundToInt (val (k)); }

    /* text the way the sheet sets it: at its baseline, size in points, optional letter spacing */
    void txt (Graphics& g, const String& s, float x, float base, float pt, Colour c, int style = 0, Justification j = Justification::left, float spacing = 0.0f) const
    {
        auto f = theme::fontPt (pt, style);
        if (spacing != 0.0f) f = f.withExtraKerningFactor (spacing / pt);
        g.setFont (f); g.setColour (c);
        g.drawSingleLineText (s, roundToInt (x), roundToInt (base), j);
    }

    struct Sec { Rectangle<float> r; const char* name; };
    static const std::vector<Sec>& sections()
    {
        static const std::vector<Sec> s = {
            { { 20, 92, 470, 250 }, "MACROS" }, { { 500, 92, 350, 250 }, "OSC A  |  OSC B" }, { { 860, 92, 350, 250 }, "FILTER" },
            { { 1220, 92, 360, 250 }, "PHONK  |  AFRO" }, { { 20, 352, 390, 268 }, "ENVELOPES" }, { { 420, 352, 390, 268 }, "LO-FI  |  DREAMCORE" },
            { { 820, 352, 370, 268 }, "CHOP  |  GLITCHPOP" }, { { 1200, 352, 380, 268 }, "FX" } };
        return s;
    }
    void knob (int par, float cx, float cy, float r, int segs, float th, const String& label, bool acc, Kind k = Knob, const String& tip = {})
    {
        ctls.push_back ({ k, par, { cx - r - 8, cy - r - 8, r * 2 + 16, r * 2 + 16 }, r, 0, label, acc, segs, th, tip });
    }
    void build()
    {
        using namespace fouram;
        ctls.clear();
        ctls.push_back ({ Logo, -1, { 20, 14, 150, 72 }, 0, 0, "", false, 0, 0, "Click: skin CYAN / PURPLE" });
        ctls.push_back ({ PrevNext, -1, { 520, 24, 34, 52 }, 0, -1, "<", false, 0, 0, "The preset before" });
        ctls.push_back ({ Preset, -1, { 554, 24, 492, 52 }, 0, 0, "", false, 0, 0, "Presets: load, save your own" });
        ctls.push_back ({ PrevNext, -1, { 1046, 24, 34, 52 }, 0, 1, ">", false, 0, 0, "The next preset" });
        const char* vm[] = { "POLY", "MONO", "LEGATO" };
        for (int q = 0; q < 3; ++q) ctls.push_back ({ Choice, VMODE, { 1110.0f + q * 80, 30, 72, 34 }, 0, q, vm[q], false, 0, 0, "Voices" });
        ctls.push_back ({ Save, -1, { 1508, 30, 72, 34 }, 0, 0, "SAVE", false, 0, 0, "Save this sound as a preset" });
        const char* mac[] = { "TONE", "MOTION", "SPACE", "DIRT" };
        const char* mtip[] = { "Cutoff, envelope, resonance", "Detune, chorus, width", "Hall and delay", "Drive and filter drive" };
        for (int i = 0; i < 4; ++i) knob (TONE + i, 85.5f + (float) i * 113, 200, 47, 32, 7, mac[i], i % 2 == 1, Big, mtip[i]);
        ctls.push_back ({ EngLabel, OSCA, { 520, 212, 150, 24 }, 0, 0, "OSC A", false, 0, 0, "Click: next engine (right-click: back)" });
        ctls.push_back ({ EngLabel, OSCB, { 688, 212, 150, 24 }, 0, 0, "OSC B", false, 0, 0, "Click: next engine (right-click: back)" });
        knob (SHAPE, 558, 280, 25, 20, 4, "SHAPE", false); knob (DETUNE, 632, 280, 25, 20, 4, "DETUNE", false);
        knob (MIX, 726, 280, 25, 20, 4, "A / B", true); knob (BTUNE, 800, 280, 25, 20, 4, "B TUNE", true);
        const char* ft[] = { "CRUISE", "K-73", "PROB-6", "OB-SEM" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, FILTER, { 880.0f + (float) q * 79, 229, 73, 24 }, 0, q, ft[q], false, 0, 0, "The filter" });
        const int fK[] = { CUTOFF, RESO, ENVAMT, FDRIVE };
        const char* fN[] = { "CUTOFF", "RESO", "ENV", "DRIVE" };
        for (int q = 0; q < 4; ++q) knob (fK[q], 916.0f + (float) q * 79, 291, 21, 18, 4, fN[q], false);
        ctls.push_back ({ Card, GLIDE, { 1240, 128, 320, 42 }, 0, 0, "808 GLIDE", false, 0, 0, "Click: on/off (legato). Drag the number: the glide time" });
        ctls.push_back ({ Card, OSCA, { 1240, 180, 320, 42 }, 0, 3, "COWBELL", false, 0, 0, "Click: OSC A becomes the bell" });
        ctls.push_back ({ Card, OSCA, { 1240, 232, 320, 42 }, 0, 4, "LOG DRUM", false, 0, 0, "Click: OSC A becomes the log drum" });
        ctls.push_back ({ Card, CLIP, { 1240, 284, 320, 42 }, 0, 0, "CLIPPER", false, 0, 0, "Click: on/off. Drag the number: how hard" });
        for (int q = 0; q < 4; ++q) knob (FATT + q, 57.0f + (float) q * 45.5f, 546, 16.5f, 15, 3.5f, String::charToString ((juce_wchar) "ADSR"[q]), false);
        for (int q = 0; q < 4; ++q) knob (AATT + q, 242.0f + (float) q * 45.5f, 546, 16.5f, 15, 3.5f, String::charToString ((juce_wchar) "ADSR"[q]), true);
        const char* lf[] = { "WOBBLE", "CRUSH", "SHIMMER", "HAZE" };
        const int lfK[] = { WOBBLE, CRUSH, SHIMMER, HAZE };
        for (int q = 0; q < 4; ++q) knob (lfK[q], 483.0f + (float) q * 88, 432, 31, 22, 5, lf[q], q % 2 == 1);
        ctls.push_back ({ ChopOn, CHOP, { 848, 386, 320, 16 }, 0, 0, "", false, 0, 0, "Click: CHOP on/off" });
        ctls.push_back ({ Pattern, -1, { 850, 408, 320, 28 }, 0, 0, "", false, 0, 0, "Click a step: the chop pattern" });
        const char* cg[] = { "GLITCH", "PITCH", "FORMANT" };
        const int cgK[] = { GLITCH, PSTEP, FORMANT };
        for (int q = 0; q < 3; ++q) knob (cgK[q], 890.0f + (float) q * 115, 497, 29, 22, 5, cg[q], q == 1);
        const char* cr[] = { "1/8", "1/16", "1/32", "TRIP" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, CRATE, { 850.0f + (float) q * 80, 586, 74, 24 }, 0, q, cr[q], false, 0, 0, "The chop grid" });
        const char* fxN[] = { "DRIVE", "CHORUS", "DELAY", "HALL", "PUMP", "WIDTH" };
        const int fxK[] = { DRIVE, CHORUS, DELAY, HALL, PUMP, SPREAD };
        for (int q = 0; q < 6; ++q) knob (fxK[q], 1272.0f + (float) (q % 3) * 118, 432.0f + (float) (q / 3) * 116, 34, 24, 5, fxN[q], q % 2 == 1);
    }

    void click (int i, Point<float> d, const MouseEvent& e)
    {
        using namespace fouram;
        auto& c = ctls[(size_t) i];
        switch (c.kind)
        {
            case Knob: case Big:
                if (e.mods.isPopupMenu()) { param (c.par)->setParameter (info (c.par).def, sendNotification); break; }
                drag = i; dragStart = norm (c.par); param (c.par)->parameterChangeGestureBegin();
                break;
            case Choice: param (c.par)->setParameter ((float) c.value, sendNotification); break;
            case EngLabel:
            {
                const int n = info (c.par).choices;
                param (c.par)->setParameter ((float) ((choice (c.par) + (e.mods.isPopupMenu() ? n - 1 : 1)) % n), sendNotification);
                break;
            }
            case Card:
                if (c.par == OSCA) param (OSCA)->setParameter (choice (OSCA) == c.value ? 1.0f : (float) c.value, sendNotification);
                else
                {
                    const bool glide = c.par == GLIDE;
                    const bool on = val (c.par) > 0.001f && (! glide || choice (VMODE) > 0);
                    if (on && d.x > c.hit.getRight() - 70) { drag = i; dragStart = norm (c.par); param (c.par)->parameterChangeGestureBegin(); break; }
                    if (glide) param (VMODE)->setParameter (on ? 0.0f : 2.0f, sendNotification);
                    param (c.par)->setParameter (on ? 0.0f : (glide ? 0.35f : 0.4f), sendNotification);
                }
                break;
            case ChopOn: param (CHOP)->setParameter (val (CHOP) > 0.001f ? 0.0f : 0.8f, sendNotification); break;
            case Pattern:
            {
                const int s = jlimit (0, 15, (int) ((d.x - c.hit.getX()) / 20.0f));
                p->setChopPattern (p->chopPattern() ^ (1 << (15 - s)));
                if (val (CHOP) < 0.001f) param (CHOP)->setParameter (0.8f, sendNotification);   /* touching the pattern switches CHOP on */
                break;
            }
            case Preset:
            {   /* the menu opens right under the preset display, not at the panel's corner */
                const float sc = scale(); const auto off = offset (sc);
                p->presetMenu (this, localAreaToGlobal (ctls[(size_t) i].hit.transformedBy (AffineTransform::scale (sc).translated (off)).toNearestInt()));
                break;
            }
            case PrevNext: p->stepPreset (c.value < 0 ? -1 : 1); break;
            case Save: p->saveAs(); break;
            case Share:
            {
                FourAmView still (*p);              /* the picture: the panel at its own size */
                still.setSize ((int) DW, (int) DH);
                const auto nm = p->presetName(), shown = nm.contains (" - ") ? nm.fromFirstOccurrenceOf (" - ", false, false) : nm;
                share::open ("4AM", shown == "Init" ? String ("My sound") : shown, ".4am", p->presetText(), still.createComponentSnapshot (still.getLocalBounds(), true, 1.0f));
                break;
            }
            case Logo:
                skin = 1 - skin;
                skinFile().getParentDirectory().createDirectory();
                skinFile().replaceWithText (String (skin));
                cache = {};
                PanelPics::get().redraw ("4AM");
                break;
        }
        repaint();
    }

    void timerCallback() override
    {
        bool changed = false;
        if ((int) lastVals.size() != fouram::NPAR) { lastVals.assign (fouram::NPAR, -1e9f); changed = true; }
        for (int k = 0; k < fouram::NPAR; ++k) if (val (k) != lastVals[(size_t) k]) { lastVals[(size_t) k] = val (k); changed = true; }
        if (p->presetName() != lastPreset) { lastPreset = p->presetName(); changed = true; }
        if (p->chopPattern() != lastPattern) { lastPattern = p->chopPattern(); changed = true; }
        if (val (fouram::WOBBLE) > 0.001f) changed = true;   /* the PITCH DRIFT line moves */
        if (Time::getMillisecondCounter() / 5000 != lastSecond) { lastSecond = Time::getMillisecondCounter() / 5000; changed = true; }   /* the clock */
        if (changed) repaint();
    }

    /* a line of light: a clean core and air around it. No blur, so it costs nothing while a knob turns */
    static void neon (Graphics& g, const Path& q, Colour c, float w, float air = 1.0f)
    {
        const float wide[] = { 13.0f, 7.5f, 3.6f }, a[] = { 0.045f, 0.075f, 0.16f };
        for (int i = 0; i < 3; ++i) { g.setColour (c.withMultipliedAlpha (a[i] * air)); g.strokePath (q, PathStrokeType (w + wide[i], PathStrokeType::curved, PathStrokeType::rounded)); }
        g.setColour (c); g.strokePath (q, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.42f * c.getFloatAlpha())); g.strokePath (q, PathStrokeType (w * 0.42f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    static Path through (const std::vector<Point<float>>& pts) { Path q; for (size_t i = 0; i < pts.size(); ++i) if (i == 0) q.startNewSubPath (pts[i]); else q.lineTo (pts[i]); return q; }
    /* a small screen, the line in it and its light falling down to the bottom */
    void screen (Graphics& g, Rectangle<float> r) const
    {
        g.setColour (DIM()); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (Colour (0x12ffffff)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (Colour (0x0cffffff));
        for (int i = 1; i < 6; ++i) g.fillRect (r.getX() + r.getWidth() * (float) i / 6.0f, r.getY() + 4, 1.0f, r.getHeight() - 8);
    }
    void trace (Graphics& g, Rectangle<float> r, const std::vector<Point<float>>& pts, Colour c, float w) const
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        auto q = through (pts), under = q;
        under.lineTo (pts.back().x, r.getBottom()); under.lineTo (pts.front().x, r.getBottom()); under.closeSubPath();
        g.setGradientFill (ColourGradient (c.withAlpha (0.20f), 0, r.getY(), c.withAlpha (0.0f), 0, r.getBottom(), false));
        g.fillPath (under);
        neon (g, q, c, w);
    }
    /* a button of light: lit from within, brightest in the middle */
    void lamp (Graphics& g, Rectangle<float> r, bool on, bool hov, Colour c, float round = 4.0f) const
    {
        if (on)
        {
            for (int i = 3; --i >= 0;) { g.setColour (c.withAlpha (0.055f)); g.drawRoundedRectangle (r.expanded (1.0f + (float) i * 1.6f), round + 1.0f + (float) i, 3.0f + (float) i * 2.0f); }
            ColourGradient cg (c.withMultipliedBrightness (0.78f), r.getCentreX(), r.getCentreY(), c.withMultipliedBrightness (0.36f), r.getX(), r.getCentreY(), true);
            g.setGradientFill (cg);
        }
        else g.setColour (Colour (hov ? 0x22ffffff : 0x0dffffff));
        g.fillRoundedRectangle (r, round);
        g.setColour (on ? c.withAlpha (0.95f) : c.withAlpha (hov ? 0.55f : 0.24f)); g.drawRoundedRectangle (r.reduced (0.5f), round, 1.0f);
    }

    /* the still parts: the city out of focus, the panes of smoked glass in front of it, the logo, a little dust between them */
    void renderStill (float sc)
    {
        cacheScale = sc;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true);
        if (city.isNull()) city = CityWindow::faraway();
        Graphics g (cache);
        g.addTransform (AffineTransform::scale (sc));
        g.fillAll (Colour (0xff040609));
        if (city.isValid())
        {
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.setOpacity (1.0f);
            const float k = DW / (float) city.getWidth();
            g.drawImageTransformed (city, AffineTransform::scale (k).translated (0.0f, -0.30f * k * (float) city.getHeight()));
            g.setOpacity (1.0f);
        }
        if (skin == 1) { g.setColour (Colour (0xff5a1440).withAlpha (0.30f)); g.fillRect (0.0f, 0.0f, DW, DH); }
        g.setGradientFill (ColourGradient (Colour (0xd0040609), 0, 0, Colour (0x00040609), 0, 130, false)); g.fillRect (0.0f, 0.0f, DW, 130.0f);
        Random dust (4);
        for (int i = 0; i < 46; ++i) { const float d = 0.7f + 0.9f * dust.nextFloat(); g.setColour (Colours::white.withAlpha (0.04f + 0.10f * dust.nextFloat())); g.fillEllipse (dust.nextFloat() * DW, dust.nextFloat() * DH, d, d); }
        for (auto& s : sections())
        {
            const float round = 9.0f;
            for (int i = 4; --i >= 0;) { g.setColour (Colours::black.withAlpha (0.13f)); g.drawRoundedRectangle (s.r.translated (0, 2).expanded ((float) i), round + (float) i, 2.0f); }
            g.setGradientFill (ColourGradient (Colour (0xb40a1017), 0, s.r.getY(), Colour (0xc605080c), 0, s.r.getBottom(), false));
            g.fillRoundedRectangle (s.r, round);
            /* its edge catches the light from above, and only there */
            ColourGradient edge (ON().withAlpha (0.55f), s.r.getX() + s.r.getWidth() * 0.22f, s.r.getY(), ON().withAlpha (0.10f), s.r.getX() + s.r.getWidth() * 0.75f, s.r.getBottom(), false);
            g.setGradientFill (edge); g.drawRoundedRectangle (s.r.reduced (0.6f), round, 1.2f);
            Path bar; bar.startNewSubPath (s.r.getX() + 15, s.r.getY() + 13); bar.lineTo (s.r.getX() + 15, s.r.getY() + 24);
            neon (g, bar, ACC(), 2.6f);
            txt (g, s.name, s.r.getX() + 26, s.r.getY() + 24, 14.0f, LEG(), 0, Justification::left, 1.6f);
        }
        {
            GlyphArrangement ga; ga.addLineOfText (theme::fontPt (66.0f, 1), "4AM", 26.0f, 77.0f);
            Path lp; ga.createPath (lp);
            const float wide[] = { 34, 24, 16, 9, 4 };
            for (float x : wide) { g.setColour (ON().withAlpha (0.045f)); g.strokePath (lp, PathStrokeType (x, PathStrokeType::curved, PathStrokeType::rounded)); }
            g.setGradientFill (ColourGradient (ON().interpolatedWith (Colours::white, 0.86f), 0, 22, ON(), 0, 80, false)); g.fillPath (lp);
        }
        txt (g, "DRIFT  /  PHONK  /  NIGHT", 172, 47, 14.0f, ACC(), 0, Justification::left, 2.4f);
        txt (g, "D4WN  EST. 2026", 172, 68, 11.5f, SUB(), 0, Justification::left, 2.0f);
        const auto mid = Justification::horizontallyCentred;
        const char* mac[] = { "cutoff, env", "chorus, width", "hall, delay", "drive" };
        for (int i = 0; i < 4; ++i) txt (g, mac[i], 85.5f + (float) i * 113, 304, 11.5f, SUB(), 0, mid);
        txt (g, "FILTER ENV", 125, 505, 12.0f, LEG(), 0, mid, 0.6f);
        txt (g, "AMP ENV", 310, 505, 12.0f, LEG(), 0, mid, 0.6f);
        const char* subs[] = { "tape wow", "bits, rate", "octave hall", "soft VHS" };
        for (int i = 0; i < 4; ++i) txt (g, subs[i], 483.0f + (float) i * 88, 505, 11.5f, SUB(), 0, mid);
        const char* csub[] = { "stutters", "in steps", "vocal" };
        for (int i = 0; i < 3; ++i) txt (g, csub[i], 890.0f + (float) i * 115, 567, 11.5f, SUB(), 0, mid);
    }

    /* a knob: a dark machined cap that takes the light from above left, its value as light around it. No two alike: every cap has
       its own turn of the brushing and its own wear */
    void ring (Graphics& g, Point<float> c, float r, float v, Colour on, int segs, float th, int seed, bool pointer) const
    {
        Random rnd (seed);
        const float a0 = MathConstants<float>::pi * 1.25f, span = MathConstants<float>::pi * 1.5f;
        const float cap = r - th * 0.5f - jmax (2.5f, r * 0.10f), step = span / (float) segs, len = step * 0.62f;
        for (int i = 0; i < segs; ++i)
        {
            const float t = ((float) i + 0.5f) / (float) segs, a = a0 + span * t;
            const bool lit = (float) i / (float) segs < v - 1e-4f;
            Path s; s.addCentredArc (c.x, c.y, r, r, 0, a - len * 0.5f, a + len * 0.5f, true);
            if (lit) { g.setColour (on.withAlpha (0.10f)); g.strokePath (s, PathStrokeType (th + 7.0f)); g.setColour (on.withAlpha (0.16f)); g.strokePath (s, PathStrokeType (th + 3.0f)); }
            g.setColour (lit ? on.interpolatedWith (Colours::white, 0.10f + 0.12f * rnd.nextFloat()) : Colour (0x17ffffff));
            g.strokePath (s, PathStrokeType (th));
        }
        auto disc = [&] (float q) { return Rectangle<float> (c.x - q, c.y - q, q * 2, q * 2); };
        { ColourGradient sh (Colours::black.withAlpha (0.75f), c.x + 1, c.y + cap * 0.14f, Colours::black.withAlpha (0.0f), c.x + 1, c.y + cap * 1.32f, true); sh.addColour (0.72, Colours::black.withAlpha (0.6f)); g.setGradientFill (sh); g.fillEllipse (disc (cap * 1.2f).translated (1, cap * 0.14f)); }
        g.setGradientFill (ColourGradient (Colour (0xff4a5359), c.x - cap * 0.6f, c.y - cap * 0.8f, Colour (0xff080a0c), c.x + cap * 0.5f, c.y + cap * 0.8f, false)); g.fillEllipse (disc (cap));
        const float top = cap * 0.86f;
        g.setGradientFill (ColourGradient (Colour (0xff272d32), c.x - top * 0.4f, c.y - top, Colour (0xff101316), c.x + top * 0.4f, c.y + top, false)); g.fillEllipse (disc (top));
        /* the turned metal: two soft fans of light, each cap its own way round */
        const float turn = -0.75f + 0.35f * (rnd.nextFloat() - 0.5f);
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 7; ++k)
            {
                const float half = 0.55f - 0.07f * (float) k, a = turn + (float) side * MathConstants<float>::pi;
                Path f; f.addPieSegment (disc (top - 0.6f), a - half, a + half, 0.0f);
                g.setColour (Colours::white.withAlpha (side == 0 ? 0.012f : 0.007f)); g.fillPath (f);
            }
        if (cap > 14.0f)
            for (int k = 0; k < 4; ++k) { const float q = top * (0.35f + 0.6f * rnd.nextFloat()), a = rnd.nextFloat() * 6.28f; Path s; s.addCentredArc (c.x, c.y, q, q, 0, a, a + 0.5f + rnd.nextFloat(), true); g.setColour (Colours::white.withAlpha (0.03f + 0.03f * rnd.nextFloat())); g.strokePath (s, PathStrokeType (0.6f)); }
        { Path rim; rim.addCentredArc (c.x, c.y, cap - 0.5f, cap - 0.5f, 0, -1.7f, 0.5f, true); g.setColour (Colour (0x55d6e6ee)); g.strokePath (rim, PathStrokeType (0.9f)); }
        const float a = a0 + span * jlimit (0.0f, 1.0f, v), dx = std::sin (a), dy = -std::cos (a);
        Path ptr; const float in = pointer ? 0.42f : 0.76f, out = pointer ? 0.84f : 0.94f;
        ptr.startNewSubPath (c.x + dx * cap * in, c.y + dy * cap * in); ptr.lineTo (c.x + dx * cap * out, c.y + dy * cap * out);
        neon (g, ptr, on.interpolatedWith (Colours::white, 0.35f), jmax (1.6f, cap * 0.075f), 0.6f);
    }
    void drawLive (Graphics& g)
    {
        using namespace fouram;
        const auto mid = Justification::horizontallyCentred;
        g.setColour (DIM()); g.fillRoundedRectangle (520, 24, 560, 52, 7);
        g.setColour (ON().withAlpha (0.22f)); g.drawRoundedRectangle (520.5f, 24.5f, 559, 51, 7, 1.0f);
        for (int i = 0; i < (int) ctls.size(); ++i)
        {
            auto& c = ctls[(size_t) i];
            const Colour col = c.acc ? ACC() : ON();
            const bool hov = i == hover || i == drag;
            const auto ctr = c.hit.getCentre();
            switch (c.kind)
            {
                case Big:
                    ring (g, ctr, c.r, norm (c.par), col, c.segs, c.th, 1000 + i, false);
                    txt (g, String (roundToInt (norm (c.par) * 100)), ctr.x, ctr.y + 10, 25.0f, col.interpolatedWith (Colours::white, 0.45f), 0, mid);
                    txt (g, c.label, ctr.x, ctr.y + 84, 15.0f, hov ? col : LEG(), 0, mid, 1.0f);
                    break;
                case Knob:
                    ring (g, ctr, c.r, norm (c.par), col, c.segs, c.th, 1000 + i, true);
                    txt (g, hov ? FourAmPlugin::text (c.par, val (c.par)) : c.label, ctr.x, ctr.y + c.r + (c.r >= 28 ? 24.0f : 20.0f), c.r >= 28 ? 13.5f : 12.0f, hov ? col : LEG(), 0, mid);
                    break;
                case Choice:
                {
                    const bool on = choice (c.par) == c.value;
                    lamp (g, c.hit, on, hov, ON());
                    txt (g, c.label, ctr.x, ctr.y + (c.par == VMODE ? 5.5f : 5.0f), c.par == VMODE ? 13.5f : 12.0f, on ? Colours::white : LEG(), 0, mid);
                    break;
                }
                case EngLabel:
                    lamp (g, c.hit, false, hov, c.par == OSCA ? ON() : ACC());
                    txt (g, choiceName (c.par, choice (c.par)), ctr.x, ctr.y + 5, 12.5f, c.par == OSCA ? ON() : ACC(), 0, mid, 0.6f);
                    break;
                case Card:
                {
                    bool on = false; String desc;
                    if (c.par == OSCA) { on = choice (OSCA) == c.value; desc = c.value == 3 ? "the Memphis bell as an oscillator" : "Amapiano bass, the pitch drops in"; }
                    else if (c.par == GLIDE) { on = val (GLIDE) > 0.001f && choice (VMODE) > 0; desc = "mono, slides between notes"; }
                    else { on = val (c.par) > 0.001f; desc = "hard 808 clip, loud and dirty"; }
                    g.setColour (on ? ACC().withAlpha (0.13f) : hov ? Colour (0x1affffff) : Colour (0x0bffffff)); g.fillRoundedRectangle (c.hit, 5);
                    g.setColour (on ? ACC().withAlpha (0.8f) : Colour (0x18ffffff)); g.drawRoundedRectangle (c.hit.reduced (0.5f), 5, 1.0f);
                    if (on) { Path dot; dot.startNewSubPath (c.hit.getX() + 14, ctr.y - 6); dot.lineTo (c.hit.getX() + 14, ctr.y + 6); neon (g, dot, ACC(), 3.0f); }
                    else { g.setColour (Colour (0x26ffffff)); g.fillRoundedRectangle (c.hit.getX() + 12.5f, ctr.y - 7.5f, 3, 15, 1.5f); }
                    txt (g, c.label, c.hit.getX() + 28, c.hit.getY() + 19, 14.0f, on ? ACC().interpolatedWith (Colours::white, 0.35f) : LEG());
                    txt (g, desc, c.hit.getX() + 28, c.hit.getY() + 34, 11.0f, SUB());
                    if (on && c.par != OSCA) txt (g, String (roundToInt (norm (c.par) * 100)), c.hit.getRight() - 16, ctr.y + 8, 21.0f, ACC(), 0, Justification::right);
                    break;
                }
                case ChopOn:
                {
                    const bool on = val (CHOP) > 0.001f;
                    txt (g, on ? "CHOP PATTERN" : "CHOP PATTERN: OFF, CLICK TO START", c.hit.getX() + 2, c.hit.getY() + 12, 11.5f, on ? ACC() : hov ? LEG() : SUB(), 0, Justification::left, 0.6f);
                    break;
                }
                case Pattern:
                {
                    const int pat = p->chopPattern();
                    const bool active = val (CHOP) > 0.001f;
                    for (int s = 0; s < 16; ++s)
                    {
                        const Rectangle<float> q (c.hit.getX() + (float) s * 20, c.hit.getY(), 16, 28);
                        if (((pat >> (15 - s)) & 1) == 0) { g.setColour (Colour (s % 4 == 0 ? 0x20ffffff : 0x12ffffff)); g.fillRoundedRectangle (q, 3); }
                        else if (active) lamp (g, q, true, false, ACC(), 3);
                        else { g.setColour (ACC().withAlpha (0.30f)); g.fillRoundedRectangle (q, 3); }
                    }
                    break;
                }
                case Preset:
                {
                    const String nm = p->presetName(), kind = nm.contains (" - ") ? nm.upToFirstOccurrenceOf (" - ", false, false) : String ("SOUND"), shown = nm.contains (" - ") ? nm.fromFirstOccurrenceOf (" - ", false, false) : nm;
                    txt (g, kind.toUpperCase(), c.hit.getX() + 12, c.hit.getY() + 16, 10.5f, SUB(), 0, Justification::left, 1.6f);
                    txt (g, shown.toUpperCase(), c.hit.getX() + 12, c.hit.getY() + 42, 23.0f, hov ? ON() : Colour (0xfff2f8fa), 0, Justification::left, 1.2f);
                    txt (g, Time::getCurrentTime().formatted ("%H:%M"), c.hit.getRight() - 12, c.hit.getY() + 34, 17.0f, ON(), 0, Justification::right, 1.0f);
                    break;
                }
                case PrevNext:
                {
                    const float d = c.value < 0 ? -4.0f : 4.0f;
                    Path q; q.startNewSubPath (ctr.x - d, ctr.y - 8); q.lineTo (ctr.x + d, ctr.y); q.lineTo (ctr.x - d, ctr.y + 8);
                    if (hov) neon (g, q, ON(), 2.2f); else { g.setColour (SUB()); g.strokePath (q, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded)); }
                    break;
                }
                case Save: case Share:
                    lamp (g, c.hit, false, hov, ACC());
                    txt (g, c.label, ctr.x, ctr.y + 5.5f, 13.5f, ACC(), 0, mid, 0.6f);
                    break;
                case Logo: break;
            }
        }
        oscWave (g, { 520, 130, 150, 74 }, choice (OSCA), ON());
        oscWave (g, { 688, 130, 150, 74 }, choice (OSCB), ACC());
        filterCurve (g, { 880, 130, 310, 90 });
        envShape (g, { 40, 392, 170, 94 }, FATT, ON());
        envShape (g, { 225, 392, 170, 94 }, AATT, ACC());
        {
            const Rectangle<float> r (440, 526, 350, 76);
            screen (g, r);
            std::vector<Point<float>> pts;
            const float t = (float) (Time::getMillisecondCounter() % 100000) * 0.001f, wv = 0.12f + val (WOBBLE);
            for (int i = 0; i <= 350; i += 3)
                pts.push_back ({ 440.0f + (float) i, 566.0f + wv * (std::sin ((float) i * 0.06f + t * 2.0f) * 18.0f + std::sin ((float) i * 0.23f + t * 5.0f) * 4.0f) });
            trace (g, r, pts, ON(), 1.8f);
            txt (g, "PITCH DRIFT", 450, 542, 11.0f, SUB(), 0, Justification::left, 0.8f);
        }
    }
    void oscWave (Graphics& g, Rectangle<float> r, int eng, Colour c) const
    {
        screen (g, r);
        std::vector<Point<float>> pts;
        const float sh = val (fouram::SHAPE);
        for (int i = 0; i <= (int) r.getWidth() - 12; i += 2)
        {
            const float t = (float) i / (r.getWidth() - 12) * 2.0f, ph = t - std::floor (t);
            float v = 0;
            switch (eng)
            {
                case 1: for (float d : { -0.06f, 0.0f, 0.06f }) v += std::sin (2 * MathConstants<float>::pi * t * (1 + d) + d * 30) * 0.33f; break;
                case 2: v = std::sin (2 * MathConstants<float>::pi * t) * 0.6f + 0.3f * std::sin (6 * MathConstants<float>::pi * t + sh * 4); break;
                case 3: v = (ph < 0.5f ? 0.4f : -0.4f) + (std::fmod (ph * 1.48f, 1.0f) < 0.5f ? 0.3f : -0.3f); break;
                case 4: v = std::sin (2 * MathConstants<float>::pi * t * (1.0f + 1.5f * std::exp (-t * 3))) * std::exp (-t * 0.8f); break;
                default: v = sh < 0.34f ? 1 - 4 * std::abs (ph - 0.5f) : (sh < 0.67f ? 2 * ph - 1 : (ph < 0.5f ? 0.8f : -0.8f)); break;
            }
            pts.push_back ({ r.getX() + 6 + (float) i, r.getY() + r.getHeight() * 0.5f - v * r.getHeight() * 0.42f });
        }
        trace (g, r, pts, c, 1.8f);
    }
    void filterCurve (Graphics& g, Rectangle<float> r) const
    {
        screen (g, r);
        const float cut = norm (fouram::CUTOFF), res = val (fouram::RESO), mode = val (fouram::FMODE);
        const int type = choice (fouram::FILTER);
        std::vector<Point<float>> pts;
        for (int i = 0; i <= (int) r.getWidth(); i += 3)
        {
            const float f = (float) i / r.getWidth(), order = type == 3 ? 4.0f : 8.0f, x = std::pow (f / jmax (0.02f, cut), order);
            const float lp = 1.0f / (1.0f + x), hp = x / (1.0f + x);
            const float gn = (type == 0 || type == 3) ? lp * (1 - mode) + hp * mode : lp;
            const float peak = res * 0.55f * std::exp (-std::pow ((f - cut) / 0.05f, 2.0f));
            pts.push_back ({ r.getX() + (float) i, r.getBottom() - 8 - (gn * 52 + peak * 48) });
        }
        trace (g, r, pts, ON(), 2.2f);
    }
    void envShape (Graphics& g, Rectangle<float> r, int base, Colour c) const
    {
        screen (g, r);
        const float a = norm (base) * 0.3f + 0.02f, d = norm (base + 1) * 0.3f + 0.04f, s = norm (base + 2), rl = norm (base + 3) * 0.3f + 0.04f;
        const float x0 = r.getX() + 8, wd = 154, y0 = r.getBottom() - 8, ht = 76;
        const float tot = a + d + 0.2f + rl;
        trace (g, r, { { x0, y0 }, { x0 + wd * a / tot, y0 - ht }, { x0 + wd * (a + d) / tot, y0 - ht * s }, { x0 + wd * (a + d + 0.2f) / tot, y0 - ht * s }, { x0 + wd, y0 } }, c, 2.0f);
    }
};
