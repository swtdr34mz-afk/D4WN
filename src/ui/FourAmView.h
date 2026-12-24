/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* 4AM's own panel in the lower zone, drawn exactly as its design sheet (4AM-B3): a night-city screen with worn neon
 * lines, flickering segments, scratches, VHS colour shift and grain. Two skins: CYAN (cyan with red) and PURPLE (red
 * with violet); click the 4AM logo to switch.
 * All positions are the sheet's (1600 x 640, text at its baseline, sizes in points); the panel scales to the zone.
 * The still parts are drawn once into an image; only knobs and displays are drawn on change. The wear is random but
 * fixed per element, as no two knobs on a real panel are alike. Knobs the sheet has no room for (PM, F.MODE, H.SIZE,
 * D.TIME, VOLUME ...) are on 4AM's device card. */
#pragma once
#include "ShareCard.h"
#include "NightLook.h"
#include "../FourAmPlugin.h"
#include "Theme.h"

class FourAmView : public Component, private Timer, public SettableTooltipClient
{
public:
    explicit FourAmView (FourAmPlugin& plug) : p (&plug)
    {
        skin = skinFile().loadFileAsString().getIntValue() == 1 ? 1 : 0;
        lastPreset = p->presetName();   /* (the glitch is for a change, not for opening) */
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
        /* the whole panel, the live parts included, goes through the same "camera" as the sketch: VHS colour shift,
           a few torn lines, grain and the neon's bloom - that is what makes it glow */
        frame = cache.createCopy();
        {
            Graphics fg (frame);
            fg.addTransform (AffineTransform::scale (sc));
            drawLive (fg);
        }
        post (frame, sc);
        g.drawImageAt (frame, (int) off.x, (int) off.y);
        if (glitchT > 0) glitchOverlay (g);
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
    Image cache, frame; float cacheScale = 0;
    std::vector<uint8> grain;
    int skin = 0, drag = -1, hover = -1, glitchT = 0;
    float dragStart = 0;
    std::vector<float> lastVals;
    String lastPreset;
    int lastPattern = -1;
    uint32 lastSecond = 0;

    static constexpr float DW = 1600, DH = 640;
    float scale() const { return jmax (0.2f, jmin ((float) getWidth() / DW, (float) getHeight() / DH)); }
    Point<float> offset (float sc) const { return { std::round (((float) getWidth() - DW * sc) * 0.5f), std::round (((float) getHeight() - DH * sc) * 0.5f) }; }
    Point<float> toDesign (Point<float> q) const { const float sc = scale(); return (q - offset (sc)) / sc; }

    Colour ON() const   { return theme::lamp (skin == 0 ? Colour (0xff19f2ff) : Colour (0xffff2a4f)); }
    Colour ACC() const  { return skin == 0 ? Colour (0xffff2a4f) : Colour (0xffb45cff); }
    Colour LEG() const  { return skin == 0 ? Colour (0xe6bff6ff) : Colour (0xe6f4c8d6); }
    Colour OFF() const  { return ON().withAlpha (0.08f); }
    Colour DIM() const  { return Colours::black.withAlpha (0.55f); }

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
        ctls.push_back ({ PrevNext, -1, { 486, 24, 32, 52 }, 0, -1, "<", false, 0, 0, "The preset before" });
        ctls.push_back ({ Preset, -1, { 520, 24, 560, 52 }, 0, 0, "", false, 0, 0, "Presets: load, save your own" });
        ctls.push_back ({ PrevNext, -1, { 1082, 24, 24, 52 }, 0, 1, ">", false, 0, 0, "The next preset" });
        const char* vm[] = { "POLY", "MONO", "LEGATO" };
        for (int q = 0; q < 3; ++q) ctls.push_back ({ Choice, VMODE, { 1110.0f + q * 80, 30, 72, 34 }, 0, q, vm[q], false, 0, 0, "Voices" });
        ctls.push_back ({ Save, -1, { 1510, 34, 70, 30 }, 0, 0, "SAVE", false, 0, 0, "Save this sound as a preset" });
        const char* mac[] = { "TONE", "MOTION", "SPACE", "DIRT" };
        const char* mtip[] = { "Cutoff, envelope, resonance", "Detune, chorus, width", "Hall and delay", "Drive and filter drive" };
        for (int i = 0; i < 4; ++i) knob (TONE + i, 80.0f + i * 113, 200, 44, 28, 9, mac[i], i % 2 == 1, Big, mtip[i]);
        ctls.push_back ({ EngLabel, OSCA, { 520, 216, 150, 24 }, 0, 0, "OSC A", false, 0, 0, "Click: next engine (right-click: back)" });
        ctls.push_back ({ EngLabel, OSCB, { 688, 216, 150, 24 }, 0, 0, "OSC B", false, 0, 0, "Click: next engine (right-click: back)" });
        knob (SHAPE, 558, 285, 22, 18, 5, "SHAPE", false); knob (DETUNE, 632, 285, 22, 18, 5, "DETUNE", false);
        knob (MIX, 726, 285, 22, 18, 5, "A / B", true); knob (BTUNE, 800, 285, 22, 18, 5, "B TUNE", true);
        const char* ft[] = { "CRUISE", "K-73", "PROB-6", "OB-SEM" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, FILTER, { 880.0f + q * 78, 255, 72, 22 }, 0, q, ft[q], false, 0, 0, "The filter" });
        const int fK[] = { CUTOFF, RESO, ENVAMT, FDRIVE };
        const char* fN[] = { "CUTOFF", "RESO", "ENV", "DRIVE" };
        for (int q = 0; q < 4; ++q) knob (fK[q], 920.0f + q * 78, 307, 18, 16, 5, fN[q], false);
        ctls.push_back ({ Card, GLIDE, { 1240, 128, 320, 42 }, 0, 0, "808 GLIDE", false, 0, 0, "Click: on/off (legato). Drag the number: the glide time" });
        ctls.push_back ({ Card, OSCA, { 1240, 180, 320, 42 }, 0, 3, "COWBELL", false, 0, 0, "Click: OSC A becomes the bell" });
        ctls.push_back ({ Card, OSCA, { 1240, 232, 320, 42 }, 0, 4, "LOG DRUM", false, 0, 0, "Click: OSC A becomes the log drum" });
        ctls.push_back ({ Card, CLIP, { 1240, 284, 320, 42 }, 0, 0, "CLIPPER", false, 0, 0, "Click: on/off. Drag the number: how hard" });
        for (int q = 0; q < 4; ++q) knob (FATT + q, 62.0f + q * 42, 540, 14, 12, 4, String::charToString ((juce_wchar) "ADSR"[q]), false);
        for (int q = 0; q < 4; ++q) knob (AATT + q, 247.0f + q * 42, 540, 14, 12, 4, String::charToString ((juce_wchar) "ADSR"[q]), true);
        const char* lf[] = { "WOBBLE", "CRUSH", "SHIMMER", "HAZE" };
        const int lfK[] = { WOBBLE, CRUSH, SHIMMER, HAZE };
        for (int q = 0; q < 4; ++q) knob (lfK[q], 482.0f + q * 88, 435, 28, 20, 6, lf[q], q % 2 == 1);
        ctls.push_back ({ ChopOn, CHOP, { 848, 388, 220, 14 }, 0, 0, "", false, 0, 0, "Click: CHOP on/off" });
        ctls.push_back ({ Pattern, -1, { 850, 410, 336, 30 }, 0, 0, "", false, 0, 0, "Click a step: the chop pattern" });
        const char* cg[] = { "GLITCH", "PITCH", "FORMANT" };
        const int cgK[] = { GLITCH, PSTEP, FORMANT };
        for (int q = 0; q < 3; ++q) knob (cgK[q], 895.0f + q * 115, 502, 28, 20, 6, cg[q], q == 1);
        const char* cr[] = { "1/8", "1/16", "1/32", "TRIP" };
        for (int q = 0; q < 4; ++q) ctls.push_back ({ Choice, CRATE, { 852.0f + q * 84, 592, 76, 22 }, 0, q, cr[q], false, 0, 0, "The chop grid" });
        const char* fxN[] = { "DRIVE", "CHORUS", "DELAY", "HALL", "PUMP", "WIDTH" };
        const int fxK[] = { DRIVE, CHORUS, DELAY, HALL, PUMP, SPREAD };
        for (int q = 0; q < 6; ++q) knob (fxK[q], 1277.0f + (q % 3) * 120, 440.0f + (q / 3) * 112, 30, 20, 6, fxN[q], q % 2 == 1);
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
                const int s = jlimit (0, 15, (int) ((d.x - c.hit.getX()) / 21.0f));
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
                break;
        }
        repaint();
    }

    void timerCallback() override
    {
        bool changed = false;
        if ((int) lastVals.size() != fouram::NPAR) { lastVals.assign (fouram::NPAR, -1e9f); changed = true; }
        for (int k = 0; k < fouram::NPAR; ++k) if (val (k) != lastVals[(size_t) k]) { lastVals[(size_t) k] = val (k); changed = true; }
        if (p->presetName() != lastPreset) { lastPreset = p->presetName(); glitchT = 8; changed = true; }
        if (p->chopPattern() != lastPattern) { lastPattern = p->chopPattern(); changed = true; }
        if (glitchT > 0) { --glitchT; changed = true; }
        if (val (fouram::WOBBLE) > 0.001f) changed = true;   /* the PITCH DRIFT line moves */
        if (Time::getMillisecondCounter() / 1000 != lastSecond) { lastSecond = Time::getMillisecondCounter() / 1000; changed = true; }   /* the SP clock */
        if (changed) repaint();
    }

    /* a neon line that has seen nights: it wobbles, runs uneven, drops out here and there and has a faint ghost beside
       it (the VHS colour shift). Seeded by the line's place: the same every time it is drawn. */
    static void worn (Graphics& g, const std::vector<Point<float>>& pts, Colour c, float w, int seed)
    {
        if (pts.size() < 2) return;
        Random rnd (seed);
        std::vector<Point<float>> out;
        for (size_t i = 0; i + 1 < pts.size(); ++i)
        {
            const auto a = pts[i], b = pts[i + 1];
            const int n = jmax (1, (int) (a.getDistanceFrom (b) / 3.0f));
            for (int k = 0; k < n; ++k) out.push_back (a + (b - a) * ((float) k / (float) n));
        }
        out.push_back (pts.back());
        for (int ghost = 0; ghost < 2; ++ghost)
        {
            const float dx = ghost == 0 ? 1.6f : 0.0f, dy = ghost == 0 ? 0.8f : 0.0f, a = ghost == 0 ? 0.35f : 1.0f, wm = ghost == 0 ? 0.7f : 1.0f;
            size_t i = 0;
            while (i + 1 < out.size())
            {
                const int run = 3 + rnd.nextInt (12);
                if (rnd.nextFloat() < 0.10f) { i += (size_t) (1 + rnd.nextInt (3)); continue; }
                Path pp;
                for (size_t k = i; k < jmin (out.size(), i + (size_t) run + 1); ++k)
                {
                    const float j = w * 0.35f;
                    const Point<float> q (out[k].x + dx + rnd.nextFloat() * 2 * j - j, out[k].y + dy + rnd.nextFloat() * 2 * j - j);
                    if (k == i) pp.startNewSubPath (q); else pp.lineTo (q);
                }
                g.setColour (c.withMultipliedAlpha (a * (0.55f + 0.45f * rnd.nextFloat())));
                g.strokePath (pp, PathStrokeType (w * wm * (0.7f + 0.55f * rnd.nextFloat()), PathStrokeType::curved, PathStrokeType::rounded));
                i += (size_t) run;
            }
        }
    }
    static Path chamferPath (Rectangle<float> r, float c)
    {
        Path pp;
        pp.startNewSubPath (r.getX() + c, r.getY()); pp.lineTo (r.getRight(), r.getY()); pp.lineTo (r.getRight(), r.getBottom() - c);
        pp.lineTo (r.getRight() - c, r.getBottom()); pp.lineTo (r.getX(), r.getBottom()); pp.lineTo (r.getX(), r.getY() + c); pp.closeSubPath();
        return pp;
    }
    static std::vector<Point<float>> chamferPts (Rectangle<float> r, float c)
    {
        return { { r.getX() + c, r.getY() }, { r.getRight(), r.getY() }, { r.getRight(), r.getBottom() - c }, { r.getRight() - c, r.getBottom() },
                 { r.getX(), r.getBottom() }, { r.getX(), r.getY() + c }, { r.getX() + c, r.getY() } };
    }

    void renderStill (float sc)
    {
        cacheScale = sc;
        const int w = jmax (1, (int) std::ceil (DW * sc)), h = jmax (1, (int) std::ceil (DH * sc));
        cache = Image (Image::RGB, w, h, true);
        {
            Graphics g (cache);
            g.addTransform (AffineTransform::scale (sc));
            const Colour bgTop = skin == 0 ? Colour (0xff06101a) : Colour (0xff120614), bgBot = skin == 0 ? Colour (0xff030509) : Colour (0xff050205);
            g.setGradientFill (ColourGradient (bgTop, 0, 0, bgBot, 0, DH, false));
            g.fillRect (0.0f, 0.0f, DW, DH);
            Random rnd (9);
            g.setColour ((skin == 0 ? Colour (0xff0a2030) : Colour (0xff2a0a2e)).withAlpha (0.6f));
            for (float x = 0; x < DW;) { const float bw = 30.0f + (float) rnd.nextInt (61), bh = 60.0f + (float) rnd.nextInt (161); g.fillRect (x, DH - bh, bw - 4, bh); x += bw; }
            int seed = 100;
            for (auto& s : sections())
            {
                g.setColour ((skin == 0 ? Colour (0xff03070b) : Colour (0xff0a030b)).withAlpha (0.84f));
                g.fillPath (chamferPath (s.r, 14));
                worn (g, chamferPts (s.r, 14), ON().withAlpha (0.55f), 1.7f, ++seed);
                g.setColour (ACC()); g.fillRect (s.r.getX(), s.r.getY(), 6.0f, 26.0f);
                txt (g, s.name, s.r.getX() + 16, s.r.getY() + 20, 15.0f, LEG(), 1, Justification::left, 1.5f);
            }
            {
                GlyphArrangement ga; ga.addLineOfText (theme::fontPt (76.0f, 1), "4AM", 26.0f, 80.0f);
                Path lp; ga.createPath (lp);
                ColourGradient cg (Colours::white, 0, 14, Colour (0xfff2b3d9), 0, 82, false);
                cg.addColour (0.48, Colour (0xffb8b8cc)); cg.addColour (0.52, Colour (0xff40334d));
                g.setGradientFill (cg); g.fillPath (lp);
                g.setColour (ACC()); g.strokePath (lp, PathStrokeType (1.5f));
            }
            txt (g, "DRIFT  .  PHONK  .  NIGHT", 178, 46, 14.0f, ACC(), 1, Justification::left, 3.0f);
            txt (g, "D4WN // EST. 2026", 178, 68, 11.0f, LEG(), 0, Justification::left, 2.0f);
            txt (g, "FILTER ENV", 125, 503, 11.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, "AMP ENV", 310, 503, 11.0f, LEG(), 0, Justification::horizontallyCentred);
            txt (g, "PITCH DRIFT", 625, 610, 10.0f, LEG(), 0, Justification::horizontallyCentred);
            const Colour subC = ON().withAlpha (0.9f).withMultipliedBrightness (0.6f);
            const char* sub[] = { "tape wow & flutter", "bits and rate", "octave-up hall", "VHS: soft top, hiss" };
            for (int i = 0; i < 4; ++i) txt (g, sub[i], 482.0f + (float) i * 88, 503, 8.5f, subC, 0, Justification::horizontallyCentred);
            const char* csub[] = { "random stutters", "snaps in steps", "vocal chop" };
            for (int i = 0; i < 3; ++i) txt (g, csub[i], 895.0f + (float) i * 115, 570, 8.5f, subC, 0, Justification::horizontallyCentred);
            Random sr (31);
            for (int i = 0; i < 140; ++i)
            {
                const float x = sr.nextFloat() * DW, y = sr.nextFloat() * DH, l = 8.0f + sr.nextFloat() * 82.0f, a = sr.nextFloat() - 0.5f;
                g.setColour ((skin == 0 ? Colour (0xffccf2ff) : Colour (0xffffd9e6)).withAlpha (0.03f + 0.06f * sr.nextFloat()));
                g.drawLine (x, y, x + l * std::cos (a), y + l * std::sin (a), 0.4f + 0.6f * sr.nextFloat());
            }
            for (int i = 0; i < 3; ++i) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRect (0.0f, 100.0f + sr.nextFloat() * (DH - 160), DW, 2.0f + sr.nextFloat() * 4.0f); }
        }
        grain = nightGrain (w, h);
    }

    void post (Image& im, float sc) const { nightPost (im, sc, grain); }

    void ring (Graphics& g, Point<float> c, float r, float v, Colour on, int segs, float th, int seed) const
    {
        Random rnd (seed);
        const float a0 = MathConstants<float>::pi * 0.75f, a1 = MathConstants<float>::pi * 2.25f;
        static const float fl[6] = { 1, 1, 1, 0.85f, 0.6f, 0.35f };
        for (int i = 0; i < segs; ++i)
        {
            const float t = (float) i / (float) (segs - 1), a = a0 + (a1 - a0) * t, da = (a1 - a0) / (float) segs * 0.32f;
            const bool lit = t <= v + 1e-4f;
            const float flick = fl[rnd.nextInt (6)];
            const float jr = lit ? rnd.nextFloat() * 1.6f - 0.8f : 0.0f;
            const float d0 = da * (lit ? 0.8f + 0.3f * rnd.nextFloat() : 1.0f);
            Path s; s.addCentredArc (c.x, c.y, r + jr, r + jr, 0, a - d0 + MathConstants<float>::halfPi, a + da + MathConstants<float>::halfPi, true);
            if (lit) { g.setColour (on.withMultipliedAlpha (0.14f * flick)); g.strokePath (s, PathStrokeType (th + 6.0f)); }
            g.setColour (lit ? on.withMultipliedAlpha (flick) : OFF());
            g.strokePath (s, PathStrokeType (th));
        }
    }
    void seven (Graphics& g, float x, float y, float hgt, const String& s, Colour c) const
    {
        static const char* segs[] = { "abcdef", "bc", "abged", "abgcd", "fgbc", "afgcd", "afgedc", "abc", "abcdefg", "abcdfg" };
        const float w = hgt * 0.5f, t = hgt * 0.11f;
        for (auto ch : s)
        {
            const String on = ch == '-' ? "g" : (ch >= '0' && ch <= '9' ? segs[ch - '0'] : "");
            const Rectangle<float> geo[] = { { x + t, y, w - 2 * t, t }, { x + w - t, y + t, t, hgt / 2 - t * 1.5f }, { x + w - t, y + hgt / 2 + t / 2, t, hgt / 2 - t * 1.5f },
                                             { x + t, y + hgt - t, w - 2 * t, t }, { x, y + hgt / 2 + t / 2, t, hgt / 2 - t * 1.5f }, { x, y + t, t, hgt / 2 - t * 1.5f },
                                             { x + t, y + hgt / 2 - t / 2, w - 2 * t, t } };
            for (int k = 0; k < 7; ++k) { g.setColour (on.containsChar ((juce_wchar) ('a' + k)) ? c : c.withAlpha (0.08f)); g.fillRect (geo[k]); }
            x += w + hgt * 0.18f;
        }
    }
    void drawLive (Graphics& g)
    {
        using namespace fouram;
        int seed = 1000;
        for (int i = 0; i < (int) ctls.size(); ++i)
        {
            auto& c = ctls[(size_t) i];
            const Colour col = c.acc ? ACC() : ON();
            const bool hov = i == hover || i == drag;
            switch (c.kind)
            {
                case Big:
                {
                    const auto ctr = c.hit.getCentre();
                    ring (g, ctr, c.r, norm (c.par), col, c.segs, c.th, ++seed);
                    seven (g, ctr.x - 22, ctr.y - 12, 24, String (jmin (99, roundToInt (norm (c.par) * 100))).paddedLeft ('0', 2), col);
                    txt (g, c.label, ctr.x, ctr.y + 78, 14.0f, hov ? col : LEG(), 0, Justification::horizontallyCentred, 1.0f);
                    break;
                }
                case Knob:
                {
                    const auto ctr = c.hit.getCentre();
                    ring (g, ctr, c.r, norm (c.par), col, c.segs, c.th, ++seed);
                    const float pt = c.r >= 28 ? 12.0f : 10.0f, base = ctr.y + c.r + (c.r >= 28 ? 22.0f : (c.r >= 18 ? 17.0f : 21.0f));
                    txt (g, hov ? FourAmPlugin::text (c.par, val (c.par)) : c.label, ctr.x, base, pt, hov ? col : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case Choice:
                {
                    const bool on = choice (c.par) == c.value;
                    if (c.par == VMODE)
                    {
                        if (on) { g.setColour (ON()); g.fillPath (chamferPath (c.hit, 7)); }
                        else worn (g, chamferPts (c.hit, 7), ON().withAlpha (0.5f), 1.2f, ++seed);
                        txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 23, 13.0f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                        break;
                    }
                    if (on) { g.setColour (ON()); g.fillRect (c.hit); }
                    else { g.setColour (OFF()); g.drawRect (c.hit, 1.0f); }
                    txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 16, 11.0f, on ? Colours::black : LEG(), 0, Justification::horizontallyCentred);
                    break;
                }
                case EngLabel:
                    txt (g, c.label + "  " + String (choiceName (c.par, choice (c.par))), c.hit.getCentreX(), c.hit.getY() + 17, 12.0f, hov ? ON() : LEG(), 0, Justification::horizontallyCentred);
                    break;
                case Card:
                {
                    bool on = false; String desc;
                    if (c.par == OSCA) { on = choice (OSCA) == c.value; desc = c.value == 3 ? "the Memphis bell as an oscillator" : "Amapiano bass, the pitch drops in"; }
                    else if (c.par == GLIDE) { on = val (GLIDE) > 0.001f && choice (VMODE) > 0; desc = "mono, slides between notes"; }
                    else { on = val (c.par) > 0.001f; desc = "hard 808 clip, loud and dirty"; }
                    g.setColour (on ? ACC().withAlpha (0.22f) : DIM()); g.fillPath (chamferPath (c.hit, 8));
                    worn (g, chamferPts (c.hit, 8), on ? ACC() : OFF(), 1.4f, ++seed);
                    txt (g, c.label, c.hit.getX() + 14, c.hit.getY() + 19, 15.0f, on ? ACC() : LEG());
                    txt (g, desc, c.hit.getX() + 14, c.hit.getY() + 35, 10.0f, on ? LEG() : OFF());
                    if (on && c.par != OSCA) seven (g, c.hit.getRight() - 52, c.hit.getY() + 10, 22, String (jmin (99, roundToInt (norm (c.par) * 100))).paddedLeft ('0', 2), ACC());
                    break;
                }
                case ChopOn:
                    txt (g, val (CHOP) > 0.001f ? "CHOP PATTERN" : "CHOP PATTERN  (off - click)", c.hit.getX() + 2, c.hit.getY() + 12, 11.0f, val (CHOP) > 0.001f ? LEG() : ON().withAlpha (0.4f));
                    break;
                case Pattern:
                {
                    const int pat = p->chopPattern();
                    const bool active = val (CHOP) > 0.001f;
                    for (int s = 0; s < 16; ++s)
                    {
                        const bool on = ((pat >> (15 - s)) & 1) != 0;
                        g.setColour (on ? ACC().withMultipliedAlpha (active ? 1.0f : 0.4f) : OFF());
                        g.fillRect (c.hit.getX() + (float) s * 21, c.hit.getY(), 17.0f, 30.0f);
                    }
                    break;
                }
                case Preset:
                {
                    g.setColour (Colours::black.withAlpha (0.7f)); g.fillRect (c.hit);
                    const String nm = p->presetName(), shown = nm.contains (" - ") ? nm.fromFirstOccurrenceOf (" - ", false, false) : nm;
                    txt (g, "PLAY >  " + shown.toUpperCase(), c.hit.getX() + 20, c.hit.getY() + 36, 26.0f, Colours::white.withAlpha (0.92f), 1, Justification::left, 2.0f);
                    txt (g, "SP " + Time::getCurrentTime().formatted ("%H:%M:%S"), c.hit.getRight() - 20, c.hit.getY() + 36, 14.0f, LEG(), 0, Justification::right);
                    break;
                }
                case PrevNext: if (hov) txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 36, 24.0f, ON(), 0, Justification::horizontallyCentred); break;   /* the sketch shows no arrows: only on hover */
                case Save: txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 20, 14.0f, ACC(), 0, Justification::horizontallyCentred); break;
                case Share: txt (g, c.label, c.hit.getCentreX(), c.hit.getY() + 20, 14.0f, hov ? Colours::white : ON(), 0, Justification::horizontallyCentred); break;
                case Logo: break;
            }
        }
        oscWave (g, { 520, 135, 150, 70 }, choice (OSCA), ON(), 11);
        oscWave (g, { 688, 135, 150, 70 }, choice (OSCB), ACC(), 12);
        filterCurve (g, { 880, 135, 310, 110 });
        envShape (g, { 40, 395, 170, 90 }, FATT, ON(), 21);
        envShape (g, { 225, 395, 170, 90 }, AATT, ACC(), 22);
        {
            std::vector<Point<float>> pts;
            const float t = (float) (Time::getMillisecondCounter() % 100000) * 0.001f, wv = 0.25f + val (WOBBLE);
            for (int i = 0; i <= 330; i += 3)
                pts.push_back ({ 460.0f + (float) i, 565.0f + wv * (std::sin ((float) i * 0.06f + t * 2.0f) * 10.0f + std::sin ((float) i * 0.37f + t * 9.0f) * 3.0f) });
            worn (g, pts, ON(), 1.8f, 33);
        }
    }
    void oscWave (Graphics& g, Rectangle<float> r, int eng, Colour c, int seed) const
    {
        g.setColour (DIM()); g.fillRect (r);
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
        worn (g, pts, c, 1.6f, seed);
    }
    void filterCurve (Graphics& g, Rectangle<float> r) const
    {
        g.setColour (DIM()); g.fillRect (r);
        g.setColour (OFF());
        for (float x = r.getX(); x < r.getRight(); x += 31.0f) g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const float cut = norm (fouram::CUTOFF), res = val (fouram::RESO), mode = val (fouram::FMODE);
        const int type = choice (fouram::FILTER);
        std::vector<Point<float>> pts;
        for (int i = 0; i <= (int) r.getWidth(); i += 3)
        {
            const float f = (float) i / r.getWidth(), order = type == 3 ? 4.0f : 8.0f, x = std::pow (f / jmax (0.02f, cut), order);
            const float lp = 1.0f / (1.0f + x), hp = x / (1.0f + x);
            const float gn = (type == 0 || type == 3) ? lp * (1 - mode) + hp * mode : lp;
            const float peak = res * 0.55f * std::exp (-std::pow ((f - cut) / 0.05f, 2.0f));
            pts.push_back ({ r.getX() + (float) i, r.getY() + 100 - (gn * 70 + peak * 60) });
        }
        worn (g, pts, ON(), 2.4f, 41);
    }
    void envShape (Graphics& g, Rectangle<float> r, int base, Colour c, int seed) const
    {
        g.setColour (DIM()); g.fillRect (r);
        const float a = norm (base) * 0.3f + 0.02f, d = norm (base + 1) * 0.3f + 0.04f, s = norm (base + 2), rl = norm (base + 3) * 0.3f + 0.04f;
        const float x0 = r.getX() + 8, wd = 154, y0 = r.getY() + 82, ht = 74;
        const float tot = a + d + 0.2f + rl;
        worn (g, { { x0, y0 }, { x0 + wd * a / tot, y0 - ht }, { x0 + wd * (a + d) / tot, y0 - ht * s }, { x0 + wd * (a + d + 0.2f) / tot, y0 - ht * s }, { x0 + wd, y0 } }, c, 2.2f, seed);
    }
    void glitchOverlay (Graphics& g)
    {
        if (cache.isNull()) return;
        Random rnd (glitchT * 97 + 3);
        const auto off = offset (cacheScale);
        for (int i = 0; i < 4; ++i)
        {
            const int y = rnd.nextInt (jmax (1, cache.getHeight() - 20)), h = 3 + rnd.nextInt (10), dx = rnd.nextInt (40) - 20;
            g.drawImage (cache, (int) off.x + dx, (int) off.y + y, cache.getWidth(), h, 0, y, cache.getWidth(), h);
        }
    }
};
